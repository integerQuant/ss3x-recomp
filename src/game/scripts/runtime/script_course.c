#include "rendering/frames/gameplay_scene_draw.h"
#include "audio/movie/owner.h"
#include "audio/sequence/frontend_sequence.h"
#include "audio/gameplay/sound_gameplay_events.h"
#include "scripts/runtime/script_course.h"
#include "scripts/runtime/script_runtime.h"
#include "gameplay/session/owner.h"
#include "scripts/runtime/script_archive_slots.h"
#include "audio/process/sound_cancel_outcome.h"
#include "player/effects/effect_process.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/game_random.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "player/manager/selection.h"
#include "services/modes/game_mode.h"
#include "services/errors/diagnostics.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "gameplay/session/ordering.h"
#include "gameplay/views/layout.h"
#include "gameplay/world/world.h"
#include "services/numeric/renderer_numeric.h"
#include "scripts/runtime/script_embedded.h"
#include "gameplay/states/transition_manager.h"
#include "gameplay/views/viewport_effect.h"
#include "gameplay/views/view.h"
#include "frontend/ui/context_lookup.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/input.h"
#include "audio/process/sound_process.h"
#include "services/game/game_music.h"
#include <xmmintrin.h>
static int channel_cancel_live(struct ssx3_native_script_runtime *,unsigned,int,int);
static int channel_cancel_live_continue(struct ssx3_native_script_runtime *,unsigned,int,int,const void *,struct ssx3_sound_cancel_outcome *);
static int channel_drop_continue(struct ssx3_native_script_runtime *,struct ssx3_script_channel *,unsigned,struct ssx3_sound_cancel_outcome *);
static int channel_drop(struct ssx3_native_script_runtime *,struct ssx3_script_channel *,unsigned);
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int ssx3_script_course_bind(struct ssx3_native_script_runtime *r,struct ssx3_animation_assets *animations,struct ssx3_script_sound_resources *sounds,int32_t *source_key)
{
 if(!r||!animations||!sounds||!source_key)return EINVAL;
 if(r->course.animations||r->course.sounds||r->course.source_key)return EALREADY;
 r->course.animations=animations;r->course.sounds=sounds;r->course.source_key=source_key;return 0;
}
int ssx3_script_course_construct_channels(struct ssx3_native_script_runtime *r)
{
 if(!r||!r->initialized)return EINVAL;
 struct ssx3_script_course *c=&r->course;
 if(c->channels_constructed)return EALREADY;
 for(unsigned i=0;i<4;i++){
  struct ssx3_script_channel *ch=&c->channels[i];
  memset(ch,0,sizeof *ch);ch->owner=r;ch->enabled=(i<2);ch->current=i==3?1:0;ch->field_b4=-1;
 }
 c->channels_constructed=1;return 0;
}
/* FAC90 -> FAB60(1) -> F9C70(5), constructor-empty branch. */
static void channel_cancel_result(struct ssx3_script_channel *ch,const struct ssx3_sound_cancel_outcome *out)
{
 if(out->operation_error&&!ch->cancel_all_operation_error)ch->cancel_all_operation_error=out->operation_error;
 if(out->cleanup_error&&!ch->cancel_all_cleanup_error)ch->cancel_all_cleanup_error=out->cleanup_error;
}
static int cancel_channel(struct ssx3_native_script_runtime *r,unsigned index,struct ssx3_sound_cancel_outcome *out)
{
 if(r->channel_owner&&ssx3_gameplay_state_one_needs_script(r->channel_owner))return EBUSY;
 struct ssx3_script_course *c=&r->course;
 if(!c->channels_constructed||index>=4)return ENODATA;
 struct ssx3_script_channel *ch=&c->channels[index];if(ch->owner!=r)return EINVAL;
 if(!ch->cancel_all_active){ch->cancel_all_active=1;ch->cancel_all_operation_error=ch->start_error;
  if(atomic_load(&r->execution_phase)==(int32_t)index&&c->frame_error&&!ch->cancel_all_operation_error)ch->cancel_all_operation_error=c->frame_error;}
 struct ssx3_sound_cancel_outcome child={0};int e=0;
 if(ch->cancel_all_active==1&&ch->drop_active&&ch->drop_requested!=5){unsigned requested=ch->drop_requested;
  e=channel_drop_continue(r,ch,requested,&child);channel_cancel_result(ch,&child);if(!child.completed){out->pending=child.pending;return e?e:EBUSY;}}
 if(ch->cancel_all_active==1&&c->movie_prepare_active&&c->movie_prepare_channel==index){struct ssx3_native_gameplay_state *g=r->channel_owner;if(!g||!g->process)return ENODATA;
  if(c->movie_prepare_error&&!ch->cancel_all_operation_error)ch->cancel_all_operation_error=c->movie_prepare_error;
  e=ssx3_native_movie_overlay_abort_continue(g->process,&child);channel_cancel_result(ch,&child);if(!child.completed){out->pending=child.pending;return e?e:EBUSY;}
  c->movie_prepare_active=0;c->movie_prepare_error=0;
 }
 if(ch->cancel_all_active==1)ch->cancel_all_active=2;
 if(ch->cancel_all_active==2&&c->phase_end_pending&&c->phase_end_index==(int32_t)index){struct ssx3_native_gameplay_state *g=r->channel_owner;
  if(!g||!g->process||!g->process->frontend||!g->process->frontend->audio||!g->process->frontend->audio->owner||!g->effect_settings)return ENODATA;
  struct ssx3_native_sound_context *sound=g->process->frontend->audio->owner;
  if(c->phase_end_operation_error&&!ch->cancel_all_operation_error)ch->cancel_all_operation_error=c->phase_end_operation_error;
  if(c->phase_end_cleanup_error&&!ch->cancel_all_cleanup_error)ch->cancel_all_cleanup_error=c->phase_end_cleanup_error;
  e=ssx3_sound_gameplay_events_abort_owned_continue(sound,&c->phase_end_pending,&child);channel_cancel_result(ch,&child);if(!child.completed){out->pending=child.pending;return e?e:EBUSY;}
  c->phase_end_pending=c->phase_end_waiting=c->phase_end_cleanup_call=0;c->phase_end_abort_error=c->phase_end_operation_error=c->phase_end_cleanup_error=0;
  ssx3_player_effect_set_course_auto(g->effect_settings,0);
 }
 if(ch->cancel_all_active==2)ch->cancel_all_active=3;
 if(ch->playing||ch->field_bc||ch->state==3||ch->cancel_stage||
    (index<2&&atomic_load(&r->execution_phase)==(int32_t)index)){
  e=channel_cancel_live_continue(r,index,1,1,ch->cancel_all_owner,&child);channel_cancel_result(ch,&child);if(!child.completed){out->pending=child.pending;return e?e:EBUSY;}
 }else{
  if(ch->queue_read>=5||ch->queue_write>=5)return EINVAL;
  e=channel_drop_continue(r,ch,5,&child);channel_cancel_result(ch,&child);if(!child.completed){out->pending=child.pending;return e?e:EBUSY;}
  ch->state=ch->field_c0=ch->field_b0=ch->field_b8=ch->field_bc=ch->field_ac=0;
  ch->flag_a=ch->flag_b=0;ch->field_b4=-1;ch->activation_stage=ch->activation_next_start=ch->activation_drop_count=0;
 }
 *out=(struct ssx3_sound_cancel_outcome){1,ch->cancel_all_operation_error,ch->cancel_all_cleanup_error};
 ch->cancel_all_active=0;ch->cancel_all_operation_error=ch->cancel_all_cleanup_error=0;return out->cleanup_error;
}
int ssx3_script_course_cancel_channel_owned_continue(struct ssx3_native_script_runtime *r,unsigned index,const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!out||!retained)return EINVAL;*retained=0;memset(out,0,sizeof *out);if(!r||index>=4||!caller)return EINVAL;
 struct ssx3_script_channel *ch=&r->course.channels[index];
 if(ch->cancel_all_owner&&ch->cancel_all_owner!=caller)return EBUSY;
 if(ch->cancel_owner&&ch->cancel_owner!=caller)return EBUSY;
 if(!ch->cancel_all_owner&&ch->cancel_all_active)return EBUSY;
 out->operation_error=ch->cancel_all_operation_error;out->cleanup_error=ch->cancel_all_cleanup_error;
 if(ch->cancel_all_owner==caller)*retained=1;
 if(ch->cancel_all_running||ch->cancel_running||ch->drop_running)return EBUSY;
 ch->cancel_all_owner=caller;
 ch->cancel_all_running=1;int e=cancel_channel(r,index,out);ch->cancel_all_running=0;
 if(!out->completed){out->operation_error=ch->cancel_all_operation_error;out->cleanup_error=ch->cancel_all_cleanup_error;if(out->operation_error||out->cleanup_error)out->pending=0;}
 if(ch->cancel_all_active)*retained=1;else {ch->cancel_all_owner=NULL;*retained=0;}return e;
}
int ssx3_script_course_cancel_channel_continue(struct ssx3_native_script_runtime *r,unsigned index,struct ssx3_sound_cancel_outcome *out)
{int retained=0;return ssx3_script_course_cancel_channel_owned_continue(r,index,r,&retained,out);}
int ssx3_script_course_cancel_channel_join_owned_continue(struct ssx3_native_script_runtime *r,unsigned index,const void *caller,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!r||index>=4||!caller)return EINVAL;
 if(r->course.channels[index].cancel_all_owner!=caller){out->completed=1;return 0;}
 int retained=0;return ssx3_script_course_cancel_channel_owned_continue(r,index,caller,&retained,out);
}
int ssx3_script_course_cancel_channel(struct ssx3_native_script_runtime *r,unsigned index)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_script_course_cancel_channel_continue(r,index,&out);
 if(r){struct ssx3_script_close_outcome closed={out.completed,out.operation_error,out.cleanup_error};ssx3_native_script_retain_close_result(r,&closed);}
 return out.completed&&out.operation_error?out.operation_error:e;
}
int ssx3_script_course_retire_channels(struct ssx3_native_script_runtime *r)
{
 if(!r)return EINVAL;
 if(r->phase_borrowers||(r->channel_owner&&(ssx3_gameplay_state_one_needs_script(r->channel_owner)||
    (r->channel_owner->state_service.state_one_stage>=13&&r->channel_owner->state_service.state_one_stage<=15))))return EBUSY;
 if(!r->course.channels_constructed)return 0;
 for(unsigned i=0;i<4;i++){
  int e=ssx3_script_course_cancel_channel(r,i);if(e)return e;
 }
 memset(r->course.channels,0,sizeof r->course.channels);
 r->course.channels_constructed=0;return 0;
}
int ssx3_script_course_enqueue_restart(struct ssx3_native_script_runtime *r,int multi)
{
 if(!r||!r->course.channels_constructed||(multi!=0&&multi!=1))return EINVAL;
 struct ssx3_script_channel *ch=&r->course.channels[0];
 if(ch->owner!=r||ch->queue_read>=5||ch->queue_write>=5)return EINVAL;
 if(ch->cancel_all_active||ch->cancel_stage||ch->drop_active)return EBUSY;
 if(ch->state!=0)return ENOTSUP;
 unsigned count=multi?2:1;
 for(unsigned i=0;i<count;i++){
  if(ch->queue_full)continue;
  struct ssx3_script_channel_item *item=&ch->queue[ch->queue_write];
  *item=(struct ssx3_script_channel_item){.filter_group=multi&&i==0?4:5,.task=-1,.control=multi&&i==0?3:0,.handle=-1,.roles={-1,-1,-1}};
  ch->queue_write=(ch->queue_write+1)%5;if(ch->queue_write==ch->queue_read)ch->queue_full=1;
 }
 return 0;
}
int ssx3_script_course_queued_group(struct ssx3_native_script_runtime *r,unsigned channel,unsigned offset,int32_t *group)
{
 if(!r||!group||!r->course.channels_constructed||channel>=2)return EINVAL;
 struct ssx3_script_channel *ch=&r->course.channels[channel];
 if(ch->owner!=r||ch->queue_read>=5||ch->queue_write>=5)return EINVAL;
 unsigned count=(ch->queue_write+5-ch->queue_read)%5;if(ch->queue_full)count=5;
 if(offset>=count){*group=28;return 0;}
 int32_t value=ch->queue[(ch->queue_read+offset)%5].filter_group;*group=value<28?value:28;return 0;
}
int ssx3_script_course_enqueue_transport(struct ssx3_native_script_runtime *r,int32_t argument)
{
 if(!r||!r->course.channels_constructed)return ENODATA;
 if(argument<0||argument>3)return EINVAL;
 if(argument==1)return 0;
 struct ssx3_script_channel *ch=&r->course.channels[1];
 if(ch->owner!=r||ch->queue_read>=5||ch->queue_write>=5)return EINVAL;
 if(ch->cancel_all_active||ch->cancel_stage||ch->drop_active)return EBUSY;
 if(ch->state!=0)return ENOTSUP;
 unsigned count=argument==0?2u:argument==1?0u:1u;
 for(unsigned i=0;i<count;i++){
  if(ch->queue_full)continue;
  struct ssx3_script_channel_item *item=&ch->queue[ch->queue_write];
  *item=(struct ssx3_script_channel_item){.filter_group=argument?11:(i?23:22),.task=-1,
   .control=argument?3:(i?1:3),.handle=-1,.roles={-1,-1,-1}};
  ch->queue_write=(ch->queue_write+1)%5;
  if(ch->queue_write==ch->queue_read)ch->queue_full=1;
 }
 return 0;
}
int ssx3_script_course_enqueue_session(struct ssx3_native_script_runtime *r,int32_t session)
{
 if(!r||!r->course.channels_constructed)return ENODATA;
 if(session<0||session>2)return ENOTSUP;
 struct ssx3_script_channel *ch=&r->course.channels[0];
 if(ch->owner!=r||ch->queue_read>=5||ch->queue_write>=5)return EINVAL;
 if(ch->cancel_all_active||ch->cancel_stage||ch->drop_active)return EBUSY;
 if(ch->state!=0)return ENOTSUP;
 static const int32_t groups[3]={2,3,5},controls[3]={0,3,0};
 static const int32_t groups_multi[2]={4,5},controls_multi[2]={3,0};
 unsigned count=session==0?3:2;
 for(unsigned i=0;i<count;i++){
  /* FB930 ignores FB190's false return on a full queue. */
  if(ch->queue_full)continue;
  struct ssx3_script_channel_item *item=&ch->queue[ch->queue_write];
  *item=(struct ssx3_script_channel_item){.filter_group=session==0?groups[i]:groups_multi[i],.task=-1,.control=session==0?controls[i]:controls_multi[i],.handle=-1,.roles={-1,-1,-1}};
  ch->queue_write=(ch->queue_write+1)%5;
  if(ch->queue_write==ch->queue_read)ch->queue_full=1;
 }
 return 0;
}
/* FAE40 walks queue entries in order. FAA40 uses the live master usage
 * counter and F94D0 masks before consuming the real render RNG once for
 * the lowest-usage eligible set, including a one-element set. */
