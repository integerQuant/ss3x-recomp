#include "audio/movie/owner.h"
#include "audio/device/sound_device.h"
#include "services/numeric/renderer_numeric.h"
#include "services/process/game_scheduler.h"
#include "rendering/renderer/renderer.h"
#include "rendering/frames/source.h"
#include "rendering/renderer/owner.h"
#include "rendering/frames/drain.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

enum { OPEN_SETUP=1,OPEN_QUEUED,OPEN_FIRST,OPEN_DECODER,OPEN_AUDIO,OPEN_CLOCK,OPEN_IMAGE,OPEN_READY };
/* Original process-lifetime BSS 36C054. Movie image transfers are Source-actor serialized. */
static uint32_t active_movies;
uint32_t ssx3_native_movie_active_count(void){return active_movies;}

static uint16_t le16(const unsigned char *p){return (uint16_t)(p[0]|((unsigned)p[1]<<8));}
static int mad(const struct ssx3_native_strm_segment *s)
{return s&&s->extent>=4&&(!memcmp(s->bytes,"MADm",4)||!memcmp(s->bytes,"MADk",4)||!memcmp(s->bytes,"MADe",4));}
static int first_return(struct ssx3_native_movie *m)
{
 struct ssx3_native_strm_segment *s=m->first_packet;if(!s)return 0;
 int e;bool committed=false;
 if(!m->first_pinned){e=ssx3_native_strm_segment_pin_attempt(s,&committed);if(committed)m->first_pinned=1;if(e)return e;}
 if(!m->first_returned){
  struct ssx3_native_strm_retirement returned={0};e=ssx3_native_strm_segment_return_continue(s,&returned);
  if(returned.completed&&returned.operation_error)e=returned.operation_error;
  int lock=pthread_mutex_lock(&s->owner->lock);if(lock)return lock;
  m->first_returned=s->returned;lock=pthread_mutex_unlock(&s->owner->lock);
  if(e||lock)return e?e:lock;
 }
 committed=false;e=ssx3_native_strm_segment_unpin_attempt(s,&committed);
 if(committed){m->first_packet=NULL;m->first_pinned=m->first_returned=0;}
 return e;
}
static int fail(struct ssx3_native_movie *m,int e)
{if(e&&!m->failure)m->failure=e;return e;}
/* Setup calls can commit resources before returning an error.  They are not
 * restarted by resume_open, even when that native error happens to be EAGAIN. */
static int setup_fail(struct ssx3_native_movie *m,int e)
{if(e&&!m->failure)m->failure=e;return e;}
static int source_actor(const struct ssx3_native_movie *m)
{return m&&m->scheduler&&ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(m->scheduler));}
/* 173A70 waits by dispatching the actual process callbacks and yielding the
 * Source actor. Only an actual producer or sound-owned loan can justify a
 * wait; a stranded ring/loan is an explicit refusal rather than a spin. */
