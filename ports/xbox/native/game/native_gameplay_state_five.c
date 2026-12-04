#include "native_gameplay_state_five.h"
#include "native_gameplay_finishov.h"
#include "native_gameplay_owner.h"
#include "native_gameplay_state_transition.h"
#include "native_game_process_context.h"
#include "native_first_state_owner.h"
#include "native_game_services.h"
#include "native_game_services_data.h"
#include "native_player_manager.h"
#include "native_replay_owner.h"
#include "native_script_runtime.h"
#include "native_script_course.h"
#include "native_ui_update.h"
#include "native_process_callbacks.h"
#include "native_gameplay_world.h"
#include "native_game_view_layout.h"
#include "native_game_view_controller.h"
#include "native_ui_context_lookup.h"
#include "native_ui_context.h"
#include "native_fe_ui_context.h"
#include "native_game_music.h"
#include <stdatomic.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
static int admitted(struct ssx3_native_gameplay_state *g)
{
 if(g&&g->cancellations.five.active)return EBUSY;
 if(!g||!g->constructed||!g->process||!g->process->frontend||!g->process->frontend->services||!g->players||!g->replay||!g->ui||!g->timer)return EINVAL;
 if(!g->state_service.initialized||!g->state_service.current_present||g->state_service.current!=5)return ENOTSUP;
 if(!g->process->callbacks||!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 return 0;
}
static int acquire(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_native_game_process_context *p=g->process;int e=pthread_mutex_lock(&p->script_lock);if(e)return e;
 struct ssx3_native_script_runtime *r=p->script_runtime;
 if(p->script_retiring||!r||r!=g->script_channels||r->channel_owner!=g||!r->course.channels_constructed)e=ENODATA;
 else if(r->phase_borrowers==UINT32_MAX)e=EOVERFLOW;
 else {++r->phase_borrowers;g->state_five.script=r;}
 int u=pthread_mutex_unlock(&p->script_lock);return e?e:u;
}
static int release_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 *out=(struct ssx3_sound_cancel_outcome){0};
 if(!g->state_five.script){out->completed=1;return 0;}
 struct ssx3_native_game_process_context *p=g->process;int e=pthread_mutex_lock(&p->script_lock);if(e){out->cleanup_error=e;return e;}
 if(p->script_runtime!=g->state_five.script||!g->state_five.script->phase_borrowers)e=EINVAL;
 else {--g->state_five.script->phase_borrowers;g->state_five.script=NULL;out->completed=1;}
 int u=pthread_mutex_unlock(&p->script_lock);out->cleanup_error=u;return e?e:u;
}
static int release(struct ssx3_native_gameplay_state *g)
{struct ssx3_sound_cancel_outcome out={0};return release_continue(g,&out);}