static int find_context(struct ssx3_native_script_runtime *r,struct ssx3_script_channel *ch,
 unsigned start,int skip,const struct ssx3_script_selection_services *services,int32_t *selected)
{
 unsigned count=(ch->queue_write+5-ch->queue_read)%5;if(ch->queue_full)count=5;
 *selected=-1;
 for(unsigned n=start;n<count;n++){
  struct ssx3_script_channel_item *item=&ch->queue[(ch->queue_read+n)%5];
  if(skip&&((uint32_t)item->control&2u))continue;
  if(item->filter_group>28){
   if(item->filter_group>31)return ENOTSUP;struct ssx3_native_gameplay_state *g=r->channel_owner;
   if(!g||!g->process)return ENODATA;struct ssx3_movie_overlay *movie=&g->process->movie_overlay;
   if(item->handle>=0){*selected=(int32_t)n;return 0;}
   if(r->course.movie_prepare_error)return r->course.movie_prepare_error;
   if(r->course.movie_prepare_active){if(r->course.movie_prepare_channel!=(unsigned)(ch-r->course.channels)||r->course.movie_prepare_group!=item->filter_group)return EBUSY;
    int e=ssx3_native_movie_overlay_resume_load(g->process);if(e){if(movie->movie&&movie->movie->failure)r->course.movie_prepare_error=e;return e;}
    r->course.movie_prepare_active=0;item->handle=0;*selected=(int32_t)n;return 0;}
   if(movie->movie){*selected=(int32_t)n;return 0;}
   static const char *const paths[]={"data/movies/ABC1.mad","data/movies/DBC2.mad","data/movies/EBC3.mad"};
   int e=ssx3_native_movie_overlay_load(g->process,paths[item->filter_group-29]);
   if(movie->movie){r->course.movie_prepare_active=1;r->course.movie_prepare_channel=(unsigned)(ch-r->course.channels);r->course.movie_prepare_group=item->filter_group;}
   if(e){if(movie->movie&&movie->movie->failure)r->course.movie_prepare_error=e;return e;}
   r->course.movie_prepare_active=0;item->handle=0;*selected=(int32_t)n;return 0;
  }
  if(item->handle>=0){
   if(item->handle>=16||!r->contexts[item->handle].active)return EINVAL;
   if(r->contexts[item->handle].prepare_error)return r->contexts[item->handle].prepare_error;
   *selected=(int32_t)n;return 0;
  }
  if(item->filter_group<0||item->filter_group>28)return ENOTSUP;
  int32_t script=item->task;
  if(script<0){
   if((size_t)item->filter_group>=r->course.group_count)return ERANGE;
   struct ssx3_script_filter_group *group=&r->course.groups[item->filter_group];
   if(!group->count)continue;
   if(!group->records||group->count>INT32_MAX)return ERANGE;
   struct ssx3_native_script_descriptor descriptor={.roles={item->roles[0],item->roles[1],item->roles[2]},.view=-1};
   if(!services->players)return EINVAL;
   /* F94D0 indexes each nonnegative raw selector before F3360.
    * Admit only selectors backed by the live player array. */
   for(unsigned j=0;j<3;j++)if(descriptor.roles[j]>=services->players->player_count)return ENOTSUP;
   uint32_t masks[21];int error=0;
   if(!ssx3_native_script_selection_masks(services,&descriptor,masks,&error))return error?error:EIO;
   if(group->count>SIZE_MAX/sizeof(const struct ssx3_script_filter_record *))return EOVERFLOW;
   const struct ssx3_script_filter_record **candidates=malloc(group->count*sizeof *candidates);
   if(!candidates)return ENOMEM;
   uint32_t eligible=0;int32_t best=65535;
   for(size_t i=0;i<group->count;i++){
    const struct ssx3_script_filter_record *record=&group->records[i];
    if(record->script<0||(size_t)record->script>=r->index.count){free(candidates);return ERANGE;}
    int32_t usage;uint32_t bits=r->index.entries[record->script].key;memcpy(&usage,&bits,sizeof usage);
    if(usage>best)continue;
    unsigned k=0;for(;k<21;k++)if(record->mask[k]&&!(masks[k]&(uint32_t)(int32_t)record->mask[k]))break;
    if(k!=21)continue;
    if(usage<best){eligible=0;best=usage;}candidates[eligible++]=record;
   }
   if(!eligible){free(candidates);continue;}
   script=candidates[ssx3_game_random_next(&services->render->random)%eligible]->script;
   free(candidates);
  }
  if(script<0||(size_t)script>=r->index.count)return ERANGE;
  struct ssx3_native_script_context *context=NULL;int error=0;
  int ok=ssx3_native_script_prepare(r,services->players,(size_t)script,item->roles,&context,&error);
  if(context)item->handle=(int32_t)context->ordinal;
  if(!ok)return error?error:EIO;
  *selected=(int32_t)n;return 0;
 }
 return 0;
}
static int channel_activate(struct ssx3_native_script_runtime *r,unsigned index,
 const struct ssx3_script_selection_services *services,int32_t activation_request)
{
 if(!r||!services||!services->render||!r->course.channels_constructed||index>=2)return EINVAL;
 struct ssx3_script_channel *ch=&r->course.channels[index];
 if(ch->owner!=r||ch->queue_read>=5||ch->queue_write>=5)return EINVAL;
 if(ch->cancel_all_active||ch->cancel_stage)return EBUSY;
 if(ch->playing||ch->field_bc||ch->state==3)return ENOTSUP;
 if(!ch->activation_stage){
  if(ch->state)return ENOTSUP;
  ch->field_ac=activation_request;
  if(ch->queue_read==ch->queue_write&&!ch->queue_full)return 0;
  if(!r->course.groups)return ENODATA;
  int32_t selected;int e=find_context(r,ch,0,0,services,&selected);if(e)return e;
  if(selected<0)return ssx3_script_course_cancel_channel(r,index);
  ch->activation_drop_count=(unsigned)selected;ch->activation_next_start=(unsigned)selected+1;ch->activation_stage=3;
 }
 if(ch->activation_stage==3){struct ssx3_sound_cancel_outcome dropped={0};int e=0;
  if(ch->activation_drop_count){e=channel_drop_continue(r,ch,ch->activation_drop_count,&dropped);
   struct ssx3_script_close_outcome closed={dropped.completed,dropped.operation_error,dropped.cleanup_error};ssx3_native_script_retain_close_result(r,&closed);
   if(!dropped.completed)return e?e:EBUSY;}
  struct ssx3_script_channel_item *item=&ch->queue[ch->queue_read];
  if(item->filter_group>28)ch->state=item->handle<0?1:2;
  else {if(item->handle<0||item->handle>=16)return EINVAL;
   struct ssx3_native_script_context *context=&r->contexts[item->handle];ch->state=context->source_state==1?1:2;}
  ch->activation_stage=1;ch->activation_drop_count=0;
  if(dropped.operation_error||dropped.cleanup_error)return dropped.operation_error?dropped.operation_error:dropped.cleanup_error;
 }
 if(ch->activation_stage==1){
  int32_t next;int e=find_context(r,ch,ch->activation_next_start,0,services,&next);if(e)return e;
  ch->field_b4=next;ch->activation_stage=2;
 }
 return 0;
}
/* Stage 2 commits the next context and stays set during playback. The
 * results map can append a transfer to that live channel. Only the drop
 * and lookup steps are unfinished activation work. */
static int channel_activation_pending(const struct ssx3_script_channel *ch)
{return ch->activation_stage&&ch->activation_stage!=2;}
int ssx3_script_course_activate(struct ssx3_native_script_runtime *r,unsigned index,const struct ssx3_script_selection_services *services)
{
 if(!r||!services||!services->render||!r->course.channels_constructed||index>=2)return EINVAL;
 struct ssx3_script_channel *ch=&r->course.channels[index];if(ch->owner!=r||ch->queue_read>=5||ch->queue_write>=5)return EINVAL;
 if(ch->cancel_all_active||ch->cancel_stage)return EBUSY;
 if(channel_activation_pending(ch))return channel_activate(r,index,services,0);
 if(ch->state==1){if(!ch->queue_full&&ch->queue_read==ch->queue_write)return ENODATA;struct ssx3_script_channel_item *item=&ch->queue[ch->queue_read];
  if(item->filter_group>28)ch->state=2;
  else {if(item->handle<0||item->handle>=16)return EINVAL;struct ssx3_native_script_context *context=&r->contexts[item->handle];int native=0;
   if(!ssx3_native_script_context_poll(r,context,&native))return native?native:EIO;if(context->source_state==2)ch->state=2;}}
 if(ch->state)return 0;return channel_activate(r,index,services,0);
}
static uint32_t le32(const unsigned char *p)
{return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static int16_t le16s(const unsigned char *p)
{uint16_t v=(uint16_t)p[0]|((uint16_t)p[1]<<8);int16_t x;memcpy(&x,&v,2);return x;}
static void free_groups(struct ssx3_script_course *c)
{
 for(size_t i=0;i<c->group_count;i++)free(c->groups[i].records);
 free(c->groups);c->groups=NULL;c->group_count=0;
}
/* F7DC0 fixes up table entries. Decode once at the file boundary instead of
 * retaining guest-relative pointers. FAA40 consumes the first 46 bytes of
 * each 48-byte record; its trailing two bytes are padding. */
static int decode_filter(struct ssx3_script_course *c)
{
 const unsigned char *b=c->filter_bytes;size_t n=c->filter_size;
 if(!b||n<4)return EINVAL;
 int32_t signed_count;uint32_t x=le32(b);memcpy(&signed_count,&x,4);
 if(signed_count<0||(size_t)signed_count>(n-4)/8)return EINVAL;
 size_t count=(size_t)signed_count;
 struct ssx3_script_filter_group *groups=count?calloc(count,sizeof *groups):NULL;
 if(count&&!groups)return ENOMEM;
 for(size_t i=0;i<count;i++){
  int32_t entries;uint32_t v=le32(b+4+i*8);memcpy(&entries,&v,4);
  uint32_t off=le32(b+8+i*8);
  if(entries<0||(entries&&((size_t)off>n||(size_t)entries>(n-(size_t)off)/48)))goto bad;
  groups[i].count=(size_t)entries;
  if(!entries)continue;
  groups[i].records=calloc((size_t)entries,sizeof *groups[i].records);
  if(!groups[i].records)goto oom;
  for(size_t j=0;j<(size_t)entries;j++){
   const unsigned char *p=b+off+j*48;struct ssx3_script_filter_record *record=&groups[i].records[j];
   v=le32(p);memcpy(&record->script,&v,4);
   for(unsigned k=0;k<21;k++)record->mask[k]=le16s(p+4+2*k);
  }
 }
 free_groups(c);c->groups=groups;c->group_count=count;return 0;
oom:
 for(size_t i=0;i<count;i++)free(groups[i].records);free(groups);return ENOMEM;
bad:
 for(size_t i=0;i<count;i++)free(groups[i].records);free(groups);return EINVAL;
}
static int close_course(struct ssx3_native_script_runtime *r,struct ssx3_native_file_result *result,int *error,struct ssx3_script_close_outcome *out)
{
 if(!r||!r->archives||!result||!error)return 0;*error=0;
 struct ssx3_script_course *c=&r->course;
 if(c->filter_operation){struct ssx3_native_async_file_retirement child={0};
  if(c->filter_close_stage==0){int32_t game_result=0;*error=ssx3_native_async_file_stop_continue(c->filter_operation,&game_result,&child);
   if(child.operation_error&&!c->close_operation_error)c->close_operation_error=child.operation_error;
   if(child.cleanup_error&&!c->close_error)c->close_error=child.cleanup_error;
   if(!child.completed)return 0;c->filter_close_stage=1;
  }
  if(c->filter_close_stage==1){size_t bytes=0;*error=ssx3_native_async_file_retire_continue(c->filter_operation,&bytes,result,&child);
   if(child.operation_error&&!c->close_operation_error)c->close_operation_error=child.operation_error;
   if(child.cleanup_error&&!c->close_error)c->close_error=child.cleanup_error;
   if(!child.completed)return 0;c->filter_close_stage=2;
  }
  if(c->filter_close_stage==2){*error=ssx3_native_async_file_close_continue(&c->filter_operation,result,&child);
   if(child.operation_error&&!c->close_operation_error)c->close_operation_error=child.operation_error;
   if(child.cleanup_error&&!c->close_error)c->close_error=child.cleanup_error;
   if(!child.completed)return 0;c->filter_close_stage=3;
  }
 }
 struct ssx3_script_close_outcome archive={0};*error=ssx3_native_script_archive_close_continue(r->archives,&r->archives->slots[1],result,&archive);
 if(archive.operation_error&&!c->close_operation_error)c->close_operation_error=archive.operation_error;
 if(archive.cleanup_error&&!c->close_error)c->close_error=archive.cleanup_error;
 if(!archive.completed)return 0;*error=0;
 /* A partial F7CC0 publication resumes its post-call sentinel store only
  * after the actual retained archive leaves have retired. */
 if((c->archive_finishing&(1u<<1))&&c->source_key)*c->source_key=10;
 free_groups(c);free(c->filter_bytes);c->filter_bytes=NULL;c->filter_size=0;
 if((c->archive_finishing&(1u<<1))&&c->source_key)*c->source_key=10;
 c->archive_finishing&=(uint16_t)~(1u<<1);c->filter_joined=0;c->entry_stage=0;c->section[0]=0;
 out->operation_error=c->close_operation_error;out->cleanup_error=c->close_error;out->completed=1;
 c->close_operation_error=c->close_error=c->entry_error=0;c->filter_close_stage=0;return 1;
}
int ssx3_script_course_close_continue(struct ssx3_native_script_runtime *r,struct ssx3_native_file_result *result,
 struct ssx3_script_close_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_script_close_outcome){0};
 if(!r||!r->archives||!result)return EINVAL;struct ssx3_script_course *c=&r->course;
 if(c->entry_error&&!c->close_operation_error)c->close_operation_error=c->entry_error;
 out->operation_error=c->close_operation_error;out->cleanup_error=c->close_error;
 if(r->channel_owner&&(ssx3_gameplay_state_one_needs_script(r->channel_owner)||(r->channel_owner->state_service.state_one_stage>=13&&r->channel_owner->state_service.state_one_stage<=15)))return EBUSY;
 if(c->pump_active||c->closing)return EBUSY;c->retiring=1;c->closing=1;int error=0;
 int completed=close_course(r,result,&error,out);c->closing=0;
 if(completed){c->retiring=0;ssx3_native_script_retain_close_result(r,out);return out->cleanup_error;}
 out->operation_error=c->close_operation_error;out->cleanup_error=c->close_error;ssx3_native_script_retain_close_result(r,out);return error?error:EBUSY;
}
int ssx3_script_course_close(struct ssx3_native_script_runtime *r,struct ssx3_native_file_result *result,int *error)
{
 if(!error)return 0;struct ssx3_script_close_outcome out={0};int current=ssx3_script_course_close_continue(r,result,&out);
 *error=out.operation_error?out.operation_error:current;return out.completed&&!*error;
}
int ssx3_script_course_entry(struct ssx3_native_script_runtime *r,const char *section,struct ssx3_native_file_result *result,int *error)
{
 if(!r||!r->initialized||!r->archives||!section||!result||!error)return 0;*error=0;
 struct ssx3_script_course *c=&r->course;
 if(c->entry_error){*error=c->entry_error;return 0;}
 if(c->pump_active||c->closing){*error=EBUSY;return 0;}
 /* Stage 1 owns a failed close from this very entry and must retry it.
  * An independently interrupted F8C30 retains its old entry stage; a new
  * entry must not report success over that partly retired course. */
 if(c->retiring&&c->entry_stage!=1){*error=EBUSY;return 0;}
 if(!c->entry_stage||c->entry_stage==4){
  size_t len=strnlen(section,sizeof c->section);if(len==sizeof c->section){*error=EINVAL;return 0;}
  int e=ssx3_script_course_cancel_channel(r,0);if(e){*error=e;return 0;}
  c->entry_stage=1;
 }
 if(c->entry_stage==1){
  struct ssx3_script_close_outcome closed={0};*error=ssx3_script_course_close_continue(r,result,&closed);
  if(!closed.completed){c->entry_stage=1;return 0;}
  if(closed.operation_error||closed.cleanup_error){c->entry_error=closed.operation_error?closed.operation_error:closed.cleanup_error;c->entry_stage=1;*error=c->entry_error;return 0;}
  memcpy(c->section,section,strlen(section)+1);c->entry_stage=2;
 }
 if(c->entry_stage==2){
  int n=snprintf(c->filter_path,sizeof c->filter_path,"data/scripts/scdat.big|data/scripts/scfilter%s.dat",c->section);
  if(n<0||(size_t)n>=sizeof c->filter_path){*error=EOVERFLOW;return 0;}
  int ok=ssx3_native_async_file_start_allocated(&c->filter_operation,r->channel,c->filter_path,result);
  if(c->filter_operation)c->entry_stage=3;
  if(!ok){*error=result->native_error?result->native_error:EIO;return 0;}
 }
 if(c->entry_stage==3){
  int ok=ssx3_native_script_archive_begin_course(r->archives,c->section,result);
  if(r->archives->slots[1].operation)c->entry_stage=4;
  if(!ok){*error=result->native_error?result->native_error:EIO;return 0;}
 }
 return 1;
}
static int pump_body(struct ssx3_native_script_runtime *r,struct ssx3_native_file_result *result,int *error,int require_course)
{
 struct ssx3_script_course *c=&r->course;
 if(require_course&&c->entry_stage!=4){*error=EBUSY;return 0;}
 /* F8A10 checks the metadata first, then ten archive slots. */
 if(c->filter_operation){
  int done=c->filter_joined;
  if(!done){int e=ssx3_native_async_file_poll(c->filter_operation,&done,result);if(e){*error=e;return 0;}}
  if(done){
   if(!c->filter_joined){
    size_t bytes=0;if(!ssx3_native_async_file_join_attempt(c->filter_operation,&bytes,result)){*error=result->native_error?result->native_error:EIO;return 0;}
    if(result->status==SSX3_NATIVE_FILE_OK&&!c->filter_bytes){
     if(!ssx3_native_async_file_take_buffer(c->filter_operation,&c->filter_bytes,&c->filter_size)){*error=EBUSY;return 0;}
    }
    c->filter_joined=1;
   }
   struct ssx3_native_file_result closed={0};ssx3_native_async_file_close(&c->filter_operation,&closed);
   if(c->filter_operation){*result=closed;*error=closed.native_error?closed.native_error:EBUSY;return 0;}
   c->filter_joined=0;
  }
 }
 if(c->filter_bytes){int e=decode_filter(c);if(e){*error=e;return 0;}free(c->filter_bytes);c->filter_bytes=NULL;c->filter_size=0;}
 for(unsigned i=0;i<10;i++){
  struct ssx3_native_script_archive_slot *slot=&r->archives->slots[i];uint16_t bit=(uint16_t)(1u<<i);
  if(slot->retiring)continue; /* F7BF0 retains the operation across its wait. */
  if(slot->operation&&!(c->archive_finishing&bit)){
   int done=0;int e=ssx3_native_async_file_poll(slot->operation,&done,result);if(e){*error=e;return 0;}
   if(!done)continue;
   if(result->status!=SSX3_NATIVE_FILE_OK){
    size_t bytes=0;struct ssx3_native_file_result prior={0};
    if(!ssx3_native_async_file_join_attempt(slot->operation,&bytes,&prior)){*result=prior;*error=prior.native_error?prior.native_error:EIO;return 0;}
    struct ssx3_native_file_result closed={0};ssx3_native_async_file_close(&slot->operation,&closed);
    if(slot->operation){*result=closed;*error=closed.native_error?closed.native_error:EBUSY;return 0;}
    --r->archives->pending;
    /* The caller-buffer admission retained a real backing loan. Failed
     * completed F7CC0 does not publish a root, but still retires that loan. */
    if(slot->archive||slot->publication||slot->unindexed){*error=EBUSY;return 0;}
    ssx3_scene_backing_release(&slot->borrowed_backing);
    memset(slot,0,sizeof *slot);slot->number=-1;continue;
   }
   c->archive_finishing|=bit;
  }
  if(c->archive_finishing&bit){
   /* F7D85 selects the completing slot during F3D40 publication;
    * F7D99 restores the process sentinel only after the call. */
   *c->source_key=(int32_t)i;
   if(!ssx3_native_script_archive_finish(r->archives,slot,c->animations,c->sounds,&r->index,c->source_key,result,error))return 0;
   *c->source_key=10;c->archive_finishing&=(uint16_t)~bit;
  }
 }
 return 1;
}
static int pump(struct ssx3_native_script_runtime *r,struct ssx3_native_file_result *result,int *error)
{
 if(r->course.pump_active||r->course.retiring){*error=EBUSY;return 0;}
 r->course.pump_active=1;
 int ok=pump_body(r,result,error,1);
 r->course.pump_active=0;return ok;
}
int ssx3_script_course_publish_frame(struct ssx3_native_script_runtime *r,struct ssx3_native_file_result *result,int *error)
{
 if(!r||!r->initialized||!result||!error)return 0;
 *error=0;
 struct ssx3_script_course *c=&r->course;
 if(!c->filter_operation&&!c->filter_bytes&&!c->archive_finishing&&(!r->archives||!r->archives->pending))return 1;
 if(!r->archives||!c->animations||!c->sounds||!c->source_key){*error=ENODATA;return 0;}
 if(c->pump_active||c->retiring||c->closing){*error=EBUSY;return 0;}
 c->pump_active=1;
 int ok=pump_body(r,result,error,0);
 c->pump_active=0;return ok;
}
int ssx3_script_course_ready(struct ssx3_native_script_runtime *r,int *ready,struct ssx3_native_file_result *result,int *error)
{
 if(!r||!r->archives||!r->course.animations||!r->course.sounds||!r->course.source_key||!ready||!result||!error)return 0;
 *error=0;*ready=0;
 if(!pump(r,result,error))return 0;
 /* FA170 returns false immediately when the metadata request is still live. */
 if(r->course.filter_operation)return 1;
 /* F9640(1) invokes F8A10 once more before inspecting slot1. */
 if(!pump(r,result,error))return 0;
 *ready=r->archives->slots[1].operation==NULL;return 1;
}
int ssx3_script_course_channel_state(struct ssx3_native_script_runtime *r,unsigned index,int32_t *state,struct ssx3_native_file_result *result,int *error)
{
 if(!r||!state||!result||!error||index>=2||!r->course.channels_constructed)return 0;
 *error=0;
 if(!pump(r,result,error))return 0;
 struct ssx3_script_channel *ch=&r->course.channels[index];
 if(ch->owner!=r){*error=EINVAL;return 0;}
 if(ch->state==1){
  if(ch->queue_read>=5){*error=EINVAL;return 0;}
  struct ssx3_script_channel_item *item=&ch->queue[ch->queue_read];
  if(item->filter_group>28)ch->state=2;
  else {if(item->handle<0||item->handle>=16){*error=EINVAL;return 0;}
   struct ssx3_native_script_context *context=&r->contexts[item->handle];
   if(!ssx3_native_script_context_poll(r,context,error))return 0;if(context->source_state==2)ch->state=2;}
 }
 *state=ch->state;return 1;
}

