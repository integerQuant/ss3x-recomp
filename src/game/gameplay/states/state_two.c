#include "gameplay/states/state_transition.h"
#include "gameplay/session/owner.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "gameplay/world/world.h"
#include "gameplay/hud/ui.h"
#include "gameplay/ui/screen9.h"
#include "gameplay/views/viewport_effect.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "gameplay/views/layout.h"
#include "gameplay/views/view.h"
#include "player/manager/manager.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "scripts/runtime/script_runtime.h"
#include "scripts/runtime/script_course.h"
#include "scripts/world/process.h"
#include "replay/replay_owner.h"
#include "audio/process/sound_process.h"
#include "frontend/ui/update.h"
#include "frontend/ui/context.h"
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* 4BE80 returns the separate process singleton; 4C130 does not read its
 * uninitialized bytes. This typed cell represents only initialized byte6. */
struct ssx3_relationship_service {uint8_t flag6;};
int ssx3_native_game_process_relationship_get(struct ssx3_native_game_process_context *p)
{
 if(!p)return EINVAL;
 if(p->relationship_service)return 0;
 struct ssx3_relationship_service *o=malloc(sizeof *o);if(!o)return ENOMEM;
 o->flag6=0;p->relationship_service=o;return 0;
}
static int acquire_script(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_native_game_process_context *p=g->process;
 int e=pthread_mutex_lock(&p->script_lock);if(e)return e;
 struct ssx3_native_script_runtime *r=p->script_runtime;
 if(p->script_retiring||!r||r!=g->script_channels||r->channel_owner!=g)e=ENODATA;
 else if(r->phase_borrowers==UINT32_MAX)e=EOVERFLOW;
 else {++r->phase_borrowers;g->state_two.script=r;}
 int u=pthread_mutex_unlock(&p->script_lock);return e?e:u;
}
static int release_script_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 *out=(struct ssx3_sound_cancel_outcome){0};
 if(!g->state_two.script){out->completed=1;return 0;}
 struct ssx3_native_game_process_context *p=g->process;int e=pthread_mutex_lock(&p->script_lock);if(e){out->cleanup_error=e;return e;}
 struct ssx3_native_script_runtime *r=g->state_two.script;
 if(p->script_runtime!=r||!r->phase_borrowers)e=EINVAL;
 else {--r->phase_borrowers;g->state_two.script=NULL;out->completed=1;}
 int u=pthread_mutex_unlock(&p->script_lock);out->cleanup_error=u;return e?e:u;
}
static int release_script(struct ssx3_native_gameplay_state *g)
{struct ssx3_sound_cancel_outcome out={0};return release_script_continue(g,&out);}
static int ready_parents(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->state_service.initialized||!g->process||!g->process->frontend||
    !g->process->frontend->services||!g->players||!g->views||!g->world||!g->replay||!g->ui||
    !g->actor_registry||!g->actor_registry->script_loan)return ENODATA;
 return 0;
}
static int state_one_exit_or_enter_two(struct ssx3_native_gameplay_state *g,int exit_target)
{
 if(g&&g->cancellations.two.active)return EBUSY;
 int e=ready_parents(g);if(e)return e;
 struct ssx3_native_game_process_context *p=g->process;
 struct ssx3_game_services_owner *services=p->frontend->services;
 struct ssx3_wscript_process *w=g->actor_registry->script_loan;
 if(!g->state_two.active){
  if(!g->state_service.current_present||g->state_service.current!=1||g->state_service.pending!=(exit_target?exit_target:2)||
     g->state_service.entry_incomplete||g->state_service.phase_pending||g->state_service.phase_present)return ENOTSUP;
  e=acquire_script(g);if(e)return e;
  g->state_two.category=p->game_mode.selection.category;g->state_two.session=p->game_mode.selection.session;
  g->state_two.active=1;g->state_two.exit_only=exit_target;g->state_two.stage=1;
 }
 if(g->state_two.exit_only!=(unsigned)exit_target)return EBUSY;
 if(g->state_two.error)return g->state_two.error;
 if(g->state_two.stage!=25&&(p->game_mode.selection.category!=g->state_two.category||p->game_mode.selection.session!=g->state_two.session))return EBUSY;
 int present=0,native=0;
 for(;;)switch(g->state_two.stage){
 case 1:{int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_script_course_cancel_channel_owned_continue(g->state_two.script,1,&g->state_two,&retained,&child);
  if(retained)g->state_two.script_cancel_owned|=2u;else g->state_two.script_cancel_owned&=~2u;g->state_two.script_cancel_pending=child.pending;
  if(child.operation_error&&!g->state_two.error)g->state_two.error=child.operation_error;if(child.cleanup_error&&!g->state_two.sound_cleanup_error)g->state_two.sound_cleanup_error=child.cleanup_error;
  if(!child.completed||e||g->state_two.error||g->state_two.sound_cleanup_error){if(e&&!child.pending&&!g->state_two.error&&!g->state_two.sound_cleanup_error)g->state_two.error=e;return e?e:g->state_two.error?g->state_two.error:g->state_two.sound_cleanup_error?g->state_two.sound_cleanup_error:EBUSY;}g->state_two.stage=2;break;}
 case 2:e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;g->state_two.stage=3;break;
 case 3:if(!g->state_two.category){g->state_two.stage=100;break;}
  {int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_player_manager_reset_for_course_owned_continue(g->players,services,1,&g->state_two,&retained,&child);g->state_two.reset_owned=retained;g->state_two.reset_pending=child.pending;if(child.operation_error&&!g->state_two.error)g->state_two.error=child.operation_error;if(child.cleanup_error&&!g->state_two.sound_cleanup_error)g->state_two.sound_cleanup_error=child.cleanup_error;if(e||g->state_two.error||g->state_two.sound_cleanup_error)return e?e:g->state_two.error?g->state_two.error:g->state_two.sound_cleanup_error;}g->state_two.stage=4;break;
 case 100:{int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_player_manager_rebuild_computers_owned_continue(g->players,services,&g->state_two,&retained,&child);
  g->state_two.reset_pending=child.pending;if(child.operation_error&&!g->state_two.error)g->state_two.error=child.operation_error;if(child.cleanup_error&&!g->state_two.sound_cleanup_error)g->state_two.sound_cleanup_error=child.cleanup_error;
  if(!child.completed||e)return e?e:EBUSY;g->state_two.stage=101;break;}
 case 101:{int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_player_manager_reset_for_course_owned_continue(g->players,services,0,&g->state_two,&retained,&child);g->state_two.reset_owned=retained;g->state_two.reset_pending=child.pending;if(child.operation_error&&!g->state_two.error)g->state_two.error=child.operation_error;if(child.cleanup_error&&!g->state_two.sound_cleanup_error)g->state_two.sound_cleanup_error=child.cleanup_error;if(e||g->state_two.error||g->state_two.sound_cleanup_error)return e?e:g->state_two.error?g->state_two.error:g->state_two.sound_cleanup_error;}g->state_two.stage=5;break;
 case 4:e=ssx3_native_replay_start_recording(g->replay);if(e)return e;g->state_two.stage=5;break;
 case 5:if(g->state_two.category!=4){int pending=0;e=ssx3_player_manager_transition_reset_owned_attempt(g->players,services,&g->state_two,&pending);g->state_two.reset_owned=g->players->transition_reset_owner==&g->state_two;g->state_two.reset_pending=pending;
  if(g->state_two.reset_owned&&g->players->course_reset_owner==&g->state_two){
   if(g->players->course_reset_out.operation_error&&!g->state_two.error)g->state_two.error=g->players->course_reset_out.operation_error;
   if(g->players->course_reset_out.cleanup_error&&!g->state_two.sound_cleanup_error)g->state_two.sound_cleanup_error=g->players->course_reset_out.cleanup_error;}
  if(e||g->state_two.error||g->state_two.sound_cleanup_error){if(e&&!pending&&!g->state_two.error&&!g->state_two.sound_cleanup_error)g->state_two.error=e;return e?e:g->state_two.error?g->state_two.error:g->state_two.sound_cleanup_error;}g->players->state_flag_15=1;}g->state_two.stage=6;break;
 case 6:e=ssx3_player_manager_set_ranking(g->players,0);if(e)return e;g->state_two.stage=7;break;
 case 7:if(g->state_two.category!=4){e=ssx3_player_manager_set_ranking(g->players,(g->state_two.category==0||g->state_two.category==5)?1:2);if(e)return e;}g->state_two.stage=8;break;
 case 8:e=ssx3_wscript_course_destroy_missions(w);if(e)return e;g->state_two.stage=9;break;
 case 9:e=ssx3_native_gameplay_course_input_reset(g);if(e)return e;g->state_two.stage=10;break;
 case 10:e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;if(!present)return ENODATA;g->state_two.stage=11;break;
 case 11:
  e=ssx3_wscript_course_enter_challenges(w,g);if(e)return e;
  e=ssx3_wscript_course_exit_programs(w);if(e)return e;
  e=ssx3_wscript_course_finish_exit(w);if(e)return e;g->state_two.stage=12;break;
 case 12:g->players->state_flag_8c=0;ssx3_player_manager_set_state(g->players,3);g->state_two.stage=13;break;
 case 13:if(!ssx3_game_services_select_provider(services,1,&native))return native?native:EIO;g->state_two.stage=14;break;
 case 14:
  e=ssx3_player_manager_course_reset_inputs(g->players,&g->state_two.reset);if(e)return e;
  g->state_two.stage=15;break;
 case 15:e=ssx3_player_manager_transition_pose(&g->state_two.pose,g->players,&g->state_two.reset);
  if(e){g->state_two.error=e;return e;}g->state_two.stage=16;break;
 case 16:{
  e=ssx3_native_game_process_relationship_get(p);if(e)return e;
  struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
  e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
  e=ssx3_character_transition_relationship_update(&g->state_two.relationship,services,characters,&g->state_two.reset);
  if(e){g->state_two.error=e;return e;}g->state_two.stage=17;break;
 }
 case 17:
  g->state_service.state_one_script_flag=0;
  if(g->views->camera_count==1){if(!g->views->owned_views[0])return ENODATA;
   unsigned index=g->views->owned_views[0]->view_index==0?1u:0u;
   g->world->parent.grid.sections.views[index].enabled=0;}
  g->state_two.stage=18;break;
 case 18: /* CAC90 publishes selection before CA600 and D6070. */
  if(exit_target){e=release_script(g);if(e)return e;memset(&g->state_two,0,sizeof g->state_two);return 0;}
  g->state_service.previous=g->state_service.current;g->state_service.previous_present=g->state_service.current_present;
  g->state_service.current=2;g->state_service.current_present=1;g->state_service.pending=g->state_service.pending_argument=0;
  g->state_service.entry_incomplete=1;g->state_two.stage=19;break;
 case 19:{unsigned second=0;if(g->views->camera_count==2){if(!g->views->owned_views[1]||g->views->owned_views[1]->view_index<0)return ENODATA;second=(unsigned)g->views->owned_views[1]->view_index;}
  e=ssx3_native_game_view_layout_update(g->views,p->frontend->renderer,&g->world->parent.grid.sections,2,g->replay->state,second);
  if(e){g->state_two.error=e;return e;}g->state_two.stage=20;break;}
 case 20:g->state_two.ready=0;g->state_two.stage=21;break;
 case 21:{
  /* C7E00 returns its actual registered child even on a later error. Its
   * destructor clears this weak pointer if it retires asynchronously. */
  e=ssx3_gameplay_hud_select_state2_context(g,&g->state_two.hud_child);
  if(e){g->state_two.error=e;return e;}g->state_two.stage=22;break;
 }
 case 22:{struct ssx3_game_view_process *c=&p->camera;
  if(c->frame_stack_index<0||c->frame_stack_index>=7)return ERANGE;
  ++c->frame_stack_index;c->frame_stack[c->frame_stack_index]=1;c->frame_flags=c->frame_flag_table[1];
  g->state_two.stack_depth=c->frame_stack_index;g->state_two.entry_done=1;g->state_two.stage=23;break;}
 case 23:e=ssx3_native_gameplay_viewport_reset(g);if(e)return e;g->state_two.stage=24;break;
 case 24:if(!ssx3_game_services_select_provider(services,0,&native))return native?native:EIO;
  g->state_service.entry_incomplete=0;g->state_two.stage=25;return 0;
 case 25:return 0;
 default:return EINVAL;
 }
}
int ssx3_gameplay_state_signal_current_ready(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->state_service.initialized||!g->state_service.current_present||g->state_service.entry_incomplete)return ENOTSUP;
 if((g->replay_restore_active||g->state_service.module_snapshot_active)||(g->replay_restore_damaged||g->state_service.module_snapshot_damaged))return EBUSY;
 if(g->state_service.current==1){g->state_service.state_one_ready=1;return 0;}
 if(g->state_service.current==14&&g->state_fourteen.active){g->state_fourteen.ready=1;return 0;}
 if(g->state_service.current!=2||!g->state_two.active)return ENOTSUP;
 g->state_two.ready=1;return 0;
}
int ssx3_gameplay_state_update_two(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->state_two.active||g->state_two.stage!=25||g->state_service.current!=2)return EINVAL;
 if(g->state_two.hud_child&&g->state_two.hud_child->input_pending)return EBUSY;
 if(g->state_two.ready==1&&g->state_service.state_two_target){g->state_service.pending=g->state_service.state_two_target;g->state_service.pending_argument=g->state_service.state_two_argument;}return 0;
}
/* D66D0/D60C0. This callback does not claim the unimplemented state3 entry. */
int ssx3_gameplay_state_enter_two(struct ssx3_native_gameplay_state *g)
{return state_one_exit_or_enter_two(g,0);}
int ssx3_gameplay_state_exit_one_for_target(struct ssx3_native_gameplay_state *g,int target)
{if(target!=14&&target!=15)return EINVAL;return state_one_exit_or_enter_two(g,target);}
static int state_exit_two_run(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *result)
{
 if(g&&g->cancellations.two.active)return EBUSY;
 int e=ready_parents(g);if(e)return e;
 if(!g->state_two.active||g->state_service.current!=2)return EINVAL;
 if(g->state_two.hud_child&&g->state_two.hud_child->input_pending)return EBUSY;
 struct ssx3_game_services_owner *services=g->process->frontend->services;int present=0;
 if(g->state_two.stage==25){struct ssx3_game_view_process *c=&g->process->camera;
  if(c->frame_stack_index<=0||c->frame_stack_index>7)return ERANGE;
  int pause_top=g->pause_frame.stack_owned&&c->frame_stack_index==g->state_two.stack_depth+1&&c->frame_stack[c->frame_stack_index]==2;
  if(!pause_top&&(c->frame_stack_index!=g->state_two.stack_depth||c->frame_stack[c->frame_stack_index]!=1))return EBUSY;
  int32_t index=c->frame_stack[c->frame_stack_index-1];if(index<0||index>1)return ENOTSUP;
  --c->frame_stack_index;c->frame_flags=c->frame_flag_table[index];if(pause_top)g->pause_frame.stack_owned=0;
  g->state_two.entry_done=0;g->state_two.stage=26;}
 if(g->state_two.stage==26){int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_script_course_cancel_channel_owned_continue(g->state_two.script,0,&g->state_two,&retained,&child);
  if(retained)g->state_two.script_cancel_owned|=1u;else g->state_two.script_cancel_owned&=~1u;g->state_two.exit_pending=child.pending;if(child.operation_error&&!g->state_two.abort_error)g->state_two.abort_error=child.operation_error;
  if(child.cleanup_error&&!g->state_two.sound_cleanup_error)g->state_two.sound_cleanup_error=child.cleanup_error;
  if(!child.completed){if(e&&!child.pending&&!g->state_two.abort_error&&!g->state_two.sound_cleanup_error)g->state_two.abort_error=e;return e?e:EBUSY;}g->state_two.stage=27;if(e){if(!g->state_two.abort_error&&!g->state_two.sound_cleanup_error)g->state_two.abort_error=e;return e;}}
 if(g->state_two.stage==27){e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;g->state_two.stage=28;}
 if(g->state_two.stage==28){if(g->process->game_mode.selection.category!=4){
  int pending=0;e=ssx3_player_manager_transition_reset_owned_attempt(g->players,services,&g->state_two,&pending);g->state_two.reset_owned=g->players->transition_reset_owner==&g->state_two;g->state_two.exit_pending=pending;
  if(g->players->transition_reset_stage&&g->players->course_reset_owner==&g->state_two){
   if(g->players->course_reset_out.operation_error&&!g->state_two.abort_error)g->state_two.abort_error=g->players->course_reset_out.operation_error;
   if(g->players->course_reset_out.cleanup_error&&!g->state_two.sound_cleanup_error)g->state_two.sound_cleanup_error=g->players->course_reset_out.cleanup_error;
  }
  if(e)return e;g->players->state_flag_15=1;}g->state_two.stage=29;}
 if(g->state_two.stage==29){struct ssx3_native_game_audio *a=g->process->frontend->audio;if(!a||!a->owner)return ENODATA;
  int retained=0;struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_native_sound_context_start_gameplay_owned_continue(a->owner,g->players,&g->state_two,&retained,&child);
  g->state_two.sound_owned=retained;g->state_two.sound_pending=child.pending;g->state_two.exit_pending=child.pending;
  if(child.operation_error&&!g->state_two.abort_error)g->state_two.abort_error=child.operation_error;
  if(child.cleanup_error&&!g->state_two.sound_cleanup_error)g->state_two.sound_cleanup_error=child.cleanup_error;
  if(!child.completed){if(e&&!child.pending&&!g->state_two.abort_error&&!g->state_two.sound_cleanup_error)g->state_two.abort_error=e;return e?e:EBUSY;}if(e&&!g->state_two.abort_error&&!g->state_two.sound_cleanup_error)g->state_two.abort_error=e;g->state_two.stage=30;}
 if(g->state_two.stage!=30)return EINVAL;
 e=release_script(g);if(e)return g->state_two.abort_error?g->state_two.abort_error:e;
 result->operation_error=g->state_two.abort_error;result->cleanup_error=g->state_two.sound_cleanup_error;result->completed=1;
 e=g->state_two.abort_error?g->state_two.abort_error:g->state_two.sound_cleanup_error;memset(&g->state_two,0,sizeof g->state_two);return e;
}
int ssx3_gameplay_state_exit_two_owned_continue(struct ssx3_native_gameplay_state *g,const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!g||!caller||!retained||!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 *retained=g->state_two.exit_owner==caller;
 if(g->state_two.exit_owner&&!*retained)return EBUSY;
 if(!g->state_two.exit_owner&&g->state_two.stage>=26)return EBUSY;
 if(*retained&&(g->state_two.abort_error||g->state_two.sound_cleanup_error)){out->operation_error=g->state_two.abort_error;out->cleanup_error=g->state_two.sound_cleanup_error;return out->operation_error?out->operation_error:out->cleanup_error;}
 g->state_two.exit_pending=0;int e=state_exit_two_run(g,out);
 if(g->state_two.active&&g->state_two.stage>=26&&!g->state_two.exit_owner)g->state_two.exit_owner=caller;
 *retained=g->state_two.exit_owner==caller;
 if(*retained&&e&&!g->state_two.exit_pending&&!g->state_two.abort_error&&!g->state_two.sound_cleanup_error)g->state_two.abort_error=e;
 if(*retained){out->pending=g->state_two.exit_pending;out->operation_error=g->state_two.abort_error;out->cleanup_error=g->state_two.sound_cleanup_error;
  if(out->operation_error||out->cleanup_error)out->pending=0;}
 return e;
}
int ssx3_gameplay_state_exit_two(struct ssx3_native_gameplay_state *g)
{int retained=0;struct ssx3_sound_cancel_outcome out={0};return ssx3_gameplay_state_exit_two_owned_continue(g,g,&retained,&out);}
static int state_two_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!g->process||!g->players)return EINVAL;
 struct ssx3_runtime_cancel *c=&g->cancellations.two;
 ssx3_runtime_cancel_begin(c,g->state_two.error?g->state_two.error:g->state_two.abort_error);
 ssx3_runtime_cancel_cleanup(c,g->state_two.sound_cleanup_error);
 if(c->cursor==0){if(g->state_two.script&&g->state_two.script->course.channels_constructed){
   for(unsigned index=0;index<2;index++){unsigned bit=1u<<index;if(!(g->state_two.script_cancel_owned&bit))continue;
    struct ssx3_sound_cancel_outcome child={0};int e=ssx3_script_course_cancel_channel_join_owned_continue(g->state_two.script,index,&g->state_two,&child);ssx3_runtime_cancel_join(c,&child);
    if(!child.completed){int r=ssx3_runtime_cancel_pending(c,out,e);out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return r;}g->state_two.script_cancel_owned&=~bit;if(index==0)c->index=1;}
   if(!c->index){int retained=0;struct ssx3_sound_cancel_outcome child={0};int e=ssx3_script_course_cancel_channel_owned_continue(g->state_two.script,0,&g->state_two,&retained,&child);ssx3_runtime_cancel_join(c,&child);
    if(retained)g->state_two.script_cancel_owned|=1u;if(!child.completed){int r=ssx3_runtime_cancel_pending(c,out,e);out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return r;}c->index=1;}}
  c->index=0;c->cursor=1;}
 if(c->cursor==1){
  if(g->state_two.stage>=9&&g->state_two.stage<=11){
   if(!g->actor_registry||!g->actor_registry->script_loan)return ssx3_runtime_cancel_pending(c,out,ENODATA);
   struct ssx3_wscript_process *w=g->actor_registry->script_loan;
   if(w->course_exit_stage||w->challenge_enter_stage||w->course_restart_cancel.active){
    struct ssx3_sound_cancel_outcome child={0};int e=ssx3_wscript_course_restart_abort_continue(w,g,&child);
    ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
   }
  }
  if(g->state_two.hud_child){struct ssx3_sound_cancel_outcome child={0};
   int e=ssx3_gameplay_hud_retire_selected_context_continue(g,g->state_two.hud_child,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed){int r=ssx3_runtime_cancel_pending(c,out,e);out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return r;}g->state_two.hud_child=NULL;}c->cursor=2;}
 if(c->cursor==2){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_cancel_course_reset_owned_continue(g->players,&g->state_two,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed){int r=ssx3_runtime_cancel_pending(c,out,e);out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return r;}g->state_two.reset_owned=g->state_two.reset_pending=0;c->cursor=3;}
 if(c->cursor==3){struct ssx3_sound_cancel_outcome child={0};int e=g->players->phase_rebuild_owner==&g->state_two?ssx3_player_manager_cancel_phase_construction_owned_continue(g->players,&g->state_two,&child):ssx3_player_manager_cancel_phase_construction_continue(g->players,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed){int r=ssx3_runtime_cancel_pending(c,out,e);out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return r;}c->cursor=4;}
 if(c->cursor==4){
  if(g->state_two.stage>=29&&g->state_two.stage<=30){struct ssx3_native_sound_context *sound=
    g->process->frontend&&g->process->frontend->audio?g->process->frontend->audio->owner:NULL;
   if(!sound)return ssx3_runtime_cancel_pending(c,out,ENODATA);
   if(g->state_two.sound_owned){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_sound_context_cancel_gameplay_start_owned_continue(sound,&g->state_two,&child);
    ssx3_runtime_cancel_join(c,&child);if(!child.completed){int r=ssx3_runtime_cancel_pending(c,out,e);out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return r;}g->state_two.sound_owned=0;g->state_two.sound_pending=0;}
  }c->index=0;c->cursor=5;
 }
 if(g->state_two.entry_done){struct ssx3_game_view_process *camera=&g->process->camera;
  if(camera->frame_stack_index<=0||camera->frame_stack_index>7)return ssx3_runtime_cancel_pending(c,out,ERANGE);
  if(camera->frame_stack_index!=g->state_two.stack_depth||camera->frame_stack[camera->frame_stack_index]!=1)return ssx3_runtime_cancel_pending(c,out,EBUSY);
  int32_t index=camera->frame_stack[camera->frame_stack_index-1];if(index<0||index>1)return ssx3_runtime_cancel_pending(c,out,ENOTSUP);
  --camera->frame_stack_index;camera->frame_flags=camera->frame_flag_table[index];g->state_two.entry_done=0;
 }
 struct ssx3_sound_cancel_outcome release_out={0};int e=release_script_continue(g,&release_out);ssx3_runtime_cancel_join(c,&release_out);
  if(!release_out.completed)return ssx3_runtime_cancel_pending(c,out,e);
 if(g->state_service.current_present&&g->state_service.current==2)g->state_service.entry_incomplete=0;
 memset(&g->state_two,0,sizeof g->state_two);g->state_service.state_four_stage=0;return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_gameplay_state_abort_two_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{return state_two_abort_continue(g,out);}
int ssx3_gameplay_state_retire_two_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!g->module_stop_active)return EINVAL;return state_two_abort_continue(g,out);}
int ssx3_gameplay_state_abort_two(struct ssx3_native_gameplay_state *g)
{if(!g||!g->state_two.active)return EINVAL;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_state_abort_two_continue(g,&out);return out.operation_error?out.operation_error:e;}
int ssx3_gameplay_state_retire_two(struct ssx3_native_gameplay_state *g)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_state_retire_two_continue(g,&out);return out.operation_error?out.operation_error:e;}

int ssx3_gameplay_state_exit_two_owned_abort_continue(struct ssx3_native_gameplay_state *g,const void *caller,struct ssx3_sound_cancel_outcome *out)
{
 if(!g||!caller||!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!g->state_two.exit_owner){out->completed=1;return 0;}
 if(g->state_two.exit_owner!=caller)return EBUSY;
 return state_two_abort_continue(g,out);
}
