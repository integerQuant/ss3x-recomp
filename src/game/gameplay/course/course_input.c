#include "replay/player_causal_replay.h"
#include "replay/replay_file.h"
#include "gameplay/course/course_input.h"
#include "gameplay/session/owner.h"
#include "gameplay/course/course.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "player/manager/manager.h"
#include "physics/control/human.h"
#include "player/state/lifecycle.h"
#include "frontend/ui/input.h"
#include "services/game/game_action_owner.h"
#include "rendering/frames/source.h"
#include "services/io/file_channel.h"
#include "services/io/async_file_load.h"
#include "services/game/game_services.h"
#include "frontend/riders/character_process.h"
#include "frontend/mountain/map.h"
#include "replay/replay_frames.h"
#include "gameplay/course/course_input_stream.h"
#include "replay/replay_restore.h"
#include "replay/replay_snapshot.h"
#include "replay/replay_owner.h"
#include "gameplay/views/view.h"
#include "gameplay/views/layout.h"
#include "player/state/mission.h"
#include "services/game/game_music.h"
#include "services/process/process_callbacks.h"
#include "services/process/actor.h"
#include <string.h>
#include <errno.h>
#include <stdint.h>
#include <stdatomic.h>
#include <limits.h>
#include <stdlib.h>
#include <stdio.h>

/* Native lifetime for EE1A0's two allocated controller objects. The Source
 * parent can retire before the Mission destructor; retain their physical
 * storage and actual action-binding loan until the final native borrower. */
struct literal_revision {struct literal_revision *next;uint64_t revision,end;struct ssx3_native_game_controls controls;};
struct literal_history {
 uint64_t read_revision,loan_revision,last_end;
 struct ssx3_native_game_controls held;
 struct literal_revision *first,*last;
};
static void literal_append(struct literal_history *h,struct literal_revision *row)
{
 if(h->last)h->last->next=row;else h->first=row;
 h->last=row;
}
static void literal_claim(struct literal_history *h,uint64_t cutoff,struct ssx3_native_game_controls *out,uint64_t *revision)
{
 if(h->first&&h->first->end<=cutoff){*out=h->first->controls;*revision=h->first->revision;}
 else {
  *out=h->held;*revision=h->read_revision;
  for(unsigned i=0;i<24;i++)out->controls[i].pressed=out->controls[i].released=out->controls[i].repeat=0;
 }
 h->loan_revision=*revision;
}
static void literal_read(struct literal_history *h,uint64_t revision)
{
 if(h->first&&h->first->revision==revision){
  struct literal_revision *done=h->first;
  h->held=done->controls;h->first=done->next;if(!h->first)h->last=NULL;free(done);
 }
 h->read_revision=revision;
}
struct ssx3_course_input_controller {
 struct ssx3_native_ui_controller view;
 struct ssx3_native_game_controls *record;
 struct ssx3_native_game_action_owner *actions;
 unsigned references,source_active;
 uint64_t revision;
 struct literal_history history;
 const void *reader;
 uint64_t cancelled_revisions;
 struct ssx3_native_game_controls legacy;
 uint64_t legacy_revision;
};
/* EE1A0: +64 and the second member of +6C are copies of the real
 * Human's two input-owner references, not copies of a controller object. */