int ssx3_script_course_source_state(struct ssx3_native_script_runtime *r,unsigned index,int32_t *state)
{
 if(!r||!state||!r->course.channels_constructed||index>=2)return EINVAL;
 struct ssx3_script_channel *ch=&r->course.channels[index];if(ch->owner!=r)return EINVAL;
 if(ch->state!=3){*state=0;return 0;}if(ch->field_bc){*state=3;return 0;}
 if(ch->field_c0){*state=ch->field_b4<0?5:4;return 0;}
 if(ch->queue_read>=5||(!ch->queue_full&&ch->queue_read==ch->queue_write))return ENODATA;
 struct ssx3_script_channel_item *item=&ch->queue[ch->queue_read];
 if((uint32_t)item->control&8u){uint32_t bits=(uint32_t)ch->field_b0-1u;int32_t remaining;memcpy(&remaining,&bits,4);
  *state=ch->flag_b&&remaining<=0?(ch->field_b4<0?5:4):2;return 0;}
 if(item->handle<0||item->handle>=16){*state=1;return 0;}
 struct ssx3_native_script_context *c=&r->contexts[item->handle];if(!c->active){*state=1;return 0;}
 int error=0;if(c->source_state==1&&!ssx3_native_script_context_poll(r,c,&error))return error?error:EIO;
 if((c->source_state==4||c->source_state==5)&&(!c->task||c->task->context!=c))return ENODATA;
 *state=(c->source_state==4||c->source_state==5)&&c->task->scheduled_state==4?(ch->field_b4<0?5:4):1;
 return 0;
}
/* FA1A0(phase,0,1), bounded to F97E0's state0 bare-return arm. */
int ssx3_script_course_play_idle(struct ssx3_native_script_runtime *r,struct ssx3_player_effect_process *effects,unsigned index)
{
 if(!r||!effects||!r->course.channels_constructed||index>=2)return EINVAL;
 struct ssx3_script_channel *ch=&r->course.channels[index];
 if(ch->cancel_all_active||ch->cancel_stage)return EBUSY;
 if(ch->owner!=r)return EINVAL;
 if(ch->state!=0)return ENOTSUP;
 atomic_store(&r->execution_phase,(int32_t)index);
 ssx3_player_effect_set_course_auto(effects,1);
 /* F97E0 observes state0 and returns0 without inspecting its queue. */
 atomic_store(&r->execution_phase,2);
 atomic_store(&r->input_gate,0); /* F7FA0 clears +548 after changing phase. */
 ssx3_player_effect_set_course_auto(effects,0);return 0;
}

int ssx3_script_course_transition_busy(struct ssx3_native_script_runtime *r,int *busy)
{
 if(!r||!busy||!r->course.channels_constructed)return EINVAL;
 int32_t phase=atomic_load(&r->execution_phase);
 if(phase==2){*busy=0;return 0;}
 if(phase<0||phase>=2)return ENOTSUP;
 struct ssx3_script_channel *ch=&r->course.channels[phase];
 if(ch->owner!=r)return EINVAL;
 *busy=ch->flag_b!=0;return 0; /* F74E0: +AA */
}
int ssx3_script_course_transition_advance_empty(struct ssx3_native_script_runtime *r)
{
 if(!r||!r->course.channels_constructed)return EINVAL;
 struct ssx3_script_channel *ch=&r->course.channels[1];
 if(ch->owner!=r||ch->queue_read>=5||ch->queue_write>=5)return EINVAL;
 /* F9AD0(0) returns 28 for an empty queue. FC290 maps 28 to zero;
  * FBCA0 adds zero to +B8 and returns immediately, for any +B8. */
 if(ch->queue_read!=ch->queue_write||ch->queue_full)return ENOTSUP;
 return 0;
}

int ssx3_script_course_set_input_gate(struct ssx3_native_script_runtime *r,int32_t value)
{
 if(!r||!r->initialized)return EINVAL;atomic_store(&r->input_gate,value);return 0;
}
int ssx3_script_course_input_ready(struct ssx3_native_script_runtime *r,int *ready)
{
 if(!r||!r->initialized||!ready)return EINVAL;
 int32_t phase=atomic_load(&r->execution_phase);
 if(phase==2){*ready=1;return 0;}
 if(atomic_load(&r->input_gate)){*ready=0;return 0;}
 if(phase<0||phase>=2||!r->course.channels_constructed)return ENODATA;
 struct ssx3_script_channel *ch=&r->course.channels[phase];
 if(ch->owner!=r)return ENODATA;
 if(ch->state!=3){*ready=0;return 0;}
 if(ch->queue_read>=5)return ERANGE;
 /* F81C0's false arm does not call F8120. */
 uint32_t flags=(uint32_t)ch->queue[ch->queue_read].control;
 if(!(flags&1u)||ch->flag_a){*ready=0;return 0;}
 if(ch->field_bc){*ready=0;return 0;} /* F8120 returns 3. */
 if(!ch->field_c0&&!(flags&8u)){
  int32_t handle=ch->queue[ch->queue_read].handle;
  if(handle<0||handle>=16)return ENOTSUP;
  struct ssx3_native_script_context *context=&r->contexts[handle];
  if(context->active&&context->source_state==1){
   int error=0;
   if(!ssx3_native_script_context_poll(r,context,&error))return error?error:EIO;
  }
  if(context->active&&(context->source_state==4||context->source_state==5)&&
     (!context->task||context->task->context!=context))return ENODATA;
 }
 *ready=1;return 0;
}

/* FB190's non-prechecking, state-zero queue arm. FB9E0 ignores full. */
static void result_append(struct ssx3_script_channel *ch,int32_t group,int32_t control,const int32_t roles[3])
{
 if(ch->queue_full)return;
 ch->queue[ch->queue_write]=(struct ssx3_script_channel_item){.filter_group=group,.task=-1,.control=control,.handle=-1,
  .roles={roles[0],roles[1],roles[2]}};
 ch->queue_write=(ch->queue_write+1)%5;
 if(ch->queue_write==ch->queue_read)ch->queue_full=1;
}
/* D4609 through FB760, for D44E0's state-zero arm. The enclosing
 * D44E0 timer and UI paths are owned by its caller. stage preserves Source
 * ordering when a native service operation fails after the queue changed. */