static int pump_stream(struct ssx3_native_movie *m,struct ssx3_native_strm *s,
 int video_wait,struct ssx3_native_strm_file_entry *request,int close_retry)
{
 if(!s||!ssx3_native_file_is_designated_actor(s->channel))return EPERM;
 int e=pthread_mutex_lock(&s->lock);if(e)return e;
 int failure=s->native_error;
 int io=s->active||s->orphan||s->launchers||s->callbacks;
 int ready=video_wait&&(s->routes[0].first||s->state==0);
 int retired=request&&request!=s->current_file&&request->completed&&!request->segment_refs;
 int sound_loan=0;
 if(video_wait&&s->state==2&&m->audio&&m->audio->opened&&m->audio->stream>=0&&m->audio->track>=0&&
    m->sound&&m->sound->installed&&m->sound->device&&
    m->sound->device->initialized&&m->sound->device->periodic_installed){
  if(s->output_count>1&&s->routes[1].first)sound_loan=1;
  for(struct ssx3_native_strm_segment *p=s->first_segment;!sound_loan&&p;p=p->next)
   if(p->handed_out&&!p->returned)sound_loan=1;
 }
 int references=0;
 for(struct ssx3_native_strm_file_entry *f=s->first_file;f;f=f->next)
  if(f->external_refs){references=1;break;}
 int stream_closed=close_retry&&!video_wait&&!request&&!s->file&&!io&&
  !s->first_segment&&!s->segment_pins&&!references;
 e=pthread_mutex_unlock(&s->lock);if(e)return e;
 /* A historical stream failure must not suppress a real cleanup join. */
 if(failure&&!request&&!close_retry)return failure;
 if(ready||retired||stream_closed)return 0;
 if(sound_loan){
  struct ssx3_audio_stream_query_result q=ssx3_audio_stream_query(m->sound,m->audio->stream);
  if(q.native_error)return q.native_error;
  if(q.game_result<0||!q.active_tracks)sound_loan=0;
 }
 if(!io&&!sound_loan)return EBUSY;
 int error=0;if(!ssx3_native_file_pump_actor(s->channel,&error))return error?error:EIO;
 /* Retiring file work does not require a healthy playback clock or audio
  * actor after their real owners have stopped. */
 if(request||close_retry)return 0;
 struct ssx3_process_callbacks *callbacks=ssx3_native_game_scheduler_callbacks(m->scheduler);
 error=atomic_load_explicit(&callbacks->error,memory_order_relaxed);
 if(!error)error=ssx3_native_timer_service_status(callbacks->timers);
 if(error)return error;
 if(m->sound&&m->sound->device&&m->sound->device->initialized){
  e=ssx3_native_audio_actor_lock(m->sound->actor);if(e)return e;
  int sound_error=m->sound->device->tick.error;
  e=ssx3_native_audio_actor_unlock(m->sound->actor);
  if(sound_error||e)return sound_error?sound_error:e;
 }
 return 0;
}
static int priorities(struct ssx3_native_strm *s,unsigned char normal,unsigned char boost)
{
 int e=pthread_mutex_lock(&s->lock);if(e)return e;
 s->normal_priority=normal;s->boost_priority=boost;
 s->priority=s->boosted?boost:normal;
 return pthread_mutex_unlock(&s->lock);
}
static int set_paused(struct ssx3_native_movie *m,int paused)
{
 uint32_t rate=paused?0u:4096u;
 if(m->audio){struct ssx3_audio_stream_mutation_result x=ssx3_native_movie_audio_set_rate(m->audio,(int32_t)rate);if(x.native_error)return x.native_error;}
 int e=ssx3_native_movie_clock_set_rate(&m->clock,rate);if(e)return e;
 m->paused=!!paused;return 0;
}
int ssx3_native_movie_open(struct ssx3_native_movie *m,
 struct ssx3_native_game_scheduler *scheduler,struct ssx3_audio_stream_registry *sound,
 struct ssx3_native_file_channel *files,struct ssx3_renderer *renderer,
 const char *video,const char *audio,uint32_t offset,uint32_t sort)
{
 if(!m||m->phase||!scheduler||m->scheduler!=scheduler||!files||!renderer||!video||!*video)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(scheduler))||
    !ssx3_native_file_is_designated_actor(files)||!ssx3_renderer_is_source(renderer))return EPERM;
 m->scheduler=scheduler;m->sound=sound;m->renderer=renderer;m->offset_ms=offset;
 m->image.selector=-1;m->image.draw_sort=sort;
 m->audio_enabled=sound&&sound->device&&sound->device->initialized;
 m->separate=audio&&*audio;
 /* 1735A0 sets the first stream's M route, the SC audio route and
  * discard fallback; the optional second stream routes only SC. */
 struct ssx3_native_strm_route video_routes[3]={
  {.mask=0xff,.value=0x4d,.target=1},
  {.mask=0xffff,.value=0x4353,.target=m->audio_enabled&&!m->separate?2:-1},
  {.mask=0,.value=0,.target=-2}};
 unsigned video_outputs=m->separate?1:2;
 if(m->separate)video_routes[1]=video_routes[2];
 m->phase=OPEN_SETUP;
 int e=ssx3_native_strm_open(&m->video_stream,files,m->separate?0x8fb80u:0xbfb80u,
  2,video_routes,m->separate?2:3,video_outputs);
 if(e)return setup_fail(m,e);
 e=priorities(m->video_stream,152,52);if(e)return setup_fail(m,e);
 if(m->separate){
  struct ssx3_native_strm_route routes[2]={{.mask=0xffff,.value=0x4353,.target=m->audio_enabled?1:-1},{.mask=0,.value=0,.target=-2}};
  e=ssx3_native_strm_open(&m->audio_stream,files,0x2fb80u,2,routes,2,1);if(e)return setup_fail(m,e);
  e=priorities(m->audio_stream,152,52);if(e)return setup_fail(m,e);
  /* 17374A enqueues the separate audio file before the video file;
   * 177D60 starts each real request on admission. */
  e=ssx3_native_strm_enqueue_owned(m->audio_stream,audio,0,0,&m->audio_request);if(e)return setup_fail(m,e);
  e=ssx3_native_strm_start(m->audio_stream);if(e)return setup_fail(m,e);
 }
 e=ssx3_native_strm_enqueue_owned(m->video_stream,video,0,0,&m->video_request);if(e)return setup_fail(m,e);
 e=ssx3_native_strm_start(m->video_stream);if(e)return setup_fail(m,e);
 m->phase=OPEN_QUEUED;
 return ssx3_native_movie_resume_open(m);
}
int ssx3_native_movie_allocate(struct ssx3_native_movie **out,struct ssx3_native_game_scheduler *scheduler,
 struct ssx3_native_file_channel *files,struct ssx3_renderer *renderer)
{
 if(!out||*out||!scheduler||!files||!renderer)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(scheduler))||
    !ssx3_native_file_is_designated_actor(files)||!ssx3_renderer_is_source(renderer))return EPERM;
 struct ssx3_native_movie *m=calloc(1,sizeof *m);if(!m)return ENOMEM;
 m->scheduler=scheduler;m->image.selector=-1;*out=m;return 0;
}
int ssx3_native_movie_create(struct ssx3_native_movie **out,
 struct ssx3_native_game_scheduler *scheduler,struct ssx3_audio_stream_registry *sound,
 struct ssx3_native_file_channel *files,struct ssx3_renderer *renderer,
 const char *video,const char *audio,uint32_t offset,uint32_t sort)
{
 if(!out||*out||!scheduler||!files||!renderer||!video||!*video)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(scheduler))||
    !ssx3_native_file_is_designated_actor(files)||!ssx3_renderer_is_source(renderer))return EPERM;
 int e=ssx3_native_movie_allocate(out,scheduler,files,renderer);if(e)return e;
 struct ssx3_native_movie *m=*out;
 e=ssx3_native_movie_open(m,scheduler,sound,files,renderer,video,audio,offset,sort);
 if(e&&!m->phase){free(m);*out=NULL;}
 return e;
}
static int resume_open_step(struct ssx3_native_movie *m)
{
 if(!m||!m->phase||m->closing)return EINVAL;if(!source_actor(m))return EPERM;if(m->failure)return m->failure;
 int e;
 if(m->phase==OPEN_QUEUED){
  if(m->defer_playback)return 0;
  e=priorities(m->video_stream,151,51);if(e)return setup_fail(m,e);
  if(m->audio_stream){e=priorities(m->audio_stream,151,51);if(e)return setup_fail(m,e);}
  m->phase=OPEN_FIRST;
 }
 if(m->phase==OPEN_FIRST){
  for(;;){
   if(m->first_packet&&!mad(m->first_packet)){e=first_return(m);if(e)return fail(m,e);}
   if(!m->first_packet){
    e=ssx3_native_strm_take(m->video_stream,0,&m->first_packet);if(e)return fail(m,e);
    if(!m->first_packet){bool done=false;e=ssx3_native_strm_finished(m->video_stream,0,&done);if(e)return fail(m,e);return done?fail(m,ENODATA):EAGAIN;}
    if(!mad(m->first_packet))continue;
   }
   if(m->first_packet->extent<20)return fail(m,EINVAL);
   uint32_t w=le16(m->first_packet->bytes+16),h=le16(m->first_packet->bytes+18);
   e=ssx3_native_movie_decoder_open(&m->decoder,w,h);if(e)return fail(m,e);
   m->phase=OPEN_DECODER;break;
  }
 }
 if(m->phase==OPEN_DECODER){
  if(m->first_packet){
   struct ssx3_native_strm_segment *s=m->first_packet;m->first_packet=NULL;
   e=ssx3_native_movie_decoder_submit(&m->decoder,s);
   m->decoder.frame_counter=1;
   if(e)return fail(m,e);
  }else if(m->decoder.pending){e=ssx3_native_movie_decoder_resume(&m->decoder);if(e)return fail(m,e);m->decoder.frame_counter=1;}
  if(!m->decoder.ready)return fail(m,EIO);
  m->saved_frame_counter=m->decoder.frame_counter;m->frame_pending=1;m->phase=OPEN_AUDIO;
 }
 if(m->phase==OPEN_AUDIO){
  if(m->audio_enabled){
   struct ssx3_native_strm *s=m->separate?m->audio_stream:m->video_stream;
   struct ssx3_native_strm_file_entry *request=m->separate?m->audio_request:m->video_request;
   e=ssx3_native_movie_audio_open(&m->audio,m->sound,s,m->separate?0:1,request);if(e)return fail(m,e);
  }
  m->phase=OPEN_CLOCK;
 }
 if(m->phase==OPEN_CLOCK){
  e=ssx3_native_movie_clock_open(&m->clock,m->scheduler);if(e)return fail(m,e);
  e=ssx3_native_movie_clock_begin(&m->clock,m->audio);if(e)return fail(m,e);
  if(m->audio){
   struct ssx3_audio_stream_mutation_result x=ssx3_native_movie_audio_start(m->audio);if(x.native_error)return fail(m,x.native_error);
   x=ssx3_native_movie_audio_set_rate(m->audio,4096);if(x.native_error)return fail(m,x.native_error);
  }
  e=ssx3_native_movie_clock_set_rate(&m->clock,4096);if(e)return fail(m,e);
  m->phase=OPEN_IMAGE;
 }
 if(m->phase==OPEN_IMAGE){
  /* 170480 pauses the real audio/clock while 171300 creates its image,
   * then resumes them before returning the first decoded frame. */
  e=set_paused(m,1);if(e)return fail(m,e);
  uint32_t sort=m->image.draw_sort;
  e=ssx3_native_movie_image_open(&m->image,m->renderer,m->decoder.width,m->decoder.height,sort);if(e)return fail(m,e);
  e=set_paused(m,0);if(e)return fail(m,e);
  ++active_movies;m->counted_active=1; /* 1704D1 */
  m->phase=OPEN_READY;
 }
 return 0;
}
int ssx3_native_movie_resume_open(struct ssx3_native_movie *m)
{
 if(!m)return EINVAL;
 for(;;){
  int e=resume_open_step(m);
  if(e!=EAGAIN||m->failure)return e;
  e=pump_stream(m,m->video_stream,1,NULL,0);if(e)return fail(m,e);
 }
}
int ssx3_native_movie_start_deferred(struct ssx3_native_movie *m)
{
 if(!m)return EINVAL;
 if(m->failure)return m->failure;
 if(!m->defer_playback||m->phase!=OPEN_QUEUED||m->closing)return EINVAL;
 if(!source_actor(m))return EPERM;
 m->defer_playback=0;return ssx3_native_movie_resume_open(m);
}
static int poll_finished(struct ssx3_native_movie *m,int *complete)
{
 int drained=1,e;
 if(m->audio){e=ssx3_native_movie_audio_drained(m->audio,&drained);if(e)return fail(m,e);}
 m->complete=!!drained;*complete=m->complete;return 0;
}
static int update_step(struct ssx3_native_movie *m,int *complete)
{
 if(!m||!complete||m->phase!=OPEN_READY||m->closing)return EINVAL;
 if(!source_actor(m))return EPERM;
 if(m->failure)return m->failure;*complete=m->complete;if(m->complete||m->frame_pending)return 0;
 int due=0,e;
 if(!m->decoder.advance.phase){e=ssx3_native_movie_clock_due(&m->clock,m->offset_ms,m->decoder.frame_rate,m->saved_frame_counter,&due);if(e)return fail(m,e);if(!due)return m->video_ended?poll_finished(m,complete):0;}
 int ready=0;int32_t target=ssx3_float_to_game_int(m->clock.frame_position);
 e=ssx3_native_movie_decoder_advance(&m->decoder,m->video_stream,0,target,&ready);
 if(e==EAGAIN&&!m->decoder.retirement_error){
  struct ssx3_native_file_result result={0};int status=ssx3_native_strm_status(m->video_stream,&result);
  if(!status)return EAGAIN;
  return fail(m,status);
 }
 if(e)return fail(m,e);m->saved_frame_counter=m->decoder.frame_counter;
 if(ready){m->video_ended=0;m->frame_pending=1;return 0;}
 m->video_ended=1;return poll_finished(m,complete);
}
int ssx3_native_movie_update(struct ssx3_native_movie *m,int *complete)
{
 if(!m)return EINVAL;
 for(;;){
  int e=update_step(m,complete);
  if(e!=EAGAIN||m->failure)return e;
  e=pump_stream(m,m->video_stream,1,NULL,0);if(e)return fail(m,e);
 }
}
int ssx3_native_movie_pause(struct ssx3_native_movie *m,int paused)
{
 if(!m||m->phase!=OPEN_READY||m->closing)return EINVAL;
 if(!source_actor(m))return EPERM;if(m->failure)return m->failure;
 paused=!!paused;if(m->complete||m->paused==(unsigned)paused)return 0;
 return fail(m,set_paused(m,paused));
}
int ssx3_native_movie_draw(struct ssx3_native_movie *m,
 struct ssx3_command_banks *banks,struct ssx3_native_view_matrix_stack *view,int force_redraw)
{
 if(!m||m->phase!=OPEN_READY||m->closing)return EINVAL;if(!source_actor(m))return EPERM;if(m->failure)return m->failure;
 if(force_redraw||m->paused||m->complete){
  /* A paused or finished movie redraws its current display texture. */
  return fail(m,ssx3_native_movie_image_redraw(&m->image,banks,view));
 }
 if(m->frame_pending){int consumed=0;int e=ssx3_native_movie_image_present(&m->image,&m->decoder,banks,view,&consumed);
  if(consumed)m->frame_pending=0;return fail(m,e);}
 return fail(m,ssx3_native_movie_image_redraw(&m->image,banks,view));
}
static void movie_child(struct ssx3_native_movie *m,const struct ssx3_native_strm_retirement *out)
{
 if(out->operation_error&&!m->failure)m->failure=out->operation_error;
 if(out->cleanup_error&&!m->cleanup_error)m->cleanup_error=out->cleanup_error;
 m->stream_pending_io=out->pending_io;
}
static int close_first_packet(struct ssx3_native_movie *m)
{
 struct ssx3_native_strm_segment *s=m->first_packet;if(!s)return 0;int error;
 if(!m->first_pinned){bool committed=false;error=ssx3_native_strm_segment_pin_attempt(s,&committed);
  if(committed){m->first_pinned=1;if(error&&!m->cleanup_error)m->cleanup_error=error;}if(error)return error;}
 if(!m->first_returned){struct ssx3_native_strm_retirement out={0};error=ssx3_native_strm_segment_return_continue(s,&out);
  movie_child(m,&out);if(!out.completed)return error?error:EBUSY;m->first_returned=1;}
 bool committed=false;error=ssx3_native_strm_segment_unpin_attempt(s,&committed);
 if(committed){m->first_packet=NULL;m->first_pinned=m->first_returned=0;if(error&&!m->cleanup_error)m->cleanup_error=error;}
 return error;
}
static int close_stream(struct ssx3_native_movie *m,struct ssx3_native_strm **s,struct ssx3_native_strm_file_entry **request)
{
 if(!*s)return 0;int error;
 while(*request){struct ssx3_native_strm_retirement out={0};
  error=ssx3_native_strm_reap_orphan_continue(*s,&out);movie_child(m,&out);if(!out.completed)return error?error:EBUSY;
  error=ssx3_native_strm_cancel_owned_continue(*s,*request,&out);movie_child(m,&out);
  if(out.completed){error=ssx3_native_strm_release_owned(*s,request);if(error){if(!*request&&!m->cleanup_error)m->cleanup_error=error;return error;}break;}
  if(!out.pending_io)return error?error:EBUSY;
  error=pump_stream(m,*s,0,*request,0);if(error)return error;
 }
 while(*s){struct ssx3_native_file_result result={0};struct ssx3_native_strm_retirement out={0};
  error=ssx3_native_strm_reap_orphan_continue(*s,&out);movie_child(m,&out);if(!out.completed)return error?error:EBUSY;
  error=ssx3_native_strm_close_continue(s,&result,&out);movie_child(m,&out);if(out.completed)return out.cleanup_error;
  if(!out.pending_io)return error?error:EBUSY;
  error=pump_stream(m,*s,0,NULL,1);if(error)return error;
 }
 return 0;
}
static int close_movie(struct ssx3_native_movie *m,int *completed)
{
 *completed=0;
 if(!m)return EINVAL;if(!source_actor(m))return EPERM;
 if(!m->phase){*completed=1;return 0;}
 m->closing=1;int e;
 if(m->image.opened&&!m->renderer_drained){
  if(!m->renderer||!m->renderer->owner)return EINVAL;
  if(!ssx3_renderer_drain(m->renderer->owner))return EIO;
  m->renderer_drained=1;
 }
 if(m->image.renderer){
  e=ssx3_native_movie_image_cancel_presentation(&m->image);if(e)return e;
  /* 1706E0 releases the held video frame before retiring its renderer. */
  if(m->decoder.ready){e=ssx3_native_movie_decoder_release_frame(&m->decoder);if(e)return e;}
  struct ssx3_native_strm_retirement image={0};e=ssx3_native_movie_image_close_continue(&m->image,&image);movie_child(m,&image);
  if(!image.completed)return e?e:EBUSY;
  if(m->counted_active){--active_movies;m->counted_active=0;} /* 170739 */
 }
 if(m->decoder.pending){struct ssx3_native_strm_retirement out={0};
  e=ssx3_native_movie_decoder_retire_packet_continue(&m->decoder,&out);movie_child(m,&out);
  if(!out.completed)return e?e:EBUSY;
 }
 if(m->decoder.ready){e=ssx3_native_movie_decoder_release_frame(&m->decoder);if(e)return e;}
 if(m->decoder.advance.phase){e=ssx3_native_movie_decoder_cancel_advance(&m->decoder);if(e)return e;}
 if(m->decoder.codec||m->decoder.planes){e=ssx3_native_movie_decoder_close(&m->decoder);if(e)return e;}
 if(m->first_packet){
  e=close_first_packet(m);if(e&&m->first_packet)return e;
  if(e&&!m->cleanup_error)m->cleanup_error=e;
 }
 if(m->audio){struct ssx3_native_strm_retirement out={0};e=ssx3_native_movie_audio_close_continue(&m->audio,&out);movie_child(m,&out);
  if(!out.completed)return e?e:EBUSY;
 }
 if(m->clock.scheduler){e=ssx3_native_movie_clock_close(&m->clock);if(e)return e;}
 e=close_stream(m,&m->video_stream,&m->video_request);
 if(e&&m->video_stream)return e;
 if(e&&!m->cleanup_error)m->cleanup_error=e;
 e=close_stream(m,&m->audio_stream,&m->audio_request);
 if(e&&m->audio_stream)return e;
 if(e&&!m->cleanup_error)m->cleanup_error=e;
 e=m->cleanup_error;m->phase=0;*completed=1;return e;
}
int ssx3_native_movie_close_continue(struct ssx3_native_movie **owner,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};if(!owner||!*owner)return EINVAL;
 struct ssx3_native_movie *m=*owner;if(m->close_running)return EBUSY;m->close_running=1;m->stream_pending_io=0;
 int completed=0,error=close_movie(m,&completed);m->close_running=0;
 out->operation_error=m->failure;out->cleanup_error=m->cleanup_error;out->pending_io=m->stream_pending_io;out->completed=completed;
 if(!completed)return error?error:EBUSY;
 free(m);*owner=NULL;out->pending_io=0;return out->cleanup_error;
}
int ssx3_native_movie_close(struct ssx3_native_movie **out,int *native_error)
{
 if(!native_error)return 0;struct ssx3_native_strm_retirement result={0};
 *native_error=ssx3_native_movie_close_continue(out,&result);return result.completed;
}