struct course_input {
 struct ssx3_native_gameplay_state *game;
 struct ssx3_player_manager *manager;
 struct ssx3_player_human *human;
 struct ssx3_native_file_channel *files;
 const struct ssx3_native_action_map *actions;
 const struct ssx3_native_game_controls *source_controls; /*EE1A0+64*/
 struct ssx3_native_game_controls *record;
 struct ssx3_course_input_controller *controller;
 struct ssx3_native_file_provider *archive;
 int32_t selected,mode_70;
 uint8_t snapshot_present;
 struct ssx3_native_async_file_load *pending_file;
 unsigned char *pending_bytes;size_t pending_size;unsigned pending_joined,pending_published,pending_cancel_stage;
 int pending_error,pending_cleanup_error;
 struct ssx3_replay_frame save_frame;
 struct ssx3_course_input_stream *current_frame;
 struct {int32_t identifier;unsigned char *data;uint32_t size;} *playback_files;
 size_t playback_count,playback_capacity;char section[16];
 struct {
  unsigned kind,stage,executing,created,replay_changed,cancel_running,cancelling,pending,runnable,reported,scoped_running;
  unsigned camera_stage,mission_retire_owned,mission_construct_owned,course_reset_owned,error_is_cleanup,file_owned;int32_t replay_previous;
  const void *owner;
  struct ssx3_replay_restore restore;
  struct ssx3_replay_restore_scope scope;
  struct ssx3_sound_cancel_outcome cancel;
  int error,cleanup_error;
 } operation;
 unsigned prepare_stage;int32_t prepare_identifier;int prepare_error;
 unsigned challenge_stage;int challenge_error;
 unsigned initialized;
};
int ssx3_native_gameplay_course_input_legacy_pending(const struct ssx3_native_gameplay_state *g)
{
 const struct course_input *o=g?g->course_input:NULL;
 return o&&o->controller&&!o->controller->reader&&(o->controller->history.first||o->controller->view.controls==&o->controller->legacy);
}
int ssx3_native_gameplay_course_input_legacy_cancel(struct ssx3_native_gameplay_state *g,struct ssx3_course_input_controller *c)
{
 if(!c||c->reader||(!c->history.first&&c->view.controls!=&c->legacy))return 0;
 if(!g||!g->players||!g->course_input||g->course_input->controller!=c||g->course_input->manager!=g->players)return ESTALE;
 uint64_t count=0;
 for(struct literal_revision *r=c->history.first;r;r=r->next){
  if(count==UINT64_MAX-c->cancelled_revisions||count==UINT64_MAX-g->players->literal_inputs_cancelled)return EOVERFLOW;
  ++count;
 }
 while(c->history.first){struct literal_revision *r=c->history.first;c->history.first=r->next;free(r);}
 c->history.last=NULL;c->legacy_revision=0;c->view.controls=c->record;
 c->cancelled_revisions+=count;g->players->literal_inputs_cancelled+=count;
 return 0;
}
static int operation_begin(struct course_input *,unsigned,const void *);
static int stop_mode_owned(struct course_input *,const void *);
static int file_error(const struct ssx3_native_file_result *r)
{
 if(r->native_error)return r->native_error;
 switch(r->status){case SSX3_NATIVE_FILE_RESOURCE:return ENOMEM;
 case SSX3_NATIVE_FILE_UNSUPPORTED:return ENOTSUP;
 case SSX3_NATIVE_FILE_PRIORITY:return EAGAIN;
 case SSX3_NATIVE_FILE_INVALID:return EINVAL;
 default:return EIO;}
}
static int archive_job(struct course_input *o,struct ssx3_native_file_request *q)
{
 if(!ssx3_native_file_submit(o->files,q))return file_error(&q->result);
 int error=0,waited=ssx3_native_file_wait(o->files,q,&error);
 int retired=ssx3_native_file_retire(o->files,q);
 if(q->job==SSX3_NATIVE_FILE_MOUNT_BIGF&&q->result.provider)o->archive=q->result.provider;
 if(q->job==SSX3_NATIVE_FILE_UNMOUNT&&retired&&q->result.status==SSX3_NATIVE_FILE_OK)o->archive=NULL;
 if(!waited||!retired)return error?error:EIO;
 if(q->result.native_error||q->result.status==SSX3_NATIVE_FILE_RESOURCE||q->result.status==SSX3_NATIVE_FILE_UNSUPPORTED)
  return file_error(&q->result);
 /* 205320/2052F0 ignore completed Source mount/unmount game failures. */
 return 0;
}
struct course_input_bind_call {
 struct course_input *input;
 struct ssx3_native_game_action_owner *actions;
 struct ssx3_native_ui_controller *human_input;
 int error;
};
static void course_input_bind_on_source(void *context)
{
 struct course_input_bind_call *c=context;
 unsigned port=0;while(port<4&&c->actions->controller_slots[port]!=c->human_input)++port;
 if(port==4){c->error=ENODATA;return;}
 struct ssx3_native_ui_controller *binding=NULL;
 c->error=ssx3_native_game_actions_acquire_controller(c->actions,port,&binding);
 if(c->error)return;
 c->input->controller->actions=c->actions;
 c->input->controller->view=(struct ssx3_native_ui_controller){.actions=binding->actions,
  .controls=c->input->record,.device=binding->device};
}
int ssx3_native_gameplay_open_course_input(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->players||!g->players->constructed)return EINVAL;
 if(g->course_input)return EBUSY;
 struct ssx3_player_manager *m=g->players;
 if(m->populated_init.stage)return EBUSY;
 struct ssx3_player_human *h=m->owned_humans[0];
 if(!h||m->human_count<1||m->humans[0]!=&h->player||h->player.manager_owner!=m||!h->player.input||
    !h->player.input->actions||!h->player.input->controls)return ENODATA;
 if(!g->process||!g->process->frontend||!g->process->frontend->files)return ENODATA;
 struct ssx3_native_file_channel *files=g->process->frontend->files;
 int e=0;
 if(g->loading_prefix&&g->loading_prefix->worker_task){
  if(!ssx3_gameplay_prefix_is_worker(g))return EPERM;
 }else if(!ssx3_native_file_is_designated_actor(files))return EPERM;
 struct course_input *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 g->course_input=o;o->game=g;o->manager=m;o->human=h;o->files=files;
 o->actions=h->player.input->actions;o->source_controls=h->player.input->controls;o->selected=-1;o->pending_file=NULL;o->playback_capacity=40;o->snapshot_present=0;
 ssx3_replay_frame_initialize(&o->save_frame);
 o->record=malloc(sizeof *o->record);if(!o->record)return ENOMEM;
 ssx3_native_game_controls_init(o->record);
 o->controller=malloc(sizeof *o->controller);if(!o->controller)return ENOMEM;
 *o->controller=(struct ssx3_course_input_controller){.record=o->record,.references=1,.source_active=1,.revision=1};
 struct ssx3_native_game_action_owner *actions=g->process->frontend->actions;
 if(!actions)return ENODATA;
 struct course_input_bind_call bind={.input=o,.actions=actions,.human_input=h->player.input};
 int native=0;
 if(!ssx3_renderer_source_call(g->process->frontend->renderer,course_input_bind_on_source,&bind,&native))
  return native?native:EIO;
 if(bind.error)return bind.error;
 uint32_t size=0;struct ssx3_native_file_result result={0};
 int found=ssx3_native_file_path_info(files,NULL,"|data\\missions\\playback.big",&size,&result);
 if(found){struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
   .input.mount={"|data\\missions\\playback.big",""}};
  e=archive_job(o,&q);if(e)return e;
 }else if(result.native_error||result.status!=SSX3_NATIVE_FILE_NOT_FOUND)return file_error(&result);
 o->initialized=1;return 0;
}
static int playback_actor(struct ssx3_native_gameplay_state *g,struct course_input **out)
{
 if(!g||!g->constructed||!g->course_input)return EINVAL;
 struct course_input *o=g->course_input;
 if(!o->initialized||o->game!=g||o->manager!=g->players)return EBUSY;
 if(!ssx3_native_file_is_designated_actor(o->files))return EPERM;
 *out=o;return 0;
}
static void clear_reported_attempt(struct ssx3_native_gameplay_state *g)
{if(g&&g->course_input&&g->course_input->files&&ssx3_native_file_is_designated_actor(g->course_input->files))g->course_input->operation.reported=0;}
int ssx3_native_gameplay_course_input_restart_owned_continue(struct ssx3_native_gameplay_state *g,const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!retained||!out)return EINVAL;*retained=0;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!caller)return EINVAL;clear_reported_attempt(g);
 struct course_input *o=g->course_input;if(o&&o->operation.stage&&o->operation.owner==caller)*retained=1;
 int e=playback_actor(g,&o);if(e)return e;
 o->operation.reported=0;
 if(o->operation.stage&&o->operation.owner!=caller)return EBUSY;
 if(!o->operation.executing&&!o->operation.cancel_running)o->operation.pending=o->operation.runnable=0;
 e=stop_mode_owned(o,caller);
 if(o->operation.stage&&o->operation.owner==caller){*retained=1;out->pending=(o->operation.pending||o->operation.runnable)&&!o->operation.executing&&!o->operation.cancel_running&&!o->operation.error&&!o->operation.cleanup_error;
  if(!o->operation.error_is_cleanup)out->operation_error=o->operation.error;out->cleanup_error=o->operation.cleanup_error;}
 if(e)return e;
 o->snapshot_present=0;o->mode_70=0;
 if(o->current_frame)ssx3_course_input_stream_reset(o->current_frame);
 *retained=0;out->completed=1;return 0;
}
int ssx3_native_gameplay_course_input_restart(struct ssx3_native_gameplay_state *g)
{if(!g||!g->course_input)return EINVAL;int retained=0;struct ssx3_sound_cancel_outcome out={0};return ssx3_native_gameplay_course_input_restart_owned_continue(g,g->course_input,&retained,&out);}
int ssx3_native_gameplay_course_input_stop_recording(struct ssx3_native_gameplay_state *g)
{
 struct course_input *o=NULL;int e=playback_actor(g,&o);if(e)return e;
 o->snapshot_present=0;return 0;
}
static int playback_index(const struct course_input *o,int32_t identifier,int32_t *index)
{
 *index=-1;if(o->playback_count>o->playback_capacity)return ERANGE;
 if(o->playback_count&&!o->playback_files)return ENODATA;
 for(size_t i=0;i<o->playback_count;i++)if(o->playback_files[i].identifier==identifier){*index=(int32_t)i;break;}
 return 0;
}
int ssx3_native_gameplay_course_input_playback_pending(struct ssx3_native_gameplay_state *g,int *pending)
{
 if(!pending)return EINVAL;*pending=0;struct course_input *o=NULL;int e=playback_actor(g,&o);if(e)return e;
 *pending=o->pending_file!=NULL;return 0;
}
int ssx3_native_gameplay_course_input_playback_ready(struct ssx3_native_gameplay_state *g,int32_t identifier,int *ready)
{
 if(!ready)return EINVAL;*ready=0;struct course_input *o=NULL;int e=playback_actor(g,&o);if(e)return e;
 int32_t index=-1;e=playback_index(o,identifier,&index);if(e)return e;
 if(index>=0&&(o->playback_files[index].data||!o->pending_file))*ready=1;
 return 0;
}
int ssx3_native_gameplay_course_input_request_playback(struct ssx3_native_gameplay_state *g,int32_t identifier,int *accepted)
{
 if(!accepted)return EINVAL;*accepted=0;struct course_input *o=NULL;int e=playback_actor(g,&o);if(e)return e;
 int32_t index=-1;e=playback_index(o,identifier,&index);if(e||index<0)return e;
 if(o->playback_files[index].data){*accepted=1;return 0;}
 if(o->pending_file)return EBUSY;
 o->selected=index;
 char path[256];int n=snprintf(path,sizeof path,"|data\\missions\\%s_%08x.pb",o->section,(uint32_t)identifier);
 if(n<0||(size_t)n>=sizeof path)return EOVERFLOW;
 struct ssx3_native_file_result result={0};
 int ok=ssx3_native_async_file_start_allocated(&o->pending_file,o->files,path,&result);
 *accepted=o->pending_file!=NULL;
 if(!ok&&(!o->pending_file||result.native_error||result.status==SSX3_NATIVE_FILE_RESOURCE||result.status==SSX3_NATIVE_FILE_UNSUPPORTED))return file_error(&result);return 0;
}
static void file_retirement(struct course_input *o,const struct ssx3_native_async_file_retirement *out)
{
 if(!o->pending_error)o->pending_error=out->operation_error;
 if(!o->pending_cleanup_error)o->pending_cleanup_error=out->cleanup_error;
}
int ssx3_native_gameplay_course_input_publish_playback(struct ssx3_native_gameplay_state *g)
{
 struct course_input *o=NULL;int e=playback_actor(g,&o);if(e)return e;
 if(!o->pending_file)return o->pending_error?o->pending_error:o->pending_cleanup_error;
 if(o->pending_cancel_stage)return EBUSY;
 if(o->selected<0||(size_t)o->selected>=o->playback_count||!o->playback_files)return ENODATA;
 struct ssx3_native_file_result result={0};struct ssx3_native_async_file_retirement retired={0};
 if(!o->pending_joined){
  int ready=0;e=ssx3_native_async_file_poll(o->pending_file,&ready,&result);if(e){if(!o->pending_error)o->pending_error=e;return e;}if(!ready)return 0;
  size_t bytes=0;e=ssx3_native_async_file_retire_continue(o->pending_file,&bytes,&result,&retired);file_retirement(o,&retired);
  if(!retired.completed)return e?e:EBUSY;
  if(result.status==SSX3_NATIVE_FILE_OK&&!o->pending_error&&!o->pending_cleanup_error){
   if(!ssx3_native_async_file_take_buffer(o->pending_file,&o->pending_bytes,&o->pending_size))return EBUSY;
  }
  o->pending_joined=1;
 }
 if(!o->pending_published){
  if(o->pending_bytes&&o->pending_size){
   if(o->pending_size>INT32_MAX)return EOVERFLOW;
   o->playback_files[o->selected].data=o->pending_bytes;o->playback_files[o->selected].size=(uint32_t)o->pending_size;
   o->pending_bytes=NULL;
  }
  free(o->pending_bytes);o->pending_bytes=NULL;o->pending_size=0;o->pending_published=1;
 }
 retired=(struct ssx3_native_async_file_retirement){0};e=ssx3_native_async_file_close_continue(&o->pending_file,&result,&retired);file_retirement(o,&retired);
 if(!retired.completed)return e?e:EBUSY;
 o->pending_joined=o->pending_published=0;return o->pending_error?o->pending_error:o->pending_cleanup_error;
}
static int cancel_playback(struct course_input *o)
{
 if(o->pending_file){
  struct ssx3_native_async_file_retirement retired={0};int e=0;
  if(!o->pending_cancel_stage){int32_t result=-1;
   e=ssx3_native_async_file_stop_continue(o->pending_file,&result,&retired);file_retirement(o,&retired);
   if(!retired.completed)return e?e:EBUSY;o->pending_cancel_stage=1;}
  size_t bytes=0;struct ssx3_native_file_result result={0};
  if(o->pending_cancel_stage==1){retired=(struct ssx3_native_async_file_retirement){0};
   e=ssx3_native_async_file_retire_continue(o->pending_file,&bytes,&result,&retired);file_retirement(o,&retired);
   if(!retired.completed)return e?e:EBUSY;o->pending_cancel_stage=2;}
  retired=(struct ssx3_native_async_file_retirement){0};e=ssx3_native_async_file_close_continue(&o->pending_file,&result,&retired);file_retirement(o,&retired);
  if(!retired.completed)return e?e:EBUSY;
 }
 free(o->pending_bytes);o->pending_bytes=NULL;o->pending_size=0;o->pending_joined=o->pending_published=o->pending_cancel_stage=0;
 return 0;
}
static int reset_body(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->course_input)return EINVAL;
 struct course_input *o=g->course_input;
 if(!o->initialized||o->operation.stage)return EBUSY;
 int error=ssx3_native_gameplay_course_input_legacy_cancel(g,o->controller);if(error)return error;
 error=cancel_playback(o);if(error)return error;
 if(o->playback_files){for(size_t i=0;i<o->playback_count;i++)free(o->playback_files[i].data);free(o->playback_files);o->playback_files=NULL;}
 o->playback_count=0;int closed=ssx3_replay_frame_close(&o->save_frame);if(closed)return closed;o->snapshot_present=0;
 free(o->current_frame);o->current_frame=NULL;o->challenge_stage=0;o->challenge_error=0;
 o->mode_70=0;o->prepare_stage=0;o->prepare_error=0;return 0;
}
int ssx3_native_gameplay_course_input_reset_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!g->course_input)return EINVAL;
 struct course_input *o=g->course_input;int e=reset_body(g);
 out->operation_error=o->pending_error;out->cleanup_error=o->pending_cleanup_error;
 out->completed=!ssx3_native_gameplay_course_input_legacy_pending(g)&&!o->pending_file&&!o->current_frame&&!o->save_frame.payload&&!o->playback_files&&!o->operation.stage;
 if(out->completed){o->pending_error=o->pending_cleanup_error=0;return out->cleanup_error;}
 return e?e:EBUSY;
}
int ssx3_native_gameplay_course_input_reset(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_gameplay_course_input_reset_continue(g,&out);
 return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):e;
}
int ssx3_native_gameplay_course_input_prepare_challenge(struct ssx3_native_gameplay_state *g,const char *section)
{
 if(!g||!g->course_input||!section||!g->process||!g->process->frontend)return EINVAL;
 struct course_input *o=g->course_input;if(!o->initialized)return EBUSY;if(o->challenge_error)return o->challenge_error;
 size_t n=0;while(n<sizeof o->section&&section[n])++n;if(n==sizeof o->section)return ERANGE;int e=0;
 if(!o->challenge_stage){memcpy(o->section,section,n+1);o->selected=-1;o->pending_file=NULL;
  e=ssx3_replay_frame_allocate(&o->save_frame,0x14000u);if(e)goto fail;o->challenge_stage=1;}
 if(o->challenge_stage==1){o->current_frame=malloc(sizeof *o->current_frame);if(!o->current_frame){e=ENOMEM;goto fail;}
  ssx3_course_input_stream_reset(o->current_frame);o->challenge_stage=2;}
 if(o->challenge_stage==2){o->playback_files=calloc(o->playback_capacity,sizeof *o->playback_files);
  if(!o->playback_files){e=ENOMEM;goto fail;}
  for(size_t i=0;i<o->playback_capacity;i++)o->playback_files[i].identifier=-1;o->challenge_stage=3;}
 if(o->challenge_stage==3){struct ssx3_game_services_owner *services=g->process->frontend->services;int present=0;
  if(!services){e=ENODATA;goto fail;}e=ssx3_game_services_kind_access(services,10,&present);if(e||!present){if(!e)e=ENODATA;goto fail;}
  struct ssx3_character_process *c=NULL;struct ssx3_game_services_data *data=NULL;
  e=ssx3_game_services_player_state_borrow_marshaled(services,&c,&data);if(e)goto fail;
  int32_t course;memcpy(&course,&c->active_selections[16],4);if(course<0||course>=23){e=ERANGE;goto fail;}
  const struct ssx3_frontend_map_catalog *catalog=&g->process->game_mode.map_catalog;
  for(unsigned i=0;i<88;i++)if(catalog->descriptor_courses[i]==course){
   if(o->playback_count>=o->playback_capacity){e=EOVERFLOW;goto fail;}
   o->playback_files[o->playback_count++].identifier=catalog->descriptor_ids[i];
  }
  o->challenge_stage=4;
 }
 return 0;
fail:o->challenge_error=e;return e;
}
int ssx3_native_gameplay_course_input_mode(const struct ssx3_native_gameplay_state *g,int32_t *mode)
{
 if(!g||!mode||!g->course_input)return ENODATA;
 const struct course_input *o=g->course_input;
 if(!o->initialized||o->game!=g||o->manager!=g->players)return EBUSY;
 *mode=o->mode_70;return 0;
}
int ssx3_native_gameplay_course_input_frame(struct ssx3_native_gameplay_state *g,int *blocked)
{
 if(!blocked)return EINVAL;*blocked=0;struct course_input *o=NULL;int e=playback_actor(g,&o);if(e)return e;
 struct ssx3_course_input_controller *controller=o->controller;
 if(!controller->reader&&controller->history.first){
  if(o->mode_70!=1||!controller->source_active||!o->manager->mission_count||!o->manager->mission_riders[0]||
     o->manager->mission_riders[0]->controller_loan!=controller)return ESTALE;
  controller->legacy=controller->history.first->controls;controller->legacy_revision=controller->history.first->revision;
  controller->view.controls=&controller->legacy;return 0;
 }
 if(controller->view.controls==&controller->legacy)controller->view.controls=controller->record;
 int advances=o->mode_70==1||o->mode_70==3;
 if(advances&&o->controller->revision==UINT64_MAX)return EOVERFLOW;
 if(advances&&o->controller->reader){
  if(o->mode_70==3)return ENOTSUP;
  if(!g->schedule.active||!g->schedule.row_active)return EBUSY;
  if(g->schedule.input_end<o->controller->history.last_end)return ERANGE;
 }
 struct literal_revision *pending=NULL;
 int defer=g->update_frame.handoff_generation&&!controller->reader&&o->mode_70==1&&o->manager->mission_count;
 if(defer&&(!controller->source_active||!o->manager->mission_riders[0]||o->manager->mission_riders[0]->controller_loan!=controller))return ESTALE;
 if(advances&&(o->controller->reader||defer)){pending=malloc(sizeof *pending);if(!pending)return ENOMEM;}
 e=ssx3_course_input_stream_frame(o->current_frame,o->mode_70,o->source_controls,o->record,blocked);
 if(!e&&advances&&!*blocked){struct ssx3_course_input_controller *c=o->controller;++c->revision;
  if(c->reader||defer){*pending=(struct literal_revision){.revision=c->revision,.end=defer?g->update_frame.handoff_end:g->schedule.input_end,.controls=*c->record};
   literal_append(&c->history,pending);pending=NULL;
   if(defer){c->legacy=*c->record;c->legacy_revision=c->revision;c->view.controls=&c->legacy;}
   else c->history.last_end=g->schedule.input_end;
  }
 }free(pending);return e;
}
int ssx3_native_gameplay_course_input_select_playback(struct ssx3_native_gameplay_state *g,int32_t identifier,int *loaded)
{
 if(!loaded)return EINVAL;*loaded=0;struct course_input *o=NULL;int e=playback_actor(g,&o);if(e)return e;
 if(o->mode_70||o->pending_error||o->pending_cleanup_error)return o->pending_error?o->pending_error:o->pending_cleanup_error?o->pending_cleanup_error:EBUSY;if(!o->current_frame)return ENODATA;
 int32_t index=-1;e=playback_index(o,identifier,&index);if(e)return e;
 if(index<0)return 0;
 if(!o->playback_files[index].data){ssx3_course_input_stream_reset(o->current_frame);return 0;}
 e=ssx3_course_input_stream_decode(o->current_frame,o->playback_files[index].data,o->playback_files[index].size);
 if(e)return e;*loaded=o->current_frame->used!=0;return 0;
}
int ssx3_native_gameplay_course_input_prepare_playback(struct ssx3_native_gameplay_state *g,int32_t identifier,int *done,int *loaded)
{
 if(!done||!loaded)return EINVAL;*done=*loaded=0;clear_reported_attempt(g);struct course_input *o=NULL;int e=playback_actor(g,&o);if(e)return e;
 o->operation.reported=0;
 if(o->prepare_error)return o->prepare_error;if(o->mode_70||(o->operation.stage&&(o->operation.kind!=5||o->operation.owner!=o)))return EBUSY;
 if(o->prepare_stage&&o->prepare_identifier!=identifier)return EBUSY;
 if(!o->prepare_stage){int32_t index=-1;e=playback_index(o,identifier,&index);if(e)return e;
  if(index<0){*done=1;return 0;}
  if(!o->playback_files[index].data&&o->pending_file)return EBUSY;
  e=operation_begin(o,5,o);if(e)return e;
  int had_file=o->pending_file!=NULL;
  int accepted=0;e=ssx3_native_gameplay_course_input_request_playback(g,identifier,&accepted);
  if(!had_file&&o->pending_file)o->operation.file_owned=1;
  if(e){o->prepare_error=o->operation.error=e;return e;}if(!accepted){e=ssx3_replay_restore_scope_end(&o->operation.scope);if(e)return e;memset(&o->operation,0,sizeof o->operation);*done=1;return 0;}
  o->prepare_identifier=identifier;o->prepare_stage=1;
 }
 if(o->prepare_stage==1){int ready=0;e=ssx3_native_gameplay_course_input_playback_ready(g,identifier,&ready);if(e)return e;
  if(!ready){e=ssx3_native_gameplay_course_input_publish_playback(g);if(e){
    o->prepare_error=o->operation.error=e;return e;}
   e=ssx3_native_gameplay_course_input_playback_ready(g,identifier,&ready);if(e)return e;
   if(!ready){struct ssx3_native_file_result result={0};int waiting=0,completed=0;
    if(!o->pending_file){o->prepare_error=o->operation.error=ENODATA;return ENODATA;}
    e=ssx3_native_async_file_poll_progress(o->pending_file,&completed,&waiting,&result);
    if(e){o->prepare_error=o->operation.error=e;return e;}
    if(completed){o->operation.reported=1;return 0;}
    if(waiting){o->operation.reported=1;return 0;}
    o->prepare_error=o->operation.error=EBUSY;return EBUSY;}}
  o->prepare_stage=2;}
 e=ssx3_native_gameplay_course_input_select_playback(g,identifier,loaded);if(e){o->prepare_error=o->operation.error=e;return e;}
 e=ssx3_replay_restore_scope_end(&o->operation.scope);if(e)return e;memset(&o->operation,0,sizeof o->operation);
 o->prepare_stage=0;*done=1;return 0;
}
int ssx3_native_gameplay_course_input_ready(const struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->course_input)return 0;
 const struct course_input *o=g->course_input;
 return o->initialized&&o->game==g&&o->manager==g->players&&o->record&&o->controller&&o->controller->source_active&&
  (o->controller->view.controls==o->record||(!o->controller->reader&&o->controller->view.controls==&o->controller->legacy))&&o->controller->view.actions==o->actions&&o->human&&o->files&&o->actions;
}
/*127E0 retains the genuine CourseInput controller through Mission retirement. */
int ssx3_native_gameplay_course_input_acquire_controller(struct ssx3_native_gameplay_state *g,
 struct ssx3_course_input_controller **loan,struct ssx3_native_ui_controller **out)
{
 if(!loan||*loan||!out)return EINVAL;*out=NULL;
 if(!ssx3_native_gameplay_course_input_ready(g))return ENODATA;
 struct course_input *o=g->course_input;
 if(o->controller->references==UINT_MAX)return EOVERFLOW;
 ++o->controller->references;*loan=o->controller;*out=&o->controller->view;return 0;
}
int ssx3_native_gameplay_course_input_controller_live(const struct ssx3_course_input_controller *c)
{return c&&c->references&&c->source_active;}
int ssx3_native_gameplay_course_input_snapshot(struct ssx3_native_gameplay_state *g,const struct ssx3_course_input_controller *c,
 const struct ssx3_native_ui_controller *binding,struct ssx3_native_game_controls *out,uint64_t *revision)
{
 if(!g||!g->process||!out||!revision||!binding)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(!ssx3_native_gameplay_course_input_ready(g))return ECANCELED;
 const struct course_input *o=g->course_input;
 if(c!=o->controller||binding!=&c->view||!c->references||!c->source_active||!c->revision||
    c->view.controls!=c->record||c->view.actions!=o->actions||c->view.source||c->record->count<0||c->record->count>24)return ESTALE;
 *out=*c->record;*revision=c->revision;return 0;
}
int ssx3_native_gameplay_course_input_literal_begin(struct ssx3_native_gameplay_state *g,struct ssx3_course_input_controller *c,
 const struct ssx3_native_ui_controller *binding,const void *reader,uint64_t cutoff,struct ssx3_native_game_controls *out,uint64_t *revision)
{
 if(!reader)return EINVAL;struct ssx3_native_game_controls current;uint64_t produced=0;
 int e=ssx3_native_gameplay_course_input_snapshot(g,c,binding,&current,&produced);if(e)return e;
 if(!c->reader){
  if(c->history.read_revision!=c->revision)return EAGAIN;
  if(c->references==UINT_MAX)return EOVERFLOW;
  if(c->history.first||c->history.last||c->legacy_revision)return EBUSY;
  ++c->references;c->reader=reader;c->history.held=current;c->history.last_end=cutoff;
 }
 if(c->reader!=reader||c->history.loan_revision)return EBUSY;
 literal_claim(&c->history,cutoff,out,revision);return 0;
}
int ssx3_native_gameplay_course_input_literal_read(struct ssx3_course_input_controller *c,const void *reader,uint64_t revision)
{
 if(!c||!c->references||!c->source_active)return ECANCELED;
 if(!reader){
  if(c->reader)return EBUSY;
  if(c->view.controls!=&c->legacy){if(c->history.first)return EBUSY;c->history.read_revision=c->revision;return 0;}
  if(!c->legacy_revision)return 0;
  if(!c->history.first||c->history.first->revision!=c->legacy_revision)return ESTALE;
  revision=c->legacy_revision;c->legacy_revision=0;
  for(unsigned i=0;i<24;i++)c->legacy.controls[i].pressed=c->legacy.controls[i].released=c->legacy.controls[i].repeat=0;
 }else if(c->reader!=reader||c->history.loan_revision!=revision)return ESTALE;
 literal_read(&c->history,revision);return 0;
}
int ssx3_native_gameplay_course_input_literal_release(struct ssx3_course_input_controller *c,const void *reader,uint64_t revision)
{
 if(!c||c->reader!=reader||c->history.loan_revision!=revision)return ESTALE;
 c->history.loan_revision=0;return 0;
}
int ssx3_native_gameplay_course_input_literal_transfer(struct ssx3_native_gameplay_state *g,struct ssx3_course_input_controller **slot,const void *reader,int commit)
{
 if(!g||!slot||!*slot||!reader)return EINVAL;
 struct ssx3_course_input_controller *c=*slot;
 if(c->reader!=reader||!g->course_input||g->course_input->controller!=c)return ESTALE;
 if(!c->source_active)return ECANCELED;
 if(c->history.loan_revision||c->legacy_revision||c->references<2)return EBUSY;
 if(c->history.first){
  if(!g->players||g->course_input->manager!=g->players||g->course_input->mode_70!=1||c->references<3||
     g->players->mission_count!=1||!g->players->mission_riders[0]||g->players->mission_riders[0]->controller_loan!=c)return ESTALE;
  if(!c->history.last||c->history.last->revision!=c->revision||c->history.first->revision<=c->history.read_revision||c->history.last->end>g->schedule.input_end)return ESTALE;
 }else if(c->history.last)return ESTALE;
 if(!commit)return 0;
 c->reader=NULL;
 if(c->history.first){c->legacy=c->history.first->controls;c->legacy_revision=c->history.first->revision;c->view.controls=&c->legacy;}
 return ssx3_native_gameplay_course_input_release_controller(slot);
}
int ssx3_native_gameplay_course_input_literal_cancel(struct ssx3_course_input_controller **loan,const void *reader,uint64_t *cancelled)
{
 if(!cancelled)return EINVAL;*cancelled=0;
 if(!loan||!*loan||!reader)return EINVAL;struct ssx3_course_input_controller *c=*loan;
 if(c->reader!=reader||c->history.loan_revision)return EBUSY;
 struct literal_revision *first=c->history.first,*last=c->history.last;uint64_t count=0;
 for(struct literal_revision *r=first;r;r=r->next){if(count==UINT64_MAX-c->cancelled_revisions)return EOVERFLOW;++count;}
 c->reader=NULL;c->history.first=c->history.last=NULL;c->cancelled_revisions+=count;
 int e=ssx3_native_gameplay_course_input_release_controller(loan);
 if(e){c->reader=reader;c->history.first=first;c->history.last=last;c->cancelled_revisions-=count;return e;}
 while(first){struct literal_revision *next=first->next;free(first);first=next;}*cancelled=count;return 0;
}
int ssx3_native_gameplay_course_input_release_controller(struct ssx3_course_input_controller **loan)
{
 if(!loan)return EINVAL;if(!*loan)return 0;
 struct ssx3_course_input_controller *c=*loan;if(!c->references)return EINVAL;
 if(c->references==1){
  if(c->history.first||c->history.last||c->reader||c->history.loan_revision)return EBUSY;
  if(c->actions){int e=ssx3_native_game_actions_release_controller(c->actions);if(e)return e;}
  free(c->record);free(c);
 }else --c->references;
 *loan=NULL;return 0;
}
int ssx3_native_gameplay_close_course_input_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(g&&g->simulation_frame.stage)return EBUSY;
 if(!g||!g->constructed)return EINVAL;if(!g->course_input){out->completed=1;return 0;}
 if(g->ui_frame.stage||g->message_sound.stage)return EBUSY;
 /* A bounded CCCB4 FX owner has no roster children or course-input loan. */
 if(g->roster&&g->roster->course&&!g->roster->closing)return EBUSY;
 if((g->state_two.active||g->state_three.stage||g->state_three_update.stage||g->state_service.state_four_stage)||
    (g->players&&(g->players->state3_preframe.stage||g->players->state3_input.stage||g->players->state3_control.stage||g->players->state3_animation.stage||g->players->state3_pose_frame.stage||g->players->state3_course_progress.stage||g->players->state3_effect_frame.stage||g->players->state3_post_effects.stage||g->players->state3_wake_frame.stage||g->players->state3_spark_frame.stage||g->players->mission_construct.stage||g->players->frame.active||g->players->state3_physics_effects.active||g->players->state3_through_physics_effects.stage))||g->course_phase.script)return EBUSY;
 struct course_input *o=g->course_input;
 out->operation_error=o->pending_error;out->cleanup_error=o->pending_cleanup_error;
 int cancellation=cancel_playback(o);if(cancellation)return cancellation;
 if(o->archive){struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={o->archive}};
  int e=archive_job(o,&q);if(e)return e;if(o->archive)return EBUSY;}
 if(o->initialized){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_gameplay_course_input_reset_continue(g,&child);
  if(!out->operation_error)out->operation_error=child.operation_error;if(!out->cleanup_error)out->cleanup_error=child.cleanup_error;
  if(!child.completed)return e?e:EBUSY;}
 if(o->controller){
  o->controller->source_active=0;
  int e=ssx3_native_gameplay_course_input_release_controller(&o->controller);if(e)return e;
 }else free(o->record);
 o->record=NULL;
 free(o);g->course_input=NULL;out->completed=1;return out->cleanup_error;
}
int ssx3_native_gameplay_close_course_input(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_gameplay_close_course_input_continue(g,&out);
 return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):e;
}