int ssx3_script_course_result_producer(struct ssx3_native_gameplay_state *g,
 struct ssx3_native_script_runtime *r,struct ssx3_script_ass1_producer *op)
{
 if(!g||!r||!op||!g->constructed||!g->process||!g->process->frontend||!g->players||!g->views)return EINVAL;
 if(op->complete)return EALREADY;
 if(op->stage&&(op->game!=g||op->script!=r))return EBUSY;
 struct ssx3_game_services_owner *services=g->process->frontend->services;
 struct ssx3_game_mode_process *mode=&g->process->game_mode;
 struct ssx3_player_manager *players=g->players;
 if(!services||!r->course.channels_constructed||r->channel_owner!=g||
    players->gameplay!=g||g->views->game!=g)return ENODATA;
 if(!r->phase_borrowers)return EBUSY; /* Caller holds the real Script loan across retries. */
 struct ssx3_script_channel *ch=&r->course.channels[0];
 if(ch->owner!=r||ch->queue_read>=5||ch->queue_write>=5)return EINVAL;
 if(ch->cancel_all_active||ch->cancel_stage)return EBUSY;
 if(players->human_count<0||players->human_count>2||players->computer_count<0||players->computer_count>5||players->computer_actor_count<0||players->computer_actor_count>5||players->player_count<0||players->player_count>6)return ERANGE;
 int e=0,present=0;
 if(!op->stage){
  /* D44F4's kind0 operation precedes the D4567 state switch. */
  if(!op->kind_already_accessed){e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;}
  if(!mode->player_status[0])for(int32_t i=0;i<players->human_count;i++){
   struct ssx3_player *p=players->humans[i];if(!p)return ENODATA;
   /* D465D virtual +4 is 11830 (Player+250). D4660..D467A
    * square all four lanes, add B1 then 4E permutations, sqrtps. */
   __m128 v=_mm_loadu_ps(p->velocity),a=_mm_mul_ps(v,v);
   a=_mm_add_ps(a,_mm_shuffle_ps(a,a,0xb1));a=_mm_add_ps(a,_mm_shuffle_ps(a,a,0x4e));
   float speed=_mm_cvtss_f32(_mm_sqrt_ps(a));uint32_t bits=UINT32_C(0x438ae38e);float limit;memcpy(&limit,&bits,4);
   if(ssx3_native_original_compare_f32(speed,limit)==SSX3_NUM_GREATER){op->complete=1;return 0;}
  }
  uint8_t a,b;e=ssx3_game_mode_script_gates(mode,&a,&b);if(e)return e;
  if(mode->selection.category!=4&&a&&!b){op->complete=1;return 0;}
  op->game=g;op->script=r;op->entered=1;op->stage=1;
 }
 if(op->stage==1){e=ssx3_script_course_cancel_channel(r,0);if(e)return e;op->stage=2;}
 if(op->stage==2){
  e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;if(!present)return ENODATA;
  uint8_t a,b;e=ssx3_game_mode_script_gates(mode,&a,&b);if(e)return e;
  (void)b;
  if(mode->selection.category==4||mode->selection.session!=0||!a||g->views->active_count!=1){op->stage=5;}
  else {
   int ranked=0;
   for(int32_t i=0;i<players->human_count;i++){
    struct ssx3_player *p=players->humans[i];if(!p)return ENODATA;
    int32_t n=p->selection_index;if(n<0||n>=10)return ERANGE;
    if(mode->ranks[n]<3){ranked=1;break;}
   }
   if(ranked){
    int32_t roles[3],winner=3;static const int32_t groups[4]={9,7,8,6};
    for(unsigned i=0;i<3;i++){
     int32_t n=mode->slots[i];roles[i]=n;
     if(n>=players->player_count){roles[i]=-1;continue;}
     if(n<0||!players->players[n])return ENODATA;
     /* FBAC2 virtual+1C is 118C0, the live Player+844 byte. */
     if(ssx3_player_view_icon_class(players->players[n]))winner=(int32_t)i;
    }
    int32_t group=groups[winner];
    if(winner==0){
     int32_t n=players->players[roles[0]]->selection_index;
     if(n<0||n>=6)return ERANGE;
     struct ssx3_character_process *characters;struct ssx3_game_services_data *data;
     e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
     uint32_t slot=characters->active_selections[n];if(slot>=6)return ERANGE;
     /* 4AB20 reads mapped 316BE8+15, not 51DA0's 339270+15. */
     int32_t variant=characters->selections[slot].variant;
     if((variant>=10&&variant<=20)||variant==28)group=10;
    }
    result_append(ch,group,1,roles);
   }
   /* FBB45 repeats the session-byte check after the human loop. */
   if(players->human_count>0&&mode->selection.session!=0)op->stage=5;
   else op->stage=3;
  }
 }
 if(op->stage==3){
  int32_t category=mode->selection.category;
  if(category<0||category>3){op->stage=5;}
  else {
   e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;if(!present)return ENODATA;
   struct ssx3_character_process *characters;struct ssx3_game_services_data *data;
   e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
   int32_t selected;e=ssx3_gameplay_ordering_first_selected(characters,data,&selected);if(e)return e;
   if(selected<0||selected>=6)return ENOTSUP;
   uint32_t slot=characters->active_selections[selected];if(slot>=6)return ERANGE;
   const struct ssx3_character_selection *raw=&characters->selections[slot];
   int profile=raw->identity==-1?2:(int)(raw->flags&1u);
   int32_t character;e=ssx3_player_manager_character(characters,data,(unsigned)selected,&character);if(e)return e;
   if(character<0||character>=10||characters->profiles_initialized!=30)return ENODATA;
   int32_t course=mode->selection.course;if(course<0||course>=23)return ERANGE;
   int32_t peak=mode->map_catalog.course_peak[course];
   int first=mode->selection.category==0;
   unsigned notice_bit=(unsigned)(first?3:0)+(unsigned)peak;
   unsigned progress_bit=(unsigned)(first?6:9)+(unsigned)peak;
   uint32_t *flags=&characters->profiles[profile][character].selection_flags;
   int notice=peak>=0&&peak<=2&&((*flags>>notice_bit)&1u);
   int passed=peak>=0&&peak<=2&&((*flags>>progress_bit)&1u);
   /* FBBC1 uses 4AB20: raw mapped selection, distinct from
    * 51D60 above, which reads the live kind1 current character. */
   if((raw->variant>=10&&raw->variant<=20)||passed||notice){op->stage=5;}
   else {
    int32_t role=-1;
    struct ssx3_player *p=players->computer_count>0?players->computers[0]:
     players->computer_actor_count>0?players->computer_actors[0]:NULL;
    if((players->computer_count>0||players->computer_actor_count>0)&&!p)return ENODATA;
    if(p){role=p->selection_index;if(role<0||role>=players->player_count)return ERANGE;}
    int32_t roles[3]={role,-1,-1};
    result_append(ch,24,1,roles);result_append(ch,25,3,roles);
    /* 51810 mutates the same profile even if a full queue refused an append. */
    if(peak>=0&&peak<=2)*flags|=UINT32_C(1)<<notice_bit;
    op->stage=5;
   }
  }
 }
 if(op->stage==5){
  if(ch->queue_read==ch->queue_write&&!ch->queue_full){op->stage=0;op->complete=1;return 0;}
  if(!g->world||!g->world->render)return ENODATA;
  struct ssx3_character_process *characters;struct ssx3_game_services_data *data;
  e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
  struct ssx3_script_selection_services selection={.players=players,.characters=characters,.service_data=data,.render=g->world->render};
  e=ssx3_script_course_activate(r,0,&selection);if(e)return e;
  op->stage=0;op->complete=1;
 }
 return 0;
}


static int channel_wait_next(struct ssx3_native_script_runtime *,struct ssx3_script_channel *);
static int movie_start_pending(struct ssx3_native_gameplay_state *g)
{
 return g&&g->process&&g->process->movie_overlay.start_pending;
}
static int transport_filter_pick(struct ssx3_native_script_runtime *r,int32_t index,const struct ssx3_script_selection_services *services,int32_t *script)
{
 *script=-1;if(index<0||(size_t)index>=r->course.group_count)return ERANGE;
 struct ssx3_script_filter_group *group=&r->course.groups[index];if(!group->count)return 0;
 if(!group->records||group->count>INT32_MAX)return ERANGE;
 struct ssx3_native_script_descriptor descriptor={.roles={-1,-1,-1},.view=-1};uint32_t masks[21];int error=0;
 if(!ssx3_native_script_selection_masks(services,&descriptor,masks,&error))return error?error:EIO;
 if(group->count>SIZE_MAX/sizeof(const struct ssx3_script_filter_record *))return EOVERFLOW;
 const struct ssx3_script_filter_record **candidates=malloc(group->count*sizeof *candidates);
 if(!candidates)return ENOMEM;
 uint32_t eligible=0;int32_t best=65535;
 for(size_t i=0;i<group->count;i++){const struct ssx3_script_filter_record *record=&group->records[i];
  if(record->script<0||(size_t)record->script>=r->index.count){free(candidates);return ERANGE;}
  int32_t usage;uint32_t bits=r->index.entries[record->script].key;memcpy(&usage,&bits,sizeof usage);if(usage>best)continue;
  unsigned k=0;for(;k<21;k++)if(record->mask[k]&&!(masks[k]&(uint32_t)(int32_t)record->mask[k]))break;if(k!=21)continue;
  if(usage<best){eligible=0;best=usage;}candidates[eligible++]=record;
 }
 if(eligible)*script=candidates[ssx3_game_random_next(&services->render->random)%eligible]->script;
 free(candidates);return 0;
}
/* All three append paths inspect the head task's final update (F3900,
 * task +20). Context state 4 also covers ordinary playback, including a
 * looping transport shot. Forcing a pause there advances to the queued
 * intro as soon as its file arrives, before the course caller is ready. */