int ssx3_gameplay_state_five_can_bind(struct ssx3_native_gameplay_state *g)
{
 if(g&&g->cancellations.five.active)return EBUSY;
 if(!g||!g->process||!g->script_channels)return ENODATA;
 struct ssx3_native_game_process_context *p=g->process;int e=pthread_mutex_lock(&p->script_lock);if(e)return e;
 struct ssx3_native_script_runtime *r=p->script_runtime;
 if(p->script_retiring||!r||r!=g->script_channels||r->channel_owner!=g||!r->course.channels_constructed)e=ENODATA;
 else if(r->phase_borrowers==UINT32_MAX)e=EOVERFLOW;
 int u=pthread_mutex_unlock(&p->script_lock);return e?e:u;
}
int ssx3_gameplay_state_five_bind(struct ssx3_native_gameplay_state *g)
{
 if(g&&g->cancellations.five.active)return EBUSY;
 if(!g||g->state_five.active||g->state_five.select_stage)return EBUSY;
 int e=acquire(g);if(!g->state_five.script)return e?e:ENODATA;g->state_five.active=1;g->state_five.entry_stage=5;g->state_five.snapshot_bound=1;g->state_five.error=e;return e;
}
int ssx3_gameplay_state_five_unbind(struct ssx3_native_gameplay_state *g)
{
 if(g&&g->cancellations.five.active)return EBUSY;
 if(!g||!g->state_five.active)return EINVAL;
 if(g->state_five.select_stage||g->state_five.update_stage||g->state_five.exit_stage)return EBUSY;
 int e=release(g);if(g->state_five.script)return e?e:EBUSY;memset(&g->state_five,0,sizeof g->state_five);return e;
}
static int finish_event(struct ssx3_native_gameplay_state *g,unsigned event)
{
 struct ssx3_ui_context *hud=ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("finishov"));
 if(!hud)return 0;
 if(!hud->ops||!hud->ops->context_event)return ENOTSUP;
 int32_t result=0;int error=0;
 return hud->ops->context_event(hud,event,0,&result,&error)?0:(error?error:EIO);
}
int ssx3_gameplay_state_five_enter(struct ssx3_native_gameplay_state *g)
{
 int e=admitted(g);if(e)return e;
 if(!g->state_service.entry_incomplete)return EINVAL;
 if(g->state_five.error)return g->state_five.error;if(g->state_five.cleanup_error)return g->state_five.cleanup_error;
 if(!g->state_five.active){e=acquire(g);if(!g->state_five.script)return e?e:ENODATA;g->state_five.active=1;g->state_five.entry_stage=1;if(e)return g->state_five.error=e;}
 if(g->state_five.entry_stage==1){if(g->replay->state!=14&&g->replay->state!=15)g->replay->input_gate_602=1;g->state_five.entry_stage=2;}
 if(g->state_five.entry_stage==2){e=ssx3_native_ui_mark_primary_for_state(g->ui);if(e)return e;g->state_five.entry_stage=3;}
 if(g->state_five.entry_stage==3){struct ssx3_sound_cancel_outcome child={0};int retained=0;
  e=ssx3_script_course_cancel_channel_owned_continue(g->state_five.script,0,&g->state_five,&retained,&child);
  g->state_five.script_cancel_owned=retained;g->state_five.script_cancel_pending=child.pending;
  if(child.operation_error&&!g->state_five.error)g->state_five.error=child.operation_error;
  if(child.cleanup_error&&!g->state_five.cleanup_error)g->state_five.cleanup_error=child.cleanup_error;
  if(child.completed)g->state_five.entry_stage=4;
  if(e||child.operation_error||child.cleanup_error){if(!child.pending&&!g->state_five.error&&!g->state_five.cleanup_error)g->state_five.error=e;return g->state_five.error?g->state_five.error:g->state_five.cleanup_error?g->state_five.cleanup_error:e;}
  if(!child.completed)return EBUSY;}
 if(g->state_five.entry_stage==4){g->state_service.state_five_phase=0;g->state_service.state_five_countdown=180;g->timer->flags|=16u;
  g->state_service.entry_incomplete=0;g->state_five.entry_stage=5;}
 return 0;
}
int ssx3_gameplay_state_five_update(struct ssx3_native_gameplay_state *g)
{
 int e=admitted(g);if(e)return e;
 if(!g->state_five.active||g->state_five.entry_stage!=5||g->state_service.entry_incomplete)return EINVAL;
 if(g->state_five.error)return g->state_five.error;if(g->state_five.cleanup_error)return g->state_five.cleanup_error;
 struct ssx3_game_services_owner *services=g->process->frontend->services;unsigned *stage=&g->state_five.update_stage;int present=0;
 if(!*stage){e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;*stage=1;}
 if(*stage==1){if(g->state_service.state_five_countdown){uint32_t bits;memcpy(&bits,&g->state_service.state_five_countdown,4);--bits;memcpy(&g->state_service.state_five_countdown,&bits,4);
   if(!g->state_service.state_five_countdown&&(g->replay->state==0||g->replay->state>=10)){*stage=10;}
   else *stage=2;
  }else *stage=2;}
 if(*stage==10){e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;*stage=11;}
 if(*stage==11){int32_t category=g->process->game_mode.selection.category,session=g->process->game_mode.selection.session;
  if(category==4&&session!=2)g->process->hud.screen_selection=2;
  else {unsigned kind=session==2||category==0||category==5?12:category==1||category==2||category==3||category==6?13:12;
   e=ssx3_gameplay_finishov_register(g,kind);if(e)return e;}
  *stage=12;}
 if(*stage==12){if(g->state_service.state_five_phase!=2){e=finish_event(g,0);if(e)return e;}*stage=2;}
 if(g->state_service.state_five_phase==0){
  if(*stage==2){g->state_five.producer.kind_already_accessed=1;e=ssx3_script_course_result_producer(g,g->state_five.script,&g->state_five.producer);if(g->state_five.producer.entered)g->state_five.script_touched=1;if(e)return e;
   if(!g->state_five.producer.complete)return EBUSY;
   if(!g->state_five.producer.entered){memset(&g->state_five.producer,0,sizeof g->state_five.producer);*stage=0;return 0;}
   struct ssx3_script_channel *ch=&g->state_five.script->course.channels[0];
   if(ch->queue_full||ch->queue_read!=ch->queue_write)g->state_service.state_five_target=12;
   *stage=3;
  }
  if(*stage==3&&g->process->game_mode.selection.category==0){
   e=ssx3_native_game_process_relationship_get(g->process);if(e)return e;
   struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;struct ssx3_player_reset_services reset;
   e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
   e=ssx3_player_manager_course_reset_inputs(g->players,&reset);if(e)return e;
   e=ssx3_character_transition_relationship_update(&g->state_five.relationship,services,characters,&reset);if(e)return e;
  }
  g->state_service.state_five_phase=1;memset(&g->state_five.producer,0,sizeof g->state_five.producer);*stage=0;return 0;
 }
 if(g->state_service.state_five_phase==1){int32_t state=0;struct ssx3_native_file_result result={0};int native=0;
  if(!ssx3_script_course_channel_state(g->state_five.script,0,&state,&result,&native))return native?native:EIO;
  if(state==1){*stage=0;return 0;}
  e=finish_event(g,1);if(e)return g->state_five.error=e;
  g->timer->flags&=~16u;if(!g->timer->flags)g->timer->elapsed=0.0f;
  g->state_service.state_five_phase=2;*stage=0;return 0;
 }
 if(g->state_service.state_five_phase==2){if(g->process->game_mode.selection.category==4&&!g->process->game_mode.selection.session&&g->state_service.state_five_target){
   e=ssx3_gameplay_state_request_deferred(g,g->state_service.state_five_target,g->state_service.state_five_argument);if(e)return e;}
  *stage=0;return 0;
 }
 return ENOTSUP;
}
static int reset_view(struct ssx3_native_gameplay_state *g,struct ssx3_game_view_chase_controller *view)
{
 if(!view||!view->algorithms||!view->chase)return EINVAL;
 unsigned *stage=&g->state_five.view_stage;int e=0;
 if(!*stage){if(view->pending_algorithm||view->algorithms->retiring)return EBUSY;
  if(view->selected==0x4c)view->flags&=~1u;
  else {view->flags|=1u;view->requested=view->selected;view->mode_argument_34=0;}
  if((view->flags&2u)&&view->active_selection!=0x5d)return 0;
  g->state_five.view_tick=g->players->tick;*stage=1;}
 if(*stage==1){int32_t selection=view->selected;struct ssx3_game_view_chase *c=view->chase;
  if(selection==0x42)e=ssx3_game_view_algorithm_create_mode42(c->calculation.target.player,c->process,c->world,c->refinement,c->half,&view->pending_algorithm);
  else if(selection==0x44)e=ssx3_game_view_algorithm_create_mode44(c->calculation.target.player,c->process,c->world,c->refinement,c->half,&view->pending_algorithm);
  else if(selection>=0x3c&&selection<=0x3e)e=ssx3_game_view_algorithm_create_chase_selection(c->calculation.target.player,c->process,c->world,c->refinement,c->half,selection,&view->pending_algorithm);
  else return ENOTSUP;if(e)return e;g->state_five.view_created=view->pending_algorithm;view->last_added=ssx3_game_view_algorithm_selection(view->pending_algorithm);*stage=2;}
 if(*stage==2){if(view->algorithms->count||view->algorithms->retiring){e=ssx3_game_view_algorithms_close(view->algorithms);if(e)return e;}*stage=3;}
 if(*stage==3){e=ssx3_game_view_algorithms_insert(view->algorithms,&view->pending_algorithm,1.0f,1,g->state_five.view_tick);if(e)return e;*stage=4;}
 if(*stage==4){e=ssx3_game_view_algorithm_reset(g->state_five.view_created,g->state_five.view_tick);if(e)return g->state_five.error=e;
  g->state_five.view_created=NULL;*stage=0;}
 return 0;
}
int ssx3_gameplay_state_five_exit(struct ssx3_native_gameplay_state *g)
{
 int e=admitted(g);if(e)return e;if(!g->state_five.active||g->state_five.entry_stage!=5)return EINVAL;g->state_five.script_play_pending=0;
 if(g->state_five.error||g->state_five.cleanup_error)return g->state_five.error?g->state_five.error:g->state_five.cleanup_error;
 if(!g->views||!g->world||!g->world->render)return ENODATA;
 if(!g->state_five.exit_stage)g->state_five.exit_stage=1;
 if(g->state_five.exit_stage==1){
  while(g->state_five.exit_index<g->views->camera_count){
   struct ssx3_game_view_chase_controller *view=g->views->controllers[g->state_five.exit_index];if(!view)return ENODATA;
   e=reset_view(g,view);if(e)return e;++g->state_five.exit_index;
  }
  g->state_service.state_five_phase=2;g->state_five.exit_stage=2;
 }
 if(g->state_five.exit_stage==2){
  struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
  e=ssx3_game_services_player_state_borrow_marshaled(g->process->frontend->services,&characters,&data);if(e)return e;
  struct ssx3_script_selection_services selection={.players=g->players,.characters=characters,.service_data=data,.render=g->world->render,.sound=g->process->frontend->audio?g->process->frontend->audio->owner:NULL};
  int32_t old_phase=atomic_load(&g->state_five.script->execution_phase);int old_state=g->state_five.script->course.channels[0].state;
  int pending=0;e=ssx3_script_course_play_attempt(g->state_five.script,0,1,0,&selection,&pending);g->state_five.script_play_pending=pending;
  if(old_phase!=0&&atomic_load(&g->state_five.script->execution_phase)==0)g->state_five.phase_owned=1;
  if(old_state!=3&&g->state_five.script->course.channels[0].state==3)g->state_five.script_touched=1;
  if(e){if(!pending)g->state_five.error=e;return e;}g->state_five.exit_stage=3;
 }
 if(g->state_five.exit_stage==3){e=ssx3_script_course_set_input_gate(g->state_five.script,1);if(e)return e;g->state_five.exit_stage=4;}
 if(g->state_five.exit_stage==4){g->state_service.state_five_target=7;e=release(g);if(g->state_five.script)return e?e:EBUSY;memset(&g->state_five,0,sizeof g->state_five);if(e)return e;}
 return 0;
}
int ssx3_gameplay_state_five_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!g->process)return EINVAL;
 struct ssx3_runtime_cancel *c=&g->cancellations.five;ssx3_runtime_cancel_begin(c,g->state_five.error);ssx3_runtime_cancel_cleanup(c,g->state_five.cleanup_error);
 if(c->cursor==0){if(g->state_five.view_stage){if(!g->views||g->state_five.exit_index>=g->views->camera_count)return ssx3_runtime_cancel_pending(c,out,EINVAL);
   struct ssx3_game_view_chase_controller *view=g->views->controllers[g->state_five.exit_index];if(!view)return ssx3_runtime_cancel_pending(c,out,ENODATA);
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_game_view_controller_selection_abort_continue(view,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->state_five.view_created=NULL;g->state_five.view_stage=0;}
  c->cursor=1;}
 if(c->cursor==1){if(g->state_five.script_cancel_owned){struct ssx3_sound_cancel_outcome child={0};
   int e=ssx3_script_course_cancel_channel_join_owned_continue(g->state_five.script,0,&g->state_five,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->state_five.script_cancel_owned=g->state_five.script_cancel_pending=g->state_five.script_touched=0;}
  if(g->state_five.script_touched){struct ssx3_sound_cancel_outcome child={0};int retained=0;
   int e=ssx3_script_course_cancel_channel_owned_continue(g->state_five.script,0,&g->state_five,&retained,&child);g->state_five.script_cancel_owned=retained;
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->state_five.script_touched=0;}
  memset(&g->state_five.producer,0,sizeof g->state_five.producer);c->cursor=2;}
 if(g->state_five.phase_owned){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_script_course_end_phase_abort_continue(g->state_five.script,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->state_five.phase_owned=0;}
 if(g->timer){g->timer->flags&=~16u;if(!g->timer->flags)g->timer->elapsed=0.0f;}
 struct ssx3_sound_cancel_outcome release_out={0};int e=release_continue(g,&release_out);ssx3_runtime_cancel_join(c,&release_out);
  if(!release_out.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&release_out);
 g->state_service.entry_incomplete=0;memset(&g->state_five,0,sizeof g->state_five);return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_gameplay_state_five_abort(struct ssx3_native_gameplay_state *g)
{if(!g||!g->state_five.active)return EINVAL;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_state_five_abort_continue(g,&out);return out.operation_error?out.operation_error:e;}