static int course_input_cancel_scope(void *context,struct ssx3_sound_cancel_outcome *out)
{struct ssx3_native_gameplay_state *g=context;return ssx3_native_gameplay_course_input_abort_owned_continue(g,g&&g->course_input?g->course_input->operation.owner:NULL,out);}
int ssx3_native_gameplay_course_input_operation_active(const struct ssx3_native_gameplay_state *g)
{return g&&g->course_input&&g->course_input->operation.stage;}
int ssx3_native_gameplay_course_input_operation_pending(const struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->course_input)return 0;const struct course_input *o=g->course_input;
 if(!o->files||!ssx3_native_file_is_designated_actor(o->files))return 0;
 return o->operation.stage&&!o->operation.error&&!o->operation.cancelling&&o->operation.reported;
}
int ssx3_native_gameplay_course_input_owns_operation(const struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->course_input||!g->process||!g->process->callbacks)return 0;
 const struct course_input *o=g->course_input;
 struct ssx3_native_actor *actor=g->process->callbacks->actor;
 return o->operation.stage&&o->operation.executing&&ssx3_replay_restore_scope_current(g)&&
  g->replay_restore_scope==&o->operation.scope&&
  (o->operation.cancel_running||o->operation.scoped_running||
   (g->replay_frame_operation?ssx3_native_actor_operation_current(actor,g->replay_frame_operation):
    g->replay_update_operation?ssx3_native_actor_operation_current(actor,g->replay_update_operation):1));
}
int ssx3_native_gameplay_course_input_is_restart_child(const struct ssx3_native_gameplay_state *g,const void *owner)
{
 if(!g||!g->course_input||owner!=g->course_input)return 0;
 return g->course_restart.running&&g->course_restart.owner&&!g->course_restart.stage&&
  g->course_input->operation.owner==&g->course_restart;
}
static int operation_begin(struct course_input *o,unsigned kind,const void *caller)
{
 if(!caller)return EINVAL;
 if(o->operation.stage)return !o->operation.executing&&o->operation.owner==caller&&o->operation.kind==kind&&
  (ssx3_replay_restore_scope_current(o->game)||o->game->replay_restore_scope==&o->operation.scope)?0:EBUSY;
 if(kind!=5&&o->pending_file)return EBUSY;
 if(o->game->replay&&(o->game->replay->timeline||o->game->replay->seek||o->game->replay->saved_restore||
    o->game->replay->recording_pending||o->game->replay->recording_frame_error||o->game->replay->file_capture))return EBUSY;
 if(!o->game->replay||!o->game->replay->constructed||!o->game->views||!o->game->views->owned_views[0]||
    !o->game->process->frontend->services||!o->game->process->frontend->audio||!o->game->process->frontend->audio->owner)return ENODATA;
 o->operation.owner=caller;int e=ssx3_replay_restore_scope_begin(&o->operation.scope,o->game,o);if(e){o->operation.owner=NULL;return e;}
 o->operation.kind=kind;o->operation.stage=1;
 e=ssx3_replay_restore_scope_set_cancel(&o->operation.scope,course_input_cancel_scope,o->game);
 if(e){int released=ssx3_replay_restore_scope_end(&o->operation.scope);if(!released)memset(&o->operation,0,sizeof o->operation);
  else {o->operation.error=e;o->operation.cleanup_error=released;}return released?released:e;}
 return 0;
}
static int operation_fail(struct course_input *o,int e)
{if(!o->operation.error)o->operation.error=e?e:EIO;return o->operation.error;}
static int snapshot_save(struct course_input *o)
{
 if(o->snapshot_present)return 0;
 if(!o->save_frame.payload)return ENODATA;
 int e=ssx3_replay_frame_reset_metadata(&o->save_frame);if(e)return e;
 o->save_frame.flags=1;e=ssx3_replay_snapshot_write(o->game,&o->save_frame);if(e)return e;
 o->snapshot_present=1;return 0;
}
static int snapshot_restore(struct course_input *o,int *done)
{
 *done=0;if(!o->snapshot_present){*done=1;return 0;}
 return ssx3_replay_restore_continue_scoped(&o->operation.restore,o->game,&o->save_frame,
  o->game->process->frontend->renderer,o->game->process->frontend->audio->owner,&o->operation.scope,done);
}
static int mission_rebuild(struct course_input *o)
{
 struct ssx3_player_manager *m=o->manager;struct ssx3_native_gameplay_state *g=o->game;int e=0;
 if(o->operation.stage==1){
  if(m->mission_count){
   struct ssx3_player *mission=ssx3_player_mission_player(m->mission_riders[0]);if(!mission)return operation_fail(o,ENODATA);
   for(unsigned i=0;i<g->views->camera_count;i++){
    struct ssx3_game_view *v=g->views->owned_views[i];
    if(v&&v->chase.calculation.target.player==mission){unsigned stage=0;
     e=ssx3_game_view_retarget(v,&o->human->player,0,&stage);if(e)return operation_fail(o,e);}
   }
  }
  struct ssx3_sound_cancel_outcome out={0};int retained=0;
  e=ssx3_player_manager_retire_mission_owned_continue(m,&o->operation,&retained,&out);
  o->operation.mission_retire_owned=(unsigned)retained;
  if(out.cleanup_error&&!o->operation.cleanup_error)o->operation.cleanup_error=out.cleanup_error;
  if(out.operation_error||out.cleanup_error){o->operation.error_is_cleanup=!out.operation_error;return operation_fail(o,out.operation_error?out.operation_error:out.cleanup_error);}
  if(!out.completed){if(out.pending){o->operation.pending=1;return e?e:EBUSY;}return operation_fail(o,e?e:EBUSY);}o->operation.stage=2;
 }
 if(o->operation.stage==2){int retained=0,runnable=0;struct ssx3_sound_cancel_outcome out={0};
  e=ssx3_player_manager_construct_mission_owned_progress(m,g->process->frontend->services,&o->operation,&retained,&runnable,&out);
  o->operation.mission_construct_owned=(unsigned)retained;
  if(retained&&m->mission_construct.cleanup_error&&!o->operation.cleanup_error)o->operation.cleanup_error=m->mission_construct.cleanup_error;
  if(out.operation_error||out.cleanup_error){o->operation.error_is_cleanup=!out.operation_error;return operation_fail(o,out.operation_error?out.operation_error:out.cleanup_error);}
  if(!out.completed){if(out.pending||runnable){o->operation.pending=out.pending;o->operation.runnable=(unsigned)runnable;return e?e:EBUSY;}
   return operation_fail(o,retained&&m->mission_construct.error?m->mission_construct.error:e?e:EBUSY);}
  if(e)return operation_fail(o,e);o->operation.created=1;o->operation.stage=3;}
 if(o->operation.stage==3){struct ssx3_sound_cancel_outcome out={0};int retained=0;
  e=ssx3_player_manager_reset_for_course_owned_continue(m,g->process->frontend->services,0,&o->operation,&retained,&out);
  o->operation.course_reset_owned=(unsigned)retained;
  if(out.cleanup_error&&!o->operation.cleanup_error)o->operation.cleanup_error=out.cleanup_error;
  if(out.operation_error||out.cleanup_error){o->operation.error_is_cleanup=!out.operation_error;return operation_fail(o,out.operation_error?out.operation_error:out.cleanup_error);}
  if(!out.completed){if(out.pending){o->operation.pending=1;return e?e:EBUSY;}return operation_fail(o,e?e:EBUSY);}
  if(e)return operation_fail(o,e);
  o->operation.stage=4;}
 return 0;
}
static int operation_continue(struct course_input *o,int *done)
{
 *done=0;if(o->operation.cancelling)return EBUSY;if(o->operation.error)return o->operation.error;
 o->operation.pending=o->operation.runnable=0;
 unsigned kind=o->operation.kind;int e=0;
 if(kind==1||kind==2){e=mission_rebuild(o);if(e)return e;}
 else if(o->operation.stage==1)o->operation.stage=4;
 if(o->operation.stage==4){
  if(kind==1){o->operation.replay_previous=o->game->replay->state;
   o->game->replay->recording_previous_state=o->operation.replay_previous;o->game->replay->state=14;o->operation.replay_changed=1;}
  else if(kind==2){o->operation.replay_previous=o->game->replay->state;
   o->game->replay->state=o->game->replay->recording_previous_state;o->operation.replay_changed=1;}
  o->operation.stage=5;
 }
 if(o->operation.stage==5){
  if(kind==1||kind==3){e=snapshot_save(o);if(e)return operation_fail(o,e);}
  else {int ready=0;e=snapshot_restore(o,&ready);
   if(e){if(ssx3_replay_restore_pending(&o->operation.restore)){o->operation.pending=1;return e;}return operation_fail(o,e);}
   if(!ready)return operation_fail(o,EIO);}
  o->operation.stage=6;
 }
 if(o->operation.stage==6){
  if(kind==1){o->current_frame->cursor=0;o->game->process->gameplay_random=o->current_frame->random;
   o->manager->tick=o->current_frame->tick;o->mode_70=1;}
  else if(kind==3){o->current_frame->cursor=0;o->mode_70=2;}
  else o->mode_70=0;
  o->operation.stage=7;
 }
 if(o->operation.stage==7){
  if(kind==1||kind==2){struct ssx3_player *target=kind==1?ssx3_player_mission_player(o->manager->mission_riders[0]):&o->human->player;
   if(!target)return operation_fail(o,ENODATA);
   e=ssx3_game_view_retarget(o->game->views->owned_views[0],target,1,&o->operation.camera_stage);if(e)return operation_fail(o,e);}
  o->operation.stage=8;
 }
 if(o->operation.stage==8){e=ssx3_replay_restore_scope_end(&o->operation.scope);if(e)return operation_fail(o,e);
  memset(&o->operation,0,sizeof o->operation);*done=1;return 0;}
 return operation_fail(o,EINVAL);
}
struct course_input_scoped_continue {struct course_input *input;int done,error;};
static void course_input_continue_scoped(void *context)
{
 struct course_input_scoped_continue *c=context;
 c->input->operation.scoped_running=1;
 c->input->operation.executing=1;
 c->error=operation_continue(c->input,&c->done);
 c->input->operation.executing=0;
 c->input->operation.scoped_running=0;
}
static int run_operation_continue(struct course_input *o,int *done)
{
 if(o->game->replay_restore_scope==&o->operation.scope&&!ssx3_replay_restore_scope_current(o->game)){
  struct course_input_scoped_continue call={.input=o};int scope_error=0;
  if(!ssx3_replay_restore_scope_call(&o->operation.scope,course_input_continue_scoped,&call,&scope_error))return scope_error?scope_error:EIO;
  *done=call.done;return call.error;
 }
 o->operation.executing=1;int e=operation_continue(o,done);o->operation.executing=0;return e;
}
int ssx3_native_gameplay_course_input_start_mode(struct ssx3_native_gameplay_state *g,int32_t mode,int *done)
{
 if(!done)return EINVAL;*done=0;clear_reported_attempt(g);if(mode!=1&&mode!=2)return EINVAL;
 struct course_input *o=NULL;int e=playback_actor(g,&o);if(e)return e;
 o->operation.reported=0;
 if(!o->operation.stage){if(o->mode_70){*done=1;return 0;}if(!o->current_frame)return ENODATA;
  if(mode==1&&!o->current_frame->used){*done=1;return 0;}}
 e=operation_begin(o,mode==1?1:3,o);if(e)return e;
 e=run_operation_continue(o,done);
 o->operation.reported=(o->operation.pending||o->operation.runnable)&&!o->operation.error&&!o->operation.cancelling;return e;
}
static int stop_mode_owned(struct course_input *o,const void *caller)
{
 int e=0;
 unsigned kind=o->mode_70==1?2:o->mode_70==2?4:0;
 if(!kind&&!o->operation.stage)return 0;
 if(o->operation.stage)kind=o->operation.kind;
 if(kind!=2&&kind!=4)return EBUSY;
 e=operation_begin(o,kind,caller);if(e)return e;int done=0;
 e=run_operation_continue(o,&done);return e?e:done?0:EBUSY;
}
int ssx3_native_gameplay_course_input_stop_mode(struct ssx3_native_gameplay_state *g)
{clear_reported_attempt(g);struct course_input *o=NULL;int e=playback_actor(g,&o);if(e)return e;o->operation.reported=0;
 int admissible=!o->operation.stage||(o->operation.owner==o&&(o->operation.kind==2||o->operation.kind==4)&&
  !o->operation.executing&&!o->operation.cancelling&&ssx3_replay_restore_scope_current(g));
 e=stop_mode_owned(o,o);o->operation.reported=admissible&&(o->operation.pending||o->operation.runnable)&&!o->operation.error&&!o->operation.cancelling;return e;}