static int channel_wait_if_ending(struct ssx3_native_script_runtime *r,struct ssx3_script_channel *ch,
 const struct ssx3_script_channel_item *head)
{
 if(head->handle<0||head->handle>=16)return EINVAL;
 const struct ssx3_native_script_context *c=&r->contexts[head->handle];
 if(!c->active||!c->task||c->task->context!=c)return ENODATA;
 return c->task->scheduled_state==4?channel_wait_next(r,ch):0;
}
static int transport_append(struct ssx3_native_script_runtime *r,struct ssx3_script_channel *ch,
 struct ssx3_script_transition_operation *op,const struct ssx3_script_selection_services *services,
 int32_t group,int32_t control,int precheck)
{
 if(!op->append_stage){if(ch->queue_full)return 0;op->selected=-1;
  if(precheck){int e=transport_filter_pick(r,group,services,&op->selected);if(e)return e;if(op->selected<0)return 0;}
  ch->queue[ch->queue_write]=(struct ssx3_script_channel_item){.filter_group=group,.task=op->selected,.control=control,.handle=-1,.roles={-1,-1,-1}};
  ch->queue_write=(ch->queue_write+1)%5;if(ch->queue_write==ch->queue_read)ch->queue_full=1;op->append_stage=1;
 }
 if(op->append_stage==1){
  if(!ch->state||ch->field_b4>=0){op->append_stage=0;return 0;}
  unsigned count=(ch->queue_write+5-ch->queue_read)%5;if(ch->queue_full)count=5;
  int32_t found=-1;int e=find_context(r,ch,count-1,0,services,&found);if(e)return e;ch->field_b4=found;
  op->append_stage=2;
 }
 if(op->append_stage==2&&ch->state==3){struct ssx3_script_channel_item *head=&ch->queue[ch->queue_read];
  if(head->filter_group>28){struct ssx3_native_gameplay_state *g=r->channel_owner;if(!g||!g->process)return ENODATA;
   struct ssx3_movie_overlay *movie=&g->process->movie_overlay;if(movie->active&&movie->movie&&movie->movie->complete){int e=channel_wait_next(r,ch);if(e)return e;}}
  else {int e=channel_wait_if_ending(r,ch,head);if(e)return e;}}
 op->append_stage=0;return 0;
}
static int career_append(struct ssx3_native_script_runtime *r,struct ssx3_script_channel *ch,
 struct ssx3_script_transition_operation *op,const struct ssx3_script_selection_services *services,int32_t group,int movie)
{
 if(!op->append_stage){
  if(ch->queue_full)return 0;
  ch->queue[ch->queue_write]=(struct ssx3_script_channel_item){.filter_group=group,.task=-1,.control=3,.handle=-1,.roles={-1,-1,-1}};
  ch->queue_write=(ch->queue_write+1)%5;if(ch->queue_write==ch->queue_read)ch->queue_full=1;
  op->append_stage=1;
 }
 if(op->append_stage==1){
  if(!ch->state||ch->field_b4>=0){op->append_stage=0;return 0;}
  unsigned count=(ch->queue_write+5-ch->queue_read)%5;if(ch->queue_full)count=5;
  int32_t found=-1;int e=find_context(r,ch,count-1,0,services,&found);if(e)return e;ch->field_b4=found;
  op->append_stage=2;
 }
 if(op->append_stage==2&&ch->state==3){
  struct ssx3_script_channel_item *head=&ch->queue[ch->queue_read];
  if(!movie&&head->filter_group>28){
   struct ssx3_native_gameplay_state *g=r->channel_owner;if(!g||!g->process)return ENODATA;
   struct ssx3_movie_overlay *movie=&g->process->movie_overlay;
   if(movie->active&&movie->movie&&movie->movie->complete){int e=channel_wait_next(r,ch);if(e)return e;}
  }else {int e=channel_wait_if_ending(r,ch,head);if(e)return e;}
 }
 op->append_stage=0;return 0;
}
int ssx3_script_course_career_queue(struct ssx3_native_gameplay_state *g,struct ssx3_native_script_runtime *r,
 struct ssx3_script_transition_operation *op,int32_t course,enum ssx3_script_career_queue_kind kind,int *completed)
{
 if(!g||!r||!op||!completed||course<14||course>16||(kind!=SSX3_SCRIPT_CAREER_INTRO&&kind!=SSX3_SCRIPT_CAREER_MOVIE&&kind!=SSX3_SCRIPT_CAREER_TRANSPORT))return EINVAL;*completed=0;
 if(!op->stage||(op->game==g&&op->script==r&&op->first==course&&op->second==(int)kind))op->pending=0;
 if(!g->constructed||!g->process||!g->process->frontend||!g->process->frontend->services||!g->players||!g->world||!g->world->render)return ENODATA;
 if(!r->phase_borrowers||r->channel_owner!=g||!r->course.channels_constructed)return EBUSY;
 if(op->aborting)return EBUSY;if(op->error)return op->error;if(op->cleanup_error)return op->cleanup_error;
 if(op->stage&&(op->game!=g||op->script!=r||op->first!=course||op->second!=(int)kind))return EBUSY;
 op->pending=0;
 struct ssx3_script_channel *ch=&r->course.channels[1];
 if(ch->owner!=r||ch->queue_read>=5||ch->queue_write>=5)return EINVAL;
 if(ch->cancel_all_active||ch->cancel_stage)return EBUSY;
 if(!op->stage){op->game=g;op->script=r;op->first=course;op->second=kind;op->stage=1;}
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 int e=ssx3_game_services_player_state_borrow_marshaled(g->process->frontend->services,&characters,&data);
 if(e){op->error=e;return e;}
 struct ssx3_script_selection_services selection={.players=g->players,.characters=characters,.service_data=data,.render=g->world->render,
  .sound=g->process->frontend->audio?g->process->frontend->audio->owner:NULL};
 if(r->frame_services){op->error=EBUSY;return EBUSY;}r->frame_services=&selection;
 if(op->stage==1){e=career_append(r,ch,op,&selection,kind==SSX3_SCRIPT_CAREER_MOVIE?course+15:kind==SSX3_SCRIPT_CAREER_INTRO&&course==14?0:16,kind==SSX3_SCRIPT_CAREER_MOVIE);if(e)goto failed;op->stage=2;}
 if(op->stage==2&&kind!=SSX3_SCRIPT_CAREER_MOVIE){e=career_append(r,ch,op,&selection,kind==SSX3_SCRIPT_CAREER_INTRO&&course==14?1:17,0);if(e)goto failed;op->stage=3;}
 r->frame_services=NULL;memset(op,0,sizeof *op);*completed=1;return 0;
failed:
 r->frame_services=NULL;op->error=e?e:EIO;return op->error;
}
int ssx3_script_course_transport_queue(struct ssx3_native_gameplay_state *g,struct ssx3_native_script_runtime *r,
 struct ssx3_script_transition_operation *op,int32_t argument,int *completed)
{
 if(!g||!r||!op||!completed||argument<0||argument>3)return EINVAL;*completed=0;
 if(!op->stage||(op->game==g&&op->script==r&&op->first==argument))op->pending=0;
 if(!g->constructed||!g->process||!g->process->frontend||!g->process->frontend->services||!g->players||!g->world||!g->world->render)return ENODATA;
 if(!r->phase_borrowers||r->channel_owner!=g||!r->course.channels_constructed)return EBUSY;
 if(op->aborting)return EBUSY;if(op->error)return op->error;if(op->cleanup_error)return op->cleanup_error;
 if(op->stage&&(op->game!=g||op->script!=r||op->first!=argument))return EBUSY;
 op->pending=0;
 struct ssx3_script_channel *ch=&r->course.channels[1];if(ch->owner!=r||ch->queue_read>=5||ch->queue_write>=5)return EINVAL;
 if(ch->cancel_all_active||ch->cancel_stage)return EBUSY;
 if(!op->stage){op->game=g;op->script=r;op->first=argument;op->stage=1;}
 if(argument==1){memset(op,0,sizeof *op);*completed=1;return 0;}
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 int e=ssx3_game_services_player_state_borrow_marshaled(g->process->frontend->services,&characters,&data);if(e){op->error=e;return e;}
 struct ssx3_script_selection_services selection={.players=g->players,.characters=characters,.service_data=data,.render=g->world->render,
  .sound=g->process->frontend->audio?g->process->frontend->audio->owner:NULL};
 if(r->frame_services){op->error=EBUSY;return EBUSY;}r->frame_services=&selection;
 if(op->stage==1){e=transport_append(r,ch,op,&selection,argument?11:22,3,0);if(e)goto failed;op->stage=2;}
 if(op->stage==2&&argument==0){e=transport_append(r,ch,op,&selection,23,1,0);if(e)goto failed;op->stage=3;}
 r->frame_services=NULL;memset(op,0,sizeof *op);*completed=1;return 0;
failed:
 r->frame_services=NULL;op->error=e?e:EIO;return op->error;
}
int ssx3_script_course_transition_begin(struct ssx3_native_gameplay_state *g,struct ssx3_native_script_runtime *r,
 struct ssx3_script_transition_operation *op,int first,int second,int *completed)
{
 if(!g||!r||!op||!completed)return EINVAL;*completed=0;
 if(!op->stage||(op->game==g&&op->script==r&&op->first==first&&op->second==second))op->pending=0;
 if(!g->constructed||!g->process||!g->process->frontend||!g->players||!g->world||!g->world->render||!g->effect_settings)return ENODATA;
 if(!r->phase_borrowers||r->channel_owner!=g||!r->course.channels_constructed)return EBUSY;
 if((first!=0&&first!=1)||(second!=0&&second!=1))return EINVAL;
 if(op->aborting)return EBUSY;if(op->error)return op->error;if(op->cleanup_error)return op->cleanup_error;
 if(op->stage&&(op->game!=g||op->script!=r||op->first!=first||op->second!=second))return EBUSY;
 op->pending=0;
 struct ssx3_script_channel *ch=&r->course.channels[1];
 if(ch->owner!=r||ch->queue_read>=5||ch->queue_write>=5)return EINVAL;
 if(ch->cancel_all_active||ch->cancel_stage)return EBUSY;
 if(!op->stage){
  ssx3_diagnostic("transport script state=%d activation=%u queued=%u next=%d fade=%d lead=%d",
   ch->state,ch->activation_stage,ch->queue_full?5u:(ch->queue_write+5u-ch->queue_read)%5u,ch->field_b4,first,second);
  if(g->players->trace_race)fprintf(stderr,"RACE_TRANSFER course=%d target=%d event=%d state=%d activation=%u next=%d fade=%d lead=%d\n",
   g->process->game_mode.selection.course,g->process->game_mode.selected_event,g->process->game_mode.selection.event,
   ch->state,ch->activation_stage,ch->field_b4,first,second);
  if(channel_activation_pending(ch))return EBUSY;
  if(!g->players->constructed||g->players->human_count<0||g->players->human_count>2)return ENODATA;
  op->game=g;op->script=r;op->first=first;op->second=second;op->stage=1;
 }
 int e=0;int32_t roles[3]={-1,-1,-1};
 (void)roles;struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 e=ssx3_game_services_player_state_borrow_marshaled(g->process->frontend->services,&characters,&data);if(e)goto failed;
 struct ssx3_script_selection_services selection={.players=g->players,.characters=characters,.service_data=data,.render=g->world->render,
  .sound=g->process->frontend->audio?g->process->frontend->audio->owner:NULL};
 if(r->frame_services){e=EBUSY;goto failed;}r->frame_services=&selection;
 if(op->stage==1){if(second){e=transport_append(r,ch,op,&selection,first?18:12,1,1);if(e)goto append_failed;}op->stage=2;}
 if(op->stage==2){e=transport_append(r,ch,op,&selection,first?19:13,0,!first);if(e)goto append_failed;op->stage=3;}
 if(op->stage==3){if(!first&&!op->renderer_written){if(!g->world->render->renderer){e=ENODATA;goto append_failed;}g->world->render->renderer->skip_present_once=1;op->renderer_written=1;}
  int single=g->players->human_count==1;e=transport_append(r,ch,op,&selection,first?(single?20:21):(single?14:15),8,!first&&single);if(e)goto append_failed;op->stage=4;}
 r->frame_services=NULL;
 if(op->stage==4){e=ssx3_script_course_activate(r,1,&selection);if(e)goto failed;op->stage=5;}
 if(op->stage==5){int pending=0;e=ssx3_script_course_play_attempt(r,1,0,1,&selection,&pending);if(e){op->pending=pending;goto failed;}op->stage=6;}
 if(op->stage==6){struct ssx3_native_game_audio *audio=g->process->frontend->audio;
  if(!audio||!audio->owner){e=ENODATA;goto failed;}
  struct ssx3_sound_cancel_outcome child={0};int admitted=0;e=ssx3_sound_gameplay_event_owned_continue(audio->owner,op,20,&admitted,&child);
  if(child.operation_error&&!op->error)op->error=child.operation_error;
  if(child.cleanup_error&&!op->cleanup_error)op->cleanup_error=child.cleanup_error;
  op->pending=child.pending&&admitted&&!op->error&&!op->cleanup_error;
  if(child.completed)op->stage=7;
  if(op->error||op->cleanup_error)return op->error?op->error:op->cleanup_error;
  if(e)goto failed;if(!child.completed){e=op->pending?EBUSY:EIO;goto failed;}
 }
 memset(op,0,sizeof *op);*completed=1;return 0;
append_failed:
 r->frame_services=NULL;
failed:
 if(!op->pending&&!op->error&&!op->cleanup_error)op->error=e?e:EIO;
 return op->error?op->error:op->cleanup_error?op->cleanup_error:e?e:EBUSY;
}
int ssx3_script_course_transition_abort_continue(struct ssx3_script_transition_operation *op,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);if(!op)return EINVAL;
 if(!op->stage){out->completed=1;out->operation_error=op->error;out->cleanup_error=op->cleanup_error;op->error=op->cleanup_error=0;return out->cleanup_error;}
 op->aborting=1;struct ssx3_native_gameplay_state *g=op->game;struct ssx3_native_script_runtime *r=op->script;
 int e=0,waiting=0;op->pending=0;if(!g||!r||!g->process||!g->process->frontend){e=EINVAL;goto pending;}
 if(op->stage==6){struct ssx3_native_game_audio *audio=g->process->frontend->audio;if(!audio||!audio->owner){e=ENODATA;goto pending;}
  struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_gameplay_events_abort_owned_continue(audio->owner,op,&child);
  if(child.operation_error&&!op->error)op->error=child.operation_error;if(child.cleanup_error&&!op->cleanup_error)op->cleanup_error=child.cleanup_error;
  if(!child.completed){waiting=child.pending;goto pending;}op->stage=7;
 }
 {struct ssx3_sound_cancel_outcome child={0};int retained=0;
  if(op->cancel_owned)e=ssx3_script_course_cancel_channel_join_owned_continue(r,1,op,&child);
  else {e=ssx3_script_course_cancel_channel_owned_continue(r,1,op,&retained,&child);op->cancel_owned=retained;}
  if(child.operation_error&&!op->error)op->error=child.operation_error;if(child.cleanup_error&&!op->cleanup_error)op->cleanup_error=child.cleanup_error;
  if(!child.completed){waiting=child.pending;goto pending;}}
 *out=(struct ssx3_sound_cancel_outcome){1,op->error,op->cleanup_error};memset(op,0,sizeof *op);return out->cleanup_error;
pending:out->operation_error=op->error;out->cleanup_error=op->cleanup_error;out->pending=waiting&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;
}
int ssx3_script_course_transition_abort(struct ssx3_script_transition_operation *op,int *completed)
{
 if(!completed)return EINVAL;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_script_course_transition_abort_continue(op,&out);
 *completed=(int)out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}

/* F8040 offsets are relative to the current queue head, including after the
 * original F9C70 prefix-removal bug preserved by FB440. */
