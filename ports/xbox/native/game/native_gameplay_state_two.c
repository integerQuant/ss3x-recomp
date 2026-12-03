#include "native_gameplay_state_transition.h"
#include "native_gameplay_owner.h"
#include "native_gameplay_actor_registry.h"
#include "native_gameplay_world.h"
#include "native_gameplay_hud_ui.h"
#include "native_gameplay_screen9.h"
#include "native_gameplay_viewport_effect.h"
#include "native_game_process_context.h"
#include "native_first_state_owner.h"
#include "native_game_view_layout.h"
#include "native_game_view.h"
#include "native_player_manager.h"
#include "native_game_services.h"
#include "native_game_services_data.h"
#include "native_script_runtime.h"
#include "native_script_course.h"
#include "native_wscript_process.h"
#include "native_replay_owner.h"
#include "native_sound_process.h"
#include "native_ui_update.h"
#include "native_ui_context.h"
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
static int release_script(struct ssx3_native_gameplay_state *g)
{
 if(!g->state_two.script)return 0;
 struct ssx3_native_game_process_context *p=g->process;int e=pthread_mutex_lock(&p->script_lock);if(e)return e;
 struct ssx3_native_script_runtime *r=g->state_two.script;
 if(p->script_runtime!=r||!r->phase_borrowers)e=EINVAL;
 else {--r->phase_borrowers;g->state_two.script=NULL;}
 int u=pthread_mutex_unlock(&p->script_lock);return e?e:u;
}
static int ready_parents(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->state_service.initialized||!g->process||!g->process->frontend||
    !g->process->frontend->services||!g->players||!g->views||!g->world||!g->replay||!g->ui||
    !g->actor_registry||!g->actor_registry->script_loan)return ENODATA;
 return 0;
}
static int state_one_exit_or_enter_two(struct ssx3_native_gameplay_state *g,int exit_target)
{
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
 case 1:e=ssx3_script_course_cancel_channel(g->state_two.script,1);if(e)return e;g->state_two.stage=2;break;
 case 2:e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;g->state_two.stage=3;break;
 case 3:if(!g->state_two.category){g->state_two.stage=100;break;}
  e=ssx3_player_manager_reset_for_course(g->players,services,1);if(e)return e;g->state_two.stage=4;break;
 case 100:e=ssx3_player_manager_rebuild_computers(g->players,services);if(e)return e;g->state_two.stage=101;break;
 case 101:e=ssx3_player_manager_reset_for_course(g->players,services,0);if(e)return e;g->state_two.stage=5;break;
 case 4:e=ssx3_native_replay_start_recording(g->replay);if(e)return e;g->state_two.stage=5;break;
 case 5:if(g->state_two.category!=4){e=ssx3_player_manager_transition_reset(g->players,services);if(e)return e;g->players->state_flag_15=1;}g->state_two.stage=6;break;
 case 6:e=ssx3_player_manager_set_ranking(g->players,0);if(e)return e;g->state_two.stage=7;break;
 case 7:if(g->state_two.category!=4){e=ssx3_player_manager_set_ranking(g->players,(g->state_two.category==0||g->state_two.category==5)?1:2);if(e)return e;}g->state_two.stage=8;break;
 case 8:e=ssx3_wscript_course_destroy_missions(w);if(e)return e;g->state_two.stage=9;break;
 case 9:e=ssx3_native_gameplay_course_input_reset(g);if(e)return e;g->state_two.stage=10;break;
 case 10:e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;g->state_two.stage=11;break;
 case 11:e=ssx3_wscript_course_exit_programs(w);if(e)return e;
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
  e=ssx3_game_services_player_state_borrow(services,&characters,&data);if(e)return e;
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
int ssx3_gameplay_state_exit_two(struct ssx3_native_gameplay_state *g)
{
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
 if(g->state_two.stage==26){e=ssx3_script_course_cancel_channel(g->state_two.script,0);if(e)return e;g->state_two.stage=27;}
 if(g->state_two.stage==27){e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;g->state_two.stage=28;}
 if(g->state_two.stage==28){if(g->process->game_mode.selection.category!=4){
  e=ssx3_player_manager_transition_reset(g->players,services);if(e)return e;g->players->state_flag_15=1;}g->state_two.stage=29;}
 if(g->state_two.stage==29){struct ssx3_native_game_audio *a=g->process->frontend->audio;if(!a||!a->owner)return ENODATA;
  int completed=0;e=ssx3_native_sound_context_start_gameplay(a->owner,g->players,&completed);
  if(!completed)return e?e:EBUSY;if(e&&!g->state_two.abort_error)g->state_two.abort_error=e;g->state_two.stage=30;}
 if(g->state_two.stage!=30)return EINVAL;
 e=release_script(g);if(e)return g->state_two.abort_error?g->state_two.abort_error:e;
 e=g->state_two.abort_error;memset(&g->state_two,0,sizeof g->state_two);return e;
}
/* Native fatal unwind after a failed Source callback. For an incomplete
 * D6070 there is no completed entry to replay or exit: retire only its real
 * published HUD child, and unwind the already executed D66D0 stack prefix.
 * Completed entry uses its real exit callback. Every earlier effect remains. */
static int abort_two(struct ssx3_native_gameplay_state *g,int exit_completed)
{
 if(!g||!g->state_two.active||!g->process||!g->players)return EINVAL;
 if(g->state_two.error&&!g->state_two.abort_error)g->state_two.abort_error=g->state_two.error;
 if(!(exit_completed&&g->state_two.stage>=25&&g->state_two.stage<=30)&&g->state_two.script&&g->state_two.script->course.channels_constructed){
  int canceled=ssx3_script_course_cancel_channel(g->state_two.script,0);
  if(canceled){if(canceled!=EBUSY&&canceled!=EAGAIN&&!g->state_two.abort_error)g->state_two.abort_error=canceled;return canceled;}
 }
 if(g->state_two.hud_child&&g->state_two.hud_child->input_pending){
  int x=ssx3_gameplay_screen9_retire_context(g,g->state_two.hud_child);
  if(x&&g->state_two.hud_child)return x;
  if(x&&!g->state_two.abort_error)g->state_two.abort_error=x;
 }
 if(exit_completed&&g->state_two.stage>=25&&g->state_two.stage<=30){
  int first=g->state_two.abort_error;int x=ssx3_gameplay_state_exit_two(g);
  if(x&&g->state_two.active)return x;
  g->state_service.state_four_stage=0;return first?first:x;
 }
 int e=ssx3_player_manager_cancel_course_reset(g->players);
 if(e&&g->players->course_reset_stage)return e;
 if(e&&!g->state_two.abort_error)g->state_two.abort_error=e;
 if(g->state_two.stage==100&&(g->players->phase_rebuild_stage||g->players->phase_construct.kind)){
  int x=ssx3_player_manager_cancel_phase_construction(g->players);
  if(g->players->phase_rebuild_stage||g->players->phase_construct.kind)return x?x:EBUSY;
  if(x&&!g->state_two.abort_error)g->state_two.abort_error=x;
 }
 /* D60C0 may have reached 10A730; its own retained partial stop must be
  * cancelled by its real owner, not mistaken for completed Sound work. */
 if(g->state_two.stage>=29&&g->state_two.stage<=30&&g->process->frontend&&g->process->frontend->audio&&g->process->frontend->audio->owner){
  struct ssx3_native_sound_context *sound=g->process->frontend->audio->owner;
  if(sound->gameplay_start.stage){
   if(sound->gameplay_start.manager!=g->players)return EBUSY;
   /* An already submitted FF2D0 must finish before Sound can release its
    * continuation. Consume only that pending stop, not later Source calls. */
   if(sound->player_special.pending_stop){
    if(sound->gameplay_start.stage!=7)return EBUSY;
    int consumed=0;int x=ssx3_sound_player_special_reset_attempt(sound,&sound->player_special,&consumed);
    if(!consumed)return x?x:EBUSY;if(x&&!e)e=x;
   }
   int x=ssx3_native_sound_context_cancel_gameplay_start(sound);if(x)return x;
  }
 }
 if(g->state_two.hud_child){
  int x=ssx3_gameplay_screen9_retire_context(g,g->state_two.hud_child);if(x)return x;
  g->state_two.hud_child=NULL;
 }
 if(g->state_two.entry_done){
  struct ssx3_game_view_process *c=&g->process->camera;
  if(c->frame_stack_index<=0||c->frame_stack_index>7)return ERANGE;
  if(c->frame_stack_index!=g->state_two.stack_depth||c->frame_stack[c->frame_stack_index]!=1)return EBUSY;
  int32_t index=c->frame_stack[c->frame_stack_index-1];if(index<0||index>1)return ENOTSUP;
  --c->frame_stack_index;c->frame_flags=c->frame_flag_table[index];
  g->state_two.entry_done=0;
 }
 int x=release_script(g);if(x)return g->state_two.abort_error?g->state_two.abort_error:x;
 if(e&&!g->state_two.abort_error)g->state_two.abort_error=e;
 e=g->state_two.abort_error;memset(&g->state_two,0,sizeof g->state_two);g->state_service.state_four_stage=0;return e;
}

int ssx3_gameplay_state_abort_two(struct ssx3_native_gameplay_state *g)
{return abort_two(g,1);}
int ssx3_gameplay_state_retire_two(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->module_stop_active)return EINVAL;
 return abort_two(g,0);
}