static void join_cancel(struct ssx3_sound_cancel_outcome *out,const struct ssx3_sound_cancel_outcome *child)
{
 if(!out->operation_error)out->operation_error=child->operation_error;
 if(!out->cleanup_error)out->cleanup_error=child->cleanup_error;
}
int ssx3_native_gameplay_course_input_abort_owned_continue(struct ssx3_native_gameplay_state *g,const void *caller,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!g||!caller)return EINVAL;if(!g->course_input||!g->course_input->operation.stage||g->course_input->operation.owner!=caller){out->completed=1;return 0;}
 struct course_input *o=NULL;int e=playback_actor(g,&o);if(e)return e;
 if(!o->operation.stage){out->completed=1;return 0;}
 *out=o->operation.cancel;
 if(o->operation.cancel_running||o->operation.executing)return EBUSY;
 if(!ssx3_replay_restore_scope_current(g)){
  if(g->replay_restore_scope==&o->operation.scope)return ssx3_replay_restore_scope_cancel_continue(&o->operation.scope,out);
  return EBUSY;
 }
 o->operation.cancel_running=1;o->operation.cancelling=1;o->operation.executing=1;
 if(!o->operation.cancel.operation_error&&!o->operation.error_is_cleanup)o->operation.cancel.operation_error=o->operation.error;
 if(!o->operation.cancel.cleanup_error)o->operation.cancel.cleanup_error=o->operation.cleanup_error;
 struct ssx3_sound_cancel_outcome child={0};unsigned child_pending=0;
 if(o->operation.restore.stage){e=ssx3_replay_restore_abort_continue(&o->operation.restore,&child);join_cancel(&o->operation.cancel,&child);if(!child.completed){child_pending=child.pending;goto pending;}}
 if(o->operation.course_reset_owned){child=(struct ssx3_sound_cancel_outcome){0};
  e=ssx3_player_manager_cancel_course_reset_owned_continue(o->manager,&o->operation,&child);join_cancel(&o->operation.cancel,&child);if(!child.completed){child_pending=child.pending;goto pending;}
  o->operation.course_reset_owned=0;}
 if(o->operation.mission_construct_owned){child=(struct ssx3_sound_cancel_outcome){0};
  e=ssx3_player_manager_construct_mission_abort_owned_continue(o->manager,&o->operation,&child);join_cancel(&o->operation.cancel,&child);if(!child.completed){child_pending=child.pending;goto pending;}
  o->operation.mission_construct_owned=0;}
 if(o->operation.created||o->operation.mission_retire_owned){
  for(unsigned i=0;i<g->views->camera_count;i++){struct ssx3_game_view *v=g->views->owned_views[i];if(v){unsigned stage=0;e=ssx3_game_view_retarget(v,&o->human->player,0,&stage);if(e)goto pending;}}
  child=(struct ssx3_sound_cancel_outcome){0};
  if(o->operation.mission_retire_owned){
   e=ssx3_player_manager_retire_mission_join_owned_continue(o->manager,&o->operation,&child);
   join_cancel(&o->operation.cancel,&child);if(!child.completed){child_pending=child.pending;goto pending;}
   o->operation.mission_retire_owned=0;
  }
  if(o->operation.created){int retained=0;child=(struct ssx3_sound_cancel_outcome){0};
   e=ssx3_player_manager_retire_mission_owned_continue(o->manager,&o->operation,&retained,&child);
   o->operation.mission_retire_owned=(unsigned)retained;
   join_cancel(&o->operation.cancel,&child);if(!child.completed){child_pending=child.pending;goto pending;}o->operation.created=0;
  }
 }
 if(o->operation.kind==5){if(o->operation.file_owned&&o->pending_file){e=cancel_playback(o);if(e)goto pending;}
  if(o->operation.file_owned&&!o->operation.cancel.operation_error)o->operation.cancel.operation_error=o->pending_error;
  if(o->operation.file_owned&&!o->operation.cancel.cleanup_error)o->operation.cancel.cleanup_error=o->pending_cleanup_error;
  o->prepare_stage=0;o->prepare_error=0;}
 if(o->operation.replay_changed)g->replay->state=o->operation.replay_previous;
 o->mode_70=0;*out=o->operation.cancel;e=ssx3_replay_restore_scope_end(&o->operation.scope);if(e)goto pending;
 memset(&o->operation,0,sizeof o->operation);out->completed=1;return out->cleanup_error;