static struct ssx3_script_channel_item *channel_item(struct ssx3_script_channel *ch,int32_t n)
{
 unsigned count=(ch->queue_write+5-ch->queue_read)%5;if(ch->queue_full)count=5;
 return n>=0&&(uint32_t)n<count?&ch->queue[(ch->queue_read+(unsigned)n)%5]:NULL;
}
static struct ssx3_native_gameplay_state *channel_game(struct ssx3_native_script_runtime *r)
{
 struct ssx3_native_gameplay_state *g=r?r->channel_owner:NULL;
 return g&&g->constructed&&g->script_channels==r&&r->phase_borrowers?g:NULL;
}
static int channel_context(struct ssx3_native_script_runtime *r,struct ssx3_script_channel_item *item,
 struct ssx3_native_script_context **out)
{
 if(!item||item->filter_group>28)return ENOTSUP;
 if(item->handle<0||item->handle>=16)return ENODATA;
 struct ssx3_native_script_context *c=&r->contexts[item->handle];
 if(!c->active)return EINVAL;*out=c;return 0;
}
int ssx3_script_course_task_selected(struct ssx3_native_script_runtime *r,const struct ssx3_native_script_task *task)
{
 int32_t phase=atomic_load(&r->execution_phase);if(phase==2)return 0;
 if(phase<0||phase>=2||!r->course.channels_constructed)return 0;
 struct ssx3_script_channel *ch=&r->course.channels[phase];
 struct ssx3_script_channel_item *item=channel_item(ch,0);
 if(ch->state!=3||!item||item->filter_group>28||item->handle<0||item->handle>=16)return 0;
 return r->contexts[item->handle].active&&r->contexts[item->handle].task==task;
}
/* F8330/F8360: match the actual task before changing 148070's palette. */
int ssx3_script_course_task_callback(struct ssx3_native_script_runtime *r,struct ssx3_native_script_task *task,int begin)
{
 if(!ssx3_script_course_task_selected(r,task))return 0;
 if(!task->program_owner)return ENODATA;
 if(!task->program_owner->asset.relative_frame_mode)return 0;
 struct ssx3_native_gameplay_state *g=channel_game(r);if(!g||!g->effect_settings)return ENODATA;
 static const struct ssx3_scene_setting_name transp={.bytes={'T','R','A','N','S','P',0,0}};
 ssx3_player_effect_override_palette(g->effect_settings,begin?&transp:NULL);return 0;
}
static int channel_hud(struct ssx3_native_gameplay_state *g,uint32_t event)
{
 if(!g||!g->ui)return ENODATA;
 struct ssx3_ui_context *hud=ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"));
 if(!hud)return 0;
 if(!hud->ops||!hud->ops->context_event)return ENOTSUP;
 int32_t result=0;int error=0;
 return hud->ops->context_event(hud,event,0,&result,&error)?0:(error?error:EIO);
}
static void transition_pause(struct ssx3_transition_manager *m,int on)
{
 if(!m->active)m->paused=0;
 else if(on)++m->paused;
 else if(m->paused)--m->paused;
}
/* F8650, including the independent force flag and wrapping nested count. */
static int channel_pause(struct ssx3_native_script_runtime *r,struct ssx3_script_channel *ch,int on,int force)
{
 struct ssx3_native_gameplay_state *g=channel_game(r);if(!g)return ENODATA;
 if(!ch->pause_stage){
  if(ch->state!=3)return 0;
  if(force){if(ch->flag_a==(uint8_t)on)return 0;ch->flag_a=(uint8_t)on;if(ch->field_bc)return 0;}
  else {uint32_t bits;memcpy(&bits,&ch->field_bc,4);
   if(on){int32_t old=ch->field_bc;++bits;memcpy(&ch->field_bc,&bits,4);if(old)return 0;}
   else {if(ch->field_bc<=0)return 0;--bits;memcpy(&ch->field_bc,&bits,4);if(ch->field_bc)return 0;}
   if(ch->flag_a)return 0;
  }
  ch->pause_on=(uint8_t)on;ch->pause_stage=1;
 }
 int e=0,native=0;struct ssx3_native_script_context *c=NULL;
 if(ch->pause_stage==1){struct ssx3_script_channel_item *item=channel_item(ch,0);if(!item)return ENODATA;
  if(item->filter_group>28){e=ssx3_native_movie_overlay_hold(g->process,ch->pause_on);if(e)return e;}
  else {e=channel_context(r,item,&c);if(e)return e;
   if(ch->pause_on){if(c->source_state>=3&&c->source_state<=5&&!ssx3_native_script_context_pause(r,c->ordinal,&native))return native?native:EIO;}
   else if(c->source_state==5&&!ssx3_native_script_context_resume(r,c->ordinal,&native))return native?native:EIO;}
  ch->pause_stage=2;
 }
 if(ch->pause_stage==2){if(ch->enabled){e=ssx3_native_gameplay_viewport_pause(g,ch->pause_on);if(e)return e;}ch->pause_stage=3;}
 if(ch->pause_stage==3){
  if(ch->enabled){if(!g->transition[0])return ENODATA;transition_pause(g->transition[0],ch->pause_on);}
  ch->pause_stage=0;
 }
 return 0;
}
int ssx3_script_course_pause(struct ssx3_native_script_runtime *r,unsigned index,int on,int force)
{
 if(!r||index>=2||!r->course.channels_constructed)return EINVAL;
 if(!channel_game(r))return ENODATA;
 if(r->course.channels[index].cancel_all_active||r->course.channels[index].cancel_stage)return EBUSY;
 return channel_pause(r,&r->course.channels[index],(uint8_t)on,(uint8_t)force);
}
static void phase_end_result(struct ssx3_script_course *c,const struct ssx3_sound_cancel_outcome *child)
{
 if(child->operation_error&&!c->phase_end_operation_error)c->phase_end_operation_error=child->operation_error;
 if(child->cleanup_error&&!c->phase_end_cleanup_error)c->phase_end_cleanup_error=child->cleanup_error;
}
static int channel_end_phase_continue(struct ssx3_native_script_runtime *r,int cancel,struct ssx3_sound_cancel_outcome *out)
{
 memset(out,0,sizeof *out);struct ssx3_script_course *c=&r->course;int32_t phase=atomic_load(&r->execution_phase);
 if(phase==2&&!c->phase_end_pending){out->completed=1;return 0;}
 struct ssx3_native_gameplay_state *g=channel_game(r);
 if(!g||!g->effect_settings||!g->process||!g->process->frontend||!g->process->frontend->audio||!g->process->frontend->audio->owner)return ENODATA;
 if(!c->phase_end_pending){if(phase<0||phase>=2)return ENOTSUP;c->phase_end_index=phase;c->phase_end_pending=1;c->phase_end_cleanup_call=cancel!=0;
  atomic_store(&r->execution_phase,2);atomic_store(&r->input_gate,0);}
 struct ssx3_native_sound_context *sound=g->process->frontend->audio->owner;int e=0,waiting=0;c->phase_end_waiting=0;
 if(sound->script_sound_active_5e14){struct ssx3_sound_cancel_outcome child={0};
  int admitted=0;e=ssx3_sound_gameplay_event_owned_continue(sound,&c->phase_end_pending,19,&admitted,&child);phase_end_result(c,&child);
  if(!child.completed&&cancel&&(child.operation_error||child.cleanup_error)){
   e=ssx3_sound_gameplay_events_abort_owned_continue(sound,&c->phase_end_pending,&child);phase_end_result(c,&child);
  }
  if(!child.completed){waiting=child.pending;goto pending;}sound->script_sound_active_5e14=0;
 }
 ssx3_player_effect_set_course_auto(g->effect_settings,0);c->phase_end_pending=c->phase_end_waiting=c->phase_end_cleanup_call=0;
 *out=(struct ssx3_sound_cancel_outcome){1,c->phase_end_operation_error,c->phase_end_cleanup_error};
 c->phase_end_operation_error=c->phase_end_cleanup_error=0;return out->cleanup_error;
pending:
 out->operation_error=c->phase_end_operation_error;out->cleanup_error=c->phase_end_cleanup_error;c->phase_end_waiting=waiting&&!out->operation_error&&!out->cleanup_error;out->pending=c->phase_end_waiting;return e?e:EBUSY;
}
static int channel_end_phase(struct ssx3_native_script_runtime *r)
{
 struct ssx3_sound_cancel_outcome out={0};int e=channel_end_phase_continue(r,0,&out);
 struct ssx3_script_close_outcome closed={out.completed,out.operation_error,out.cleanup_error};ssx3_native_script_retain_close_result(r,&closed);
 return out.completed&&out.operation_error?out.operation_error:e;
}
int ssx3_script_course_end_phase(struct ssx3_native_script_runtime *r)
{if(!r)return EINVAL;return channel_end_phase(r);}
/* F9C70: retain each physical queue entry until its real stop has joined. */
static int channel_movie_retire(struct ssx3_native_script_runtime *r,struct ssx3_sound_cancel_outcome *out)
{
 memset(out,0,sizeof *out);struct ssx3_native_gameplay_state *g=r->channel_owner;
 if(!g||!g->process||!g->process->frontend||!g->process->frontend->audio||!g->process->frontend->audio->owner)return ENODATA;
 struct ssx3_native_sound_context *sound=g->process->frontend->audio->owner;struct ssx3_movie_overlay *movie=&g->process->movie_overlay;
 if(!r->course.movie_retire_stage){if(movie->active&&movie->movie&&!movie->movie->complete&&sound->music.playlist_enabled&&sound->music.active_playlist!=0){
   if(sound->music.current_sequence){int native=0,done=0;int32_t result=0;
    int ok=ssx3_frontend_sequence_select_attempt(sound->music.current_sequence,0,0,&result,&done,&native);
    if(done){sound->music.active_playlist=0;r->course.movie_retire_stage=1;if(!ok&&!r->course.movie_retire_error)r->course.movie_retire_error=native?native:EIO;}
    if(!done)return ok?EBUSY:(native?native:EIO);
   }else {sound->music.active_playlist=0;r->course.movie_retire_stage=1;}
  }else r->course.movie_retire_stage=1;}
 if(r->course.movie_retire_stage==1){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_movie_overlay_close_continue(g->process,&child);
  if(child.operation_error&&!r->course.movie_retire_error)r->course.movie_retire_error=child.operation_error;
  if(child.cleanup_error&&!r->course.movie_retire_cleanup_error)r->course.movie_retire_cleanup_error=child.cleanup_error;
  out->operation_error=r->course.movie_retire_error;out->cleanup_error=r->course.movie_retire_cleanup_error;
  if(!child.completed){out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}r->course.movie_retire_stage=2;
 }
 *out=(struct ssx3_sound_cancel_outcome){1,r->course.movie_retire_error,r->course.movie_retire_cleanup_error};
 r->course.movie_retire_stage=0;r->course.movie_retire_error=r->course.movie_retire_cleanup_error=0;return out->cleanup_error;
}
static int channel_drop_owner(struct ssx3_native_script_runtime *r,struct ssx3_script_channel *ch,unsigned count,struct ssx3_sound_cancel_outcome *out)
{
 memset(out,0,sizeof *out);
 if(ch->drop_active&&ch->drop_requested!=count)return EBUSY;
 if(!ch->drop_active){ch->drop_active=1;ch->drop_requested=ch->drop_remaining=count;}
 while(ch->drop_remaining){struct ssx3_script_channel_item *item=channel_item(ch,0);if(!item){ch->drop_remaining=0;break;}
  if(item->handle>=0){struct ssx3_sound_cancel_outcome child={0};int e=0;
   if(item->filter_group>28)e=channel_movie_retire(r,&child);
   else {struct ssx3_native_script_context *c=NULL;e=channel_context(r,item,&c);if(e)return e;
    struct ssx3_script_close_outcome closed={0};e=ssx3_native_script_stop_loaded_continue(r,c,&closed);
    child=(struct ssx3_sound_cancel_outcome){closed.completed,closed.operation_error,closed.cleanup_error};}
   if(child.operation_error&&!ch->drop_operation_error)ch->drop_operation_error=child.operation_error;
   if(child.cleanup_error&&!ch->drop_cleanup_error)ch->drop_cleanup_error=child.cleanup_error;
   out->operation_error=ch->drop_operation_error;out->cleanup_error=ch->drop_cleanup_error;
   if(!child.completed){out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}item->handle=-1;
  }
  ch->queue_full=0;ch->queue_read=(ch->queue_read+1)%5;--ch->drop_remaining;
 }
 *out=(struct ssx3_sound_cancel_outcome){1,ch->drop_operation_error,ch->drop_cleanup_error};
 ch->drop_active=ch->drop_requested=ch->drop_remaining=0;ch->drop_operation_error=ch->drop_cleanup_error=0;return out->cleanup_error;
}
static int channel_drop_continue(struct ssx3_native_script_runtime *r,struct ssx3_script_channel *ch,unsigned count,struct ssx3_sound_cancel_outcome *out)
{
 memset(out,0,sizeof *out);out->operation_error=ch->drop_operation_error;out->cleanup_error=ch->drop_cleanup_error;
 if(ch->drop_running)return EBUSY;ch->drop_running=1;int e=channel_drop_owner(r,ch,count,out);ch->drop_running=0;
 if(!out->completed){out->operation_error=ch->drop_operation_error;out->cleanup_error=ch->drop_cleanup_error;}return e;
}
static int channel_drop(struct ssx3_native_script_runtime *r,struct ssx3_script_channel *ch,unsigned count)
{
 struct ssx3_sound_cancel_outcome out={0};int e=channel_drop_continue(r,ch,count,&out);
 struct ssx3_script_close_outcome closed={out.completed,out.operation_error,out.cleanup_error};ssx3_native_script_retain_close_result(r,&closed);
 return out.completed&&out.operation_error?out.operation_error:e;
}
/* FAB60 / FAC90, with a native cursor across real UI, scope and archive errors. */
static int channel_cancel_live_owner(struct ssx3_native_script_runtime *r,unsigned index,int reset_view,int clear_phase,int *done,int *pending)
{
 *done=0;*pending=0;struct ssx3_script_channel *ch=&r->course.channels[index];
 struct ssx3_native_gameplay_state *g=channel_game(r);if(!g)return ENODATA;
 int e=0;
 if(!ch->cancel_stage){ch->cancel_stage=1;if(ch->start_error&&!ch->cancel_operation_error)ch->cancel_operation_error=ch->start_error;}
 if(ch->cancel_stage==1){if(ch->flag_a||ch->pause_stage){e=channel_pause(r,ch,0,1);if(e)return e;}ch->cancel_stage=2;}
 if(ch->cancel_stage==2){if(ch->field_bc){ch->field_bc=1;e=channel_pause(r,ch,0,0);if(e)return e;}ch->cancel_stage=3;}
 if(ch->cancel_stage==3){
  if(ch->enabled&&ch->state==3&&reset_view){e=ssx3_native_gameplay_viewport_reset(g);if(e)return e;
   if(ch->flag_b){if(!g->transition[0])return ENODATA;e=ssx3_transition_manager_reset(g->transition[0]);if(e)return e;}}
  ch->cancel_stage=4;
 }
 if(ch->cancel_stage==4){
  if(ch->enabled&&ch->state==3){e=channel_hud(g,1);if(e)return e;}
  ch->cancel_stage=5;
 }
 if(ch->cancel_stage==5){struct ssx3_sound_cancel_outcome child={0};
  if(ch->drop_active&&ch->drop_requested!=5){unsigned requested=ch->drop_requested;e=channel_drop_continue(r,ch,requested,&child);
   if(child.operation_error&&!ch->cancel_operation_error)ch->cancel_operation_error=child.operation_error;
   if(child.cleanup_error&&!ch->cancel_cleanup_error)ch->cancel_cleanup_error=child.cleanup_error;
   if(!child.completed){*pending=child.pending;return e?e:EBUSY;}}
  e=channel_drop_continue(r,ch,5,&child);
  if(child.operation_error&&!ch->cancel_operation_error)ch->cancel_operation_error=child.operation_error;
  if(child.cleanup_error&&!ch->cancel_cleanup_error)ch->cancel_cleanup_error=child.cleanup_error;
  if(!child.completed){*pending=child.pending;return e?e:EBUSY;}ch->cancel_stage=6;}
 if(ch->cancel_stage==6){
  ch->state=ch->field_c0=ch->field_b0=ch->field_b8=ch->field_bc=ch->field_ac=0;
  ch->playing=ch->flag_a=ch->flag_b=0;ch->field_b4=-1;
  ch->activation_stage=ch->activation_next_start=ch->activation_drop_count=ch->start_stage=ch->pause_stage=0;
  ch->start_error=0;ch->advance_stage=0;r->course.frame_error=0;ch->cancel_stage=7;
 }
 if(ch->cancel_stage==7){if(clear_phase&&index<2&&(atomic_load(&r->execution_phase)==(int32_t)index||
    (r->course.phase_end_pending&&r->course.phase_end_index==(int32_t)index))){struct ssx3_sound_cancel_outcome child={0};e=channel_end_phase_continue(r,1,&child);
   if(child.operation_error&&!ch->cancel_operation_error)ch->cancel_operation_error=child.operation_error;
   if(child.cleanup_error&&!ch->cancel_cleanup_error)ch->cancel_cleanup_error=child.cleanup_error;
   if(!child.completed){*pending=child.pending;return e?e:EBUSY;}}ch->cancel_stage=0;}
 *done=1;return 0;
}
static int channel_cancel_live_continue(struct ssx3_native_script_runtime *r,unsigned index,int reset_view,int clear_phase,const void *caller,struct ssx3_sound_cancel_outcome *out)
{
 memset(out,0,sizeof *out);struct ssx3_script_channel *ch=&r->course.channels[index];
 if(ch->cancel_all_owner&&ch->cancel_all_owner!=caller)return EBUSY;
 if(!caller)return EINVAL;if(ch->cancel_owner&&ch->cancel_owner!=caller)return EBUSY;
 if(!ch->cancel_owner&&ch->cancel_stage)return EBUSY;
 out->operation_error=ch->cancel_operation_error;out->cleanup_error=ch->cancel_cleanup_error;
 if(ch->cancel_running)return EBUSY;ch->cancel_running=1;
 ch->cancel_owner=caller;
 int done=0,pending=0,e=channel_cancel_live_owner(r,index,reset_view,clear_phase,&done,&pending);ch->cancel_running=0;out->completed=(unsigned)done;
 out->operation_error=ch->cancel_operation_error;out->cleanup_error=ch->cancel_cleanup_error;
 if(done){ch->cancel_owner=NULL;ch->cancel_operation_error=ch->cancel_cleanup_error=0;return out->cleanup_error;}if(!ch->cancel_stage)ch->cancel_owner=NULL;out->pending=pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;
}
static int channel_cancel_live(struct ssx3_native_script_runtime *r,unsigned index,int reset_view,int clear_phase)
{
 struct ssx3_sound_cancel_outcome out={0};int e=channel_cancel_live_continue(r,index,reset_view,clear_phase,r,&out);
 struct ssx3_script_close_outcome closed={out.completed,out.operation_error,out.cleanup_error};ssx3_native_script_retain_close_result(r,&closed);
 return out.completed&&out.operation_error?out.operation_error:e;
}
int ssx3_script_course_reset_gameplay_channel_owned_continue(struct ssx3_native_script_runtime *r,unsigned index,const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!out||!retained)return EINVAL;*retained=0;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!r||!caller||!r->course.channels_constructed||index>=4)return EINVAL;
 int e=channel_cancel_live_continue(r,index,1,0,caller,out);*retained=r->course.channels[index].cancel_owner==caller;return e;
}
int ssx3_script_course_reset_gameplay_channel_continue(struct ssx3_native_script_runtime *r,unsigned index,struct ssx3_sound_cancel_outcome *out)
{int retained=0;return ssx3_script_course_reset_gameplay_channel_owned_continue(r,index,r,&retained,out);}
int ssx3_script_course_reset_gameplay_channel_join_owned_continue(struct ssx3_native_script_runtime *r,unsigned index,const void *caller,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!r||index>=4||!caller)return EINVAL;
 if(r->course.channels[index].cancel_owner!=caller){out->completed=1;return 0;}
 int retained=0;return ssx3_script_course_reset_gameplay_channel_owned_continue(r,index,caller,&retained,out);
}
int ssx3_script_course_reset_gameplay_channel(struct ssx3_native_script_runtime *r,unsigned index)
{
 if(!r||!r->course.channels_constructed||index>=4)return EINVAL;
 return channel_cancel_live(r,index,1,0);
}
/* F78D0 backed shape domain; type7 retains its actual capture guard. */
static struct ssx3_transition_shape *channel_shape(struct ssx3_transition_manager *m,struct ssx3_game_random *rng,int type,int color)
{
 const float black[4]={1,0,0,0},white[4]={1,1,1,1};const float *rgba=color?white:black;
 switch(type){
 case 1:return ssx3_transition_shape_solid(m->pool,rgba);
 case 2:return ssx3_transition_shape_linear(m->pool,rgba,-1,0);
 case 3:return ssx3_transition_shape_linear(m->pool,rgba,1,0);
 case 4:return ssx3_transition_shape_linear(m->pool,rgba,0,-1);
 case 5:return ssx3_transition_shape_linear(m->pool,rgba,0,1);
 case 6:return ssx3_transition_shape_radial(m->pool,rgba,rng);
 default:return NULL;
 }
}
static float channel_seconds(int32_t frames)
{return ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(frames),0x1.111112p-6f));}
static int channel_transition(struct ssx3_native_script_runtime *r,struct ssx3_script_channel *ch,
 const struct ssx3_script_program_transition *t,int fade,int start,float *viewport_duration,int *requested)
{
 struct ssx3_native_gameplay_state *g=channel_game(r);
 if(!g||!g->transition[0]||!g->world||!g->world->render)return ENODATA;
 struct ssx3_transition_manager *m=g->transition[0];
 int e=0;if(m->active){e=ssx3_transition_manager_reset(m);if(e)return e;}
 int32_t a=fade?t->fade_in:0,b=fade?t->hold:0,c=t->fade_out;
 if(requested)*requested=0;if(start)ch->field_b0=0;
 if(a+b+c<=0)return 0;
 /* F99AC skips a start capture when its leading duration is zero. */
 if(start&&t->type==7&&!a)return 0;
 if(t->type<1||t->type>6||t->color<0||t->color>1)return ENOTSUP;
 unsigned available=0;for(unsigned i=0;i<4;i++)if(!m->pool->occupied[i])++available;
 if(available<2)return ENOTSUP;
 struct ssx3_transition_shape *first=channel_shape(m,&g->world->render->random,t->type,t->color);
 struct ssx3_transition_shape *second=channel_shape(m,&g->world->render->random,t->type,t->color);
 if(!first||!second){if(first)(void)ssx3_transition_shape_release(m->pool,&first);if(second)(void)ssx3_transition_shape_release(m->pool,&second);return ENOTSUP;}
 e=ssx3_transition_manager_start_plain(m,2,first,second,channel_seconds(a),channel_seconds(b),channel_seconds(c),NULL);
 if(e){(void)ssx3_transition_shape_release(m->pool,&first);(void)ssx3_transition_shape_release(m->pool,&second);return e;}
 ch->field_b0=a+b;if(requested)*requested=1;if(viewport_duration)*viewport_duration=channel_seconds(a);return 0;
}
static int channel_dispatch(struct ssx3_native_script_runtime *r,struct ssx3_native_script_context *c)
{
 int ran=0,error=0;
 if(!ssx3_native_script_context_dispatch(r,c->ordinal,&ran,&error))return error?error:EIO;
 if(ran&&r->observers.embedded)for(unsigned i=0;i<2;i++){
  struct ssx3_native_script_composite *composite=&r->observers.embedded->composite[i];
  int matches=0;
  for(size_t j=0;j<composite->module.registered;j++){
   size_t slot=composite->module.handlers[j]->registry_slot;
   if(slot>=30)return EINVAL;
   if(r->observers.entries[slot].active_script_id==c->task->script_id){matches=1;break;}
  }
  if(matches){int e=ssx3_native_script_composite_frame(composite);if(e)return e;}
 }
 return 0;
}
/* F97E0. Source state3/HUD writes precede F8E50; failures preserve that
 * prefix for real FAB60 cleanup rather than replaying a successful callback. */
