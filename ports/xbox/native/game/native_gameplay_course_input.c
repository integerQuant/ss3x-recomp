#include "native_gameplay_course_input.h"
#include "native_gameplay_owner.h"
#include "native_gameplay_course.h"
#include "native_game_process_context.h"
#include "native_first_state_owner.h"
#include "native_player_manager.h"
#include "native_player_human.h"
#include "native_player_lifecycle.h"
#include "native_ui_input.h"
#include "native_game_action_owner.h"
#include "native_renderer_source.h"
#include "native_file_channel.h"
#include "native_async_file_load.h"
#include "native_game_services.h"
#include "native_character_process.h"
#include "native_frontend_map.h"
#include "native_replay_frames.h"
#include <string.h>
#include <errno.h>
#include <stdint.h>
#include <limits.h>
#include <stdlib.h>
#include <stdio.h>

/* Native lifetime for EE1A0's two allocated controller objects. The Source
 * parent can retire before the Mission destructor; retain their physical
 * storage and actual action-binding loan until the final native borrower. */
struct ssx3_course_input_controller {
 struct ssx3_native_ui_controller view;
 struct ssx3_native_game_controls *record;
 struct ssx3_native_game_action_owner *actions;
 unsigned references,source_active;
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
 uint8_t recording_enabled;
 struct ssx3_native_async_file_load *pending_file;
 unsigned char *pending_bytes;size_t pending_size;unsigned pending_joined,pending_published;
 /* ED960 owns these real buffers and the forty EE1A0-admitted file slots.
  * Playback execution remains unadmitted. */
 struct ssx3_replay_frame save_frame; /* embedded ED1B0; borrowed ED4B0 bytes */
 unsigned char *save_frame_data,*current_frame;
 struct {int32_t identifier;unsigned char *data;uint32_t size;} *playback_files;
 size_t playback_count,playback_capacity;char section[16];
 unsigned challenge_stage;int challenge_error;
 unsigned initialized;
};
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
 o->actions=h->player.input->actions;o->source_controls=h->player.input->controls;o->selected=-1;o->pending_file=NULL;o->playback_capacity=40;o->recording_enabled=0;
 ssx3_replay_frame_initialize(&o->save_frame);
 o->record=malloc(sizeof *o->record);if(!o->record)return ENOMEM;
 ssx3_native_game_controls_init(o->record);
 o->controller=malloc(sizeof *o->controller);if(!o->controller)return ENOMEM;
 *o->controller=(struct ssx3_course_input_controller){.record=o->record,.references=1,.source_active=1};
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
int ssx3_native_gameplay_course_input_restart(struct ssx3_native_gameplay_state *g)
{
 struct course_input *o=NULL;int e=playback_actor(g,&o);if(e)return e;
 if(o->mode_70==1||o->mode_70==2)return ENOTSUP;
 o->recording_enabled=0;o->mode_70=0;
 if(o->current_frame){uint32_t magic=UINT32_C(0xdbac0101),capacity=UINT32_C(0x1c200);
  memset(o->current_frame,0,0x1c22cu);memcpy(o->current_frame,&magic,4);memcpy(o->current_frame+4,&capacity,4);}
 return 0;
}
int ssx3_native_gameplay_course_input_stop_mode(struct ssx3_native_gameplay_state *g)
{
 struct course_input *o=NULL;int e=playback_actor(g,&o);if(e)return e;
 if(o->mode_70==1||o->mode_70==2)return ENOTSUP;return 0;
}
int ssx3_native_gameplay_course_input_stop_recording(struct ssx3_native_gameplay_state *g)
{
 struct course_input *o=NULL;int e=playback_actor(g,&o);if(e)return e;
 o->recording_enabled=0;return 0;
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
 if(index>=0&&o->playback_files[index].data&&!o->pending_file)*ready=1;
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
int ssx3_native_gameplay_course_input_publish_playback(struct ssx3_native_gameplay_state *g)
{
 struct course_input *o=NULL;int e=playback_actor(g,&o);if(e)return e;if(!o->pending_file)return 0;
 if(o->selected<0||(size_t)o->selected>=o->playback_count||!o->playback_files)return ENODATA;
 struct ssx3_native_file_result result={0};
 if(!o->pending_joined){
  int ready=0;e=ssx3_native_async_file_poll(o->pending_file,&ready,&result);if(e)return e;if(!ready)return 0;
  size_t bytes=0;if(!ssx3_native_async_file_join_attempt(o->pending_file,&bytes,&result))return file_error(&result);
  if(result.status==SSX3_NATIVE_FILE_OK){
   if(!ssx3_native_async_file_take_buffer(o->pending_file,&o->pending_bytes,&o->pending_size))return EBUSY;
  }
  o->pending_joined=1;
 }
 if(!o->pending_published){
  if(o->pending_bytes&&o->pending_size){
   if(o->pending_size>INT32_MAX)return EOVERFLOW;
   unsigned char *bytes=malloc(o->pending_size);if(!bytes)return ENOMEM;
   o->playback_files[o->selected].data=bytes;o->playback_files[o->selected].size=(uint32_t)o->pending_size;
   memcpy(bytes,o->pending_bytes,o->pending_size);
  }
  free(o->pending_bytes);o->pending_bytes=NULL;o->pending_size=0;o->pending_published=1;
 }
 int ok=ssx3_native_async_file_close(&o->pending_file,&result);if(o->pending_file)return file_error(&result);
 o->pending_joined=o->pending_published=0;
 if(!ok&&(result.native_error||result.status==SSX3_NATIVE_FILE_RESOURCE||result.status==SSX3_NATIVE_FILE_UNSUPPORTED))return file_error(&result);return 0;
}
static int cancel_playback(struct course_input *o)
{
 if(o->pending_file){
  int error=0;if(!ssx3_native_async_file_stop(o->pending_file,&error))return error?error:EIO;
  size_t bytes=0;struct ssx3_native_file_result result={0};
  if(!ssx3_native_async_file_retire_attempt(o->pending_file,&bytes,&result))return file_error(&result);
  int ok=ssx3_native_async_file_close(&o->pending_file,&result);if(o->pending_file)return file_error(&result);
  if(!ok&&(result.native_error||result.status==SSX3_NATIVE_FILE_RESOURCE||result.status==SSX3_NATIVE_FILE_UNSUPPORTED))return file_error(&result);
 }
 free(o->pending_bytes);o->pending_bytes=NULL;o->pending_size=0;o->pending_joined=o->pending_published=0;return 0;
}
int ssx3_native_gameplay_course_input_reset(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->course_input)return EINVAL;
 struct course_input *o=g->course_input;
 if(!o->initialized)return EBUSY;
 int error=cancel_playback(o);if(error)return error;
 if(o->playback_files){for(size_t i=0;i<o->playback_count;i++)free(o->playback_files[i].data);free(o->playback_files);o->playback_files=NULL;}
 o->playback_count=0;free(o->save_frame_data);o->save_frame_data=NULL;ssx3_replay_frame_initialize(&o->save_frame);
 free(o->current_frame);o->current_frame=NULL;o->challenge_stage=0;o->challenge_error=0;
 o->mode_70=0;return 0;
}
int ssx3_native_gameplay_course_input_prepare_challenge(struct ssx3_native_gameplay_state *g,const char *section)
{
 if(!g||!g->course_input||!section||!g->process||!g->process->frontend)return EINVAL;
 struct course_input *o=g->course_input;if(!o->initialized)return EBUSY;if(o->challenge_error)return o->challenge_error;
 size_t n=0;while(n<sizeof o->section&&section[n])++n;if(n==sizeof o->section)return ERANGE;int e=0;
 if(!o->challenge_stage){memcpy(o->section,section,n+1);o->selected=-1;o->pending_file=NULL;
  o->save_frame_data=malloc(0x14000u);if(!o->save_frame_data){e=ENOMEM;goto fail;}
  e=ssx3_replay_frame_bind(&o->save_frame,o->save_frame_data,0);if(e)goto fail;o->challenge_stage=1;}
 if(o->challenge_stage==1){o->current_frame=calloc(1,0x1c22cu);if(!o->current_frame){e=ENOMEM;goto fail;}
  uint32_t magic=UINT32_C(0xdbac0101),capacity=UINT32_C(0x1c200);memcpy(o->current_frame,&magic,4);memcpy(o->current_frame+4,&capacity,4);o->challenge_stage=2;}
 if(o->challenge_stage==2){o->playback_files=calloc(o->playback_capacity,sizeof *o->playback_files);
  if(!o->playback_files){e=ENOMEM;goto fail;}
  for(size_t i=0;i<o->playback_capacity;i++)o->playback_files[i].identifier=-1;o->challenge_stage=3;}
 if(o->challenge_stage==3){struct ssx3_game_services_owner *services=g->process->frontend->services;int present=0;
  if(!services){e=ENODATA;goto fail;}e=ssx3_game_services_kind_access(services,10,&present);if(e||!present){if(!e)e=ENODATA;goto fail;}
  struct ssx3_character_process *c=NULL;struct ssx3_game_services_data *data=NULL;
  e=ssx3_game_services_player_state_borrow(services,&c,&data);if(e)goto fail;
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
int ssx3_native_gameplay_course_input_ready(const struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->course_input)return 0;
 const struct course_input *o=g->course_input;
 return o->initialized&&o->game==g&&o->manager==g->players&&o->record&&o->controller&&o->controller->source_active&&
  o->controller->view.controls==o->record&&o->controller->view.actions==o->actions&&o->human&&o->files&&o->actions;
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
int ssx3_native_gameplay_course_input_release_controller(struct ssx3_course_input_controller **loan)
{
 if(!loan)return EINVAL;if(!*loan)return 0;
 struct ssx3_course_input_controller *c=*loan;if(!c->references)return EINVAL;
 if(c->references==1){
  if(c->actions){int e=ssx3_native_game_actions_release_controller(c->actions);if(e)return e;}
  free(c->record);free(c);
 }else --c->references;
 *loan=NULL;return 0;
}
int ssx3_native_gameplay_close_course_input(struct ssx3_native_gameplay_state *g)
{
 if(g&&g->simulation_frame.stage)return EBUSY;
 if(!g||!g->constructed)return EINVAL;if(!g->course_input)return 0;
 if(g->ui_frame.stage||g->message_sound.stage)return EBUSY;
 /* A bounded CCCB4 FX owner has no roster children or course-input loan. */
 if(g->roster&&g->roster->course&&!g->roster->closing)return EBUSY;
 if((g->state_two.active||g->state_three.stage||g->state_three_update.stage||g->state_service.state_four_stage)||
    (g->players&&(g->players->state3_preframe.stage||g->players->state3_input.stage||g->players->state3_control.stage||g->players->state3_animation.stage||g->players->state3_pose_frame.stage||g->players->state3_course_progress.stage||g->players->state3_effect_frame.stage||g->players->state3_post_effects.stage||g->players->state3_wake_frame.stage||g->players->state3_spark_frame.stage||g->players->mission_construct.stage||g->players->frame.active||g->players->state3_physics_effects.active||g->players->state3_through_physics_effects.stage))||g->course_phase.script)return EBUSY;
 struct course_input *o=g->course_input;
 int cancellation=cancel_playback(o);if(cancellation)return cancellation;
 if(o->archive){struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={o->archive}};
  int e=archive_job(o,&q);if(e)return e;if(o->archive)return EBUSY;}
 if(o->initialized){int e=ssx3_native_gameplay_course_input_reset(g);if(e)return e;}
 if(o->controller){
  o->controller->source_active=0;
  int e=ssx3_native_gameplay_course_input_release_controller(&o->controller);if(e)return e;
 }else free(o->record);
 o->record=NULL;
 free(o);g->course_input=NULL;return 0;
}