pending:o->operation.executing=0;o->operation.cancel_running=0;*out=o->operation.cancel;
 out->pending=child_pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;
}
int ssx3_native_gameplay_course_input_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{if(!g||!g->course_input){if(out)*out=(struct ssx3_sound_cancel_outcome){.completed=1};return out?0:EINVAL;}return ssx3_native_gameplay_course_input_abort_owned_continue(g,g->course_input,out);}
int ssx3_native_course_literal_capture(struct ssx3_native_gameplay_state *g,const struct ssx3_course_input_controller *c,
 const struct ssx3_native_ui_controller *binding,const void *reader,uint64_t anchor,struct ssx3_player_causal_replay_roster *r)
{
 if(!c||!reader||!r||r->rows||r->count)return EINVAL;
 struct ssx3_native_game_controls current;uint64_t produced=0;
 int e=ssx3_native_gameplay_course_input_snapshot(g,c,binding,&current,&produced);if(e)return e;
 if(c->reader!=reader||c->history.loan_revision||c->legacy_revision)return EBUSY;
 if(!c->history.read_revision||produced<c->history.read_revision||c->history.last_end<anchor||c->history.last_end>g->schedule.input_end)return ESTALE;
 uint64_t pending=produced-c->history.read_revision;
 if(pending>=SSX3_REPLAY_MAX_BYTES/sizeof *r->rows)return ENOSPC;
 size_t n=(size_t)pending+1;
 struct ssx3_causal_replay_row *rows=calloc(n,sizeof *rows);if(!rows)return ENOMEM;
 rows[0]=(struct ssx3_causal_replay_row){c->history.read_revision,pending?0:c->history.last_end-anchor,c->history.held};
 const struct literal_revision *last=NULL;size_t i=1;
 for(const struct literal_revision *p=c->history.first;p;p=p->next){
  if(i>=n||p->revision!=c->history.read_revision+i||p->end<anchor||p->end>c->history.last_end||
     (last&&last->end>p->end)){free(rows);return ESTALE;}
  rows[i++]=(struct ssx3_causal_replay_row){p->revision,p->end-anchor,p->controls};last=p;
 }
 if(i!=n||last!=c->history.last||rows[n-1].end_ns!=c->history.last_end-anchor){free(rows);return ESTALE;}
 r->rows=rows;r->count=n;return 0;
}
struct ssx3_replay_literal_reader {
 struct literal_history history;
 unsigned slot,selection;
 uint64_t token,cutoff,consumed;
 unsigned char *actions;
 size_t actions_size;
};
int ssx3_replay_literal_close(struct ssx3_replay_literal_reader **owner)
{
 if(!owner)return EINVAL;
 struct ssx3_replay_literal_reader *r=*owner;if(!r)return 0;
 if(r->token||r->history.loan_revision)return EBUSY;
 while(r->history.first){
  struct literal_revision *p=r->history.first;r->history.first=p->next;free(p);
 }
 free(r->actions);free(r);*owner=NULL;return 0;
}
int ssx3_replay_literal_restore(struct ssx3_replay_literal_reader **out,
 const struct ssx3_player_causal_replay_image *image,uint64_t anchor)
{
 if(!out||*out)return EINVAL;
 int e=ssx3_player_causal_replay_validate(image);if(e)return e;
 unsigned slot=0;
 while(slot<image->roster_count&&image->roster[slot].group!=SSX3_REPLAY_LITERAL_GROUP)++slot;
 if(slot==image->roster_count)return 0;
 const struct ssx3_player_causal_replay_roster *saved=image->roster+slot;
 uint64_t last=saved->rows[saved->count-1].end_ns;
 if(last>UINT64_MAX-anchor)return EOVERFLOW;
 struct ssx3_replay_literal_reader *r=calloc(1,sizeof *r);if(!r)return ENOMEM;
 r->slot=slot;r->selection=(unsigned)saved->selection;r->consumed=anchor;
 r->actions=malloc(saved->actions_size);if(!r->actions){free(r);return ENOMEM;}
 memcpy(r->actions,saved->actions,saved->actions_size);r->actions_size=saved->actions_size;
 r->history.read_revision=saved->rows[0].revision;r->history.held=saved->rows[0].controls;
 r->history.last_end=anchor+last;
 for(size_t i=1;i<saved->count;i++){
  const struct ssx3_causal_replay_row *v=saved->rows+i;
  struct literal_revision *p=malloc(sizeof *p);
  if(!p){ssx3_replay_literal_close(&r);return ENOMEM;}
  *p=(struct literal_revision){.revision=v->revision,.end=anchor+v->end_ns,.controls=v->controls};
  literal_append(&r->history,p);
 }
 *out=r;return 0;
}
int ssx3_replay_literal_claim(struct ssx3_replay_literal_reader *r,unsigned slot,unsigned selection,
 const struct ssx3_native_action_map *map,uint64_t cutoff,struct ssx3_replay_literal_loan *loan)
{
 if(!r||!loan||!map)return EINVAL;
 if(r->token||loan->token||r->history.loan_revision)return EBUSY;
 if(slot!=r->slot||selection!=r->selection)return ESTALE;
 if(cutoff<r->consumed)return ERANGE;
 int e=ssx3_player_causal_replay_match(map,r->actions,r->actions_size);if(e)return e;
 static atomic_uint_fast64_t next_token=1;
 uint_fast64_t token=atomic_load(&next_token);
 do {if(token==UINT64_MAX)return EOVERFLOW;}
 while(!atomic_compare_exchange_weak(&next_token,&token,token+1));
 literal_claim(&r->history,cutoff,&loan->controls,&loan->revision);
 r->cutoff=cutoff;r->token=loan->token=token;return 0;
}
int ssx3_replay_literal_finish(struct ssx3_replay_literal_reader *r,struct ssx3_replay_literal_loan *loan,int selected)
{
 if(!r||!loan||(selected!=0&&selected!=1))return EINVAL;
 if(!r->token||loan->token!=r->token||loan->revision!=r->history.loan_revision)return ESTALE;
 if(selected){literal_read(&r->history,loan->revision);r->consumed=r->cutoff;}
 r->token=r->cutoff=r->history.loan_revision=0;*loan=(struct ssx3_replay_literal_loan){0};return 0;
}