static int channel_start(struct ssx3_native_script_runtime *r,struct ssx3_script_channel *ch,int fade,int dispatch)
{
 struct ssx3_native_gameplay_state *g=channel_game(r);if(!g||!r->frame_services)return ENODATA;
 if(ch->start_error)return ch->start_error;
 struct ssx3_native_script_context *c=NULL;int error=0,e=0;
 if(!ch->start_stage){
  if(ch->state==1&&channel_item(ch,0)&&channel_item(ch,0)->filter_group>28)ch->state=2;
  if(ch->state==1){e=channel_context(r,channel_item(ch,0),&c);if(e)return e;
   if(!ssx3_native_script_context_poll(r,c,&error))return error?error:EIO;
   if(c->source_state==2)ch->state=2;}
  if(ch->state!=2)return 0;
  ch->start_fade=(uint8_t)fade;ch->start_dispatch=(uint8_t)dispatch;ch->state=3;ch->start_stage=1;
 }
 if(channel_item(ch,0)&&channel_item(ch,0)->filter_group>28){
  if(ch->start_stage==1){ch->start_stage=2;e=channel_hud(g,0);if(e)goto failed;}
  if(ch->start_stage==2){if(ch->enabled){e=ssx3_native_gameplay_viewport_reset(g);if(e)goto failed;}ch->start_stage=3;}
  if(ch->start_stage==3){e=ssx3_native_movie_overlay_start(g->process);if(e){ch->start_pending=movie_start_pending(g);if(ch->start_pending)return e;goto failed;}ch->start_stage=4;}
  if(ch->start_stage==4){if(ch->start_dispatch){e=ssx3_native_movie_overlay_update(g->process);if(e)goto failed;}ch->start_stage=0;}return 0;
 }
 e=channel_context(r,channel_item(ch,0),&c);if(e)goto failed;
 if(ch->start_stage==1){ch->start_stage=2;e=channel_hud(g,0);if(e)goto failed;}
 if(ch->start_stage==2){
  uint8_t option=(uint8_t)(((uint32_t)channel_item(ch,0)->control>>3)&UINT32_C(0xffffff01));
  if(!ssx3_native_script_start_loaded(r,c,ch->current,0,option,&error)){e=error?error:EIO;goto failed;}
  ch->start_stage=3;
 }
 if(ch->start_stage==3){
  if(ch->enabled){if(!c->task||!c->task->program_owner){e=ENODATA;goto failed;}
   float seconds=0.0f;e=channel_transition(r,ch,&c->task->program_owner->asset.start_transition,ch->start_fade,1,&seconds,NULL);if(e)goto failed;
   if(ch->field_b0>0){if(!ssx3_native_script_context_pause(r,c->ordinal,&error)){e=error?error:EIO;goto failed;}
    ch->playing=ch->flag_b=1;ch->start_dispatch=0;}
   if(ssx3_native_original_compare_f32(seconds,0.0f)!=SSX3_NUM_GREATER)seconds=0.5f;
   e=ssx3_native_gameplay_viewport_fade_in(g,seconds);if(e)goto failed;
  }
  ch->start_stage=4;
 }
 if(ch->start_stage==4){ch->start_stage=5;if(ch->start_dispatch){e=channel_dispatch(r,c);if(e)goto failed;}}
 ch->start_stage=0;return 0;
failed:
 ch->start_error=e?e:EIO;return ch->start_error;
}
int ssx3_script_course_play_attempt(struct ssx3_native_script_runtime *r,unsigned index,int fade,int dispatch,
 const struct ssx3_script_selection_services *services,int *pending)
{
 if(!pending)return EINVAL;*pending=0;
 if(!r||!services||index>=2||!r->course.channels_constructed)return EINVAL;
 struct ssx3_native_gameplay_state *g=channel_game(r);if(!g||!g->effect_settings)return ENODATA;
 if(r->frame_services||r->course.phase_end_pending||r->course.channels[index].cancel_all_active||r->course.channels[index].cancel_stage)return EBUSY;
 r->course.channels[index].start_pending=0;
 r->frame_services=services;atomic_store(&r->execution_phase,(int32_t)index);
 ssx3_player_effect_set_course_auto(g->effect_settings,1);
 int e=channel_start(r,&r->course.channels[index],fade,dispatch);*pending=r->course.channels[index].start_pending;
 if(!e&&r->course.channels[index].state!=3){atomic_store(&r->execution_phase,2);ssx3_player_effect_set_course_auto(g->effect_settings,0);}
 r->frame_services=NULL;return e;
}

int ssx3_script_course_play(struct ssx3_native_script_runtime *r,unsigned index,int fade,int dispatch,
 const struct ssx3_script_selection_services *services)
{int pending=0;return ssx3_script_course_play_attempt(r,index,fade,dispatch,services,&pending);}

/* F83E0's ordinary-program arm. Its return is Source +AA, independent of
 * a successful zero-duration request. */
static int channel_end_transition(struct ssx3_native_script_runtime *r,struct ssx3_script_channel *ch)
{
 struct ssx3_native_gameplay_state *g=channel_game(r);if(!g||!g->transition[0])return ENODATA;
 if(ch->flag_b){if(ch->playing)return ssx3_transition_manager_reset(g->transition[0]);return 0;}
 struct ssx3_script_channel_item *item=channel_item(ch,0);if(!item)return ENODATA;
 if(item->filter_group>28){if(item->filter_group>31||!g->world||!g->world->render)return ENOTSUP;
  struct ssx3_transition_manager *m=g->transition[0];if(m->active){int e=ssx3_transition_manager_reset(m);if(e)return e;}
  struct ssx3_transition_shape *shape=channel_shape(m,&g->world->render->random,1,1);if(!shape)return ENOTSUP;
  int e=ssx3_transition_manager_start_plain(m,2,NULL,shape,0.0f,0.0f,2.0f,NULL);
  if(e){(void)ssx3_transition_shape_release(m->pool,&shape);return e;}ch->field_b0=0;return 0;}
 struct ssx3_native_script_context *c=NULL;int e=channel_context(r,item,&c);if(e)return e;
 if(!c->task||!c->task->program_owner)return ENODATA;
 int requested=0;e=channel_transition(r,ch,&c->task->program_owner->asset.end_transition,1,0,NULL,&requested);if(e)return e;
 if(requested&&ch->field_b0>0){ch->flag_b=1;ch->playing=0;}
 return 0;
}
/* F9D50: while the genuine prefetched context is still loading, force a
 * pause on the current channel. A retained error is never readiness. */
static int channel_wait_next(struct ssx3_native_script_runtime *r,struct ssx3_script_channel *ch)
{
 if(ch->field_b4<0)return 0;
 struct ssx3_script_channel_item *item=channel_item(ch,ch->field_b4);if(!item)return ENODATA;
 if(item->filter_group>28)return item->handle<0?channel_pause(r,ch,1,1):0;
 struct ssx3_native_script_context *c=NULL;int e=channel_context(r,item,&c);if(e)return e;
 int native=0;if(!ssx3_native_script_context_poll(r,c,&native))return native?native:EIO;
 return c->source_state==1?channel_pause(r,ch,1,1):0;
}
/* FAF20, preceded by FB510's F9D50. B4 is an original offset; decrement
 * the native remaining count only after each real entry fully retires. */
static int channel_advance(struct ssx3_native_script_runtime *r,unsigned index)
{
 struct ssx3_script_channel *ch=&r->course.channels[index];
 struct ssx3_native_gameplay_state *g=channel_game(r);if(!g)return ENODATA;
 int e=0,error=0;
 if(!ch->advance_stage){
  e=channel_wait_next(r,ch);if(e)return e;if(ch->flag_a)return 0;
  if(ch->field_b4>0){ch->field_c0=0;ch->advance_count=ch->field_b4;ch->advance_stage=1;}
  else {ch->advance_count=ch->flag_b;ch->advance_stage=10;}
 }
 if(ch->advance_stage==1){
  while(ch->advance_count>0){e=channel_drop(r,ch,1);if(e)return e;--ch->advance_count;}
  ch->field_b4=-1;ch->field_b8=0;ch->advance_stage=2;
 }
 if(ch->advance_stage==2){
  struct ssx3_native_script_context *c=NULL;struct ssx3_script_channel_item *item=channel_item(ch,0);if(!item)return ENODATA;
  if(item->filter_group>28){e=ssx3_native_movie_overlay_start(g->process);if(e)return e;}
  else {e=channel_context(r,item,&c);if(e)return e;
   uint8_t option=(uint8_t)(((uint32_t)item->control>>3)&UINT32_C(0xffffff01));
   if(!ssx3_native_script_start_loaded(r,c,ch->current,0,option,&error))return error?error:EIO;}
  ch->advance_stage=3;
 }
 if(ch->advance_stage==3){struct ssx3_script_channel_item *item=channel_item(ch,0);if(!item)return ENODATA;
  if(item->filter_group<=28){struct ssx3_native_script_context *c=NULL;e=channel_context(r,item,&c);if(e)return e;e=channel_dispatch(r,c);if(e)return e;}
  if(ch->flag_b)ch->playing=1;ch->advance_stage=4;
 }
 if(ch->advance_stage==4){int32_t next;
  e=find_context(r,ch,1,0,r->frame_services,&next);if(e)return e;
  ch->field_b4=next;ch->advance_stage=0;return 0;
 }
 if(ch->advance_stage==10){
  /* Preserve AA across FAB60(0), which clears it. */
  int32_t old=ch->advance_count;e=channel_cancel_live(r,index,0,0);if(e)return e;
  ch->advance_count=old;ch->advance_stage=11;
 }
 if(ch->advance_stage==11){
  if(ch->enabled){
   if(!g->transition[0])return ENODATA;
   float duration=0.5f;
   if(ch->advance_count&&g->transition[0]->active){
    struct ssx3_transition_manager *m=g->transition[0];
    double total=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(m->fade_out),m->hold);
    total=ssx3_native_pc24_add_memory_extended(total,m->fade_in);
    duration=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(total,m->elapsed));
    if(ssx3_native_original_compare_f32(duration,0.0f)==SSX3_NUM_LESS)duration=0.0f;
   }
   e=ssx3_native_gameplay_viewport_fade_out(g,duration);if(e)return e;
  }
  ch->advance_stage=0;
 }
 return 0;
}
/* FBDF0. Native failures latch at FC0C0 so a partial Source frame cannot
 * decrement a countdown or run an earlier task again on a blind retry. */
int ssx3_script_course_transition_advance(struct ssx3_native_script_runtime *r,const struct ssx3_script_selection_services *services,
 struct ssx3_script_transition_advance *op)
{
 if(!r||!services||!op||!r->course.channels_constructed)return EINVAL;if(op->error)return op->error;
 if(!channel_game(r)||r->frame_services)return EBUSY;struct ssx3_script_channel *ch=&r->course.channels[1];
 if(ch->owner!=r||ch->queue_read>=5||ch->queue_write>=5)return EINVAL;
 if(ch->cancel_all_active||ch->cancel_stage)return EBUSY;int e=0;
 r->frame_services=services;
 if(!op->stage){int32_t group=28;struct ssx3_script_channel_item *head=channel_item(ch,0);
  if(head&&head->filter_group<28)group=head->filter_group;
  static const int increments[9]={3,2,1,0,0,0,3,2,1};int increment=group>=12&&group<=20?increments[group-12]:0;
  if(!increment)goto done;
  uint32_t bits=(uint32_t)ch->field_b8+(uint32_t)increment;memcpy(&op->target,&bits,4);
  if(op->target==ch->field_b8)goto done;if(ch->field_b4>op->target)op->target=ch->field_b4;
  if(op->target<0){e=ENOTSUP;goto failed;}
  op->old_state=ch->state;op->old_ac=ch->field_ac;
  if(ch->state!=3){ch->field_b8=0;unsigned count=(ch->queue_write+5-ch->queue_read)%5;if(ch->queue_full)count=5;
   if((uint32_t)op->target>=count){op->stage=7;}else {op->remaining=(unsigned)op->target;op->stage=1;}}
  else {ch->field_b8=op->target;op->stage=3;}
 }
 if(op->stage==1){while(op->remaining){e=channel_drop(r,ch,1);if(e)goto failed;--op->remaining;}
  ch->field_b4=-1;ch->state=0;ch->activation_stage=ch->activation_next_start=ch->activation_drop_count=0;
  if(!op->old_state)goto done;op->stage=2;}
 if(op->stage==2){e=channel_activate(r,1,services,op->old_ac);if(e)goto failed;goto done;}
 if(op->stage==3){if(ch->field_b4>0&&ch->field_b4<op->target){struct ssx3_script_channel_item *item=channel_item(ch,ch->field_b4);if(!item){e=EINVAL;goto failed;}
   if(item->filter_group>28){if(item->handle!=0){struct ssx3_native_gameplay_state *g=channel_game(r);if(!g||!g->process){e=ENODATA;goto failed;}e=ssx3_native_movie_overlay_close(g->process);if(e)goto failed;}}
   else {struct ssx3_native_script_context *context=NULL;e=channel_context(r,item,&context);if(e)goto failed;int native=0;
    struct ssx3_script_close_outcome closed={0};native=ssx3_native_script_stop_loaded_continue(r,context,&closed);
    if(closed.completed)item->handle=-1;
    if(!closed.completed||closed.operation_error||closed.cleanup_error){e=closed.operation_error?closed.operation_error:native?native:EBUSY;goto failed;}}
   item->handle=-1;ch->field_b4=-1;op->stage=4;}
  else op->stage=6;}
 if(op->stage==4){if(ch->flag_a){e=channel_pause(r,ch,0,1);if(e)goto failed;}op->stage=5;}
 if(op->stage==5){int32_t next=-1;e=find_context(r,ch,(unsigned)op->target,0,services,&next);if(e)goto failed;ch->field_b4=next;op->stage=6;}
 if(op->stage==6){if(ch->flag_a)goto done;int was_flag=ch->flag_b!=0,was_playing=ch->playing!=0;
  e=channel_end_transition(r,ch);if(e)goto failed;
  if((was_flag&&!was_playing)||(!was_flag&&ch->flag_b))goto done;op->stage=ch->field_b4<0?7:8;}
 if(op->stage==7){e=channel_cancel_live(r,1,1,0);if(e)goto failed;goto done;}
 if(op->stage==8){e=channel_advance(r,1);if(e)goto failed;goto done;}
 e=EINVAL;goto failed;
done:r->frame_services=NULL;memset(op,0,sizeof *op);return 0;
failed:r->frame_services=NULL;op->error=e?e:EIO;return op->error;
}
static int channel_update(struct ssx3_native_script_runtime *r,unsigned index)
{
 struct ssx3_script_channel *ch=&r->course.channels[index];
 struct ssx3_native_gameplay_state *g=channel_game(r);if(!g)return ENODATA;
 int e=0,error=0;struct ssx3_native_script_context *c=NULL;
 if(ch->state==1&&channel_item(ch,0)&&channel_item(ch,0)->filter_group>28){ch->state=2;return 0;}
 if(ch->state==1){e=channel_context(r,channel_item(ch,0),&c);if(e)return e;
  if(!ssx3_native_script_context_poll(r,c,&error))return error?error:EIO;
  if(c->source_state==2)ch->state=2;return 0;}
 if(ch->state==2&&ch->field_ac){e=channel_start(r,ch,ch->field_ac==1,0);if(e)return e;ch->field_ac=0;}
 if(ch->state!=3||ch->field_bc)return 0;
 if(ch->flag_b){
  if(!g->transition[0])return ENODATA;
  if(ch->field_b0){uint32_t bits;memcpy(&bits,&ch->field_b0,4);--bits;memcpy(&ch->field_b0,&bits,4);
   if(!ch->field_b0){
    if(!ch->playing)return channel_advance(r,index);
    struct ssx3_script_channel_item *head=channel_item(ch,0);if(!head)return ENODATA;
    if(head->filter_group>28){e=ssx3_native_movie_overlay_start(g->process);if(e)return e;}
    else {e=channel_context(r,head,&c);if(e)return e;if(!ssx3_native_script_context_resume(r,c->ordinal,&error))return error?error:EIO;}
   }
  }
  if(!g->transition[0]->active&&!ch->field_b0)ch->playing=ch->flag_b=0;
 }
 if(ch->flag_a){struct ssx3_script_channel_item *next=channel_item(ch,ch->field_b4);if(!next)return ENODATA;
  if(next->filter_group>28){if(next->handle>=0){e=channel_pause(r,ch,0,1);if(e)return e;return channel_advance(r,index);}return 0;}
  e=channel_context(r,next,&c);if(e)return e;
  if(c->source_state==2){e=channel_pause(r,ch,0,1);if(e)return e;return channel_advance(r,index);}
  return 0;
 }
 if(ch->field_c0){uint32_t bits;memcpy(&bits,&ch->field_c0,4);--bits;memcpy(&ch->field_c0,&bits,4);
  if(!ch->field_c0){
   if(ch->flag_b){if(!g->transition[0])return ENODATA;e=ssx3_transition_manager_reset(g->transition[0]);if(e)return e;
    ch->playing=ch->flag_b=0;ch->field_b0=0;}
   return channel_advance(r,index);
  }
 }
 struct ssx3_script_channel_item *head=channel_item(ch,0);if(!head)return ENODATA;
 if(head->filter_group>28){struct ssx3_movie_overlay *movie=&g->process->movie_overlay;
  if(movie->active&&movie->movie&&movie->movie->complete){e=channel_end_transition(r,ch);if(e)return e;return channel_advance(r,index);}return 0;}
 e=channel_context(r,head,&c);if(e)return e;
 if(c->source_state==1&&!ssx3_native_script_context_poll(r,c,&error))return error?error:EIO;
 if(c->source_state==2)return channel_advance(r,index);
 if((c->source_state==4||c->source_state==5)&&c->task&&c->task->scheduled_state==4){
  e=channel_end_transition(r,ch);if(e)return e;
  return channel_advance(r,index);
 }
 return 0;
}
/* FC000: the Source writes C0=1 even if its next selection is unchanged.
 * Skip retires the old prefetch; it does not manufacture a replacement. */
static int channel_skip(struct ssx3_native_script_runtime *r,unsigned index)
{
 struct ssx3_script_channel *ch=&r->course.channels[index];
 if(ch->state!=3||ch->field_c0)return 0;
 struct ssx3_script_channel_item *head=channel_item(ch,0);
 if(!head)return EINVAL;if(!((uint32_t)head->control&1u))return 0;
 ch->field_c0=1;
 if(ch->field_b4<0){int32_t discarded;return find_context(r,ch,1,1,r->frame_services,&discarded);}
 int32_t next;int e=find_context(r,ch,(unsigned)ch->field_b4,1,r->frame_services,&next);if(e)return e;
 if(next!=ch->field_b4){
  struct ssx3_script_channel_item *old=channel_item(ch,ch->field_b4);if(!old)return ENODATA;
  if(old->filter_group>28){if(old->handle>=0){struct ssx3_native_gameplay_state *g=channel_game(r);if(!g||!g->process)return ENODATA;
    e=ssx3_native_movie_overlay_close(g->process);if(e)return e;}}
  else {struct ssx3_native_script_context *c=NULL;e=channel_context(r,old,&c);if(e)return e;
   struct ssx3_script_close_outcome closed={0};int error=ssx3_native_script_stop_loaded_continue(r,c,&closed);
   if(closed.completed)old->handle=-1;
   if(!closed.completed||closed.operation_error||closed.cleanup_error)return closed.operation_error?closed.operation_error:error?error:EBUSY;}
  ch->field_b4=next;
 }
 return next<0?0:channel_advance(r,index);
}
/* FC0C0 owns this complete ordered call, including independent modules and
 * actual input. F8A10 publication still belongs to its original file actor. */
int ssx3_script_course_frame(struct ssx3_native_script_runtime *r,const struct ssx3_script_selection_services *services)
{
 if(!r||!services||!r->initialized||!r->course.channels_constructed)return EINVAL;
 if(r->frame_services)return EBUSY;if(r->course.frame_error)return r->course.frame_error;
 for(unsigned i=0;i<4;i++)if(r->course.channels[i].cancel_all_active||r->course.channels[i].cancel_stage)return EBUSY;
 struct ssx3_native_gameplay_state *g=channel_game(r);
 if(!g||services->players!=g->players||!g->views||!r->observers.embedded)return ENODATA;
 r->frame_services=services;int e=0,error=0;
 const char *step="phase end";int channel=-1;
 if(r->course.phase_end_pending)goto resume_phase_end;
 step="channel";
 for(unsigned i=0;i<4;i++){e=channel_update(r,i);if(e){channel=(int)i;goto done;}}
 step="runtime";
 if(!ssx3_native_script_runtime_frame_current(r,&error)){e=error?error:EIO;goto done;}
 step="movie";e=ssx3_native_movie_overlay_update(g->process);if(e)goto done;
 step="embedded";e=ssx3_native_script_embedded_frame(r->observers.embedded);if(e)goto done;
 step="phase";
 int32_t phase=atomic_load(&r->execution_phase);
 if(phase!=2){
  if(phase<0||phase>=2){e=ENOTSUP;goto done;}
  struct ssx3_script_channel *ch=&r->course.channels[phase];
  struct ssx3_script_channel_item *head=channel_item(ch,0);
  if(ch->state==3&&head&&((uint32_t)head->control&1u)&&!ch->flag_a){
   if(g->players->human_count<0||g->players->human_count>2){e=ERANGE;goto done;}
   for(int32_t i=0;i<g->players->human_count;i++){
    struct ssx3_player *p=g->players->humans[i];if(!p||!p->input||!p->input->controls){e=ENODATA;goto done;}
    if(p->input->controls->count&&atomic_load(&r->input_gate)==0){int skip=0;
     if(!p->input->actions||!ssx3_native_action_test(p->input->actions,p->input->controls,0x6f,&skip)){e=EIO;goto done;}
     if(skip){e=channel_skip(r,(unsigned)phase);if(e)goto done;break;}
    }
   }
  }
  if(ch->state!=3){e=channel_end_phase(r);if(e)goto done;}
  if(!g->ui){e=ENODATA;goto done;}
  if(ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"))){
   if(!g->timer){e=ENODATA;goto done;}
   if(ch->state==3&&ch->flag_a)g->timer->flags|=2u;
   else {g->timer->flags&=~2u;if(!g->timer->flags)g->timer->elapsed=0.0f;}
  }
 }
 goto frame_tail;
resume_phase_end:
 {
  int32_t index=r->course.phase_end_index;if(index<0||index>=2){e=EINVAL;goto done;}
  struct ssx3_script_channel *ch=&r->course.channels[index];
  e=channel_end_phase(r);if(e)goto done;
  if(!g->ui){e=ENODATA;goto done;}
  if(ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"))){
   if(!g->timer){e=ENODATA;goto done;}
   if(ch->state==3&&ch->flag_a)g->timer->flags|=2u;
   else {g->timer->flags&=~2u;if(!g->timer->flags)g->timer->elapsed=0.0f;}
  }
 }
frame_tail:
 if(atomic_load(&r->input_gate)>0)atomic_fetch_sub(&r->input_gate,1);
done:
 r->frame_services=NULL;
 if(e&&!((e==EBUSY||e==EAGAIN)&&r->course.phase_end_waiting)){
  r->course.frame_error=e;
  int phase_index=atomic_load(&r->execution_phase);
  ssx3_diagnostic("script error=%d step=%s phase=%d course_phase=%d/%u players=%d",e,step,phase_index,
   g->course_phase.state,g->course_phase.update_stage,g->players?g->players->player_count:-1);
  if(channel<0)channel=phase_index;
  if(channel>=0&&channel<4){
   struct ssx3_script_channel *ch=&r->course.channels[channel];
   struct ssx3_script_channel_item *head=channel_item(ch,0);
   ssx3_diagnostic("channel=%d state=%d group=%d handle=%d next=%d advance=%u pause=%u",channel,ch->state,
    head?head->filter_group:-1,head?head->handle:-1,ch->field_b4,ch->advance_stage,ch->pause_stage);
  }
 }
 return e;
}

int ssx3_script_course_end_phase_abort_continue(struct ssx3_native_script_runtime *r,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!r)return EINVAL;
 return channel_end_phase_continue(r,1,out);
}
int ssx3_script_course_pause_abort_continue(struct ssx3_native_script_runtime *r,unsigned index,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!r||index>=2||!r->course.channels_constructed)return EINVAL;
 struct ssx3_runtime_cancel *c=&r->course.pause_cancel[index];ssx3_runtime_cancel_begin(c,0);
 struct ssx3_script_channel *ch=&r->course.channels[index];
 if(c->cursor==0){if(ch->pause_stage){int e=channel_pause(r,ch,0,1);if(e)return ssx3_runtime_cancel_pending(c,out,e);}c->cursor=1;}
 if(c->cursor==1){if(ch->flag_a){int e=channel_pause(r,ch,0,1);if(e)return ssx3_runtime_cancel_pending(c,out,e);}c->cursor=2;}
 return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_script_course_frame_abort_continue(struct ssx3_native_script_runtime *r,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!r)return EINVAL;
 if(r->frame_services||r->course.pump_active)return EBUSY;
 struct ssx3_runtime_cancel *c=&r->course.frame_cancel;ssx3_runtime_cancel_begin(c,r->course.frame_error);
 if(r->course.channels_constructed)while(c->cursor<4){struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_script_course_cancel_channel_continue(r,c->cursor,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);++c->cursor;}
 if(r->course.phase_end_pending){struct ssx3_sound_cancel_outcome child={0};int e=channel_end_phase_continue(r,1,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);}
 r->course.frame_error=0;return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_script_course_wscript_command(struct ssx3_native_gameplay_state *g,int32_t value,int32_t op)
{
 if(!g||!g->process||!g->process->frontend||!g->process->frontend->services||!g->process->script_runtime||!g->world||!g->world->render)return ENODATA;
 struct ssx3_native_script_runtime *r=g->process->script_runtime;
 if(!r->course.channels_constructed)return ENODATA;
 if(op<0||op>2)return 0;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 int e=ssx3_game_services_player_state_borrow_marshaled(g->process->frontend->services,&characters,&data);if(e)return e;
 struct ssx3_script_selection_services selection={.players=g->players,.characters=characters,.service_data=data,.render=g->world->render,
  .sound=g->process->frontend->audio?g->process->frontend->audio->owner:NULL};
 if(op==2)return ssx3_script_course_play(r,0,1,0,&selection);
 struct ssx3_script_channel *ch=&r->course.channels[0];
 if(ch->owner!=r||ch->queue_read>=5||ch->queue_write>=5)return EINVAL;
 if(ch->cancel_all_active||ch->cancel_stage)return EBUSY;
 if(!ch->queue_full){
  if(op==1){
   struct ssx3_script_channel_item *item=&ch->queue[ch->queue_write];
   *item=(struct ssx3_script_channel_item){.filter_group=value,.task=-1,.control=3,.handle=-1,.roles={-1,-1,-1}};
   ch->queue_write=(ch->queue_write+1)%5;if(ch->queue_write==ch->queue_read)ch->queue_full=1;
  }else{
   int32_t found=-1;
   for(size_t i=0;i<r->index.count;i++)if((int32_t)r->index.entries[i].value==value){found=(int32_t)i;break;}
   if(found>=0){
    struct ssx3_script_channel_item *item=&ch->queue[ch->queue_write];
    *item=(struct ssx3_script_channel_item){.filter_group=28,.task=found,.control=3,.handle=-1,.roles={-1,-1,-1}};
    ch->queue_write=(ch->queue_write+1)%5;if(ch->queue_write==ch->queue_read)ch->queue_full=1;
   }
  }
 }
 return ssx3_script_course_activate(r,0,&selection);
}
