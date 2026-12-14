#include "gameplay/gameplay_replay_ui.h"
#include "frontend/ui_engine.h"
#include "gameplay/gameplay_state_five.h"
#include "gameplay/gameplay_screen9.h"
#include "services/game_services_data.h"
#include "audio/sound_script_music.h"
#include "gameplay/gameplay_lodge_prompt.h"
#include "gameplay/gameplay_world_map.h"
#include "gameplay/game_view_process.h"
#include "audio/movie_owner.h"
#include "player/player_owner.h"
#include "frontend/ui_update.h"
#include "gameplay/gameplay_state_transition.h"
#include "gameplay/gameplay_owner.h"
#include "services/game_process_context.h"
#include "frontend/first_state_owner.h"
#include "services/game_music.h"
#include "gameplay/gameplay_world.h"
#include "gameplay/gameplay_course.h"
#include "gameplay/game_view_layout.h"
#include "gameplay/game_view.h"
#include "services/game_services.h"
#include "player/player_manager.h"
#include "gameplay/gameplay_schedule.h"
#include "player/player_owner.h"
#include "replay/replay_owner.h"
#include "replay/replay_timeline.h"
#include "player/player_lifecycle.h"
#include "grid/grid_sections.h"
#include "gameplay/transition_manager.h"
#include "services/renderer_numeric.h"
#include "services/process_callbacks.h"
#include "services/game_loop.h"
#include "scripts/script_runtime.h"
#include "scripts/script_course.h"
#include "scripts/wscript_process.h"
#include "scripts/wscript_missions.h"
#include "rendering/gameplay_actor_registry.h"
#include "gameplay/gameplay_course_input.h"
#include "rendering/game_effect_buckets.h"
#include "grid/avalanche_owner.h"
#include "player/player_process.h"
#include "physics/player_course_trigger.h"
#include "gameplay/game_view_controller.h"
#include "rendering/grid_crowd2d.h"
#include "rendering/grid_crowd3d.h"
#include "rendering/grid_effect_groups.h"
#include "frontend/ui_context_lookup.h"
#include "physics/sound_player_queue.h"
#include "audio/sound_player_special.h"
#include "audio/sound_process.h"
#include "audio/movie_owner.h"
#include "frontend/character_process.h"
#include <stdatomic.h>
#include <limits.h>
#include "frontend/fe_ui_context.h"
#include <string.h>
#include <errno.h>

int ssx3_gameplay_state_request_deferred(struct ssx3_native_gameplay_state *g,int32_t state,int32_t argument)
{
 if(!g||!g->state_service.initialized)return EINVAL;
 if((g->replay_restore_active||g->state_service.module_snapshot_active)||(g->replay_restore_damaged||g->state_service.module_snapshot_damaged))return EBUSY;
 if(g->state_service.entry_incomplete||g->state_service.hud_closing||g->state_service.course_transition_stage||g->state_service.state_one_stage||g->state_service.state_one_update_stage||g->state_three_update.stage||g->state_service.state_four_stage||g->state_service.state_six_stage)return EBUSY;
 g->state_service.pending=state;g->state_service.pending_argument=argument;return 0;
}

/* State4's derived vtable enters D4C50; CA020/CA030 are bare returns. */
static int request_four_from_two(struct ssx3_native_gameplay_state *,int32_t);
static int select_four_from_three(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_request_four(struct ssx3_native_gameplay_state *g,int32_t argument)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!g->state_service.initialized||!g->process||!g->process->frontend)return EINVAL;
 if(g->state_service.state_four_stage>=100){
  if(g->state_service.state_four_argument!=argument)return EBUSY;return select_four_from_three(g);
 }
 if(g->state_service.state_four_stage||(g->state_service.current_present&&g->state_service.current==2))return request_four_from_two(g,argument);
 if(g->state_service.current_present&&g->state_service.current==3){
  int e=ssx3_gameplay_state_request_deferred(g,4,argument);if(e)return e;
  return ssx3_gameplay_state_step_course_transition(g);
 }
 if(g->state_service.entry_incomplete||g->state_service.hud_closing||g->state_service.course_transition_stage||g->state_service.state_one_stage||g->state_service.state_one_update_stage)return EBUSY;
 if(g->state_service.phase_pending||g->state_service.phase_present||
    (g->state_service.current_present&&g->state_service.current!=4))return ENOTSUP;
 struct ssx3_native_first_state_process *f=g->process->frontend;
 if(!f->services||!g->players||!g->views||!g->replay||!g->ui)return ENODATA;
 /* CB080 writes pending and argument before invoking CAC90. */
 int e=ssx3_gameplay_state_request_deferred(g,4,argument);if(e)return e;
 int present=0;e=ssx3_game_services_kind_existing(f->services,7,&present);if(e)return e;
 /* CAC90 4BB70's kind-7 result is deliberately discarded. */
 if(!g->process->game_mode.replay_active&&g->state_service.state_block_214)return 0;
 /* The selected previous state-4 callback at +18 is the CA030 bare return. */
 g->state_service.previous=g->state_service.current;
 g->state_service.previous_present=g->state_service.current_present;
 g->state_service.current=4;g->state_service.current_present=1;g->state_service.entry_incomplete=1;
 g->state_service.pending=g->state_service.pending_argument=0;
 /* CA600 uses the actual renderer and World grid owned by GameModule. */
 struct ssx3_grid_sections *sections=g->world?&g->world->parent.grid.sections:NULL;
 unsigned second=0;
 if(g->views->camera_count==2){if(!g->views->owned_views[1])return ENODATA;
  if(g->views->owned_views[1]->view_index<0)return ERANGE;
  second=(unsigned)g->views->owned_views[1]->view_index;}
 e=ssx3_native_game_view_layout_update(g->views,f->renderer,sections,4,g->replay->state,second);if(e)return e;
 /* D4C50 entry, in original order; 155A0 is the existing state switch. */
 ssx3_player_manager_set_state(g->players,5);
 e=ssx3_game_services_kind_access(f->services,0,&present);if(e)return e;
 if(g->process->game_mode.selection.category!=4){g->players->state_flag_15=1;g->players->state_flag_8c=0;}
 int error=0;if(!ssx3_game_services_select_provider(f->services,1,&error))return error?error:EIO;
 if(g->replay->state==0||g->replay->state>=10){e=ssx3_native_ui_mark_primary_for_state(g->ui);if(e)return e;}
 g->state_service.entry_incomplete=0;return 0;
}


/* CB080/CAC90: update state2 before selecting the requested state4. */
static int request_four_from_two(struct ssx3_native_gameplay_state *g,int32_t argument)
{
 struct ssx3_native_first_state_process *f=g->process->frontend;
 if(!g->players||!g->views||!g->world||!g->replay||!g->ui||!f->services)return ENODATA;
 int e=0,present=0,native=0;
 if(g->state_service.state_four_stage&&g->state_service.state_four_argument!=argument)return EBUSY;
 if(!g->state_service.state_four_stage){
  if(!g->state_two.active||g->state_two.stage!=25||g->state_service.entry_incomplete||g->state_service.hud_closing)return EBUSY;
  g->state_service.pending=4;g->state_service.pending_argument=argument;
  e=ssx3_game_services_kind_existing(f->services,7,&present);if(e)return e;
  if(!g->process->game_mode.replay_active&&g->state_service.state_block_214)return 0;
  e=ssx3_gameplay_state_update_two(g);if(e)return e;
  if(g->state_service.pending!=4)return ENOTSUP; /* real ready requests state3 */
  g->state_service.state_four_argument=argument;g->state_service.state_four_stage=1;
 }
 if(g->state_service.state_four_stage==1){e=ssx3_gameplay_state_exit_two(g);if(e)return e;g->state_service.state_four_stage=2;}
 if(g->state_service.state_four_stage==2){
  g->state_service.previous=g->state_service.current;g->state_service.previous_present=g->state_service.current_present;
  g->state_service.current=4;g->state_service.current_present=1;g->state_service.pending=g->state_service.pending_argument=0;
  g->state_service.entry_incomplete=1;g->state_service.state_four_stage=3;
 }
 if(g->state_service.state_four_stage==3){unsigned second=0;
  if(g->views->camera_count==2){if(!g->views->owned_views[1]||g->views->owned_views[1]->view_index<0)return ENODATA;second=(unsigned)g->views->owned_views[1]->view_index;}
  e=ssx3_native_game_view_layout_update(g->views,f->renderer,&g->world->parent.grid.sections,4,g->replay->state,second);if(e)return e;
  g->state_service.state_four_stage=4;
 }
 if(g->state_service.state_four_stage==4){ssx3_player_manager_set_state(g->players,5);g->state_service.state_four_stage=5;}
 if(g->state_service.state_four_stage==5){e=ssx3_game_services_kind_access(f->services,0,&present);if(e)return e;
  if(g->process->game_mode.selection.category!=4){g->players->state_flag_15=1;g->players->state_flag_8c=0;}g->state_service.state_four_stage=6;}
 if(g->state_service.state_four_stage==6){if(!ssx3_game_services_select_provider(f->services,1,&native))return native?native:EIO;g->state_service.state_four_stage=7;}
 if(g->state_service.state_four_stage==7){if(g->replay->state==0||g->replay->state>=10){e=ssx3_native_ui_mark_primary_for_state(g->ui);if(e)return e;}
  g->state_service.entry_incomplete=0;g->state_service.state_four_stage=0;}
 return 0;
}

/* CAC90's selected State3 -> State4 branch. Admission/gate and D4B50, when
 * Source calls it, have already completed. CACC4 skips that update when a
 * pending target was present on entry. Values >=100 distinguish this native
 * continuation from the existing State2 -> State4 implementation. */
static int select_four_from_three(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->process||!g->process->frontend)return EINVAL;
 struct ssx3_native_first_state_process *f=g->process->frontend;
 if(!g->views||!g->world||!g->replay||!f->renderer)return ENODATA;
 if(!g->state_service.state_four_stage){
  if(!g->state_service.current_present||(g->state_service.current!=3&&g->state_service.current!=14&&g->state_service.current!=10&&g->state_service.current!=16)||
     (g->state_service.current==14&&!g->state_fourteen.active)||g->state_service.pending!=4||g->state_service.phase_present||g->state_service.phase_pending)return ENOTSUP;
  if(g->schedule.active&&g->state_service.current==3){
   int e=ssx3_gameplay_schedule_race_admit(g);if(e)return e;
   g->schedule.cameras.count=g->schedule.camera_mask=g->schedule.aligned=0;
  }
  g->state_service.state_four_argument=g->state_service.pending_argument;
  g->state_service.state_four_stage=100;
 }
 if(g->state_service.state_four_stage==100){
  if(g->state_service.current==16){int e=ssx3_gameplay_state_exit_sixteen(g);if(e)return e;}
  if(g->state_service.current==14){int e=ssx3_gameplay_state_exit_fourteen(g);if(e)return e;}
  if(g->state_service.current==10){int e=ssx3_gameplay_state_exit_ten(g);if(e)return e;}
  /* CA030 is the actual State3 exit: RET with no writes. */
  g->state_service.previous=g->state_service.current;g->state_service.previous_present=g->state_service.current_present;
  g->state_service.current=4;g->state_service.current_present=1;
  g->state_service.pending=g->state_service.pending_argument=0;
  g->state_service.entry_incomplete=1;g->state_service.state_four_stage=101;
 }
 if(g->state_service.state_four_stage==101){
  unsigned second=0;
  if(g->views->camera_count==2){if(!g->views->owned_views[1]||g->views->owned_views[1]->view_index<0)return ENODATA;
   second=(unsigned)g->views->owned_views[1]->view_index;}
  /* CA600's native layout validates before its first write and has no
   * failure after committing previous_mode; retry keeps the real cursor. */
  int e=ssx3_native_game_view_layout_update(g->views,f->renderer,&g->world->parent.grid.sections,4,g->replay->state,second);
  if(e)return e;g->state_service.state_four_stage=102;
 }
 if(g->state_service.state_four_stage==102){
  if(!g->players)return ENODATA;ssx3_player_manager_set_state(g->players,5);g->state_service.state_four_stage=103;
 }
 if(g->state_service.state_four_stage==103){
  if(!f->services)return ENODATA;int present=0;int e=ssx3_game_services_kind_access(f->services,0,&present);if(e)return e;
  if(g->process->game_mode.selection.category!=4){g->players->state_flag_15=1;g->players->state_flag_8c=0;}
  g->state_service.state_four_stage=104;
 }
 if(g->state_service.state_four_stage==104){int native=0;
  if(!ssx3_game_services_select_provider(f->services,1,&native))return native?native:EIO;
  g->state_service.state_four_stage=105;
 }
 if(g->state_service.state_four_stage==105){
  if(g->replay->state==0||g->replay->state>=10){int e=ssx3_native_ui_mark_primary_for_state(g->ui);if(e)return e;}
  g->state_service.entry_incomplete=0;g->state_service.state_four_stage=0;
  g->state_service.state_four_argument=0;return 0;
 }
 return EINVAL;
}
/* Fatal native unwind releases only this continuation. It does not undo
 * Source stores or claim that a failed layout/entry completed. */
int ssx3_gameplay_state_abort_four_from_three_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g)return EINVAL;
 if(g->state_service.state_four_stage&&(g->state_service.state_four_stage<100||g->state_service.state_four_stage>105))return EINVAL;
 g->state_service.state_four_stage=0;g->state_service.state_four_argument=0;
 if(g->state_service.current_present&&g->state_service.current==4)g->state_service.entry_incomplete=0;
 out->completed=1;return 0;
}
int ssx3_gameplay_state_abort_four_from_three(struct ssx3_native_gameplay_state *g)
{if(!g||g->state_service.state_four_stage<100||g->state_service.state_four_stage>105)return EINVAL;struct ssx3_sound_cancel_outcome out={0};return ssx3_gameplay_state_abort_four_from_three_continue(g,&out);}


/* CAC90's state-11 arm and D5E70. Phase callbacks and previous state-11
 * updates are separate methods, so they remain admitted only with backing. */
static int state14_course_transport_ready(const struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->course||!g->state_service.current_present||g->state_service.current!=14||
    !g->state_fourteen.active||g->state_fourteen.argument!=1||g->state_fourteen.phase!=3||
    !g->state_fourteen.preload_owned||g->state_fourteen.preload_started||!g->state_fourteen.script||
    !g->course->requests.transition_caller_active||g->course->requests.transition_state!=1||
    g->state_fourteen.target!=g->course->mapping.selection||g->state_service.course_transition_stage!=1)return 0;
 int32_t course=g->process->game_mode.selection.course;
 return course>=0&&course<23&&g->state_fourteen.target!=g->process->game_mode.map_catalog.course_id[course];
}
static int request_eleven(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_native_first_state_process *f=g->process->frontend;
 int e=0,present=0;
 if(!g->state_service.course_entry_stage){
  if(g->state_service.entry_incomplete||g->state_service.hud_closing)return EBUSY;
  if(g->state_service.phase_pending||g->state_service.phase_present||
     (g->state_service.current_present&&g->state_service.current!=4&&!state14_course_transport_ready(g)))return ENOTSUP;
  g->state_service.pending=11;g->state_service.pending_argument=0;
  g->state_service.course_entry_stage=1;
 }
 if(g->state_service.course_entry_stage==1){
  e=ssx3_game_services_kind_existing(f->services,7,&present);if(e)return e;
  if(!g->process->game_mode.replay_active&&g->state_service.state_block_214){
   g->state_service.course_entry_stage=0;return 0;
  }
  if(g->state_service.current_present&&g->state_service.current==14){
   if(!state14_course_transport_ready(g))return ENOTSUP;
   if(!g->course_phase.transport_loan){if(g->course_phase.script)return EBUSY;
    e=ssx3_gameplay_course_phase_acquire(g,&g->course_phase);if(e)return e;g->course_phase.transport_loan=1;}
   if(g->course_phase.script!=g->state_fourteen.script)return EINVAL;
   e=ssx3_gameplay_state_exit_fourteen(g);if(e)return e;
  }
  g->state_service.previous=g->state_service.current;
  g->state_service.previous_present=g->state_service.current_present;
  g->state_service.current=11;g->state_service.current_present=1;
  g->state_service.pending=g->state_service.pending_argument=0;
  g->state_service.entry_incomplete=1;g->state_service.course_entry_stage=2;
 }
 if(g->state_service.course_entry_stage==2){
  struct ssx3_grid_sections *sections=g->world?&g->world->parent.grid.sections:NULL;
  unsigned second=0;
  if(g->views->camera_count==2){
   if(!g->views->owned_views[1])return ENODATA;
   if(g->views->owned_views[1]->view_index<0)return ERANGE;
   second=(unsigned)g->views->owned_views[1]->view_index;
  }
  e=ssx3_native_game_view_layout_update(g->views,f->renderer,sections,11,g->replay->state,second);if(e)return e;
  g->state_service.course_entry_stage=3;
 }
 if(g->state_service.course_entry_stage==3){
  int native=0;if(!ssx3_game_services_select_provider(f->services,0,&native))return native?native:EIO;
  g->state_service.course_entry_stage=4;
 }
 if(g->state_service.course_entry_stage==4){
  if(!g->players)return ENODATA;
  e=ssx3_native_replay_reset_recording(g->replay,g->players->human_count);if(e)return e;
  g->state_service.course_entry_stage=5;
 }
 if(g->state_service.course_entry_stage==5){
  /* D5E93 discards the kind0 return; it does not invoke virtual-zero. */
  e=ssx3_game_services_kind_access(f->services,0,&present);if(e)return e;
  g->state_service.course_profile_index=0;g->state_service.course_entry_stage=6;
 }
 if(g->state_service.course_entry_stage==6){
  if(!g->process->game_mode.selection.session){
   e=ssx3_game_services_kind_access(f->services,1,&present);if(e)return e;
   if(!present)return ENODATA;
   g->state_service.course_entry_stage=7;
  }else g->state_service.course_entry_stage=8;
 }
 if(g->state_service.course_entry_stage==7){
  while((int32_t)g->state_service.course_profile_index<g->process->game_mode.selection.total){
   int native=0;
   if(!ssx3_game_services_profile_set_enabled(f->services,g->state_service.course_profile_index,0,&native))return native?native:EIO;
   ++g->state_service.course_profile_index;
  }
  g->state_service.course_entry_stage=8;
 }
 if(g->state_service.course_entry_stage==8){
  g->state_service.course_state=0;g->state_service.course_caller_error=0;g->state_service.entry_incomplete=0;
  g->state_service.course_entry_stage=0;
 }
 return 0;
}

/* C9DD0(10): the real pending-phase producer. */
int ssx3_gameplay_state_request_course_phase(struct ssx3_native_gameplay_state *g)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!g->state_service.initialized)return EINVAL;
 if((g->course_phase.script&&!g->course_phase.transport_loan)||g->state_service.phase_present)return EBUSY;
 if(g->course_phase.transport_loan&&(!g->course_phase.script||!g->state_service.current_present||g->state_service.current!=11))return EBUSY;
 g->state_service.phase_pending=10;return 0;
}

int ssx3_native_gameplay_course_transition_entry(struct ssx3_native_gameplay_state *g,int32_t course)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!g->state_service.initialized||!g->process||!g->process->frontend||course<0||course>=23)return EINVAL;
 struct ssx3_native_first_state_process *f=g->process->frontend;
 if(!f->services||!g->views||!g->players||!g->replay||!g->ui)return ENODATA;
 if(g->state_service.hud_closing)return EBUSY;
 if(g->state_service.course_transition_stage){
  if(g->state_service.course_transition_target!=course)return EBUSY;
 }else{g->state_service.course_transition_target=course;g->state_service.course_transition_stage=1;}
 int e=0,present=0;
 if(g->state_service.course_transition_stage==1){e=request_eleven(g);if(e)return e;g->state_service.course_transition_stage=2;}
 if(g->state_service.course_transition_stage==2){
  e=ssx3_game_services_kind_access(f->services,0,&present);if(e)return e;if(!present)return ENODATA;
  g->state_service.course_transition_stage=3;
 }
 if(g->state_service.course_transition_stage==3){
  /* DFD78 writes the real339228 selection before kind0 virtual-zero. */
  g->process->game_mode.selection.course=course;
  g->process->game_mode.event_selected=1;g->state_service.course_transition_stage=4;
 }
 if(g->state_service.course_transition_stage==4){
  int native=0;if(!ssx3_game_services_restore_active_selection_snapshot(f->services,&native))return native?native:EIO;
  g->state_service.course_transition_stage=5;
 }
 if(g->state_service.course_transition_stage==5){
  /* C9DD0 only writes +1F8. CAC90 owns selection and the phase callbacks. */
  e=ssx3_gameplay_state_request_course_phase(g);if(e)return e;g->state_service.course_transition_stage=0;
 }
 return 0;
}
int ssx3_gameplay_state_abort_course_transport_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!g->process||!g->process->callbacks||!g->course)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(!g->module_stop_active)return EBUSY;
 struct ssx3_runtime_cancel *c=&g->cancellations.transport;
 ssx3_runtime_cancel_begin(c,g->state_service.course_caller_error?g->state_service.course_caller_error:g->course_phase.course_caller_advance.error);
 struct ssx3_course_requests *r=&g->course->requests;
 if(c->cursor==0){if(g->state_service.course_caller_stage==2){
   if(!g->script_channels)return ssx3_runtime_cancel_pending(c,out,ENODATA);
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_script_course_cancel_channel_continue(g->script_channels,1,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
   memset(&g->course_phase.course_caller_advance,0,sizeof g->course_phase.course_caller_advance);g->state_service.course_caller_stage=0;
  }c->cursor=1;}
 if(c->cursor==1){if(g->state_service.course_caller_stage){
   if(g->state_service.course_caller_stage!=1)return ssx3_runtime_cancel_pending(c,out,EINVAL);
   if(r->select_phase||c->index){c->index=1;struct ssx3_sound_cancel_outcome child={0};
    int e=ssx3_course_requests_cancel_selection_continue(r,(unsigned)g->state_service.course_caller_target,1,7,&child);ssx3_runtime_cancel_join(c,&child);
    if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}
   g->state_service.course_caller_stage=0;
  }c->index=0;c->cursor=2;}
 if(c->cursor==2){
  if(g->state_service.course_transition_stage>5||g->state_service.course_entry_stage>8)return ssx3_runtime_cancel_pending(c,out,EINVAL);
  if((g->state_service.course_transition_stage>1||g->state_service.course_entry_stage>1)&&g->state_service.current_present&&g->state_service.current!=11&&g->state_service.current!=14&&g->state_service.current!=4)return ssx3_runtime_cancel_pending(c,out,ENOTSUP);
  if(g->state_service.current_present&&g->state_service.current==11)g->state_service.entry_incomplete=0;
  g->state_service.course_transition_stage=g->state_service.course_entry_stage=0;c->cursor=3;
 }
 struct ssx3_sound_cancel_outcome child={0};int e=ssx3_course_requests_cancel_pass_continue(r,&child);ssx3_runtime_cancel_join(c,&child);
 if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
 g->state_service.course_caller_error=0;return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_gameplay_state_abort_course_transport(struct ssx3_native_gameplay_state *g,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_gameplay_state_abort_course_transport_continue(g,&out);*completed=(int)out.completed;return out.operation_error?out.operation_error:e;
}
int ssx3_native_gameplay_course_transition_ready(struct ssx3_native_gameplay_state *g,int *ready)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!g->state_service.initialized||!ready)return EINVAL;
 *ready=0;
 if(g->state_service.phase_pending)return 0;
 if(!g->state_service.phase_present){*ready=1;return 0;}
 if(g->state_service.phase!=10)return ENOTSUP;
 /* A native failed entry cannot publish constructor-state5 as readiness. */
 if(g->course_phase.entry_stage!=6)return EBUSY;
 return ssx3_gameplay_course_phase_ready(&g->course_phase,ready);
}
int ssx3_native_gameplay_course_transition_finish(struct ssx3_native_gameplay_state *g,int notify)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!g->state_service.initialized)return EINVAL;
 /* E0860's notification calls PlayerManager virtual+10(3). Its producer and
  * effects remain distinct from the D5C6E/D5FC8 course transition. */
 if(notify)return ENOTSUP;
 return ssx3_gameplay_state_request_deferred(g,10,0);
}

/* CAC90's pending-phase arm only. Keep the actual callback child selected
 * across native entry failures; no state-update or phase-update is skipped
 * and reported completed by this bounded operation. */
int ssx3_gameplay_state_enter_course_phase(struct ssx3_native_gameplay_state *g)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!g->state_service.initialized||!g->constructed||!g->course)return EINVAL;
 if(g->state_service.course_transition_stage||g->state_service.entry_incomplete||g->state_service.hud_closing)return EBUSY;
 if(g->state_service.current_present&&g->state_service.current!=11)return ENOTSUP;
 if(g->state_service.phase_present){if(g->state_service.phase!=10)return ENOTSUP;}
 else{
  if(g->state_service.phase_pending!=10)return EINVAL;
  int e=0;if(!g->course_phase.script)e=ssx3_gameplay_course_phase_acquire(g,&g->course_phase);if(e)return e;
  g->state_service.phase=10;g->state_service.phase_present=1;g->state_service.phase_pending=0;
 }
 return ssx3_gameplay_course_phase_enter(g,&g->course_phase);
}
int ssx3_gameplay_state_cancel_course_phase_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!g->state_service.initialized)return EINVAL;
 if(g->activation.stage)return EBUSY;
 struct ssx3_runtime_cancel *c=&g->cancellations.phase;ssx3_runtime_cancel_begin(c,0);
 g->state_service.phase_pending=0;
 if(!g->state_service.phase_present)return ssx3_runtime_cancel_complete(c,out);
 if(g->state_service.phase!=10)return ssx3_runtime_cancel_pending(c,out,ENOTSUP);
 struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_course_phase_leave_continue(g,&g->course_phase,&child);
 ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
 g->state_service.phase=g->state_service.phase_present=0;return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_gameplay_state_cancel_course_phase(struct ssx3_native_gameplay_state *g)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_state_cancel_course_phase_continue(g,&out);return out.operation_error?out.operation_error:e;}


/* CAC90's selected phase and pending main state can both point at D4CC0.
 * The equality branch clears only the phase slot, without D4090. The retained
 * Script loan therefore belongs to the selected state until its real exit. */
int ssx3_gameplay_state_enter_ten(struct ssx3_native_gameplay_state *g)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(g&&g->activation.stage)return EBUSY;
 if(!g||!g->state_service.initialized||!g->constructed||!g->process||!g->process->frontend||!g->course||!g->views||!g->replay)return EINVAL;
 struct ssx3_gameplay_course_phase *p=&g->course_phase;
 if(g->state_service.course_transition_stage||g->state_service.hud_closing)return EBUSY;
 int from_six=g->state_service.current_present&&g->state_service.current==6&&g->state_service.pending==10;
 if(from_six){
  if(g->state_service.phase_present||g->state_service.phase_pending||p->script||
     (p->state10_exit_stage&&p->state10_exit_stage!=7)||p->state10_speech_pending||p->state10_speech.stream||p->state10_script_touched||p->state10_script_phase_owned||p->state10_script_play_pending)return ENOTSUP;
  int e=ssx3_gameplay_course_phase_acquire(g,p);if(e)return e;
  p->state10_select_stage=p->state10_entry_stage=p->state10_exit_stage=p->state10_exit_step=0;p->state10_entry_error=0;
 }
 if(!p->state10_select_stage){
  if(!from_six&&((g->state_service.current_present&&g->state_service.current!=11)||g->state_service.pending!=10||
     !g->state_service.phase_present||g->state_service.phase!=10||!p->script||p->entry_stage!=6||p->state!=5))return ENOTSUP;
  /* When current is state11, D4290 virtual+18 is a bare return.
   * A null current skips that callback at CADFF. */
  g->state_service.previous=g->state_service.current;
  g->state_service.previous_present=g->state_service.current_present;
  g->state_service.current=10;g->state_service.current_present=1;
  g->state_service.pending=g->state_service.pending_argument=0;
  g->state_service.phase=g->state_service.phase_present=0;
  g->state_service.entry_incomplete=1;p->state10_select_stage=1;p->transport_loan=0;
 }
 if(g->state_service.current!=10||!g->state_service.entry_incomplete||!p->script)return EINVAL;
 if(p->state10_select_stage==1){
  struct ssx3_native_first_state_process *f=g->process->frontend;
  struct ssx3_grid_sections *sections=g->world?&g->world->parent.grid.sections:NULL;
  unsigned second=0;
  if(g->views->camera_count==2){if(!g->views->owned_views[1])return ENODATA;
   if(g->views->owned_views[1]->view_index<0)return ERANGE;
   second=(unsigned)g->views->owned_views[1]->view_index;}
  int e=ssx3_native_game_view_layout_update(g->views,f->renderer,sections,10,g->replay->state,second);if(e)return e;
  p->state10_select_stage=2;
 }
 int e=ssx3_gameplay_course_state10_enter(g,p);if(e)return e;
 g->state_service.entry_incomplete=0;p->state10_select_stage=3;return 0;
}

int ssx3_gameplay_state_update_ten(struct ssx3_native_gameplay_state *g)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!g->state_service.current_present||g->state_service.current!=10||g->state_service.entry_incomplete)return EINVAL;
 return ssx3_gameplay_course_state10_update(g,&g->course_phase);
}
int ssx3_gameplay_state_exit_ten(struct ssx3_native_gameplay_state *g)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!g->state_service.current_present||g->state_service.current!=10||g->state_service.entry_incomplete)return EINVAL;
 if(g->state_service.pending!=1&&(g->state_service.pending!=4||g->state_service.pending_argument))return ENOTSUP;
 return ssx3_gameplay_course_state10_exit(g,&g->course_phase);
}

/* CAC90: the current D4CC0 update precedes its D5440 exit. A separately
 * completed D5440 component is accepted without replaying its effects. */
static int state_one_script_acquire(struct ssx3_native_gameplay_state *g)
{
 if(g->state_service.state_one_script)return 0;struct ssx3_native_game_process_context *p=g->process;
 int e=pthread_mutex_lock(&p->script_lock);if(e)return e;struct ssx3_native_script_runtime *r=p->script_runtime;
 if(p->script_retiring)e=EBUSY;else if(!r||r!=g->script_channels||r->channel_owner!=g||!r->course.channels_constructed)e=ENODATA;
 else if(r->phase_borrowers==UINT32_MAX)e=EOVERFLOW;else {++r->phase_borrowers;g->state_service.state_one_script=r;}
 int unlock=pthread_mutex_unlock(&p->script_lock);return e?e:unlock;
}
static int state_one_script_release_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 *out=(struct ssx3_sound_cancel_outcome){0};
 struct ssx3_native_script_runtime *r=g->state_service.state_one_script;if(!r){out->completed=1;return 0;}
 struct ssx3_native_game_process_context *p=g->process;int e=pthread_mutex_lock(&p->script_lock);if(e){out->cleanup_error=e;return e;}
 if(p->script_runtime!=r||!r->phase_borrowers)e=EINVAL;else {--r->phase_borrowers;g->state_service.state_one_script=NULL;out->completed=1;}
 int unlock=pthread_mutex_unlock(&p->script_lock);out->cleanup_error=unlock;return e?e:unlock;
}
static int state_thirteen_script_release(struct ssx3_native_gameplay_state *g);
static int course_restart_finish_sound(struct ssx3_native_gameplay_state *g);
int ssx3_gameplay_course_restart_finish_sound_owned_continue(struct ssx3_native_gameplay_state *g,const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!out||!retained)return EINVAL;*retained=0;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!caller)return EINVAL;
 if(g->course_restart.owner!=caller)return EBUSY;
 struct ssx3_sound_cancel_outcome saved=g->course_restart.retirement;g->course_restart.pending=0;
 int e=course_restart_finish_sound(g);
 if(g->course_restart.owner==caller){*retained=1;*out=g->course_restart.retirement;out->pending=g->course_restart.pending&&!out->operation_error&&!out->cleanup_error;}
 else if(!e){*out=saved;out->completed=1;}
 if(e&&*retained&&!out->pending&&!out->operation_error&&!out->cleanup_error){out->operation_error=e;g->course_restart.retirement.operation_error=e;}
 if(e&&*retained&&!out->pending&&!g->course_restart.error)g->course_restart.error=out->operation_error?out->operation_error:out->cleanup_error?out->cleanup_error:e;return e;
}
int ssx3_gameplay_course_restart_finish_sound(struct ssx3_native_gameplay_state *g)
{int retained=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_course_restart_finish_sound_owned_continue(g,g,&retained,&out);return out.completed&&out.operation_error?out.operation_error:e;}

static void state_thirteen_release_fields(struct ssx3_native_gameplay_state *g);
int ssx3_gameplay_state_enter_one(struct ssx3_native_gameplay_state *g)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!g->state_service.initialized||!g->process||!g->process->frontend||!g->players||!g->views||!g->replay)return EINVAL;
 struct ssx3_gameplay_course_phase *p=&g->course_phase;
 struct ssx3_native_first_state_process *f=g->process->frontend;
 struct ssx3_game_services_owner *services=f->services;
 struct ssx3_game_mode_process *mode=&g->process->game_mode;
 if(!services)return ENODATA;
 int e=0,present=0,native=0;g->state_service.state_one_entry_pending=0;
 if(g->state_service.state_one_entry_retirement.operation_error||g->state_service.state_one_entry_retirement.cleanup_error)return g->state_service.state_one_entry_retirement.operation_error?g->state_service.state_one_entry_retirement.operation_error:g->state_service.state_one_entry_retirement.cleanup_error;
 if(!g->state_service.state_one_stage){
  if(g->state_service.entry_incomplete||g->state_service.course_transition_stage||g->state_service.hud_closing)return EBUSY;
  int from_fifteen=g->state_service.current_present&&g->state_service.current==15&&g->state_service.pending==1&&!g->state_service.pending_argument&&g->state_fifteen.active;
  int from_four=g->state_service.current_present&&g->state_service.current==4&&
   g->state_service.pending==1&&(g->state_service.pending_argument==1||g->state_service.pending_argument==2);
  int from_game=g->state_service.current_present&&(g->state_service.current==2||g->state_service.current==3)&&
   g->state_service.pending==1&&(g->state_service.pending_argument==1||g->state_service.pending_argument==2);
  int from_thirteen=g->state_service.current_present&&g->state_service.current==13&&
   g->state_service.pending==1&&g->state_service.pending_argument==3&&g->state_thirteen.active&&g->state_thirteen.phase==3;
  if(!from_four&&!from_game&&!from_thirteen&&!from_fifteen&&(!g->state_service.current_present||g->state_service.current!=10||
   (g->state_service.pending?g->state_service.pending!=1||(g->state_service.pending_argument!=0&&g->state_service.pending_argument!=1):g->state_service.pending_argument!=0)))return ENOTSUP;
  if(g->state_service.phase_present||g->state_service.phase_pending)return ENOTSUP;
  e=ssx3_game_services_kind_existing(services,7,&present);if(e)return e;
  if(!mode->replay_active&&g->state_service.state_block_214)return 0;
  if(!from_four&&!from_game&&!from_thirteen&&!from_fifteen&&!p->state10_exit_stage){e=ssx3_gameplay_state_update_ten(g);if(e)return e;
   if(!g->state_service.pending)return 0;
   if(g->state_service.pending==4&&!g->state_service.pending_argument)return select_four_from_three(g);
   if(g->state_service.pending!=1||(g->state_service.pending_argument!=0&&g->state_service.pending_argument!=1))return ENOTSUP;}
  g->state_service.state_one_entry_argument=from_thirteen?3:(from_game||from_four||g->state_service.current==10)?g->state_service.pending_argument:0;g->state_service.state_one_stage=1;
 }
 if(g->state_service.state_one_stage==1){
  if(g->state_service.current==10){e=ssx3_gameplay_state_exit_ten(g);if(e)return e;}
  else if(g->state_service.current==2&&!g->state_service.state_one_exit_done){int retained=0;struct ssx3_sound_cancel_outcome child={0};
   e=ssx3_gameplay_state_exit_two_owned_continue(g,&g->state_service.state_one_stage,&retained,&child);g->state_service.state_one_exit_owned=retained;
   if(child.operation_error&&!g->state_service.state_one_entry_retirement.operation_error)g->state_service.state_one_entry_retirement.operation_error=child.operation_error;
   if(child.cleanup_error&&!g->state_service.state_one_entry_retirement.cleanup_error)g->state_service.state_one_entry_retirement.cleanup_error=child.cleanup_error;
   if(!child.completed){g->state_service.state_one_entry_pending=child.pending&&!g->state_service.state_one_entry_retirement.operation_error&&!g->state_service.state_one_entry_retirement.cleanup_error;return e?e:EBUSY;}
   g->state_service.state_one_exit_done=1;if(e||child.operation_error||child.cleanup_error)return child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;}
  else if(g->state_service.current==13){if(!g->timer)return ENODATA;e=state_thirteen_script_release(g);if(e)return e;g->timer->flags&=~8u;if(!g->timer->flags)g->timer->elapsed=0.0f;state_thirteen_release_fields(g);}
  else if(g->state_service.current==15){e=ssx3_gameplay_state_exit_fifteen(g);if(e)return e;}
  else if(g->state_service.current!=4&&g->state_service.current!=3)return ENOTSUP;
  g->state_service.previous=g->state_service.current;g->state_service.previous_present=g->state_service.current_present;
  g->state_service.current=1;g->state_service.current_present=1;
  g->state_service.pending=g->state_service.pending_argument=0;g->state_service.entry_incomplete=1;
  g->state_service.state_one_exit_done=0;g->state_service.state_one_stage=2;
 }
 if(g->state_service.state_one_stage==2){
  struct ssx3_grid_sections *sections=g->world?&g->world->parent.grid.sections:NULL;
  unsigned second=0;if(g->views->camera_count==2){if(!g->views->owned_views[1])return ENODATA;
   if(g->views->owned_views[1]->view_index<0)return ERANGE;second=(unsigned)g->views->owned_views[1]->view_index;}
  e=ssx3_native_game_view_layout_update(g->views,f->renderer,sections,1,g->replay->state,second);if(e)return e;
  g->state_service.state_one_stage=3;
 }
 /* D47E0 acquires kind0 and kind1, selects PlayerManager state3, resets
  * A6890(0), selects provider0 and performs EE890 before the assignments. */
 if(g->state_service.state_one_stage==3){e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;if(!present)return ENODATA;g->state_service.state_one_stage=4;}
 if(g->state_service.state_one_stage==4){e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;if(!present)return ENODATA;g->state_service.state_one_stage=5;}
 if(g->state_service.state_one_stage==5){ssx3_player_manager_set_state(g->players,3);g->state_service.state_one_stage=6;}
 if(g->state_service.state_one_stage==6){if(!g->timer)return ENODATA;g->timer->flags&=~1u;if(!g->timer->flags)g->timer->elapsed=0.0f;g->state_service.state_one_stage=7;}
 if(g->state_service.state_one_stage==7){if(!ssx3_game_services_select_provider(services,0,&native))return native?native:EIO;g->state_service.state_one_stage=8;}
 if(g->state_service.state_one_stage==8){e=ssx3_native_replay_reset_recording(g->replay,g->players->human_count);if(e)return e;g->state_service.state_one_stage=9;}
 if(g->state_service.state_one_stage==9){
  e=ssx3_game_mode_transition_delta(mode,&g->state_service.state_one_remaining);if(e)return e;
  g->state_service.state_one_index=g->players->human_count;
  int game_result=0;if(!ssx3_game_services_mode_variant(services,g->state_service.state_one_remaining,&game_result,&native))return native?native:EIO;
  g->state_service.state_one_stage=10;
 }
 if(g->state_service.state_one_stage==10){if(!ssx3_game_services_restore_active_selection_snapshot(services,&native))return native?native:EIO;g->state_service.state_one_stage=11;}
 if(g->state_service.state_one_stage==11){
  while(g->state_service.state_one_remaining>0){int32_t character,variant;
   e=ssx3_game_mode_transition_assignment(mode,(unsigned)g->state_service.state_one_index,&character,&variant);if(e)return e;
   e=ssx3_game_services_transition_selection(services,(unsigned)g->state_service.state_one_index,character,variant);if(e)return e;
   ++g->state_service.state_one_index;--g->state_service.state_one_remaining;
  }g->state_service.state_one_stage=12;
 }
 if(g->state_service.state_one_stage==12){if(!ssx3_game_services_commit_current_selection(services,&native))return native?native:EIO;g->state_service.state_one_stage=13;}
 if(g->state_service.state_one_stage==13){
  if(g->state_service.state_one_entry_argument==2||(g->state_service.state_one_entry_argument==1&&mode->selection.category!=4)){
   e=state_one_script_acquire(g);if(e)return e;
   struct ssx3_sound_cancel_outcome child={0};int retained=0;e=ssx3_script_course_cancel_channel_owned_continue(g->state_service.state_one_script,0,&g->state_service.state_one_stage,&retained,&child);
   g->state_service.state_one_cancel_owned=retained&&!child.completed;
   if(child.operation_error&&!g->state_service.state_one_entry_retirement.operation_error)g->state_service.state_one_entry_retirement.operation_error=child.operation_error;
   if(child.cleanup_error&&!g->state_service.state_one_entry_retirement.cleanup_error)g->state_service.state_one_entry_retirement.cleanup_error=child.cleanup_error;
   if(!child.completed){g->state_service.state_one_entry_pending=child.pending&&!g->state_service.state_one_entry_retirement.operation_error&&!g->state_service.state_one_entry_retirement.cleanup_error;return e?e:EBUSY;}
   g->state_service.state_one_stage=14;if(e||child.operation_error||child.cleanup_error)return child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;
  }else g->state_service.state_one_stage=17;
 }
 if(g->state_service.state_one_stage==14){e=g->state_service.state_one_entry_argument==2?ssx3_script_course_enqueue_restart(g->state_service.state_one_script,0):ssx3_script_course_enqueue_session(g->state_service.state_one_script,mode->selection.session);if(e)return e;g->state_service.state_one_script_touched=1;g->state_service.state_one_stage=15;}
 if(g->state_service.state_one_stage==15){
  if(!g->world||!g->world->render)return ENODATA;
  struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
  e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
  struct ssx3_script_selection_services selection={.players=g->players,.characters=characters,.service_data=data,.render=g->world->render,.sound=g->process->frontend->audio?g->process->frontend->audio->owner:NULL};
  e=ssx3_script_course_activate(g->state_service.state_one_script,0,&selection);if(e)return e;g->state_service.state_one_stage=16;
 }
 if(g->state_service.state_one_stage==16){struct ssx3_sound_cancel_outcome child={0};e=state_one_script_release_continue(g,&child);
  if(child.cleanup_error&&!g->state_service.state_one_entry_retirement.cleanup_error)g->state_service.state_one_entry_retirement.cleanup_error=child.cleanup_error;
  if(child.completed){g->state_service.state_one_script_touched=0;g->state_service.state_one_stage=17;}
  if(e||!child.completed)return e?e:EBUSY;
 }
 if(g->state_service.state_one_stage!=17)return EINVAL;
 g->state_service.state_one_mode=0;g->state_service.entry_incomplete=0;g->state_service.state_one_stage=0;g->state_service.state_one_entry_argument=0;return 0;
}

static int state_one_session0(struct ssx3_native_gameplay_state *g,struct ssx3_native_script_runtime *r)
{
 struct ssx3_game_services_owner *services=g->process->frontend->services;
 struct ssx3_game_mode_selection *selection=&g->process->game_mode.selection;
 unsigned *stage=&g->state_service.state_one_update_stage;int32_t mode=g->state_service.state_one_mode;
 int e=0,present=0,native=0;int32_t status=0;struct ssx3_native_file_result result={0};g->state_service.state_one_update_pending=0;
 int special=selection->category==4||(selection->category==5&&selection->event!=4)||(selection->category==6&&selection->event!=5);
 if(selection->category<0||selection->category>6)return ENOTSUP;
 if(!r||!r->course.channels_constructed||!g->timer||!g->players||!services)return ENODATA;
 if(!*stage){
  if(mode<3)g->timer->flags|=4u;
  e=ssx3_script_course_source_state(r,0,&status);if(e)return e;
  g->state_service.state_one_preamble=mode<3?(status==4?1u:0u):(status==3?2u:0u);*stage=20;
 }
 if(*stage==20){if(g->state_service.state_one_preamble){
   e=ssx3_script_course_pause(r,0,g->state_service.state_one_preamble==1,0);if(e)return e;}
  if(mode>=3){g->timer->flags&=~4u;if(!g->timer->flags)g->timer->elapsed=0.0f;}
  g->state_service.state_one_preamble=0;*stage=1;
 }
 if(mode<0||mode>3){*stage=0;return 0;}
 if(mode==0){int busy=0;e=ssx3_script_course_transition_busy(r,&busy);if(e)return e;
  if(!busy)g->state_service.state_one_mode=1;*stage=0;return 0;}
 if(mode==1){
  if(*stage==1){e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;*stage=2;}
  if(*stage==2){if(atomic_load(&r->execution_phase)==2||(g->state_service.state_one_touched&2u)||g->state_service.state_one_play_pending==2){
    struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
    e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
    if(!g->world||!g->world->render)return ENODATA;
    struct ssx3_script_selection_services ss={.players=g->players,.characters=characters,.service_data=data,.render=g->world->render,.sound=g->process->frontend->audio?g->process->frontend->audio->owner:NULL};
    int was_idle=r->course.channels[1].state!=3;int32_t old_phase=atomic_load(&r->execution_phase);
    int play_pending=0;e=ssx3_script_course_play_attempt(r,1,1,1,&ss,&play_pending);if(old_phase!=1&&atomic_load(&r->execution_phase)==1)g->state_service.state_one_phase_owned=2;
    if(was_idle&&r->course.channels[1].state==3)g->state_service.state_one_touched|=2u;
    if(e){g->state_service.state_one_play_pending=play_pending?2:0;g->state_service.state_one_update_pending=play_pending;return e;}g->state_service.state_one_play_pending=0;}*stage=3;}
  if(*stage==3){if(atomic_load(&r->execution_phase)==2||(g->state_service.state_one_touched&1u)||g->state_service.state_one_play_pending==1){
    struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
    e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
    if(!g->world||!g->world->render)return ENODATA;
    struct ssx3_script_selection_services ss={.players=g->players,.characters=characters,.service_data=data,.render=g->world->render,.sound=g->process->frontend->audio?g->process->frontend->audio->owner:NULL};
    int was_idle=r->course.channels[0].state!=3;int32_t old_phase=atomic_load(&r->execution_phase);
    int play_pending=0;e=ssx3_script_course_play_attempt(r,0,1,1,&ss,&play_pending);if(old_phase!=0&&atomic_load(&r->execution_phase)==0)g->state_service.state_one_phase_owned=1;
    if(was_idle&&r->course.channels[0].state==3)g->state_service.state_one_touched|=1u;
    if(e){g->state_service.state_one_play_pending=play_pending?1:0;g->state_service.state_one_update_pending=play_pending;return e;}g->state_service.state_one_play_pending=0;}*stage=4;}
  if(*stage==4){g->state_service.state_one_script_flag=atomic_load(&r->execution_phase)==1;*stage=5;}
  if(*stage==5){if(special)e=ssx3_player_manager_clear_frame_gate(g->players,0);else if(!selection->session){int retained=0;struct ssx3_sound_cancel_outcome child={0};
   e=ssx3_player_manager_rebuild_computers_owned_continue(g->players,services,&g->state_service.state_one_update_stage,&retained,&child);
   g->state_service.state_one_update_pending=child.pending;if(child.operation_error&&!g->state_service.state_one_update_retirement.operation_error)g->state_service.state_one_update_retirement.operation_error=child.operation_error;
   if(child.cleanup_error&&!g->state_service.state_one_update_retirement.cleanup_error)g->state_service.state_one_update_retirement.cleanup_error=child.cleanup_error;
   if(!child.completed)return e?e:EBUSY;}if(e)return e;*stage=6;}
  if(*stage==6){if(special){e=ssx3_player_manager_clear_frame_gate(g->players,1);if(e)return e;}
   else if(!selection->session&&!g->players->computer_count){e=ssx3_player_manager_append_actors(g->players,services,selection->category==0?0:2);if(e)return e;}*stage=7;}
  if(*stage==7){if(special)g->state_service.state_one_wait_gate=1;else if(!selection->session)g->players->state_flag_8c=0;*stage=8;}
  if(*stage==8){e=ssx3_player_manager_set_ranking(g->players,0);if(e)return e;*stage=9;}
  if(*stage==9){if(selection->category!=4){e=ssx3_player_manager_set_ranking(g->players,(selection->category==0||selection->category==5)?1:2);if(e)return e;}*stage=10;}
  g->state_service.state_one_mode=2;*stage=0;return 0;
 }
 if(mode==2){int ready=0;e=ssx3_player_manager_players_loaded(g->players,&ready);if(e)return e;
  if(!ready){e=ssx3_player_manager_load_first_pending(g->players);if(e)return e;*stage=0;return 0;}
  g->state_service.state_one_mode=3;*stage=0;return 0;}
 if(mode==3){
  if(*stage==1){e=ssx3_script_course_source_state(r,1,&status);if(e)return e;if(status){*stage=0;return 0;}
   if(g->players->computer_actor_count>0)g->players->state_flag_8c=1;
   if(g->players->computer_count>0)g->players->state_flag_15=1;*stage=2;}
  if(*stage==2){if(!ssx3_script_course_channel_state(r,0,&status,&result,&native))return native?native:EIO;
   if(status==2||(g->state_service.state_one_touched&1u)||g->state_service.state_one_play_pending==1){struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
    e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
    if(!g->world||!g->world->render)return ENODATA;
    struct ssx3_script_selection_services ss={.players=g->players,.characters=characters,.service_data=data,.render=g->world->render,.sound=g->process->frontend->audio?g->process->frontend->audio->owner:NULL};
    int was_idle=r->course.channels[0].state!=3;int32_t old_phase=atomic_load(&r->execution_phase);
    int play_pending=0;e=ssx3_script_course_play_attempt(r,0,!g->state_service.state_one_script_flag,1,&ss,&play_pending);if(old_phase!=0&&atomic_load(&r->execution_phase)==0)g->state_service.state_one_phase_owned=1;
    if(was_idle&&r->course.channels[0].state==3)g->state_service.state_one_touched|=1u;
    if(e){g->state_service.state_one_play_pending=play_pending?1:0;g->state_service.state_one_update_pending=play_pending;return e;}g->state_service.state_one_play_pending=0;*stage=0;return 0;}*stage=3;}
  if(*stage==3){e=ssx3_script_course_source_state(r,0,&status);if(e)return e;
   struct ssx3_script_channel *ch=&r->course.channels[0];if(ch->queue_read>=5)return ERANGE;
   int32_t group=(ch->queue_read==ch->queue_write&&!ch->queue_full)?28:ch->queue[ch->queue_read].filter_group;
   if(status&&group!=5){*stage=0;return 0;}*stage=4;}
  if(*stage==4){e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;*stage=5;}
  if(*stage==5){if(selection->category!=4){int retained=0;struct ssx3_sound_cancel_outcome child={0};
    e=ssx3_player_manager_reset_for_course_owned_continue(g->players,services,0,&g->state_service.state_one_update_stage,&retained,&child);g->state_service.state_one_reset_owned=retained;
    if(child.operation_error&&!g->state_service.state_one_update_retirement.operation_error)g->state_service.state_one_update_retirement.operation_error=child.operation_error;
    if(child.cleanup_error&&!g->state_service.state_one_update_retirement.cleanup_error)g->state_service.state_one_update_retirement.cleanup_error=child.cleanup_error;
    if(!child.completed){g->state_service.state_one_update_pending=child.pending&&!g->state_service.state_one_update_retirement.operation_error&&!g->state_service.state_one_update_retirement.cleanup_error;return e?e:EBUSY;}
    *stage=6;if(e||child.operation_error||child.cleanup_error)return child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;
    if(g->players->computer_count>0)g->players->state_flag_15=1;}else *stage=6;}
  if(*stage==6&&g->state_service.state_one_wait_gate){int a=0,b=0;
   e=ssx3_player_manager_frame_gate_ready(g->players,0,&a);if(e)return e;
   if(!a){*stage=0;return 0;}
   e=ssx3_player_manager_frame_gate_ready(g->players,1,&b);if(e)return e;
   if(!b){*stage=0;return 0;}
   int retained=0;struct ssx3_sound_cancel_outcome child={0};g->state_service.state_one_retire_call=1;e=ssx3_player_manager_retire_computers_for_phase_owned_continue(g->players,0,&g->state_service.state_one_update_stage,&retained,&child);g->state_service.state_one_retire_call=0;
   g->state_service.state_one_retire_owned=retained;
   if(child.operation_error&&!g->state_service.state_one_update_retirement.operation_error)g->state_service.state_one_update_retirement.operation_error=child.operation_error;
   if(child.cleanup_error&&!g->state_service.state_one_update_retirement.cleanup_error)g->state_service.state_one_update_retirement.cleanup_error=child.cleanup_error;
   if(!child.completed){g->state_service.state_one_update_pending=child.pending&&!g->state_service.state_one_update_retirement.operation_error&&!g->state_service.state_one_update_retirement.cleanup_error;return e?e:EBUSY;}
   if(e||child.operation_error||child.cleanup_error){*stage=7;return child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;}*stage=7;
  }else if(*stage==6)*stage=8;
  if(*stage==7){int retained=0;struct ssx3_sound_cancel_outcome child={0};g->state_service.state_one_retire_call=1;e=ssx3_player_manager_retire_computers_for_phase_owned_continue(g->players,1,&g->state_service.state_one_update_stage,&retained,&child);g->state_service.state_one_retire_call=0;
   g->state_service.state_one_retire_owned=retained;
   if(child.operation_error&&!g->state_service.state_one_update_retirement.operation_error)g->state_service.state_one_update_retirement.operation_error=child.operation_error;
   if(child.cleanup_error&&!g->state_service.state_one_update_retirement.cleanup_error)g->state_service.state_one_update_retirement.cleanup_error=child.cleanup_error;
   if(!child.completed){g->state_service.state_one_update_pending=child.pending&&!g->state_service.state_one_update_retirement.operation_error&&!g->state_service.state_one_update_retirement.cleanup_error;return e?e:EBUSY;}
   if(e||child.operation_error||child.cleanup_error){*stage=8;return child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;}g->state_service.state_one_wait_gate=0;*stage=8;}
  g->state_service.state_one_mode=4;
  if(g->state_service.state_one_target){g->state_service.pending=g->state_service.state_one_target;g->state_service.pending_argument=g->state_service.state_one_argument;}
  *stage=0;return 0;
 }
 return ENOTSUP;
}
int ssx3_gameplay_state_update_one(struct ssx3_native_gameplay_state *g)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!g->state_service.initialized||!g->process||!g->process->frontend||!g->state_service.current_present||g->state_service.current!=1||g->state_service.entry_incomplete)return EINVAL;
 struct ssx3_native_game_process_context *p=g->process;struct ssx3_native_script_runtime *r=NULL;
 if(!p->callbacks||!ssx3_process_callbacks_is_actor(p->callbacks))return EPERM;
 if(g->state_service.state_one_update_error)return g->state_service.state_one_update_error;
 if(g->state_service.state_one_update_retirement.operation_error||g->state_service.state_one_update_retirement.cleanup_error)return g->state_service.state_one_update_retirement.operation_error?g->state_service.state_one_update_retirement.operation_error:g->state_service.state_one_update_retirement.cleanup_error;
 g->state_service.state_one_update_pending=0;
 int e=pthread_mutex_lock(&p->script_lock);if(e)return e;
 if(p->script_retiring)e=EBUSY;
 else if(!p->script_runtime)e=ENODATA;
 else if(p->script_runtime->phase_borrowers==UINT32_MAX)e=EOVERFLOW;
 else {r=p->script_runtime;++r->phase_borrowers;}
 int unlock=pthread_mutex_unlock(&p->script_lock);if(e)return e;if(unlock)return unlock;
 g->state_service.state_one_source_owner=1;
 e=state_one_session0(g,r);
 /* No runtime pointer survives this call. Only stages still needing Script
  * block its channel retirement/unpublication until the callback resumes. */
 int lock=pthread_mutex_lock(&p->script_lock);if(lock)return lock;
 if(p->script_runtime!=r||!r->phase_borrowers){if(!e)e=EINVAL;}else --r->phase_borrowers;
 unlock=pthread_mutex_unlock(&p->script_lock);
 if(unlock&&!g->state_service.state_one_update_retirement.cleanup_error)g->state_service.state_one_update_retirement.cleanup_error=unlock;
 {
  if(!e&&!g->state_service.state_one_update_stage){g->state_service.state_one_source_owner=0;g->state_service.state_one_touched=0;g->state_service.state_one_phase_owned=0;}
  if(e&&!g->state_service.state_one_update_pending&&!g->state_service.state_one_update_retirement.operation_error&&!g->state_service.state_one_update_retirement.cleanup_error)g->state_service.state_one_update_error=e;
 }
 return e?e:unlock;
}

/* D5EF0. The Course owner holds +1B8 and +1C4. A partial E02C0
 * retains a native cursor after its real flag-clear, not another Source state. */
static int course_caller_continue(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_course_requests *r=&g->course->requests;
 if(g->state_service.course_caller_stage==2){
  if(!g->course_phase.transport_loan||g->course_phase.script!=g->script_channels)return ENODATA;
  struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
  int e=ssx3_game_services_player_state_borrow_marshaled(g->process->frontend->services,&characters,&data);if(e)return e;
  struct ssx3_script_selection_services selection={.players=g->players,.characters=characters,.service_data=data,
   .render=g->world->render,.sound=g->process->frontend->audio?g->process->frontend->audio->owner:NULL};
  e=ssx3_script_course_transition_advance(g->script_channels,&selection,&g->course_phase.course_caller_advance);if(e)return e;
  g->state_service.course_caller_target=g->course->mapping.selection;r->transition_caller_active=0;
  g->state_service.course_caller_stage=1;
 }
 if(g->state_service.course_caller_stage!=1)return EINVAL;
 int e=ssx3_course_requests_select(r,(unsigned)g->state_service.course_caller_target,1,7);if(e)return e;
 g->state_service.course_state=2;g->state_service.course_caller_stage=0;return 0;
}
static int course_caller_update(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_course_requests *r=&g->course->requests;
 struct ssx3_grid_sections *sections=&g->world->parent.grid.sections;
 if(g->state_service.course_caller_error)return g->state_service.course_caller_error;
 if(g->state_service.course_caller_stage)return course_caller_continue(g);
 if(!r->transition_caller_active)return 0;
 if(!g->views||!g->views->owned_views[0]||!g->views->owned_views[0]->constructed||
    !g->players||!g->process->frontend->game_loop||!g->process->callbacks)return ENODATA;
 unsigned view=g->views->owned_views[0]->view_index==0?1u:0u;
 if(g->state_service.course_state==0){
  int ready=0;int32_t target=g->course->mapping.selection;
  if(target<0||target>=23)return EINVAL;
  int e=ssx3_course_requests_ready(r,(unsigned)target,&ready);if(e||!ready)return e;
  if(g->players->human_count<1||!g->players->humans[0])return ENODATA;
  float position[4];e=ssx3_player_course_stream_position(g->players->humans[0],position);if(e)return e;
  sections->views[view].enabled=1;
  e=ssx3_grid_sections_set_view(sections,view,position,45000.0f);if(e)return e;
  g->state_service.course_state=1;return 0;
 }
 if(g->state_service.course_state!=1)return 0;
 uint32_t ticks=atomic_load_explicit(&g->process->frontend->game_loop->game_updates,memory_order_relaxed);
 uint32_t elapsed=atomic_load_explicit(&g->process->callbacks->elapsed_ticks,memory_order_relaxed);
 int32_t tick_signed,elapsed_signed;memcpy(&tick_signed,&ticks,4);memcpy(&elapsed_signed,&elapsed,4);
 float distance;int written=0;
 int e=ssx3_grid_sections_query_view(sections,view,tick_signed,elapsed_signed,&distance,&written);
 if(e){g->state_service.course_caller_error=e;return e;}
 /* Original reads an unwritten stack output if the view was disabled. */
 if(!written)return ENOTSUP;
 if(ssx3_native_original_compare_f32(distance,20000.0f)!=SSX3_NUM_LESS)return 0;
 struct ssx3_transition_manager *transition=g->transition[0];
 if(!transition)return ENODATA;
 /* virtual+1C -> 14F480 reads both +5C/+5D; +40 is active. */
 if((transition->show_capture&&transition->capture_pending_draw)||transition->active)return 0;
 if(!g->script_channels||g->script_channels->channel_owner!=g)return ENODATA;
 int busy=0;e=ssx3_script_course_transition_busy(g->script_channels,&busy);if(e||busy)return e;
 if(g->course_phase.transport_loan){g->state_service.course_caller_stage=2;return course_caller_continue(g);}
 e=ssx3_script_course_transition_advance_empty(g->script_channels);if(e)return e;
 g->state_service.course_caller_target=g->course->mapping.selection;
 r->transition_caller_active=0;g->state_service.course_caller_stage=1;
 e=ssx3_course_requests_select(r,(unsigned)g->state_service.course_caller_target,1,7);if(e)return e;
 g->state_service.course_state=2;g->state_service.course_caller_stage=0;return 0;
}

static int select_six(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_native_first_state_process *f=g->process->frontend;
 if(!g->views||!g->world||!g->replay||!f->renderer)return ENODATA;
 if(!g->state_service.state_six_stage){
  if(!g->state_service.current_present||(g->state_service.current!=2&&g->state_service.current!=3&&g->state_service.current!=4&&g->state_service.current!=7&&g->state_service.current!=14&&g->state_service.current!=16)||
     (g->state_service.current==14&&!g->state_fourteen.active)||(g->state_service.current==7&&!g->state_seven.active)||g->state_service.pending!=6||
     g->state_service.phase_present||g->state_service.phase_pending||g->state_service.entry_incomplete||g->state_service.hud_closing)return ENOTSUP;
  if(g->state_service.current==2){if(!g->state_two.active||g->state_two.stage!=25)return EBUSY;g->state_service.state_six_stage=10;}
  else g->state_service.state_six_stage=11;
 }
 if(g->state_service.state_six_stage==10){int e=ssx3_gameplay_state_exit_two(g);if(e)return e;g->state_service.state_six_stage=11;}
 if(g->state_service.state_six_stage==11){
  if(g->state_service.current==7){int e=ssx3_native_ui_mark_primary_for_state(g->ui);if(e)return e;g->state_seven.active=0;}
  if(g->state_service.current==16){int e=ssx3_gameplay_state_exit_sixteen(g);if(e)return e;}
  if(g->state_service.current==14){int e=ssx3_gameplay_state_exit_fourteen(g);if(e)return e;}
  g->state_service.previous=g->state_service.current;g->state_service.previous_present=1;
  g->state_service.current=6;g->state_service.pending=g->state_service.pending_argument=0;
  g->state_service.entry_incomplete=1;g->state_service.state_six_stage=1;
 }
 if(g->state_service.state_six_stage==1){unsigned second=0;
  if(g->views->camera_count==2){if(!g->views->owned_views[1]||g->views->owned_views[1]->view_index<0)return ENODATA;
   second=(unsigned)g->views->owned_views[1]->view_index;}
  int e=ssx3_native_game_view_layout_update(g->views,f->renderer,&g->world->parent.grid.sections,6,g->replay->state,second);if(e)return e;
  g->state_service.state_six_stage=2;
 }
 if(g->state_service.state_six_stage==2){g->state_service.pending=10;g->state_service.pending_argument=0;
  g->state_service.entry_incomplete=0;g->state_service.state_six_stage=0;}
 return 0;
}

int ssx3_gameplay_state_abort_six_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g)return EINVAL;
 if(!g->state_service.state_six_stage){out->completed=1;return 0;}
 if(g->state_service.state_six_stage==10&&g->state_two.active)return EBUSY;
 if(g->state_service.state_six_stage<10&&(g->state_service.current!=6||!g->state_service.entry_incomplete))return EINVAL;
 g->state_service.state_six_stage=0;g->state_service.entry_incomplete=0;out->completed=1;return 0;
}
int ssx3_gameplay_state_abort_six(struct ssx3_native_gameplay_state *g)
{if(!g||!g->state_service.state_six_stage)return EINVAL;struct ssx3_sound_cancel_outcome out={0};return ssx3_gameplay_state_abort_six_continue(g,&out);}


static int course_restart_script_acquire(struct ssx3_native_gameplay_state *g)
{
 if(g->course_restart.script)return 0;struct ssx3_native_game_process_context *p=g->process;
 int e=pthread_mutex_lock(&p->script_lock);if(e)return e;struct ssx3_native_script_runtime *r=p->script_runtime;
 if(p->script_retiring)e=EBUSY;else if(!r||r!=g->script_channels||r->channel_owner!=g||!r->course.channels_constructed)e=ENODATA;
 else if(r->phase_borrowers==UINT32_MAX)e=EOVERFLOW;else {++r->phase_borrowers;g->course_restart.script=r;}
 int unlock=pthread_mutex_unlock(&p->script_lock);return e?e:unlock;
}
static int course_restart_script_release_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 *out=(struct ssx3_sound_cancel_outcome){0};
 struct ssx3_native_script_runtime *r=g->course_restart.script;if(!r){out->completed=1;return 0;}struct ssx3_native_game_process_context *p=g->process;
 int e=pthread_mutex_lock(&p->script_lock);if(e){out->cleanup_error=e;return e;}
 if(p->script_runtime!=r||!r->phase_borrowers)e=EINVAL;else {--r->phase_borrowers;g->course_restart.script=NULL;out->completed=1;}
 int unlock=pthread_mutex_unlock(&p->script_lock);out->cleanup_error=unlock;return e?e:unlock;
}
static int course_restart_script_release(struct ssx3_native_gameplay_state *g)
{struct ssx3_sound_cancel_outcome out={0};return course_restart_script_release_continue(g,&out);}
static int course_restart_wscript_continue(struct ssx3_native_gameplay_state *g,unsigned kind,int *completed)
{
 struct ssx3_sound_cancel_outcome child={0};int retained=0;
 int e=ssx3_wscript_course_initialize_owned_continue(g->actor_registry->script_loan,g->process,&g->course_restart,kind,&retained,&child);
 g->course_restart.script_reset_owned=retained;*completed=child.completed;
 if(child.operation_error&&!g->course_restart.retirement.operation_error)g->course_restart.retirement.operation_error=child.operation_error;
 if(child.cleanup_error&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=child.cleanup_error;
 g->course_restart.pending=child.pending&&!g->course_restart.retirement.operation_error&&!g->course_restart.retirement.cleanup_error;
 int error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;
 if(error&&!g->course_restart.pending&&!g->course_restart.error)g->course_restart.error=error;
 return error?error:child.completed?0:EBUSY;
}
static int course_restart_body(struct ssx3_native_gameplay_state *g)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!g->process||!g->process->frontend||!g->process->frontend->services||!g->players||
    !g->actor_registry||!g->actor_registry->script_loan)return ENODATA;
 struct ssx3_wscript_process *script=g->actor_registry->script_loan;int e=0;
 if(g->course_restart.error)return g->course_restart.error;g->course_restart.pending=0;
 if(!g->course_restart.stage){if(script->course_reset_stage||g->process->avalanche.clear_active||g->process->avalanche.install)return EBUSY;
  int retained=0;struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_native_gameplay_course_input_restart_owned_continue(g,&g->course_restart,&retained,&child);g->course_restart.input_owned=(unsigned)retained;
  if(child.operation_error&&!g->course_restart.retirement.operation_error)g->course_restart.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){g->course_restart.pending=child.pending&&!g->course_restart.retirement.operation_error&&!g->course_restart.retirement.cleanup_error;return e?e:EBUSY;}
  if(e||child.operation_error||child.cleanup_error)return e?e:child.operation_error?child.operation_error:child.cleanup_error;
  g->course_restart.stage=1;}
 if(g->course_restart.stage==1){int done=0;e=course_restart_wscript_continue(g,1,&done);if(done)g->course_restart.stage=2;if(e)return e;if(!done)return EBUSY;}
 if(g->course_restart.stage==2){struct ssx3_game_effect_buckets *b=&g->process->effect_buckets;
  if(!g->actor_registry||b->actor_owner[1]!=&g->actor_registry->actors)return ENODATA;
  struct ssx3_grid_actor_bucket *bucket=&g->actor_registry->actors.buckets[1];
  if(!g->course_restart.merge_owned&&(bucket->merge_owner||bucket->merge_active||bucket->retiring))return EBUSY;
  if(b->merge_active||b->retiring)return EBUSY;
  struct ssx3_sound_cancel_outcome child={0};e=ssx3_grid_actor_process_flush_outcome(&g->actor_registry->actors,1,&g->course_restart,&child);
  if(bucket->merge_owner==&g->course_restart)g->course_restart.merge_owned=1;if(child.completed)g->course_restart.merge_owned=0;
  if(child.operation_error&&!g->course_restart.retirement.operation_error)g->course_restart.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){g->course_restart.pending=child.pending&&!g->course_restart.retirement.operation_error&&!g->course_restart.retirement.cleanup_error;return e?e:EBUSY;}
  g->course_restart.stage=3;if(e||child.operation_error||child.cleanup_error){g->course_restart.error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;return g->course_restart.error;}}
 while(g->course_restart.stage==3||g->course_restart.stage==4){unsigned index=g->course_restart.stage==3?1:8;
  struct ssx3_game_effect_buckets *b=&g->process->effect_buckets;if(!g->actor_registry||b->actor_owner[index]!=&g->actor_registry->actors)return ENODATA;
  if(b->retiring||b->merge_active||b->merging)return EBUSY;
  struct ssx3_sound_cancel_outcome child={0};int retained=0;
  e=ssx3_grid_actor_process_retire_all_owned_continue(&g->actor_registry->actors,index,&g->course_restart,&retained,&child);
  g->course_restart.clear_owned=retained?index:0;
  if(child.operation_error&&!g->course_restart.retirement.operation_error)g->course_restart.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=child.cleanup_error;
  if(child.operation_error&&!b->retire_operation_error)b->retire_operation_error=child.operation_error;
  if(child.cleanup_error&&!b->retire_cleanup_error)b->retire_cleanup_error=child.cleanup_error;
  if(!child.completed){g->course_restart.pending=child.pending&&!g->course_restart.retirement.operation_error&&!g->course_restart.retirement.cleanup_error;return e?e:EBUSY;}
  if(!b->first_error)b->first_error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;
  ++g->course_restart.stage;if(e||child.operation_error||child.cleanup_error){g->course_restart.error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;return g->course_restart.error;}}
 if(g->course_restart.stage==5){
  if(g->schedule.active||g->schedule.starting||g->schedule.aborting){
   if(!g->schedule.aborting&&g->actor_registry->actors.physics_owner==&g->schedule){
    if(g->schedule.running||g->schedule.stage||g->schedule.legacy)return EBUSY;
    int done=0;e=ssx3_grid_actor_physics_end(&g->actor_registry->actors,&g->schedule,&done);
    if(e||!done)return e?e:EPROTO;
   }
   struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_schedule_abort_continue(g,&child);
   if(child.operation_error&&!g->course_restart.retirement.operation_error)g->course_restart.retirement.operation_error=child.operation_error;
   if(child.cleanup_error&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=child.cleanup_error;
   if(!child.completed){g->course_restart.pending=child.pending&&!child.operation_error&&!child.cleanup_error;return e?e:EBUSY;}
   if(e||child.operation_error||child.cleanup_error)return child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;
  }
  ssx3_gameplay_presentation_reset(&g->schedule);
  ssx3_player_manager_set_state(g->players,3);g->course_restart.stage=6;
 }
 if(g->course_restart.stage==6){int retained=0;struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_avalanche_clear_definitions_owned_continue(&g->process->avalanche,&g->course_restart,&retained,&child);g->course_restart.avalanche_owned=retained;
  if(child.operation_error&&!g->course_restart.retirement.operation_error)g->course_restart.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){g->course_restart.pending=child.pending&&!g->course_restart.retirement.operation_error&&!g->course_restart.retirement.cleanup_error;return e?e:EBUSY;}
  g->course_restart.stage=7;if(e||child.operation_error||child.cleanup_error){g->course_restart.error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;return g->course_restart.error;}}
 if(g->course_restart.stage==7){if(!g->views||g->views->active_count>2||g->views->active_count>g->views->camera_count)return ENODATA;
  g->course_restart.tick=ssx3_player_manager_tick(g->players);g->course_restart.view=0;g->course_restart.stage=8;}
 if(g->course_restart.stage==8){while(g->course_restart.view<g->views->active_count){
  struct ssx3_game_view *view=g->views->owned_views[g->course_restart.view];if(!view)return ENODATA;
  e=ssx3_game_view_reset_active(view,g->course_restart.tick,&g->course_restart.view_stage);
  if(e){g->course_restart.error=e;return e;}g->course_restart.view_stage=0;++g->course_restart.view;}
  g->course_restart.stage=9;}
 if(g->course_restart.stage==9){if(!g->world)return ENODATA;e=ssx3_native_grid_actor_activate_objects(&g->world->parent.grid);if(e)return e;g->course_restart.stage=10;}
 if(g->course_restart.stage==10){if(!g->replay)return ENODATA;e=ssx3_native_replay_reset_recording(g->replay,g->players->human_count);if(e)return e;g->course_restart.view=0;g->course_restart.stage=11;}
 if(g->course_restart.stage==11){e=course_restart_script_acquire(g);if(e)return e;while(g->course_restart.view<2){
  struct ssx3_sound_cancel_outcome child={0};int retained=0;e=ssx3_script_course_cancel_channel_owned_continue(g->course_restart.script,g->course_restart.view,&g->course_restart,&retained,&child);
  if(retained)g->course_restart.script_touched|=1u<<g->course_restart.view;else g->course_restart.script_touched&=~(1u<<g->course_restart.view);
  if(child.operation_error&&!g->course_restart.retirement.operation_error)g->course_restart.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){g->course_restart.pending=child.pending&&!g->course_restart.retirement.operation_error&&!g->course_restart.retirement.cleanup_error;return e?e:EBUSY;}
  ++g->course_restart.view;if(e||child.operation_error||child.cleanup_error){g->course_restart.error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;return g->course_restart.error;}}
  g->course_restart.view=0;g->course_restart.stage=12;}
 if(g->course_restart.stage==12){while(g->course_restart.view<2){struct ssx3_sound_cancel_outcome child={0};
  int retained=0;e=ssx3_script_course_reset_gameplay_channel_owned_continue(g->course_restart.script,g->course_restart.view+2,&g->course_restart,&retained,&child);
  if(retained)g->course_restart.script_touched|=1u<<(g->course_restart.view+2);else g->course_restart.script_touched&=~(1u<<(g->course_restart.view+2));
  if(child.operation_error&&!g->course_restart.retirement.operation_error)g->course_restart.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){g->course_restart.pending=child.pending&&!g->course_restart.retirement.operation_error&&!g->course_restart.retirement.cleanup_error;return e?e:EBUSY;}
  ++g->course_restart.view;if(e||child.operation_error||child.cleanup_error){g->course_restart.error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;return g->course_restart.error;}}
  e=course_restart_script_release(g);if(e)return e;g->course_restart.view=0;g->course_restart.stage=13;}
 if(g->course_restart.stage==13){e=ssx3_player_course_trigger_restart(&g->process->player.course_triggers,&g->course_restart.trigger_stage,&g->course_restart.trigger_index);if(e)return e;
  g->course_restart.view=0;g->course_restart.view_stage=0;g->course_restart.stage=14;}
 if(g->course_restart.stage==14){while(g->course_restart.view<g->views->camera_count){struct ssx3_game_view *v=g->views->owned_views[g->course_restart.view];
  if(!v||!v->controller)return ENODATA;
  if(!g->course_restart.view_stage){struct ssx3_game_view_chase_controller *controller=v->controller;
   int available=controller->algorithms&&!controller->pending_algorithm&&!controller->algorithms->retiring&&!controller->replay_busy;
   e=ssx3_game_view_controller_restart(controller,g->course_restart.tick);
   if(e){if(available&&(controller->pending_algorithm||(controller->algorithms&&controller->algorithms->retiring)))g->course_restart.view_selection_owned=1;g->course_restart.error=e;return e;}g->course_restart.view_stage=1;}
  if(g->course_restart.view_stage==1){e=ssx3_game_view_controller_reset(v->controller,g->course_restart.tick);if(e){g->course_restart.error=e;return e;}g->course_restart.view_stage=2;}
  v->field_44c=0;if(!g->course_restart.view)v->flag_481=1;g->course_restart.view_stage=0;++g->course_restart.view;}
  g->course_restart.stage=15;}
 if(g->course_restart.stage==15){if(!g->crowd2d)return ENODATA;e=ssx3_grid_crowd2d_restart(g->crowd2d);if(e)return e;g->course_restart.stage=16;}
 if(g->course_restart.stage==16){if(!g->crowd3d)return ENODATA;e=ssx3_grid_crowd3d_restart(g->crowd3d);if(e)return e;g->course_restart.stage=17;}
 if(g->course_restart.stage==17){if(!g->effect_groups)return ENODATA;e=ssx3_grid_effect_groups_restart(g->effect_groups);if(e)return e;g->course_restart.stage=18;}
 if(g->course_restart.stage==18){if(!g->ui)return ENODATA;struct ssx3_ui_context *h=ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"));
  if(h){int32_t result=0,native=0;if(!h->ops||!h->ops->context_event)return ENOTSUP;if(!h->ops->context_event(h,7,0,&result,&native))return native?native:EIO;}
  g->course_restart.stage=19;}
 if(g->course_restart.stage==19){int done=0;e=course_restart_wscript_continue(g,2,&done);if(done)g->course_restart.stage=20;if(e)return e;if(!done)return EBUSY;}
 if(g->course_restart.stage==20){e=ssx3_native_gameplay_course_input_reset(g);if(e)return e;g->course_restart.stage=21;}
 if(g->course_restart.stage==21){int present=0;e=ssx3_game_services_kind_access(g->process->frontend->services,0,&present);if(e)return e;if(!present)return ENODATA;g->course_restart.stage=22;}
 if(g->course_restart.stage==22){if(g->process->game_mode.selection.category==4&&g->players->human_count==1){e=ssx3_wscript_course_enter_challenges_owned(script,g,&g->course_restart);if(e)return e;}g->course_restart.stage=23;}
 if(g->course_restart.stage==23){e=ssx3_wscript_course_restart_programs_owned(script,&g->course_restart);if(e)return e;g->course_restart.stage=24;}
 if(g->course_restart.stage==24){e=ssx3_wscript_course_finish_exit_owned(script,&g->course_restart);if(e)return e;g->course_restart.script_reset_owned=0;g->course_restart.stage=25;}
 if(g->course_restart.stage==25){struct ssx3_native_game_audio *a=g->process->frontend->audio;
  if(!a||!a->owner||!a->owner->process||!a->owner->inherited.clock.actor)return ENODATA;struct ssx3_native_sound_context *sound=a->owner;
  e=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(e)return e;
  if(sound->process->published!=sound||sound->process->retiring||sound->process->closing)e=EBUSY;
  else if(sound->process->module_borrowers==UINT_MAX)e=EOVERFLOW;else{++sound->process->module_borrowers;g->course_restart.sound=sound;g->course_restart.stage=26;}
  int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(unlock&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=unlock;if(e||unlock)return e?e:unlock;}
 if(g->course_restart.stage==26){int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_native_sound_context_start_gameplay_owned_continue(g->course_restart.sound,g->players,&g->course_restart,&retained,&child);g->course_restart.sound_owned=retained;
  if(child.operation_error&&!g->course_restart.retirement.operation_error)g->course_restart.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){g->course_restart.pending=child.pending&&!g->course_restart.retirement.operation_error&&!g->course_restart.retirement.cleanup_error;return e?e:EBUSY;}
  g->course_restart.stage=27;if(e||child.operation_error||child.cleanup_error){g->course_restart.error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;return g->course_restart.error;}}
 if(g->course_restart.stage==27){int event=g->process->game_mode.selection.event,category=g->process->game_mode.selection.category;
  if(((event>=8&&event<=13)||category==2||category==3)&&category!=4){int32_t next=0,previous=0;
   e=ssx3_game_mode_round_phases(&g->process->game_mode,&next,&previous);if(e)return e;
   if(next<=g->course_restart.sound->startgate_previous_mode){int found=0;e=ssx3_sound_player_queue_contains(g->course_restart.sound,0,0,&found);if(e)return e;
    if(!found){if(g->course_restart.sound->player_queue_evict.active)return EBUSY;
     e=ssx3_sound_player_queue_add(g->course_restart.sound,0,0,-1,0,0);if(g->course_restart.sound->player_queue_evict.active)g->course_restart.queue_owned=1;if(e){g->course_restart.error=e;return e;}}}}g->course_restart.stage=28;}
 if(g->course_restart.stage==28){struct ssx3_native_sound_context *sound=g->course_restart.sound;e=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(e)return e;
  if(!sound->process||!sound->process->module_borrowers)e=EINVAL;else{--sound->process->module_borrowers;g->course_restart.sound=NULL;g->course_restart.stage=29;}
  int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(unlock&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=unlock;if(e||unlock)return e?e:unlock;}
 return 0;
}
int ssx3_gameplay_course_restart_owned_continue(struct ssx3_native_gameplay_state *g,const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!out||!retained)return EINVAL;*retained=0;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!caller)return EINVAL;
 if(g->course_restart.owner&&g->course_restart.owner!=caller)return EBUSY;
 if(g->course_restart.stage&&!g->course_restart.owner)return EBUSY;
 if(g->course_restart.owner==caller&&(g->course_restart.stage||g->course_restart.input_owned))*retained=1;
 if(g->course_restart.running){*out=g->course_restart.retirement;out->pending=out->completed=0;return EBUSY;}
 g->course_restart.owner=caller;g->course_restart.pending=0;g->course_restart.running=1;int e=course_restart_body(g);g->course_restart.running=0;
 if(!g->course_restart.stage&&!g->course_restart.input_owned){*out=g->course_restart.retirement;memset(&g->course_restart,0,sizeof g->course_restart);return e;}
 *retained=1;*out=g->course_restart.retirement;
 out->pending=g->course_restart.pending&&!out->operation_error&&!out->cleanup_error;
 out->completed=g->course_restart.stage>=29&&!g->course_restart.error;
 if(e&&!out->pending&&!out->operation_error&&!out->cleanup_error){out->operation_error=e;g->course_restart.retirement.operation_error=e;}
 if(e&&!out->pending&&!g->course_restart.error)g->course_restart.error=out->operation_error?out->operation_error:out->cleanup_error?out->cleanup_error:e;
 return e;
}
int ssx3_gameplay_course_restart(struct ssx3_native_gameplay_state *g)
{int retained=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_course_restart_owned_continue(g,g,&retained,&out);return out.completed&&out.operation_error?out.operation_error:e;}
int ssx3_gameplay_course_restart_ack_owned(struct ssx3_native_gameplay_state *g,const void *caller)
{if(!g||!caller)return EINVAL;if(g->course_restart.running||g->course_restart.owner!=caller||g->course_restart.stage!=29||g->course_restart.error||g->course_restart.sound||g->course_restart.script||g->course_restart.script_reset_owned||g->course_restart.merge_owned||g->course_restart.clear_owned||g->course_restart.avalanche_owned||g->course_restart.sound_owned||g->course_restart.input_owned)return EBUSY;memset(&g->course_restart,0,sizeof g->course_restart);return 0;}
static int course_restart_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!g->process)return EINVAL;
 struct ssx3_runtime_cancel *c=&g->cancellations.restart;
 int operation_error=g->course_restart.retirement.operation_error;
 if(!operation_error&&!g->course_restart.retirement.cleanup_error)operation_error=g->course_restart.error;
 ssx3_runtime_cancel_begin(c,operation_error);
 ssx3_runtime_cancel_join(c,&g->course_restart.retirement);

 if(c->cursor==0&&g->course_restart.stage==5&&g->schedule.aborting){
  struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_gameplay_schedule_abort_continue(g,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
 }
 if(c->cursor==0&&g->course_restart.input_owned){struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_native_gameplay_course_input_abort_owned_continue(g,&g->course_restart,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->course_restart.input_owned=0;}

 struct ssx3_wscript_process *script=g->actor_registry?g->actor_registry->script_loan:NULL;
 if(!script&&g->course_restart.stage)return ssx3_runtime_cancel_pending(c,out,ENODATA);
 if(c->cursor==0&&g->course_restart.merge_owned){if(!g->actor_registry)return ssx3_runtime_cancel_pending(c,out,ENODATA);
  struct ssx3_grid_actor_bucket *bucket=&g->actor_registry->actors.buckets[1];
  if(bucket->merge_owner==&g->course_restart){struct ssx3_sound_cancel_outcome child={0};
   int error=ssx3_grid_actor_process_flush_outcome(&g->actor_registry->actors,1,&g->course_restart,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,error,&child);}
  g->course_restart.merge_owned=0;
 }
 if(c->cursor==0&&g->course_restart.clear_owned){struct ssx3_sound_cancel_outcome child={0};int retained=0;
  if(!g->actor_registry)return ssx3_runtime_cancel_pending(c,out,ENODATA);
  struct ssx3_grid_actor_bucket *bucket=&g->actor_registry->actors.buckets[g->course_restart.clear_owned];
  if(bucket->retirement_owner==&g->course_restart){int error=ssx3_grid_actor_process_retire_all_owned_continue(&g->actor_registry->actors,g->course_restart.clear_owned,&g->course_restart,&retained,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,error,&child);}
  g->course_restart.clear_owned=0;
 }
 if(c->cursor==0&&g->course_restart.avalanche_owned){struct ssx3_sound_cancel_outcome child={0};
  int error=ssx3_avalanche_clear_definitions_join_owned_continue(&g->process->avalanche,&g->course_restart,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,error,&child);g->course_restart.avalanche_owned=0;
 }
 if(c->cursor==0){if(g->course_restart.stage==14&&g->course_restart.view_selection_owned){
   if(!g->views||g->course_restart.view>=g->views->camera_count)return ssx3_runtime_cancel_pending(c,out,EINVAL);
   struct ssx3_game_view *view=g->views->owned_views[g->course_restart.view];if(!view||!view->controller)return ssx3_runtime_cancel_pending(c,out,ENODATA);
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_game_view_controller_selection_abort_continue(view->controller,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->course_restart.view_selection_owned=0;
  }c->cursor=1;}
 if(c->cursor==1){if(g->course_restart.script){while(g->course_restart.script_abort_index<4){
   unsigned i=g->course_restart.script_abort_index;if(g->course_restart.script_touched&(1u<<i)){struct ssx3_sound_cancel_outcome child={0};
    int e=i<2?ssx3_script_course_cancel_channel_join_owned_continue(g->course_restart.script,i,&g->course_restart,&child):ssx3_script_course_reset_gameplay_channel_join_owned_continue(g->course_restart.script,i,&g->course_restart,&child);
    ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->course_restart.script_touched&=~(1u<<i);}++g->course_restart.script_abort_index;}
   struct ssx3_sound_cancel_outcome release_out={0};int e=course_restart_script_release_continue(g,&release_out);ssx3_runtime_cancel_join(c,&release_out);
  if(!release_out.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&release_out);}
  c->cursor=2;}
 if(c->cursor==2){if(g->course_restart.sound){struct ssx3_native_sound_context *sound=g->course_restart.sound;
   if(g->course_restart.sound_owned)c->index=1;
   if(c->index){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_sound_context_cancel_gameplay_start_owned_continue(sound,&g->course_restart,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->course_restart.sound_owned=0;}
  }c->index=0;c->cursor=3;}
 if(c->cursor==3){if(g->course_restart.sound&&g->course_restart.queue_owned){
   {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_player_queue_abort_eviction_continue(g->course_restart.sound,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}
   g->course_restart.queue_owned=0;}c->cursor=4;}
 if(c->cursor==4){if(g->course_restart.sound){struct ssx3_native_sound_context *sound=g->course_restart.sound;
   int consumed=0,e=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(e){ssx3_runtime_cancel_cleanup(c,e);return ssx3_runtime_cancel_pending(c,out,e);}
   if(!sound->process||!sound->process->module_borrowers)e=EINVAL;
   else{--sound->process->module_borrowers;g->course_restart.sound=NULL;consumed=1;}
   int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);ssx3_runtime_cancel_cleanup(c,unlock);
   if(!consumed)return ssx3_runtime_cancel_pending(c,out,e?e:unlock);
  }c->cursor=5;}
 if(c->cursor==5){if(g->course_restart.script_reset_owned){if(!script)return ssx3_runtime_cancel_pending(c,out,ENODATA);struct ssx3_sound_cancel_outcome child={0};int e=ssx3_wscript_course_restart_owned_abort_continue(script,g,&g->course_restart,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->course_restart.script_reset_owned=0;}c->cursor=6;}
 memset(&g->course_restart,0,sizeof g->course_restart);return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_gameplay_course_restart_abort_owned_continue(struct ssx3_native_gameplay_state *g,const void *caller,struct ssx3_sound_cancel_outcome *out)
{if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!caller)return EINVAL;if(g->course_restart.owner!=caller){out->completed=1;return 0;}if(g->course_restart.running){*out=g->course_restart.retirement;out->pending=out->completed=0;return EBUSY;}return course_restart_abort_continue(g,out);}
int ssx3_gameplay_course_restart_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{return ssx3_gameplay_course_restart_abort_owned_continue(g,g,out);}
int ssx3_gameplay_course_restart_abort(struct ssx3_native_gameplay_state *g)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_course_restart_abort_continue(g,&out);return out.operation_error?out.operation_error:e;}

static int course_restart_finish_sound(struct ssx3_native_gameplay_state *g)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!g->process||!g->process->frontend||!g->players||g->course_restart.stage<29)return EINVAL;if(g->course_restart.error)return g->course_restart.error;int e=0;
 if(g->course_restart.stage==29){struct ssx3_native_game_audio *a=g->process->frontend->audio;
  if(!a||!a->owner||!a->owner->process||!a->owner->inherited.clock.actor)return ENODATA;struct ssx3_native_sound_context *sound=a->owner;
  e=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(e)return e;
  if(sound->process->published!=sound||sound->process->retiring||sound->process->closing)e=EBUSY;
  else if(sound->process->module_borrowers==UINT_MAX)e=EOVERFLOW;else{++sound->process->module_borrowers;g->course_restart.sound=sound;g->course_restart.stage=30;}
  int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(unlock&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=unlock;if(e||unlock)return e?e:unlock;}
 if(g->course_restart.stage==30){int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_native_sound_context_start_gameplay_owned_continue(g->course_restart.sound,g->players,&g->course_restart,&retained,&child);g->course_restart.sound_owned=retained;
  if(child.operation_error&&!g->course_restart.retirement.operation_error)g->course_restart.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){g->course_restart.pending=child.pending&&!g->course_restart.retirement.operation_error&&!g->course_restart.retirement.cleanup_error;return e?e:EBUSY;}
  g->course_restart.stage=31;if(e||child.operation_error||child.cleanup_error){g->course_restart.error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;return g->course_restart.error;}}
 if(g->course_restart.stage==31){if(g->process->game_mode.selection.category!=4){int found=0;
  e=ssx3_sound_player_queue_contains(g->course_restart.sound,0,0,&found);if(e)return e;
  if(!found){if(g->course_restart.sound->player_queue_evict.active)return EBUSY;
   e=ssx3_sound_player_queue_add(g->course_restart.sound,0,0,-1,0,0);if(g->course_restart.sound->player_queue_evict.active)g->course_restart.queue_owned=1;if(e){g->course_restart.error=e;return e;}}}
  g->course_restart.stage=32;}
 if(g->course_restart.stage==32){struct ssx3_native_sound_context *sound=g->course_restart.sound;e=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(e)return e;
  if(!sound->process||!sound->process->module_borrowers)e=EINVAL;else{--sound->process->module_borrowers;g->course_restart.sound=NULL;g->course_restart.stage=33;}
  int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(unlock&&!g->course_restart.retirement.cleanup_error)g->course_restart.retirement.cleanup_error=unlock;if(e||unlock)return e?e:unlock;}
 if(g->course_restart.stage!=33)return EINVAL;memset(&g->course_restart,0,sizeof g->course_restart);return 0;
}

static void state_thirteen_release_fields(struct ssx3_native_gameplay_state *g)
{
 unsigned phase=g->state_thirteen.phase;uint32_t ticks=g->state_thirteen.ticks;uint8_t special=g->state_thirteen.special;
 memset(&g->state_thirteen,0,sizeof g->state_thirteen);g->state_thirteen.phase=phase;g->state_thirteen.ticks=ticks;g->state_thirteen.special=special;
}
static void state_fourteen_release_fields(struct ssx3_native_gameplay_state *g)
{
 unsigned phase=g->state_fourteen.phase,select_stage=g->state_fourteen.select_stage;int32_t argument=g->state_fourteen.argument,target=g->state_fourteen.target,select_argument=g->state_fourteen.select_argument;uint8_t ready=g->state_fourteen.ready,stack_owned=g->state_fourteen.stack_owned;
 struct ssx3_ui_context *menu=g->state_fourteen.menu;
 memset(&g->state_fourteen,0,sizeof g->state_fourteen);g->state_fourteen.phase=phase;g->state_fourteen.argument=argument;g->state_fourteen.target=target;g->state_fourteen.ready=ready;g->state_fourteen.stack_owned=stack_owned;g->state_fourteen.menu=menu;g->state_fourteen.select_stage=select_stage;g->state_fourteen.select_argument=select_argument;
}
static int state_thirteen_script_acquire(struct ssx3_native_gameplay_state *g)
{
 if(g->state_thirteen.script)return 0;
 struct ssx3_native_game_process_context *p=g->process;int e=pthread_mutex_lock(&p->script_lock);if(e)return e;
 struct ssx3_native_script_runtime *r=p->script_runtime;
 if(p->script_retiring)e=EBUSY;
 else if(!r||r!=g->script_channels||r->channel_owner!=g||!r->course.channels_constructed)e=ENODATA;
 else if(r->phase_borrowers==UINT32_MAX)e=EOVERFLOW;
 else {++r->phase_borrowers;g->state_thirteen.script=r;}
 int unlock=pthread_mutex_unlock(&p->script_lock);return e?e:unlock;
}
static int state_thirteen_script_release_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 *out=(struct ssx3_sound_cancel_outcome){0};
 struct ssx3_native_script_runtime *r=g->state_thirteen.script;if(!r){out->completed=1;return 0;}
 struct ssx3_native_game_process_context *p=g->process;int e=pthread_mutex_lock(&p->script_lock);if(e){out->cleanup_error=e;return e;}
 if(p->script_runtime!=r||!r->phase_borrowers)e=EINVAL;else {--r->phase_borrowers;g->state_thirteen.script=NULL;out->completed=1;}
 int unlock=pthread_mutex_unlock(&p->script_lock);out->cleanup_error=unlock;return e?e:unlock;
}
static int state_thirteen_script_release(struct ssx3_native_gameplay_state *g)
{struct ssx3_sound_cancel_outcome out={0};return state_thirteen_script_release_continue(g,&out);}
static int state_fourteen_script_acquire(struct ssx3_native_gameplay_state *g)
{
 if(g->state_fourteen.script)return 0;
 struct ssx3_native_game_process_context *p=g->process;int e=pthread_mutex_lock(&p->script_lock);if(e)return e;
 struct ssx3_native_script_runtime *r=p->script_runtime;
 if(p->script_retiring)e=EBUSY;
 else if(!r||r!=g->script_channels||r->channel_owner!=g||!r->course.channels_constructed)e=ENODATA;
 else if(r->phase_borrowers==UINT32_MAX)e=EOVERFLOW;
 else {++r->phase_borrowers;g->state_fourteen.script=r;}
 int unlock=pthread_mutex_unlock(&p->script_lock);return e?e:unlock;
}
static int state_fourteen_script_release_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 *out=(struct ssx3_sound_cancel_outcome){0};
 struct ssx3_native_script_runtime *r=g->state_fourteen.script;if(!r){out->completed=1;return 0;}
 struct ssx3_native_game_process_context *p=g->process;int e=pthread_mutex_lock(&p->script_lock);if(e){out->cleanup_error=e;return e;}
 if(p->script_runtime!=r||!r->phase_borrowers)e=EINVAL;else {--r->phase_borrowers;g->state_fourteen.script=NULL;out->completed=1;}
 int unlock=pthread_mutex_unlock(&p->script_lock);out->cleanup_error=unlock;return e?e:unlock;
}
static int state_fourteen_script_release(struct ssx3_native_gameplay_state *g)
{struct ssx3_sound_cancel_outcome out={0};return state_fourteen_script_release_continue(g,&out);}
int ssx3_gameplay_state_enter_fourteen(struct ssx3_native_gameplay_state *g,int32_t argument,int *completed)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!completed||!g->process||!g->process->frontend||!g->players||!g->actor_registry||!g->actor_registry->script_loan)return EINVAL;
 *completed=0;if(argument<0||argument>3)return ENOTSUP;if(!g->state_service.current_present||g->state_service.current!=14||!g->state_service.entry_incomplete)return EINVAL;
 struct ssx3_native_first_state_process *f=g->process->frontend;struct ssx3_game_services_owner *services=f->services;
 if(!services)return ENODATA;int e=0,present=0;
 if(g->state_fourteen.error)return g->state_fourteen.error;
 if(!g->state_fourteen.stage){g->state_fourteen.argument=argument;g->state_fourteen.stage=1;}
 else if(g->state_fourteen.argument!=argument)return EBUSY;
 if(g->state_fourteen.stage==1){e=ssx3_wscript_missions_reset_selection(g->actor_registry->script_loan);if(e)return e;g->state_fourteen.stage=2;}
 if(g->state_fourteen.stage==2){e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;if(!present)return ENODATA;g->state_fourteen.stage=3;}
 if(g->state_fourteen.stage==3){if(!g->players->humans[0])return ENODATA;ssx3_player_manager_set_state(g->players,3);g->players->humans[0]->effect_scalar_364=0.0f;
  g->state_fourteen.phase=0;g->state_fourteen.ready=(argument==1);g->state_fourteen.menu_open=0;
  g->state_fourteen.target=argument==1?g->process->game_mode.selected_event:23;g->state_fourteen.stage=4;}
 if(g->state_fourteen.stage==4){int32_t course=g->process->game_mode.selection.course;if(course<0||course>=23||!g->process->game_mode.prepared)return ENODATA;
  if(g->state_fourteen.target==g->process->game_mode.map_catalog.course_id[course]){e=ssx3_gameplay_course_restart(g);if(e)return e;e=ssx3_gameplay_course_restart_ack_owned(g,g);if(e)return e;}g->state_fourteen.stage=5;}
 if(g->state_fourteen.stage==5){e=state_fourteen_script_acquire(g);if(e)return e;g->state_fourteen.stage=6;}
 if(g->state_fourteen.stage==6){int done=0;g->state_fourteen.channels_touched=2;e=ssx3_script_course_transport_queue(g,g->state_fourteen.script,&g->state_fourteen.queue,argument,&done);if(e)return e;if(!done)return EBUSY;g->state_fourteen.stage=7;}
 if(g->state_fourteen.stage==7){struct ssx3_character_process *c=NULL;struct ssx3_game_services_data *data=NULL;
  if(!g->world||!g->world->render)return ENODATA;e=ssx3_game_services_player_state_borrow_marshaled(services,&c,&data);if(e)return e;
  struct ssx3_script_selection_services selection={.players=g->players,.characters=c,.service_data=data,.render=g->world->render,.sound=f->audio?f->audio->owner:NULL};
  e=ssx3_script_course_activate_live(g->state_fourteen.script,1,&selection);if(e){g->state_fourteen.error=e;return e;}g->state_fourteen.stage=8;}
 if(g->state_fourteen.stage==8){if(argument!=0){struct ssx3_player_reset_services reset;int done=0;
  e=ssx3_player_manager_course_reset_inputs(g->players,&reset);if(e)return e;e=ssx3_player_reset_attempt(g->players->humans[0],&reset,&done);
  if(e){if(done)g->state_fourteen.error=e;return e;}if(!done)return EBUSY;}g->state_fourteen.stage=9;}
 if(g->state_fourteen.stage==9){struct ssx3_character_process *c=NULL;struct ssx3_game_services_data *data=NULL;
  if(!g->world||!g->world->render)return ENODATA;e=ssx3_game_services_player_state_borrow_marshaled(services,&c,&data);if(e)return e;
  struct ssx3_script_selection_services selection={.players=g->players,.characters=c,.service_data=data,.render=g->world->render,.sound=f->audio?f->audio->owner:NULL};
  int pending=0;e=ssx3_script_course_play_attempt(g->state_fourteen.script,1,argument==0?1:argument==2,0,&selection,&pending);if(e){
   if(!pending)g->state_fourteen.error=e;return e;}g->state_fourteen.stage=10;}
 if(g->state_fourteen.stage==10){g->state_fourteen.active=1;g->state_fourteen.stage=0;g->state_service.entry_incomplete=0;}
 *completed=1;return 0;
}
static int state_fourteen_pop_stack(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_game_view_process *camera=&g->process->camera;if(camera->frame_stack_index<=0||camera->frame_stack_index>=8)return ERANGE;
 int32_t prior=camera->frame_stack[camera->frame_stack_index-1];if(prior<0||prior>=13)return ERANGE;
 if(g->state_fourteen.stack_owned&&camera->frame_stack[camera->frame_stack_index]!=2)return EBUSY;
 if(g->pause_frame.stack_owned&&camera->frame_stack[camera->frame_stack_index]==2)g->pause_frame.stack_owned=0;
 --camera->frame_stack_index;camera->frame_flags=camera->frame_flag_table[prior];g->state_fourteen.stack_owned=0;return 0;
}
int ssx3_gameplay_state_update_fourteen(struct ssx3_native_gameplay_state *g)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!g->process||!g->process->frontend||!g->state_fourteen.active||!g->state_fourteen.script)return EINVAL;
 if(!g->state_service.current_present||g->state_service.current!=14||g->state_service.entry_incomplete)return EBUSY;
 if(g->state_fourteen.error)return g->state_fourteen.error;
 struct ssx3_game_services_owner *services=g->process->frontend->services;if(!services)return ENODATA;int e=0;
 if(g->state_fourteen.phase==0){
  if(!g->state_fourteen.update_stage){int32_t state=0;e=ssx3_script_course_source_state(g->state_fourteen.script,1,&state);if(e)return e;
   if(state!=0&&state!=4&&state!=5)return 0;
   if(g->state_fourteen.argument==1||g->state_fourteen.argument==3){g->state_fourteen.phase=1;return 0;}
   if(g->state_fourteen.menu)return EBUSY;
   if(g->state_fourteen.argument==0)e=ssx3_gameplay_lodge_prompt_open(g,&g->state_fourteen.menu);
   else if(g->state_fourteen.argument==2)e=ssx3_gameplay_world_map_open_state14(g,&g->state_fourteen.menu);
   else return ENOTSUP;if(e)return e;g->state_fourteen.update_stage=1;}
  if(g->state_fourteen.update_stage==1){struct ssx3_game_view_process *camera=&g->process->camera;
   if(camera->frame_stack_index<0||camera->frame_stack_index>=7)return ERANGE;
   camera->frame_stack[++camera->frame_stack_index]=2;camera->frame_flags=camera->frame_flag_table[2];g->state_fourteen.stack_owned=1;
   g->state_fourteen.ready=0;g->state_fourteen.phase=1;g->state_fourteen.update_stage=0;}return 0;
 }
 if(g->state_fourteen.phase==1){if(!g->state_fourteen.ready&&!g->state_fourteen.update_stage)return 0;
  if(!g->state_fourteen.update_stage){e=ssx3_script_course_set_input_gate(g->state_fourteen.script,30);if(e)return e;g->state_fourteen.update_stage=1;}
  if(g->state_fourteen.update_stage==1&&g->state_fourteen.argument!=1){e=state_fourteen_pop_stack(g);if(e)return e;g->state_fourteen.update_stage=5;}
  if(g->state_fourteen.update_stage==5&&g->state_fourteen.argument==0){g->state_fourteen.phase=2;g->state_fourteen.update_stage=0;return 0;}
  if(g->state_fourteen.update_stage==1||g->state_fourteen.update_stage==5){int present=0;e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;if(!present)return ENODATA;
   int32_t course=g->process->game_mode.selection.course;if(course<0||course>=23||!g->process->game_mode.prepared)return ENODATA;
   int32_t current=g->process->game_mode.map_catalog.course_id[course],target=g->state_fourteen.target;
   int target_special=target>=14&&target<=16,current_special=current>=14&&current<=16;
   if(current==target&&!target_special)g->state_fourteen.update_stage=2;
   else {if(target_special&&!g->process->game_mode.selection.session)g->state_fourteen.ready=0;
    g->state_fourteen.fade=!target_special&&!current_special;g->state_fourteen.update_stage=4;}}
  if(g->state_fourteen.update_stage==2){e=ssx3_game_services_kind10_set_flag8(services,1);if(e)return e;g->state_fourteen.update_stage=3;}
  if(g->state_fourteen.update_stage==3){e=ssx3_gameplay_state_request_deferred(g,15,0);if(e)return e;g->state_fourteen.phase=3;g->state_fourteen.update_stage=0;}
  if(g->state_fourteen.update_stage==4){int done=0;e=ssx3_script_course_transition_begin(g,g->state_fourteen.script,&g->state_fourteen.transition,g->state_fourteen.fade,1,&done);
   if(e)return e;if(!done)return EBUSY;g->state_fourteen.phase=2;g->state_fourteen.update_stage=0;}
  return 0;
 }
 if(g->state_fourteen.phase==2){if(g->state_fourteen.argument==0){if(g->state_service.state_fourteen_target){e=ssx3_gameplay_state_request_deferred(g,g->state_service.state_fourteen_target,0);if(e)return e;}g->state_fourteen.phase=3;return 0;}
  int32_t group=0;e=ssx3_script_course_queued_group(g->state_fourteen.script,1,0,&group);if(e)return e;
  if(group==13||group==19){if(!g->timer)return ENODATA;g->timer->flags|=1u;return 0;}
  if(group!=14&&group!=20)return 0;
  if(!g->state_fourteen.ready){if(!g->state_fourteen.menu_open){g->state_fourteen.menu_open=1;g->state_fourteen.ready=1;}return 0;}
  if(g->state_fourteen.target<0)return ERANGE;g->state_fourteen.menu_open=0;
  if(!g->course)return ENODATA;if(!g->state_fourteen.preload_owned&&g->course->requests.transition_caller_active)return EBUSY;
  e=ssx3_native_gameplay_preload_transition_course(g,(unsigned)g->state_fourteen.target);
  if(g->course->requests.transition_caller_active){g->state_fourteen.preload_owned=1;g->state_fourteen.preload_started=g->course->requests.select_phase!=0;}
  if(e)return e;g->state_fourteen.preload_started=0;g->state_fourteen.phase=3;return 0;
 }
 if(g->state_fourteen.phase==3)return 0;
 return ENOTSUP;
}
int ssx3_gameplay_state_exit_fourteen(struct ssx3_native_gameplay_state *g)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!g->process||!g->state_fourteen.active)return EINVAL;
 if(g->state_fourteen.stage||g->state_fourteen.update_stage||g->state_fourteen.queue.stage||g->state_fourteen.transition.stage||g->state_fourteen.preload_started)return EBUSY;
 int e=state_fourteen_script_release(g);if(e)return e;state_fourteen_release_fields(g);return 0;
}
int ssx3_gameplay_state_abort_fourteen_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!g->process)return EINVAL;
 struct ssx3_runtime_cancel *c=&g->cancellations.fourteen;ssx3_runtime_cancel_begin(c,g->state_fourteen.error);

 if(c->cursor==0){if(g->state_fourteen.menu){struct ssx3_ui_context *menu=g->state_fourteen.menu;
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_world_map_is_context(menu)?
    ssx3_gameplay_world_map_abort_continue(menu,&child):ssx3_gameplay_lodge_prompt_abort_continue(menu,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
   if(g->state_fourteen.menu)return ssx3_runtime_cancel_pending(c,out,EINVAL);
  }c->cursor=1;}
 if(g->state_fourteen.select_stage==1&&g->state_two.active)return ssx3_runtime_cancel_pending(c,out,EBUSY);
 if(c->cursor==1){if(g->state_fourteen.stack_owned){int e=state_fourteen_pop_stack(g);
   if(e)return ssx3_runtime_cancel_pending(c,out,e);}c->cursor=2;}
 if(c->cursor==2){if(g->course_restart.stage||g->course_restart.input_owned||g->cancellations.restart.active){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_course_restart_abort_continue(g,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}c->cursor=3;}
 if(c->cursor==3){if(g->state_fourteen.queue.stage||g->state_fourteen.queue.aborting){
   {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_script_course_transition_abort_continue(&g->state_fourteen.queue,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}
   g->state_fourteen.channels_touched=0;}c->cursor=4;}
 if(c->cursor==4){if(g->state_fourteen.transition.stage||g->state_fourteen.transition.aborting)
   {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_script_course_transition_abort_continue(&g->state_fourteen.transition,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}
  c->cursor=5;}
 if(c->cursor==5){if(g->state_fourteen.preload_started){
   {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_gameplay_preload_transition_course_abort_continue(g,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}
   g->state_fourteen.preload_started=0;}c->cursor=6;}
 if(g->state_fourteen.preload_owned){if(!g->course)return ssx3_runtime_cancel_pending(c,out,ENODATA);
  if(g->course->requests.select_phase)return ssx3_runtime_cancel_pending(c,out,EBUSY);
  g->course->requests.transition_caller_active=0;g->state_fourteen.preload_owned=0;}
 if(c->cursor==6){if(g->state_fourteen.stage==8&&g->players&&g->players->humans[0]&&
    (g->players->humans[0]->reset.failure||g->players->humans[0]->reset.running))
   {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_reset_abort_continue(g->players->humans[0],&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}
  c->cursor=7;}
 if(g->state_fourteen.channels_touched){
  {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_script_course_cancel_channel_continue(g->state_fourteen.script,1,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}
  g->state_fourteen.channels_touched=0;}
 struct ssx3_sound_cancel_outcome release_out={0};int e=state_fourteen_script_release_continue(g,&release_out);ssx3_runtime_cancel_join(c,&release_out);
  if(!release_out.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&release_out);
 if(g->state_service.current_present&&g->state_service.current==14)g->state_service.entry_incomplete=0;
 g->state_fourteen.select_stage=0;g->state_fourteen.select_argument=0;state_fourteen_release_fields(g);
 return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_gameplay_state_abort_fourteen(struct ssx3_native_gameplay_state *g)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_state_abort_fourteen_continue(g,&out);return out.operation_error?out.operation_error:e;}
static int select_fourteen(struct ssx3_native_gameplay_state *);
static int state_request_thirteen_immediate(struct ssx3_native_gameplay_state *g,int *completed)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!completed||!g->process||!g->process->frontend||!g->players||!g->views||!g->world||!g->replay)return EINVAL;
 *completed=0;struct ssx3_native_first_state_process *f=g->process->frontend;struct ssx3_game_services_owner *services=f->services;
 if(!services||!g->actor_registry||!g->actor_registry->script_loan)return ENODATA;int e=0,native=0,present=0;
 if(g->state_thirteen.error)return g->state_thirteen.error;g->state_thirteen.pending=0;
 if(!g->state_thirteen.stage){int32_t handler=0;e=ssx3_game_mode_selected_handler(&g->process->game_mode,&handler);if(e)return e;
  if(handler!=0&&handler!=1&&handler!=2&&handler!=4&&handler!=5&&handler!=6&&handler!=7&&handler!=8&&handler!=9)return ENOTSUP;
  if(!g->state_service.current_present||(g->state_service.current!=2&&g->state_service.current!=3&&g->state_service.current!=7)||
     (g->state_service.current==7&&!g->state_seven.active)||g->state_service.entry_incomplete||g->state_service.phase_present||g->state_service.phase_pending)return ENOTSUP;
  if(g->state_service.pending&&g->state_service.pending!=13)return EBUSY;
  if(!g->state_service.pending){e=ssx3_gameplay_state_request_deferred(g,13,0);if(e)return e;}
  e=ssx3_game_services_kind_existing(services,7,&present);if(e)return e;
  if(!g->process->game_mode.replay_active&&g->state_service.state_block_214)return 0;
  if(g->state_service.current==7&&g->state_seven.ready){e=ssx3_gameplay_state_request_deferred(g,14,2);if(e)return e;
   e=select_fourteen(g);if(!e&&!g->state_fourteen.select_stage)*completed=1;return e;}
  if(g->state_service.current==2){e=ssx3_gameplay_state_update_two(g);if(e)return e;if(g->state_service.pending!=13)return EBUSY;g->state_thirteen.stage=10;}
  else if(g->state_service.current==7)g->state_thirteen.stage=12;else g->state_thirteen.stage=11;
 }
 if(g->state_thirteen.stage==12){e=ssx3_native_ui_mark_primary_for_state(g->ui);if(e)return e;g->state_seven.active=0;g->state_thirteen.stage=11;}
 if(g->state_thirteen.stage==10){int retained=0;struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_gameplay_state_exit_two_owned_continue(g,&g->state_thirteen,&retained,&child);g->state_thirteen.exit_owned=retained;
  if(child.operation_error&&!g->state_thirteen.retirement.operation_error)g->state_thirteen.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->state_thirteen.retirement.cleanup_error)g->state_thirteen.retirement.cleanup_error=child.cleanup_error;
  g->state_thirteen.pending=child.pending&&!g->state_thirteen.retirement.operation_error&&!g->state_thirteen.retirement.cleanup_error;
  if(!child.completed)return e?e:EBUSY;g->state_thirteen.stage=11;if(e||child.operation_error||child.cleanup_error){g->state_thirteen.error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;return g->state_thirteen.error;}}
 if(g->state_thirteen.stage==11){g->state_service.previous=g->state_service.current;g->state_service.previous_present=1;g->state_service.current=13;
  g->state_service.pending=g->state_service.pending_argument=0;g->state_service.entry_incomplete=1;g->state_thirteen.stage=1;}
 if(g->state_thirteen.stage==1){unsigned second=0;if(g->views->camera_count==2){if(!g->views->owned_views[1]||g->views->owned_views[1]->view_index<0)return ENODATA;second=(unsigned)g->views->owned_views[1]->view_index;}
  e=ssx3_native_game_view_layout_update(g->views,f->renderer,&g->world->parent.grid.sections,13,g->replay->state,second);if(e)return e;g->state_thirteen.stage=2;}
 if(g->state_thirteen.stage==2){if(!ssx3_game_services_select_provider(services,0,&native))return native?native:EIO;g->state_thirteen.stage=3;}
 if(g->state_thirteen.stage==3){e=ssx3_wscript_missions_reset_selection(g->actor_registry->script_loan);if(e)return e;g->state_thirteen.stage=4;}
 if(g->state_thirteen.stage==4){e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;g->state_thirteen.stage=5;}
 if(g->state_thirteen.stage==5){e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;g->state_thirteen.stage=6;}
 if(g->state_thirteen.stage==6){struct ssx3_character_process *c=NULL;struct ssx3_game_services_data *data=NULL;
  e=ssx3_game_services_player_state_borrow_marshaled(services,&c,&data);if(e)return e;
  int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_game_mode_start_selected_owned_continue(&g->process->game_mode,g->players,services,c,data,&g->state_thirteen,&retained,&child);
  g->state_thirteen.mode_start_owned=retained&&!child.completed;
  if(child.operation_error&&!g->state_thirteen.retirement.operation_error)g->state_thirteen.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->state_thirteen.retirement.cleanup_error)g->state_thirteen.retirement.cleanup_error=child.cleanup_error;
  g->state_thirteen.pending=child.pending&&!g->state_thirteen.retirement.operation_error&&!g->state_thirteen.retirement.cleanup_error;
  if(child.completed)g->state_thirteen.stage=7;
  if(e||!child.completed||child.operation_error||child.cleanup_error){if(e&&!child.pending&&!g->state_thirteen.retirement.operation_error&&!g->state_thirteen.retirement.cleanup_error)g->state_thirteen.error=e;return e?e:child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:EBUSY;}}
 if(g->state_thirteen.stage==7){e=ssx3_gameplay_course_restart(g);g->state_thirteen.pending=g->course_restart.pending;
  if(g->course_restart.retirement.operation_error&&!g->state_thirteen.retirement.operation_error)g->state_thirteen.retirement.operation_error=g->course_restart.retirement.operation_error;
  if(g->course_restart.retirement.cleanup_error&&!g->state_thirteen.retirement.cleanup_error)g->state_thirteen.retirement.cleanup_error=g->course_restart.retirement.cleanup_error;
  if(e)return e;e=ssx3_gameplay_course_restart_ack_owned(g,g);if(e)return e;g->state_thirteen.stage=8;}
 if(g->state_thirteen.stage==8){struct ssx3_game_mode_selection *sel=&g->process->game_mode.selection;
  if(sel->category==5||sel->category==6||sel->session){g->state_thirteen.active=1;g->state_thirteen.phase=3;g->state_thirteen.stage=0;g->state_service.entry_incomplete=0;}
  else g->state_thirteen.stage=20;}
 if(g->state_thirteen.stage==20){e=ssx3_game_mode_transition_delta(&g->process->game_mode,&g->state_thirteen.remaining);if(e)return e;
  g->state_thirteen.index=g->players->human_count;int result=0;
  if(!ssx3_game_services_mode_variant(services,g->state_thirteen.remaining,&result,&native))return native?native:EIO;g->state_thirteen.stage=31;}
 if(g->state_thirteen.stage==31){if(!ssx3_game_services_restore_active_selection_snapshot(services,&native))return native?native:EIO;g->state_thirteen.stage=21;}
 if(g->state_thirteen.stage==21){while(g->state_thirteen.remaining>0){int32_t character,variant;
  e=ssx3_game_mode_transition_assignment(&g->process->game_mode,(unsigned)g->state_thirteen.index,&character,&variant);if(e)return e;
  e=ssx3_game_services_transition_selection(services,(unsigned)g->state_thirteen.index,character,variant);if(e)return e;
  ++g->state_thirteen.index;--g->state_thirteen.remaining;}g->state_thirteen.stage=22;}
 if(g->state_thirteen.stage==22){if(!ssx3_game_services_commit_current_selection(services,&native))return native?native:EIO;g->state_thirteen.stage=23;}
 if(g->state_thirteen.stage==23){e=ssx3_player_manager_clear_frame_gate(g->players,0);if(e)return e;g->state_thirteen.stage=24;}
 if(g->state_thirteen.stage==24){int32_t delta=0;e=ssx3_game_mode_transition_delta(&g->process->game_mode,&delta);if(e)return e;
  if(delta>1){e=ssx3_player_manager_clear_frame_gate(g->players,1);if(e)return e;}g->state_thirteen.stage=25;}
 if(g->state_thirteen.stage==25){e=state_thirteen_script_acquire(g);if(e)return e;
  g->state_thirteen.special=g->process->game_mode.selection.category==0;g->state_thirteen.stage=26;}
 if(g->state_thirteen.stage==26){if(g->state_thirteen.special){int done=0;
  e=ssx3_script_course_transition_begin(g,g->state_thirteen.script,&g->state_thirteen.transition,1,0,&done);
  g->state_thirteen.pending=g->state_thirteen.transition.pending;
  if(g->state_thirteen.transition.error&&!g->state_thirteen.retirement.operation_error)g->state_thirteen.retirement.operation_error=g->state_thirteen.transition.error;
  if(g->state_thirteen.transition.cleanup_error&&!g->state_thirteen.retirement.cleanup_error)g->state_thirteen.retirement.cleanup_error=g->state_thirteen.transition.cleanup_error;
  if(e)return e;if(!done)return EBUSY;g->state_thirteen.channels_touched|=2u;}g->state_thirteen.stage=27;}
 if(g->state_thirteen.stage==27){struct ssx3_sound_cancel_outcome child={0};int retained=0;e=ssx3_script_course_cancel_channel_owned_continue(g->state_thirteen.script,0,&g->state_thirteen,&retained,&child);
  if(retained||child.completed)g->state_thirteen.channels_touched|=1u;
  if(child.operation_error&&!g->state_thirteen.retirement.operation_error)g->state_thirteen.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->state_thirteen.retirement.cleanup_error)g->state_thirteen.retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){g->state_thirteen.pending=child.pending&&!g->state_thirteen.retirement.operation_error&&!g->state_thirteen.retirement.cleanup_error;return e?e:EBUSY;}
  g->state_thirteen.stage=28;if(e||child.operation_error||child.cleanup_error){g->state_thirteen.error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;return g->state_thirteen.error;}}
 if(g->state_thirteen.stage==28){uint8_t flag=0,dirty=0;e=ssx3_game_mode_script_gates(&g->process->game_mode,&flag,&dirty);if(e)return e;
  e=ssx3_script_course_enqueue_restart(g->state_thirteen.script,flag!=0);if(e)return e;g->state_thirteen.stage=29;}
 if(g->state_thirteen.stage==29){struct ssx3_character_process *c=NULL;struct ssx3_game_services_data *data=NULL;
  if(!g->world->render)return ENODATA;e=ssx3_game_services_player_state_borrow_marshaled(services,&c,&data);if(e)return e;
  struct ssx3_script_selection_services selection={.players=g->players,.characters=c,.service_data=data,.render=g->world->render,.sound=f->audio?f->audio->owner:NULL};
  e=ssx3_script_course_activate(g->state_thirteen.script,0,&selection);if(e)return e;g->state_thirteen.stage=30;}
 if(g->state_thirteen.stage==30){if(!g->timer)return ENODATA;g->timer->flags|=8u;g->state_thirteen.active=1;g->state_thirteen.phase=0;g->state_thirteen.ticks=0;
  g->state_thirteen.stage=0;g->state_service.entry_incomplete=0;}
 *completed=1;return 0;
}
static int state_thirteen_update(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_native_script_runtime *r=g->state_thirteen.script;
 struct ssx3_game_services_owner *services=g->process->frontend->services;
 unsigned *stage=&g->state_thirteen.update_stage;int e=0;
 if(!r||!services||!g->views||!g->views->owned_views[0]||!g->world||!g->players)return ENODATA;
 if(g->state_thirteen.error)return g->state_thirteen.error;g->state_thirteen.update_pending=0;
 if(!*stage){++g->state_thirteen.ticks;*stage=9;}
 if(*stage==9){int present=0;e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;if(!present)return ENODATA;*stage=1;}
 if(g->state_thirteen.phase==0){
  if(*stage==1){int ready=0;e=ssx3_player_manager_frame_gate_ready(g->players,0,&ready);if(e)return e;if(!ready){*stage=0;return 0;}*stage=2;}
  if(*stage==2){int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_player_manager_retire_computers_for_phase_owned_continue(g->players,0,&g->state_thirteen,&retained,&child);g->state_thirteen.retire_owned=retained;
   if(child.operation_error&&!g->state_thirteen.retirement.operation_error)g->state_thirteen.retirement.operation_error=child.operation_error;
   if(child.cleanup_error&&!g->state_thirteen.retirement.cleanup_error)g->state_thirteen.retirement.cleanup_error=child.cleanup_error;
   if(!child.completed){g->state_thirteen.update_pending=child.pending&&!g->state_thirteen.retirement.operation_error&&!g->state_thirteen.retirement.cleanup_error;return e?e:EBUSY;}
   if(e||child.operation_error||child.cleanup_error){*stage=3;g->state_thirteen.error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;return g->state_thirteen.error;}*stage=3;}
  if(*stage==3){if(g->players->human_count>1){int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_player_manager_retire_computers_for_phase_owned_continue(g->players,1,&g->state_thirteen,&retained,&child);g->state_thirteen.retire_owned=retained;
   if(child.operation_error&&!g->state_thirteen.retirement.operation_error)g->state_thirteen.retirement.operation_error=child.operation_error;
   if(child.cleanup_error&&!g->state_thirteen.retirement.cleanup_error)g->state_thirteen.retirement.cleanup_error=child.cleanup_error;
   if(!child.completed){g->state_thirteen.update_pending=child.pending&&!g->state_thirteen.retirement.operation_error&&!g->state_thirteen.retirement.cleanup_error;return e?e:EBUSY;}
   if(e||child.operation_error||child.cleanup_error){*stage=4;g->state_thirteen.error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;return g->state_thirteen.error;}}*stage=4;}
  if(*stage==4){int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_player_manager_rebuild_computers_owned_continue(g->players,services,&g->state_thirteen,&retained,&child);
   g->state_thirteen.update_pending=child.pending;if(child.operation_error&&!g->state_thirteen.retirement.operation_error)g->state_thirteen.retirement.operation_error=child.operation_error;
   if(child.cleanup_error&&!g->state_thirteen.retirement.cleanup_error)g->state_thirteen.retirement.cleanup_error=child.cleanup_error;
   if(!child.completed)return e?e:EBUSY;if(e)return e;g->state_thirteen.phase=1;*stage=0;return 0;}
 }
 if(g->state_thirteen.phase==1){
  if(*stage==1){int ready=0;e=ssx3_player_manager_players_loaded(g->players,&ready);if(e)return e;
   if(!ready){e=ssx3_player_manager_load_first_pending(g->players);if(e)return e;*stage=0;return 0;}*stage=2;}
  if(*stage==2){int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_player_manager_reset_for_course_owned_continue(g->players,services,0,&g->state_thirteen,&retained,&child);g->state_thirteen.reset_owned=retained;
   if(child.operation_error&&!g->state_thirteen.retirement.operation_error)g->state_thirteen.retirement.operation_error=child.operation_error;
   if(child.cleanup_error&&!g->state_thirteen.retirement.cleanup_error)g->state_thirteen.retirement.cleanup_error=child.cleanup_error;
   if(!child.completed){g->state_thirteen.update_pending=child.pending&&!g->state_thirteen.retirement.operation_error&&!g->state_thirteen.retirement.cleanup_error;return e?e:EBUSY;}
   *stage=3;if(e||child.operation_error||child.cleanup_error){g->state_thirteen.error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;return g->state_thirteen.error;}}
  if(*stage==3){if(!g->players->humans[0])return ENODATA;int32_t first=g->views->owned_views[0]->view_index;
   unsigned view=first==0?1u:0u;float position[4];e=ssx3_player_course_stream_position(g->players->humans[0],position);if(e)return e;
   g->players->state_flag_15=1;g->world->parent.grid.sections.views[view].enabled=1;
   e=ssx3_grid_sections_set_view(&g->world->parent.grid.sections,view,position,45000.0f);if(e)return e;
   g->state_thirteen.phase=2;*stage=0;return 0;}
 }
 if(g->state_thirteen.phase==2){
  if(!g->state_thirteen.special){g->state_thirteen.phase=3;*stage=0;return 0;}
  if(!g->process->frontend->game_loop||!g->process->callbacks)return ENODATA;
  int32_t first=g->views->owned_views[0]->view_index;unsigned view=first==0?1u:0u;
  if(*stage==1){uint32_t ticks=atomic_load_explicit(&g->process->frontend->game_loop->game_updates,memory_order_relaxed);
   uint32_t elapsed=atomic_load_explicit(&g->process->callbacks->elapsed_ticks,memory_order_relaxed);int32_t tick_signed,elapsed_signed;
   memcpy(&tick_signed,&ticks,4);memcpy(&elapsed_signed,&elapsed,4);float distance=0;int written=0;
   e=ssx3_grid_sections_query_view(&g->world->parent.grid.sections,view,tick_signed,elapsed_signed,&distance,&written);if(e)return e;
   if(!written)return ENOTSUP;if(ssx3_native_original_compare_f32(distance,20000.0f)!=SSX3_NUM_LESS||g->state_thirteen.ticks<120){*stage=0;return 0;}*stage=2;}
  if(*stage==2){int32_t status=0;struct ssx3_native_file_result result={0};int native=0;
   if(!ssx3_script_course_channel_state(r,0,&status,&result,&native))return native?native:EIO;if(status==1){*stage=0;return 0;}*stage=3;}
  if(*stage==3){int busy=0;e=ssx3_script_course_transition_busy(r,&busy);if(e)return e;
   struct ssx3_transition_manager *transition=g->transition[0];if(!transition)return ENODATA;
   if(busy||(transition->show_capture&&transition->capture_pending_draw)||transition->active){*stage=0;return 0;}*stage=4;}
  if(*stage==4){struct ssx3_character_process *c=NULL;struct ssx3_game_services_data *data=NULL;
   if(!g->world->render)return ENODATA;e=ssx3_game_services_player_state_borrow_marshaled(services,&c,&data);if(e)return e;
   struct ssx3_script_selection_services selection={.players=g->players,.characters=c,.service_data=data,.render=g->world->render,
    .sound=g->process->frontend->audio?g->process->frontend->audio->owner:NULL};
   e=ssx3_script_course_transition_advance(r,&selection,&g->state_thirteen.advance);if(e){g->state_thirteen.error=e;return e;}
   g->state_thirteen.phase=3;*stage=0;return 0;}
 }
 return EINVAL;
}
int ssx3_gameplay_state_abort_thirteen_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!g->process)return EINVAL;
 struct ssx3_runtime_cancel *c=&g->cancellations.thirteen;ssx3_runtime_cancel_begin(c,g->state_thirteen.error);
 ssx3_runtime_cancel_join(c,&g->state_thirteen.retirement);

 if(!g->players)return ssx3_runtime_cancel_pending(c,out,ENODATA);
 if(c->cursor==0&&g->state_thirteen.exit_owned){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_state_exit_two_owned_abort_continue(g,&g->state_thirteen,&child);ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->state_thirteen.exit_owned=0;}
 if(c->cursor==0&&g->state_thirteen.mode_start_owned){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_game_mode_start_selected_owned_abort_continue(&g->process->game_mode,&g->state_thirteen,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->state_thirteen.mode_start_owned=0;}
 if(c->cursor==0){if(g->course_restart.stage||g->course_restart.input_owned||g->cancellations.restart.active){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_course_restart_abort_continue(g,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}c->cursor=1;}
 if(g->state_thirteen.stage==10&&g->state_two.active)return ssx3_runtime_cancel_pending(c,out,EBUSY);
 if(c->cursor==1){if(g->state_thirteen.transition.stage||g->state_thirteen.transition.aborting){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_script_course_transition_abort_continue(&g->state_thirteen.transition,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}c->cursor=2;}
 if(c->cursor==2){if(g->state_thirteen.reset_owned){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_cancel_course_reset_owned_continue(g->players,&g->state_thirteen,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->state_thirteen.reset_owned=0;}c->cursor=3;}
 if(c->cursor==3){{struct ssx3_sound_cancel_outcome child={0};int e=g->players->phase_rebuild_owner==&g->state_thirteen?ssx3_player_manager_cancel_phase_construction_owned_continue(g->players,&g->state_thirteen,&child):ssx3_player_manager_cancel_phase_construction_continue(g->players,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}c->cursor=4;}
 if(c->cursor==4){if(g->state_thirteen.retire_owned){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_retire_computers_for_phase_join_owned_continue(g->players,&g->state_thirteen,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}c->cursor=5;}
 while(c->index<2){unsigned i=c->index;if(g->state_thirteen.channels_touched&(1u<<i)){
   {struct ssx3_sound_cancel_outcome child={0};int retained=0,e=ssx3_script_course_cancel_channel_owned_continue(g->state_thirteen.script,i,&g->state_thirteen,&retained,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}
   g->state_thirteen.channels_touched&=~(1u<<i);}++c->index;}
 struct ssx3_sound_cancel_outcome release_out={0};int e=state_thirteen_script_release_continue(g,&release_out);ssx3_runtime_cancel_join(c,&release_out);
  if(!release_out.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&release_out);
 if(g->state_thirteen.active&&g->state_service.current==13){if(!g->timer)return ssx3_runtime_cancel_pending(c,out,ENODATA);
  g->timer->flags&=~8u;if(!g->timer->flags)g->timer->elapsed=0.0f;}
 g->state_service.entry_incomplete=0;state_thirteen_release_fields(g);return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_gameplay_state_abort_thirteen(struct ssx3_native_gameplay_state *g)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_state_abort_thirteen_continue(g,&out);return out.operation_error?out.operation_error:e;}

int ssx3_gameplay_state_abort_pause_transition_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g)return EINVAL;
 struct ssx3_runtime_cancel *c=&g->cancellations.pause_transition;ssx3_runtime_cancel_begin(c,0);
 if(c->cursor==0){if(g->state_service.state_one_stage||g->cancellations.entry.active){
   if(g->state_service.state_one_stage==1&&(g->state_service.current==2||g->state_service.current==3)){
    if(g->state_service.current==2&&(g->state_two.active||g->cancellations.two.active)){struct ssx3_sound_cancel_outcome child={0};
     int e=ssx3_gameplay_state_abort_two_continue(g,&child);ssx3_runtime_cancel_join(c,&child);
     if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}
    g->state_service.state_one_stage=0;g->state_service.state_one_entry_argument=0;
   }else{struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_state_entry_abort_continue(g,&child);
    ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}
  }c->cursor=1;}
 if(c->cursor==1){if(g->state_thirteen.stage==10&&(g->state_two.active||g->cancellations.two.active)){
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_state_abort_two_continue(g,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}c->cursor=2;}
 if(c->cursor==2){if(g->state_thirteen.stage||g->state_thirteen.active||g->state_thirteen.mode_start_owned||g->cancellations.thirteen.active){
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_state_abort_thirteen_continue(g,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}c->cursor=3;}
 if(g->course_restart.stage||g->cancellations.restart.active){struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_gameplay_course_restart_abort_continue(g,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}
 return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_gameplay_state_abort_pause_transition(struct ssx3_native_gameplay_state *g)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_state_abort_pause_transition_continue(g,&out);return out.operation_error?out.operation_error:e;}


static int state_request_one_immediate(struct ssx3_native_gameplay_state *g,int32_t argument,int *completed)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!completed||(argument!=1&&argument!=2))return EINVAL;*completed=0;if(!g->state_service.initialized)return EINVAL;
 if(!g->state_service.state_one_stage){if(!g->process||!g->process->frontend||!g->process->frontend->services)return ENODATA;
  if(!g->state_service.current_present||(g->state_service.current!=2&&g->state_service.current!=3&&
     !(g->state_service.current==4&&(argument==1||argument==2))))return ENOTSUP;
  if(g->state_service.pending&&(g->state_service.pending!=1||g->state_service.pending_argument!=argument))return EBUSY;
  if(!g->state_service.pending){int e=ssx3_gameplay_state_request_deferred(g,1,argument);if(e)return e;}
  int present=0,e=ssx3_game_services_kind_existing(g->process->frontend->services,7,&present);if(e)return e;
  if(!g->process->game_mode.replay_active&&g->state_service.state_block_214)return 0;
  if(g->state_service.current==2){e=ssx3_gameplay_state_update_two(g);if(e)return e;if(g->state_service.pending!=1||g->state_service.pending_argument!=argument)return EBUSY;}}
 int e=ssx3_gameplay_state_enter_one(g);if(e)return e;
 *completed=g->state_service.current_present&&g->state_service.current==1&&!g->state_service.entry_incomplete&&!g->state_service.state_one_stage;return 0;
}

static int restart_state_request(struct ssx3_native_gameplay_state *g,const void *caller,unsigned kind,int32_t argument,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!out||!retained)return EINVAL;*retained=0;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!caller||(kind!=1&&kind!=13))return EINVAL;
 if(g->restart_request.owner&&(g->restart_request.owner!=caller||g->restart_request.kind!=kind||g->restart_request.argument!=argument))return EBUSY;
 if(!g->restart_request.owner){
  if(caller!=g&&((g->course_restart.owner&&g->course_restart.owner!=caller)||g->state_service.pending||g->state_service.entry_incomplete||g->state_service.state_one_stage||g->state_thirteen.stage||g->state_fourteen.select_stage))return EBUSY;
  if(g->state_two.active&&g->state_two.stage!=25)return EBUSY;
  g->restart_request.owner=caller;g->restart_request.kind=kind;g->restart_request.argument=argument;
  if(kind==13&&g->state_service.current_present&&g->state_service.current==7&&g->state_seven.ready)g->restart_request.branch=14;
 }
 if(g->restart_request.error){*retained=1;*out=kind==13?g->state_thirteen.retirement:g->state_service.state_one_entry_retirement;
  if(!out->operation_error&&!out->cleanup_error)out->operation_error=g->restart_request.error;return g->restart_request.error;}
 if(kind==13)g->state_thirteen.pending=0;else g->state_service.state_one_entry_pending=0;
 int done=0,e=0;
 if(kind==13&&g->restart_request.branch==14&&g->state_fourteen.select_stage){e=select_fourteen(g);done=!e&&!g->state_fourteen.select_stage;}
 else e=kind==13?state_request_thirteen_immediate(g,&done):state_request_one_immediate(g,argument,&done);
 if(kind==13)*out=g->state_thirteen.retirement;else *out=g->state_service.state_one_entry_retirement;
 int deferred=!e&&!done&&g->state_service.pending==(int32_t)kind&&!g->process->game_mode.replay_active&&g->state_service.state_block_214&&
  !(kind==13?g->state_thirteen.stage:g->state_service.state_one_stage);
 if(done||deferred){out->completed=1;memset(&g->restart_request,0,sizeof g->restart_request);return e;}
 int active=kind==13?(g->state_thirteen.stage||g->state_thirteen.exit_owned||g->state_service.pending==13||(g->restart_request.branch==14&&(g->state_fourteen.select_stage||g->state_service.pending==14))):
  (g->state_service.state_one_stage||g->state_service.state_one_exit_owned||g->state_service.pending==1);
 if(!active){memset(&g->restart_request,0,sizeof g->restart_request);if(e&&!out->operation_error&&!out->cleanup_error)out->operation_error=e;return e?e:EBUSY;}
 *retained=1;int pending=kind==13?g->state_thirteen.pending:g->state_service.state_one_entry_pending;
 if(kind==13&&g->restart_request.branch==14){pending=0;
  if(g->state_fourteen.error&&!out->operation_error)out->operation_error=g->state_fourteen.error;
  if(g->state_fourteen.select_stage==4){
   if(g->state_fourteen.stage==4&&g->course_restart.owner==g)pending=g->course_restart.pending;
   else if(g->state_fourteen.stage==6)pending=g->state_fourteen.queue.pending;
   else if(g->state_fourteen.stage==9&&g->state_fourteen.script)pending=g->state_fourteen.script->course.channels[1].start_pending;
  }}
 out->pending=pending&&!out->operation_error&&!out->cleanup_error;
 if(e&&!out->pending&&!out->operation_error&&!out->cleanup_error)out->operation_error=e;
 if(out->operation_error||out->cleanup_error)g->restart_request.error=out->operation_error?out->operation_error:out->cleanup_error;
 return e?e:EBUSY;
}
int ssx3_gameplay_state_restart_request_owned_continue(struct ssx3_native_gameplay_state *g,const void *caller,unsigned kind,int32_t argument,int *retained,struct ssx3_sound_cancel_outcome *out)
{return restart_state_request(g,caller,kind,argument,retained,out);}
int ssx3_gameplay_state_request_thirteen_immediate(struct ssx3_native_gameplay_state *g,int *completed)
{if(!completed)return EINVAL;int retained=0;struct ssx3_sound_cancel_outcome out={0};int e=restart_state_request(g,g,13,0,&retained,&out);*completed=out.completed;return e;}
int ssx3_gameplay_state_request_one_immediate(struct ssx3_native_gameplay_state *g,int32_t argument,int *completed)
{if(!completed)return EINVAL;int retained=0;struct ssx3_sound_cancel_outcome out={0};int e=restart_state_request(g,g,1,argument,&retained,&out);*completed=out.completed;return e;}
int ssx3_gameplay_state_restart_request_abort_owned_continue(struct ssx3_native_gameplay_state *g,const void *caller,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!caller)return EINVAL;
 if(g->restart_request.owner!=caller){out->completed=1;return 0;}int e=0;
 if(g->restart_request.kind==13&&g->restart_request.branch==14&&g->state_fourteen.select_stage)e=ssx3_gameplay_state_abort_fourteen_continue(g,out);
 else if(g->restart_request.kind==13&&g->state_thirteen.stage)e=ssx3_gameplay_state_abort_thirteen_continue(g,out);
 else if(g->restart_request.kind==1&&g->state_service.state_one_stage)e=ssx3_gameplay_state_entry_abort_continue(g,out);
 else out->completed=1;
 if(!out->operation_error)out->operation_error=g->restart_request.error;
 if(out->completed){if(g->state_service.pending==(int32_t)g->restart_request.kind||(g->restart_request.branch==14&&g->state_service.pending==14))g->state_service.pending=g->state_service.pending_argument=0;memset(&g->restart_request,0,sizeof g->restart_request);}return e;
}

static int select_fourteen(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->process||!g->process->frontend||!g->views||!g->world||!g->replay||!g->process->frontend->renderer)return ENODATA;
 if(!g->state_fourteen.select_stage){if(!g->state_service.current_present||g->state_service.pending!=14||g->state_service.entry_incomplete)return EINVAL;
  int32_t current=g->state_service.current;if(current!=1&&current!=2&&current!=3&&current!=4&&current!=7&&current!=11&&current!=14&&current!=15)return ENOTSUP;
  g->state_fourteen.select_argument=g->state_service.pending_argument;g->state_fourteen.select_stage=1;}
 if(g->state_fourteen.select_stage==1){int e=0;int32_t current=g->state_service.current;
  if(current==1)e=ssx3_gameplay_state_exit_one_for_target(g,14);
  else if(current==2)e=ssx3_gameplay_state_exit_two(g);
  else if(current==7){e=ssx3_native_ui_mark_primary_for_state(g->ui);if(!e)g->state_seven.active=0;}
  else if(current==14)e=ssx3_gameplay_state_exit_fourteen(g);
  else if(current==15)e=ssx3_gameplay_state_exit_fifteen(g);
  if(e)return e;g->state_fourteen.select_stage=2;}
 if(g->state_fourteen.select_stage==2){g->state_service.previous=g->state_service.current;g->state_service.previous_present=1;
  g->state_service.current=14;g->state_service.current_present=1;g->state_service.pending=g->state_service.pending_argument=0;
  g->state_service.entry_incomplete=1;g->state_fourteen.select_stage=3;}
 if(g->state_fourteen.select_stage==3){unsigned second=0;if(g->views->camera_count==2){
   if(!g->views->owned_views[1]||g->views->owned_views[1]->view_index<0)return ENODATA;second=(unsigned)g->views->owned_views[1]->view_index;}
  int e=ssx3_native_game_view_layout_update(g->views,g->process->frontend->renderer,&g->world->parent.grid.sections,14,g->replay->state,second);
  if(e)return e;g->state_fourteen.select_stage=4;}
 if(g->state_fourteen.select_stage==4){int done=0;int e=ssx3_gameplay_state_enter_fourteen(g,g->state_fourteen.select_argument,&done);if(e)return e;if(!done)return EBUSY;
  g->state_fourteen.select_stage=0;g->state_fourteen.select_argument=0;return 0;}
 return EINVAL;
}
static int select_five(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->process||!g->process->frontend||!g->views||!g->world||!g->replay||!g->process->frontend->renderer)return ENODATA;
 if(!g->state_five.select_stage){
  if(!g->state_service.current_present||(g->state_service.current!=3&&g->state_service.current!=4)||g->state_service.pending!=5||g->state_service.entry_incomplete||g->state_service.phase_present||g->state_service.phase_pending)return ENOTSUP;
  if(g->schedule.active&&g->replay->state==0&&!g->replay->input_gate_601){
   int e=ssx3_native_replay_finish_admit(g);if(e)return e;
   g->schedule.finishing=g->players->physics_since_legacy?SSX3_FINISH_ROW:SSX3_FINISH_EMPTY;
  }
  g->state_five.select_stage=1;
 }
 if(g->state_five.select_stage==1){g->state_service.previous=g->state_service.current;g->state_service.previous_present=1;
  g->state_service.current=5;g->state_service.current_present=1;g->state_service.pending=g->state_service.pending_argument=0;
  g->state_service.entry_incomplete=1;g->state_five.select_stage=2;}
 if(g->state_five.select_stage==2){unsigned second=0;
  if(g->views->camera_count==2){if(!g->views->owned_views[1]||g->views->owned_views[1]->view_index<0)return ENODATA;second=(unsigned)g->views->owned_views[1]->view_index;}
  int e=ssx3_native_game_view_layout_update(g->views,g->process->frontend->renderer,&g->world->parent.grid.sections,5,g->replay->state,second);if(e)return e;g->state_five.select_stage=3;}
 if(g->state_five.select_stage==3){int e=ssx3_gameplay_state_five_enter(g);if(e)return e;g->state_five.select_stage=0;return 0;}
 return EINVAL;
}
static int select_twelve(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->process||!g->process->frontend||!g->views||!g->world||!g->replay||!g->players)return ENODATA;
 struct ssx3_native_first_state_process *f=g->process->frontend;
 if(!f->renderer||!f->audio||!f->audio->owner)return ENODATA;
 if(!g->state_twelve.select_stage){
  if(!g->state_service.current_present||g->state_service.current!=5||!g->state_five.active||g->state_service.pending!=12||g->state_service.entry_incomplete)return ENOTSUP;
  int e=ssx3_native_sound_context_acquire_player(f->audio->owner);if(e)return e;
  g->state_twelve.sound=f->audio->owner;g->state_twelve.select_stage=1;
 }
 if(g->state_twelve.sound!=f->audio->owner)return EBUSY;
 if(g->state_twelve.select_stage==1){int e=ssx3_gameplay_state_five_exit(g);if(e)return e;g->state_twelve.select_stage=2;}
 if(g->state_twelve.select_stage==2){g->state_service.previous=g->state_service.current;g->state_service.previous_present=1;
  g->state_service.current=12;g->state_service.current_present=1;g->state_service.pending=g->state_service.pending_argument=0;
  g->state_service.entry_incomplete=1;g->state_twelve.select_stage=3;}
 if(g->state_twelve.select_stage==3){unsigned second=0;
  if(g->views->camera_count==2){if(!g->views->owned_views[1]||g->views->owned_views[1]->view_index<0)return ENODATA;second=(unsigned)g->views->owned_views[1]->view_index;}
  int e=ssx3_native_game_view_layout_update(g->views,f->renderer,&g->world->parent.grid.sections,12,g->replay->state,second);if(e)return e;g->state_twelve.select_stage=4;}
 if(g->state_twelve.select_stage==4){int done=0;if(!g->state_twelve.entry_stage&&g->state_twelve.sound->chartune.stage)return EBUSY;
  int e=ssx3_sound_chartune_start(g->state_twelve.sound,&done);
  if(g->state_twelve.sound->chartune.stage&&g->state_twelve.sound->chartune.method==1)g->state_twelve.entry_stage=1;
  if(e){if(e!=EBUSY&&e!=EAGAIN)g->state_twelve.error=e;return e;}if(!done)return EBUSY;g->state_twelve.entry_stage=0;g->state_twelve.select_stage=5;}
 if(g->state_twelve.select_stage==5){g->players->state_flag_8c=1;int e=ssx3_native_sound_context_release_player(g->state_twelve.sound);if(e)return e;
  g->state_twelve.sound=NULL;g->state_twelve.select_stage=g->state_twelve.entry_stage=0;g->state_service.entry_incomplete=0;return 0;}
 return EINVAL;
}
static int select_seven(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->process||!g->process->frontend||!g->views||!g->world||!g->replay||!g->players||!g->script_channels)return ENODATA;
 struct ssx3_native_first_state_process *f=g->process->frontend;if(!f->renderer||!f->services)return ENODATA;
 if(!g->state_seven.select_stage){
  if(!g->state_service.current_present||(g->state_service.current!=5&&g->state_service.current!=12)||g->state_service.pending!=7||g->state_service.entry_incomplete)return ENOTSUP;
  g->state_seven.select_stage=1;
 }
 if(g->state_seven.select_stage==1){if(g->state_service.current==5){int e=ssx3_gameplay_state_five_exit(g);if(e)return e;}
  else g->players->state_flag_8c=0;g->state_seven.select_stage=2;}
 if(g->state_seven.select_stage==2){g->state_service.previous=g->state_service.current;g->state_service.previous_present=1;
  g->state_service.current=7;g->state_service.current_present=1;g->state_service.pending=g->state_service.pending_argument=0;
  g->state_service.entry_incomplete=1;g->state_seven.active=1;g->state_seven.select_stage=3;}
 if(g->state_seven.select_stage==3){unsigned second=0;
  if(g->views->camera_count==2){if(!g->views->owned_views[1]||g->views->owned_views[1]->view_index<0)return ENODATA;second=(unsigned)g->views->owned_views[1]->view_index;}
  int e=ssx3_native_game_view_layout_update(g->views,f->renderer,&g->world->parent.grid.sections,7,g->replay->state,second);if(e)return e;g->state_seven.select_stage=4;}
 if(g->state_seven.select_stage==4){int present=0,e=ssx3_game_services_kind_access(f->services,0,&present);if(e)return e;g->state_seven.select_stage=5;}
 if(g->state_seven.select_stage==5){if(!g->process->game_mode.selection.session){int present=0,e=ssx3_game_services_kind_access(f->services,1,&present);if(e)return e;g->state_seven.select_stage=51;}
  else g->state_seven.select_stage=6;}
 if(g->state_seven.select_stage==51){int32_t count=g->process->game_mode.selection.total;if(count<0||count>19)return ERANGE;
  while(g->state_seven.index<(unsigned)count){int native=0;if(!ssx3_game_services_profile_set_enabled(f->services,g->state_seven.index,0,&native))return native?native:EIO;++g->state_seven.index;}
  g->state_seven.select_stage=6;}
 if(g->state_seven.select_stage==6){
  g->state_seven.script_pending=0;if(g->state_seven.script_error||g->state_seven.script_cleanup_error)return g->state_seven.script_error?g->state_seven.script_error:g->state_seven.script_cleanup_error;
  struct ssx3_native_script_runtime *script=g->state_seven.script_owned?g->state_seven.script:g->script_channels;
  int retained=0;struct ssx3_sound_cancel_outcome child={0};int e=ssx3_script_course_cancel_channel_owned_continue(script,0,&g->state_seven,&retained,&child);
  g->state_seven.script_owned=retained;g->state_seven.script=retained?script:NULL;g->state_seven.script_pending=child.pending;
  if(child.operation_error&&!g->state_seven.script_error)g->state_seven.script_error=child.operation_error;
  if(child.cleanup_error&&!g->state_seven.script_cleanup_error)g->state_seven.script_cleanup_error=child.cleanup_error;
  if(!child.completed){if(e&&!child.pending&&!g->state_seven.script_error&&!g->state_seven.script_cleanup_error)g->state_seven.script_error=e;return e?e:EBUSY;}
  g->state_seven.select_stage=7;if(e&&!g->state_seven.script_error&&!g->state_seven.script_cleanup_error)g->state_seven.script_error=e;
  if(g->state_seven.script_error||g->state_seven.script_cleanup_error)return g->state_seven.script_error?g->state_seven.script_error:g->state_seven.script_cleanup_error;
 }
 if(g->state_seven.select_stage==7){g->state_seven.ready=0;
  if(g->replay->state==0||g->replay->state>=10){int present=0,e=ssx3_game_services_kind_access(f->services,0,&present);if(e)return e;
   if(g->process->game_mode.selection.category==4)g->process->hud.screen_selection=4;else {g->process->hud.screen_selection=0;g->state_seven.select_stage=71;}}
  if(g->state_seven.select_stage==7)g->state_seven.select_stage=75;}
 if(g->state_seven.select_stage==71){int present=0,e=ssx3_game_services_kind_access(f->services,8,&present);if(e)return e;g->state_seven.select_stage=72;}
 if(g->state_seven.select_stage==72){int present=0,e=ssx3_game_services_kind_access(f->services,13,&present);if(e)return e;g->state_seven.select_stage=73;}
 if(g->state_seven.select_stage==73){int e=ssx3_gameplay_results_kind(g,1,1,&g->state_seven.result_kind);if(e)return e;
  int event=g->process->game_mode.selection.event;if(event<6||event>11){e=ssx3_native_replay_request_loop(g->replay);if(e)return e;}g->state_seven.select_stage=74;}
 if(g->state_seven.select_stage==74){struct ssx3_ui_context *created=NULL;
  int e=ssx3_gameplay_results_register_context(g,g->state_seven.result_kind,&created);if(e)return e;g->state_seven.select_stage=75;}
 if(g->state_seven.select_stage==75){g->state_seven.result_kind=0;g->state_service.entry_incomplete=0;g->state_seven.select_stage=0;return 0;}
 return EINVAL;
}
static int select_fifteen(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->process||!g->process->frontend||!g->views||!g->world||!g->replay||!g->process->frontend->renderer)return ENODATA;
 if(!g->state_fifteen.select_stage){if(!g->state_service.current_present||g->state_service.pending!=15||g->state_service.entry_incomplete)return EINVAL;
  int32_t current=g->state_service.current;if(current!=1&&current!=2&&current!=3&&current!=4&&current!=14)return ENOTSUP;
  g->state_fifteen.select_stage=1;}
 if(g->state_fifteen.select_stage==1){int e=0;int32_t current=g->state_service.current;
  if(current==1)e=ssx3_gameplay_state_exit_one_for_target(g,15);
  else if(current==2)e=ssx3_gameplay_state_exit_two(g);
  else if(current==14)e=ssx3_gameplay_state_exit_fourteen(g);
  if(e)return e;g->state_fifteen.select_stage=2;}
 if(g->state_fifteen.select_stage==2){g->state_service.previous=g->state_service.current;g->state_service.previous_present=1;
  g->state_service.current=15;g->state_service.current_present=1;g->state_service.pending=g->state_service.pending_argument=0;
  g->state_service.entry_incomplete=1;g->state_fifteen.select_stage=3;}
 if(g->state_fifteen.select_stage==3){unsigned second=0;if(g->views->camera_count==2){
   if(!g->views->owned_views[1]||g->views->owned_views[1]->view_index<0)return ENODATA;second=(unsigned)g->views->owned_views[1]->view_index;}
  int e=ssx3_native_game_view_layout_update(g->views,g->process->frontend->renderer,&g->world->parent.grid.sections,15,g->replay->state,second);
  if(e)return e;g->state_fifteen.select_stage=4;}
 if(g->state_fifteen.select_stage==4){int e=ssx3_gameplay_state_enter_fifteen(g);if(e)return e;
  g->state_fifteen.select_stage=0;return 0;}
 return EINVAL;
}
static int state_sixteen_context_present(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context *child)
{
 if(!g->ui||!child)return 0;
 for(struct ssx3_ui_context *c=g->ui->first_context;c;c=c->next)if(c==child)return 1;
 for(struct ssx3_ui_context *c=g->ui->first_primary_context;c;c=c->next)if(c==child)return 1;
 return g->ui->pending_primary==child;
}
static int state_sixteen_error(struct ssx3_native_gameplay_state *g,struct ssx3_wscript_process *p,int e,int ui)
{
 (void)p;(void)ui;if(e&&!g->state_sixteen.error)g->state_sixteen.error=e;return e;
}
int ssx3_gameplay_state_sixteen_pending(const struct ssx3_native_gameplay_state *g)
{
 return g&&g->state_sixteen.script_pending&&!g->state_sixteen.error&&!g->state_sixteen.retirement.operation_error&&!g->state_sixteen.retirement.cleanup_error;
}
static int state_sixteen_wscript_continue(struct ssx3_native_gameplay_state *g,unsigned kind,int *completed)
{
 struct ssx3_sound_cancel_outcome child={0};int retained=0;
 int e=ssx3_wscript_course_initialize_owned_continue(g->actor_registry->script_loan,g->process,&g->state_sixteen,kind,&retained,&child);
 g->state_sixteen.script_reset_owned=retained;*completed=child.completed;g->state_sixteen.script_pending=child.pending;
 if(child.operation_error&&!g->state_sixteen.retirement.operation_error)g->state_sixteen.retirement.operation_error=child.operation_error;
 if(child.cleanup_error&&!g->state_sixteen.retirement.cleanup_error)g->state_sixteen.retirement.cleanup_error=child.cleanup_error;
 if(e&&!child.pending&&!g->state_sixteen.retirement.operation_error&&!g->state_sixteen.retirement.cleanup_error)g->state_sixteen.error=e;
 return child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e?e:child.completed?0:EBUSY;
}
int ssx3_gameplay_state_enter_sixteen(struct ssx3_native_gameplay_state *g)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!g->process||!g->timer||!g->actor_registry||!g->actor_registry->script_loan||!g->ui)return ENODATA;
 if(!g->state_service.current_present||g->state_service.current!=16||!g->state_service.entry_incomplete)return EINVAL;
 struct ssx3_wscript_process *p=g->actor_registry->script_loan;int e=0;
 if(g->state_sixteen.error)return g->state_sixteen.error;
 if(g->state_sixteen.retirement.operation_error||g->state_sixteen.retirement.cleanup_error)return g->state_sixteen.retirement.operation_error?g->state_sixteen.retirement.operation_error:g->state_sixteen.retirement.cleanup_error;
 g->state_sixteen.script_pending=0;
 if(!g->state_sixteen.entry_stage){if(p->course_reset_stage||p->course_exit_stage||p->challenge_enter_stage)return EBUSY;
  g->state_sixteen.entry_stage=1;g->state_sixteen.script_owned=1;}
 if(g->state_sixteen.entry_stage==1){int done=0;e=state_sixteen_wscript_continue(g,1,&done);if(done)g->state_sixteen.entry_stage=2;if(e)return e;if(!done)return EBUSY;}
 if(g->state_sixteen.entry_stage==2){int done=0;e=state_sixteen_wscript_continue(g,2,&done);if(done)g->state_sixteen.entry_stage=3;if(e)return e;if(!done)return EBUSY;}
 if(g->state_sixteen.entry_stage==3){struct ssx3_sound_cancel_outcome child={0};e=ssx3_wscript_course_initialize_owned_abort_continue(p,&g->state_sixteen,&child);
  if(child.operation_error&&!g->state_sixteen.retirement.operation_error)g->state_sixteen.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->state_sixteen.retirement.cleanup_error)g->state_sixteen.retirement.cleanup_error=child.cleanup_error;
  g->state_sixteen.script_pending=child.pending;if(!child.completed)return e?e:EBUSY;g->state_sixteen.script_reset_owned=0;
  if(e||child.operation_error||child.cleanup_error)return e?e:child.operation_error?child.operation_error:child.cleanup_error;
  g->state_sixteen.script_owned=0;g->timer->flags&=~1u;if(!g->timer->flags)g->timer->elapsed=0.0f;g->state_sixteen.entry_stage=4;}
 if(g->state_sixteen.entry_stage==4){struct ssx3_ui_context *child=g->state_sixteen.ui_child;
  if(child)return g->state_sixteen.error?g->state_sixteen.error:EBUSY;
  e=ssx3_gameplay_replay_ui_register(g,&child);g->state_sixteen.ui_child=child;
  if(e){g->state_sixteen.ui_registered=state_sixteen_context_present(g,child);return state_sixteen_error(g,p,e,1);}
  g->state_sixteen.ui_child=NULL;g->state_sixteen.ui_registered=0;g->state_sixteen.entry_stage=0;
  g->state_service.entry_incomplete=0;return 0;}
 return EINVAL;
}
int ssx3_gameplay_state_exit_sixteen(struct ssx3_native_gameplay_state *g)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!g->process||!g->process->frontend||!g->process->frontend->services||!g->players||!g->actor_registry||!g->actor_registry->script_loan)return ENODATA;
 if(!g->state_service.current_present||g->state_service.current!=16||g->state_service.entry_incomplete)return EINVAL;
 if(g->state_sixteen.error)return g->state_sixteen.error;
 struct ssx3_wscript_process *p=g->actor_registry->script_loan;
 struct ssx3_game_services_owner *services=g->process->frontend->services;int e=0,present=0;
 if(!g->state_sixteen.exit_stage){g->state_sixteen.script_owned=1;g->state_sixteen.exit_stage=1;}
 if(g->state_sixteen.exit_stage==1){e=ssx3_wscript_course_destroy_missions(p);if(e)return state_sixteen_error(g,p,e,0);g->state_sixteen.exit_stage=2;}
 if(g->state_sixteen.exit_stage==2){e=ssx3_native_gameplay_course_input_reset(g);if(e)return state_sixteen_error(g,p,e,0);g->state_sixteen.exit_stage=3;}
 if(g->state_sixteen.exit_stage==3){e=ssx3_game_services_kind_access(services,0,&present);if(e)return state_sixteen_error(g,p,e,0);if(!present)return state_sixteen_error(g,p,ENODATA,0);g->state_sixteen.exit_stage=4;}
 if(g->state_sixteen.exit_stage==4){
  if(g->process->game_mode.selection.category==4&&g->players->human_count==1){e=ssx3_wscript_course_enter_challenges(p,g);if(e)return state_sixteen_error(g,p,e,0);}
  g->state_sixteen.exit_stage=5;}
 if(g->state_sixteen.exit_stage==5){e=ssx3_wscript_course_exit_programs(p);if(e)return state_sixteen_error(g,p,e,0);g->state_sixteen.exit_stage=6;}
 if(g->state_sixteen.exit_stage==6){e=ssx3_wscript_course_finish_exit(p);if(e)return state_sixteen_error(g,p,e,0);
  g->state_sixteen.script_owned=0;g->state_sixteen.exit_stage=0;return 0;}
 return EINVAL;
}
int ssx3_gameplay_state_abort_sixteen_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g)return EINVAL;
 struct ssx3_runtime_cancel *c=&g->cancellations.sixteen;ssx3_runtime_cancel_begin(c,g->state_sixteen.error);ssx3_runtime_cancel_join(c,&g->state_sixteen.retirement);
 if(c->cursor==0){if(g->state_sixteen.ui_child){struct ssx3_sound_cancel_outcome child={0};
   int e=ssx3_gameplay_replay_ui_retire_continue(g,g->state_sixteen.ui_child,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->state_sixteen.ui_child=NULL;g->state_sixteen.ui_registered=0;}
  c->cursor=1;}
 if(g->state_sixteen.script_owned){struct ssx3_wscript_process *script=g->actor_registry?g->actor_registry->script_loan:NULL;
  if(!script)return ssx3_runtime_cancel_pending(c,out,ENODATA);
  if(c->cursor==1){if(g->state_sixteen.script_reset_owned){struct ssx3_sound_cancel_outcome child={0};
    int e=ssx3_wscript_course_initialize_owned_abort_continue(script,&g->state_sixteen,&child);ssx3_runtime_cancel_join(c,&child);
    if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->state_sixteen.script_reset_owned=0;}c->cursor=2;}
  struct ssx3_sound_cancel_outcome child={0};int e=ssx3_wscript_course_restart_abort_continue(script,g,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->state_sixteen.script_owned=0;
 }
 if(g->state_service.current_present&&g->state_service.current==16)g->state_service.entry_incomplete=0;
 memset(&g->state_sixteen,0,sizeof g->state_sixteen);return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_gameplay_state_abort_sixteen(struct ssx3_native_gameplay_state *g,int *completed)
{if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_state_abort_sixteen_continue(g,&out);*completed=(int)out.completed;return out.operation_error?out.operation_error:e;}
static int select_sixteen(struct ssx3_native_gameplay_state *g)
{
 if(!g->views||!g->world||!g->replay||!g->process->frontend->renderer)return ENODATA;
 if(!g->state_sixteen.select_stage){if(g->state_service.current_present||g->state_service.pending!=16||g->state_service.pending_argument||
    g->state_service.phase_present||g->state_service.phase_pending||g->state_service.entry_incomplete||g->state_service.hud_closing)return ENOTSUP;
  g->state_sixteen.select_stage=1;}
 if(g->state_sixteen.select_stage==1){int present=0,e=ssx3_game_services_kind_existing(g->process->frontend->services,7,&present);if(e)return e;
  if(!g->process->game_mode.replay_active&&g->state_service.state_block_214)return 0;
  g->state_service.previous=g->state_service.current;g->state_service.previous_present=0;
  g->state_service.current=16;g->state_service.current_present=1;g->state_service.pending=g->state_service.pending_argument=0;
  g->state_service.entry_incomplete=1;g->state_sixteen.select_stage=2;}
 if(g->state_sixteen.select_stage==2){unsigned second=0;if(g->views->camera_count==2){
   if(!g->views->owned_views[1]||g->views->owned_views[1]->view_index<0)return ENODATA;second=(unsigned)g->views->owned_views[1]->view_index;}
  int e=ssx3_native_game_view_layout_update(g->views,g->process->frontend->renderer,&g->world->parent.grid.sections,16,g->replay->state,second);
  if(e)return e;g->state_sixteen.select_stage=3;}
 if(g->state_sixteen.select_stage==3){int e=ssx3_gameplay_state_enter_sixteen(g);if(e)return e;g->state_sixteen.select_stage=0;return 0;}
 return EINVAL;
}

int ssx3_gameplay_state_step_course_transition(struct ssx3_native_gameplay_state *g)
{
 if(g&&ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(g&&((g->replay_restore_active||g->state_service.module_snapshot_active)||(g->replay_restore_damaged||g->state_service.module_snapshot_damaged)))return EBUSY;
 if(g&&g->activation.stage)return EBUSY;
 if(g&&g->pause_restart_inflight)return 0;
 if(!g||!g->state_service.initialized||!g->process||!g->process->frontend||!g->course||!g->world||!g->replay)return EINVAL;
 if(g->state_sixteen.select_stage||(!g->state_service.current_present&&g->state_service.pending==16))return select_sixteen(g);
 if(g->state_service.current_present&&g->state_service.current==16){
  if(g->state_service.state_four_stage>=100)return select_four_from_three(g);
  if(g->state_service.state_six_stage)return select_six(g);
  if(g->state_service.entry_incomplete)return EBUSY;
  int present=0,e=ssx3_game_services_kind_existing(g->process->frontend->services,7,&present);if(e)return e;
  if(!g->process->game_mode.replay_active&&g->state_service.state_block_214)return 0;
  if(g->state_service.pending==4)return select_four_from_three(g);
  if(g->state_service.pending==6)return select_six(g);
  return g->state_service.pending?ENOTSUP:0;}
 if(g->state_seven.select_stage)return select_seven(g);
 if(g->state_twelve.select_stage)return select_twelve(g);
 if(g->state_five.select_stage)return select_five(g);
 if(g->state_fifteen.select_stage)return select_fifteen(g);
 if(g->state_fourteen.select_stage)return select_fourteen(g);
 if(g->state_service.state_six_stage)return select_six(g);
 if(g->state_thirteen.stage){int done=0;return ssx3_gameplay_state_request_thirteen_immediate(g,&done);}
 if(g->state_service.current_present&&g->state_service.current==13&&g->state_service.state_one_stage)return ssx3_gameplay_state_enter_one(g);
 if(g->state_service.current_present&&g->state_service.current==13&&g->state_thirteen.active&&g->state_thirteen.phase<3){
  if(!g->state_thirteen.update_stage){int present=0,e=ssx3_game_services_kind_existing(g->process->frontend->services,7,&present);if(e)return e;
   if(!g->process->game_mode.replay_active&&g->state_service.state_block_214)return 0;}
  return state_thirteen_update(g);}
 if(g->state_service.current_present&&g->state_service.current==13&&g->state_thirteen.active&&g->state_thirteen.phase==3){
  int present=0,e=0;if(!g->state_thirteen.update_stage){
   e=ssx3_game_services_kind_existing(g->process->frontend->services,7,&present);if(e)return e;
   if(!g->process->game_mode.replay_active&&g->state_service.state_block_214)return 0;
   ++g->state_thirteen.ticks;g->state_thirteen.update_stage=9;}
  if(g->state_thirteen.update_stage==9){e=ssx3_game_services_kind_access(g->process->frontend->services,0,&present);if(e)return e;if(!present)return ENODATA;g->state_thirteen.update_stage=1;}
  if(g->state_thirteen.update_stage==1){e=ssx3_gameplay_state_request_deferred(g,1,3);if(e)return e;g->state_thirteen.update_stage=0;}
  return ssx3_gameplay_state_enter_one(g);
 }
 if(g->state_service.state_four_stage>=100)return select_four_from_three(g);
 if(g->state_three_update.stage){
  int e=ssx3_gameplay_state_update_three(g);if(e||g->state_three_update.stage)return e;
  if(g->state_service.pending==4)return select_four_from_three(g);
  if(g->state_service.pending==6)return select_six(g);
  if(g->state_service.pending==14)return select_fourteen(g);
  if(g->state_service.pending==15)return select_fifteen(g);
  return g->state_service.pending?ENOTSUP:0;
 }
 if(g->state_three.stage)return ssx3_gameplay_state_enter_three(g);
 if(g->state_service.state_four_stage)return request_four_from_two(g,g->state_service.state_four_argument);
 if(g->state_service.entry_incomplete&&g->state_service.current==10&&g->course_phase.state10_select_stage)return ssx3_gameplay_state_enter_ten(g);
 if(g->state_service.state_one_stage)return ssx3_gameplay_state_enter_one(g);
 if(g->state_service.current_present&&g->state_service.current==14&&g->state_fourteen.active){
  int present=0,e=ssx3_game_services_kind_existing(g->process->frontend->services,7,&present);if(e)return e;
  if(!g->process->game_mode.replay_active&&g->state_service.state_block_214)return 0;
  e=ssx3_gameplay_state_update_fourteen(g);if(e)return e;
  if(g->state_service.pending==4)return select_four_from_three(g);
  if(g->state_service.pending==6)return select_six(g);
  if(g->state_service.pending==14)return select_fourteen(g);
  if(g->state_service.pending==15)return select_fifteen(g);
  return g->state_service.pending?ENOTSUP:0;
 }
 if(g->state_service.current_present&&g->state_service.current==5&&g->state_five.active){
  int present=0,e=ssx3_game_services_kind_existing(g->process->frontend->services,7,&present);if(e)return e;
  if(!g->process->game_mode.replay_active&&g->state_service.state_block_214)return 0;
  e=ssx3_gameplay_state_five_update(g);if(e)return e;
  if(g->state_service.pending==12)return select_twelve(g);
  if(g->state_service.pending==7)return select_seven(g);
  return g->state_service.pending?ENOTSUP:0;
 }
 if(g->state_service.current_present&&g->state_service.current==12){
  int present=0,e=ssx3_game_services_kind_existing(g->process->frontend->services,7,&present);if(e)return e;
  if(!g->process->game_mode.replay_active&&g->state_service.state_block_214)return 0;
  if(!g->script_channels)return ENODATA;int32_t state=0;e=ssx3_script_course_source_state(g->script_channels,0,&state);if(e)return e;
  if((state==0||state==5)&&g->state_service.state_twelve_target){e=ssx3_gameplay_state_request_deferred(g,g->state_service.state_twelve_target,0);if(e)return e;}
  if(g->state_service.pending==7)return select_seven(g);
  return g->state_service.pending?ENOTSUP:0;
 }
 if(g->state_service.current_present&&g->state_service.current==7&&g->state_seven.active){
  int present=0,e=ssx3_game_services_kind_existing(g->process->frontend->services,7,&present);if(e)return e;
  if(!g->process->game_mode.replay_active&&g->state_service.state_block_214)return 0;
  if(g->state_seven.ready){e=ssx3_gameplay_state_request_deferred(g,14,2);if(e)return e;}
  if(g->state_service.pending==6)return select_six(g);
  if(g->state_service.pending==13){int done=0;return ssx3_gameplay_state_request_thirteen_immediate(g,&done);}
  if(g->state_service.pending==14)return select_fourteen(g);
  return g->state_service.pending?ENOTSUP:0;
 }
 if(g->state_service.current_present&&g->state_service.current==6){
  if(g->state_service.pending!=10||g->state_service.entry_incomplete)return ENOTSUP;
  int present=0,e=ssx3_game_services_kind_existing(g->process->frontend->services,7,&present);if(e)return e;
  if(!g->process->game_mode.replay_active&&g->state_service.state_block_214)return 0;
  return ssx3_gameplay_state_enter_ten(g);
 }
 if(g->state_service.current_present&&g->state_service.current==10){
  if(g->state_service.pending==4&&!g->state_service.pending_argument){
   int present=0,e=ssx3_game_services_kind_existing(g->process->frontend->services,7,&present);if(e)return e;
   if(!g->process->game_mode.replay_active&&g->state_service.state_block_214)return 0;
   e=ssx3_gameplay_state_update_ten(g);if(e)return e;
   if(g->state_service.pending!=4||g->state_service.pending_argument)return ENOTSUP;
   return select_four_from_three(g);
  }
  return ssx3_gameplay_state_enter_one(g);
 }
 if(g->state_service.current_present&&g->state_service.current==4&&g->state_service.pending==1&&(g->state_service.pending_argument==1||g->state_service.pending_argument==2))return ssx3_gameplay_state_enter_one(g);
 if(g->state_service.current_present&&g->state_service.current==4){
  if(g->state_service.entry_incomplete||g->state_service.hud_closing)return EBUSY;
  if(g->state_service.phase_present||g->state_service.phase_pending)return ENOTSUP;
  int present=0,e=ssx3_game_services_kind_existing(g->process->frontend->services,7,&present);if(e)return e;
  if(!g->process->game_mode.replay_active&&g->state_service.state_block_214)return 0;
  if(g->state_service.pending==14)return select_fourteen(g);
  if(g->state_service.pending==15)return select_fifteen(g);
  if(g->state_service.pending==6)return select_six(g);
  if(g->state_service.pending==5)return select_five(g);
  return g->state_service.pending?ENOTSUP:0;
 }
 if(g->state_service.current_present&&g->state_service.current==1){
  if(g->state_two.active)return ssx3_gameplay_state_enter_two(g);
  if(g->state_service.entry_incomplete||g->state_service.hud_closing)return EBUSY;
  if((g->state_service.pending&&g->state_service.pending!=2&&g->state_service.pending!=14&&g->state_service.pending!=15)||g->state_service.phase_present||g->state_service.phase_pending)return ENOTSUP;
  int present=0,e=ssx3_game_services_kind_existing(g->process->frontend->services,7,&present);if(e)return e;
  if(!g->process->game_mode.replay_active&&g->state_service.state_block_214)return 0;
  e=ssx3_gameplay_state_update_one(g);if(e)return e;
  if(g->state_service.pending==2)return ssx3_gameplay_state_enter_two(g);
  if(g->state_service.pending==14)return select_fourteen(g);
  if(g->state_service.pending==15)return select_fifteen(g);
  return g->state_service.pending?ENOTSUP:0;
 }
 if(g->state_service.current_present&&g->state_service.current==2){
  if(g->state_two.stage<25)return ssx3_gameplay_state_enter_two(g);
  if(g->state_service.pending==13){int done=0;return ssx3_gameplay_state_request_thirteen_immediate(g,&done);}
  int present=0,e=ssx3_game_services_kind_existing(g->process->frontend->services,7,&present);if(e)return e;
  if(!g->process->game_mode.replay_active&&g->state_service.state_block_214)return 0;
  e=ssx3_gameplay_state_update_two(g);if(e)return e;
  if(g->state_service.pending==1)return ssx3_gameplay_state_enter_one(g);
  if(g->state_service.pending==14)return select_fourteen(g);
  if(g->state_service.pending==15)return select_fifteen(g);
  if(g->state_service.pending==4)return request_four_from_two(g,g->state_service.pending_argument);
  if(g->state_service.pending==6)return select_six(g);
  if(g->state_service.pending==3)return ssx3_gameplay_state_enter_three(g);
  return g->state_service.pending?ENOTSUP:0;
 }
 if(g->state_service.current_present&&g->state_service.current==3){
  if(g->state_service.pending==13){int done=0;return ssx3_gameplay_state_request_thirteen_immediate(g,&done);}
  if(g->state_service.entry_incomplete||g->state_service.hud_closing)return EBUSY;
  if(g->state_service.phase_present||g->state_service.phase_pending)return ENOTSUP;
  int present=0,e=ssx3_game_services_kind_existing(g->process->frontend->services,7,&present);if(e)return e;
  if(!g->process->game_mode.replay_active&&g->state_service.state_block_214)return 0;
  /* CACC4-CACD3 skip D4B50 precisely when state3 already has a pending target. */
  if(!g->state_service.pending){e=ssx3_gameplay_state_update_three(g);if(e)return e;}
  if(g->state_service.pending==1)return ssx3_gameplay_state_enter_one(g);
  if(g->state_service.pending==14)return select_fourteen(g);
  if(g->state_service.pending==15)return select_fifteen(g);
  if(g->state_service.pending==4)return select_four_from_three(g);
  if(g->state_service.pending==6)return select_six(g);
  if(g->state_service.pending==5)return select_five(g);
  return g->state_service.pending?ENOTSUP:0;
 }
 if(g->state_service.current_present&&g->state_service.current==15&&g->state_fifteen.active){
  int present=0,e=ssx3_game_services_kind_existing(g->process->frontend->services,7,&present);if(e)return e;
  if(!g->process->game_mode.replay_active&&g->state_service.state_block_214)return 0;
  e=ssx3_gameplay_state_update_fifteen(g);if(e)return e;if(g->state_service.pending==1)return ssx3_gameplay_state_enter_one(g);return g->state_service.pending?ENOTSUP:0;
 }
 if(g->state_service.current_present&&g->state_service.current==11&&g->state_service.pending==14){
  int present=0,e=ssx3_game_services_kind_existing(g->process->frontend->services,7,&present);if(e)return e;
  if(!g->process->game_mode.replay_active&&g->state_service.state_block_214)return 0;
  e=course_caller_update(g);if(e)return e;if(g->state_service.pending==14)return select_fourteen(g);return 0;
 }
 if(g->state_service.course_transition_stage||g->state_service.entry_incomplete||g->state_service.hud_closing)return EBUSY;
 if((g->state_service.current_present&&g->state_service.current!=11)||(g->state_service.pending&&g->state_service.pending!=10))return ENOTSUP;
 /* D5EF0 is an actual bare-return path when Course+1C4 is clear. Its
  * view/stream/Player/script branches need their other native owners. */
 int present=0,e=ssx3_game_services_kind_existing(g->process->frontend->services,7,&present);if(e)return e;
 if(!g->process->game_mode.replay_active&&g->state_service.state_block_214)return 0;
 if(g->state_service.current_present){
  int caller_error=course_caller_update(g);if(caller_error)return caller_error;
 }
 if(g->state_service.phase_pending){
  if(g->state_service.phase_pending!=10)return ENOTSUP;
  e=ssx3_gameplay_state_enter_course_phase(g);if(e)return e;
 }else if(g->state_service.phase_present&&g->course_phase.entry_stage!=6){
  e=ssx3_gameplay_state_enter_course_phase(g);if(e)return e;
 }
 if(!g->state_service.phase_present)return 0;
 if(g->state_service.phase!=10)return ENOTSUP;
 e=ssx3_gameplay_course_phase_update(g,&g->course_phase);if(e)return e;
 if(g->state_service.pending==10)return ssx3_gameplay_state_enter_ten(g);
 return 0;
}

int ssx3_gameplay_state_scheduler_frame(struct ssx3_native_gameplay_state *g)
{
 if(ssx3_gameplay_cancellation_busy(g))return EBUSY;
 if(!g||!g->constructed||!g->process||!g->process->frontend||!g->process->frontend->services||!g->state_service.initialized)return EINVAL;
 if(g->module_stop_active||g->module_runtime_unpublished)return EBUSY;
 if(!g->process->callbacks||!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(!g->state_service.current_present&&!(g->state_service.pending==10&&(g->state_service.phase_present||g->state_service.phase_pending))&&
    !(g->state_service.pending==16&&!g->state_service.phase_present&&!g->state_service.phase_pending))return ENOTSUP;
 if(g->state_service.current_present&&g->state_service.current==4&&!g->state_service.pending&&!g->state_service.phase_present&&!g->state_service.phase_pending&&
    !g->state_service.entry_incomplete&&!g->state_service.state_four_stage&&!g->state_service.course_transition_stage){
  int present=0,e=ssx3_game_services_kind_existing(g->process->frontend->services,7,&present);if(e)return e;return 0;}

 return ssx3_gameplay_state_step_course_transition(g);
}

int ssx3_gameplay_input_gate_ready(struct ssx3_native_gameplay_state *g,int *ready)
{
 if(!g||!g->constructed||!ready||!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(g->input_gate)return ENOTSUP;*ready=1;return 0;
}
int ssx3_gameplay_input_gate_consume(struct ssx3_native_gameplay_state *g,int *ready)
{
 if(!g||!g->constructed||!ready||!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(g->input_gate)return ENOTSUP;*ready=1;return 0;
}

static int state_one_abort_wait_child(struct ssx3_native_gameplay_state *g,struct ssx3_runtime_cancel *c,struct ssx3_sound_cancel_outcome *out,int error,const struct ssx3_sound_cancel_outcome *child)
{g->state_service.state_one_abort_call=0;return ssx3_runtime_cancel_wait_child(c,out,error,child);}
int ssx3_gameplay_state_one_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!g->constructed||!g->process||!g->players||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_runtime_cancel *c=&g->cancellations.one;ssx3_runtime_cancel_begin(c,g->state_service.state_one_update_error);
 ssx3_runtime_cancel_join(c,&g->state_service.state_one_update_retirement);
 struct ssx3_native_script_runtime *r=g->script_channels;if(!r)return ssx3_runtime_cancel_pending(c,out,ENODATA);
 g->state_service.state_one_abort_call=1;g->state_service.state_one_abort_stage=c->cursor+1;
 if(c->cursor==0){if(g->state_service.state_one_preamble&&r->course.channels[0].pause_stage)c->index=1;
  if(c->index){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_script_course_pause_abort_continue(r,0,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return state_one_abort_wait_child(g,c,out,e,&child);}c->index=0;c->cursor=1;}
 if(c->cursor==1){if(g->state_service.state_one_reset_owned){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_cancel_course_reset_owned_continue(g->players,&g->state_service.state_one_update_stage,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return state_one_abort_wait_child(g,c,out,e,&child);g->state_service.state_one_reset_owned=0;}c->cursor=2;}
 if(c->cursor==2){struct ssx3_sound_cancel_outcome child={0};int e=g->players->phase_rebuild_owner==&g->state_service.state_one_update_stage?ssx3_player_manager_cancel_phase_construction_owned_continue(g->players,&g->state_service.state_one_update_stage,&child):ssx3_player_manager_cancel_phase_construction_continue(g->players,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return state_one_abort_wait_child(g,c,out,e,&child);c->cursor=3;}
 if(c->cursor==3){if(g->state_service.state_one_retire_owned){struct ssx3_sound_cancel_outcome child={0};
   g->state_service.state_one_retire_call=1;int e=ssx3_player_manager_retire_computers_for_phase_join_owned_continue(g->players,&g->state_service.state_one_update_stage,&child);g->state_service.state_one_retire_call=0;
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return state_one_abort_wait_child(g,c,out,e,&child);}c->cursor=4;}
 if(c->cursor==4){while(c->index<2){unsigned i=c->index;
   if(g->state_service.state_one_touched&(1u<<i)){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_script_course_cancel_channel_continue(r,i,&child);
    ssx3_runtime_cancel_join(c,&child);if(!child.completed)return state_one_abort_wait_child(g,c,out,e,&child);g->state_service.state_one_touched&=~(1u<<i);}++c->index;}
  c->index=0;c->cursor=5;}
 if(g->state_service.state_one_phase_owned){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_script_course_end_phase_abort_continue(r,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return state_one_abort_wait_child(g,c,out,e,&child);g->state_service.state_one_phase_owned=0;}
 g->state_service.state_one_abort_stage=0;g->state_service.state_one_abort_error=0;
 g->state_service.state_one_update_error=0;g->state_service.state_one_update_stage=0;g->state_service.state_one_update_pending=g->state_service.state_one_retire_owned=0;g->state_service.state_one_update_retirement=(struct ssx3_sound_cancel_outcome){0};g->state_service.state_one_preamble=0;g->state_service.state_one_play_pending=0;
 g->state_service.state_one_source_owner=0;g->state_service.state_one_abort_call=0;return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_gameplay_state_one_abort(struct ssx3_native_gameplay_state *g,int *completed)
{if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_state_one_abort_continue(g,&out);*completed=(int)out.completed;return out.operation_error?out.operation_error:e;}

int ssx3_gameplay_state_entry_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!g->process||!g->process->callbacks||!g->players||!g->actor_registry)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(!g->state_service.current_present||(g->state_service.current!=10&&g->state_service.current!=1&&!(g->state_service.current==2&&g->state_service.state_one_stage==1)))return ENOTSUP;
 int from_four=g->state_service.current==1&&g->state_service.state_one_stage&&g->state_service.previous_present&&g->state_service.previous==4;
 struct ssx3_runtime_cancel *c=&g->cancellations.entry;ssx3_runtime_cancel_begin(c,from_four?0:g->course_phase.state10_entry_error);
 ssx3_runtime_cancel_join(c,&g->state_service.state_one_entry_retirement);
 if(g->state_service.state_one_exit_owned){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_state_exit_two_owned_abort_continue(g,&g->state_service.state_one_stage,&child);ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->state_service.state_one_exit_owned=0;}
 if(g->state_service.current==2&&g->state_service.state_one_stage==1&&!g->state_two.active){
  if(g->state_service.pending==1)g->state_service.pending=g->state_service.pending_argument=0;
  g->state_service.state_one_stage=g->state_service.state_one_exit_done=g->state_service.state_one_entry_pending=0;
  g->state_service.state_one_entry_retirement=(struct ssx3_sound_cancel_outcome){0};return ssx3_runtime_cancel_complete(c,out);
 }
 if(g->state_two.active||g->state_three.stage||g->state_three_update.stage||g->state_service.state_four_stage||
    g->state_service.state_one_source_owner||g->state_service.state_one_update_stage||g->state_service.state_one_update_error||g->state_service.state_one_update_retirement.operation_error||g->state_service.state_one_update_retirement.cleanup_error||
    g->state_service.course_transition_stage||g->state_service.course_entry_stage||g->state_service.course_caller_stage)return ssx3_runtime_cancel_pending(c,out,EBUSY);
 g->module_stop_active=1;if(from_four&&c->cursor==0)c->cursor=3;
 if(c->cursor==0){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_cancel_course_reset_continue(g->players,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);c->cursor=1;}
 if(c->cursor==1){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_cancel_phase_construction_continue(g->players,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);c->cursor=2;}
 if(c->cursor==2){if(g->players->phase_retire_kind){struct ssx3_sound_cancel_outcome child={0};
   int e=ssx3_player_manager_retire_computers_for_phase_continue(g->players,(int)g->players->phase_retire_kind-1,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}c->cursor=3;}
 if(c->cursor==3){if(g->state_service.state_one_cancel_owned&&!g->state_service.state_one_script)return ssx3_runtime_cancel_pending(c,out,ENODATA);
  if(g->state_service.state_one_script){if(g->state_service.state_one_cancel_owned){struct ssx3_sound_cancel_outcome child={0};
    int e=ssx3_script_course_cancel_channel_join_owned_continue(g->state_service.state_one_script,0,&g->state_service.state_one_stage,&child);ssx3_runtime_cancel_join(c,&child);
    if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->state_service.state_one_cancel_owned=0;
    if(g->state_service.state_one_stage==13)g->state_service.state_one_script_touched=0;}
   if(g->state_service.state_one_script_touched){struct ssx3_sound_cancel_outcome child={0};
    int retained=0,e=ssx3_script_course_cancel_channel_owned_continue(g->state_service.state_one_script,0,&g->state_service.state_one_stage,&retained,&child);g->state_service.state_one_cancel_owned=retained;ssx3_runtime_cancel_join(c,&child);
    if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);g->state_service.state_one_cancel_owned=0;g->state_service.state_one_script_touched=0;}
   struct ssx3_sound_cancel_outcome release_out={0};int e=state_one_script_release_continue(g,&release_out);ssx3_runtime_cancel_join(c,&release_out);
  if(!release_out.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&release_out);}
  c->cursor=4;}
 if(from_four){g->state_service.state_one_stage=0;g->state_service.state_one_exit_done=g->state_service.state_one_exit_owned=0;g->state_service.state_one_entry_pending=0;g->state_service.state_one_entry_retirement=(struct ssx3_sound_cancel_outcome){0};g->state_service.entry_incomplete=0;return ssx3_runtime_cancel_complete(c,out);}
 struct ssx3_gameplay_course_phase *phase=&g->course_phase;struct ssx3_native_script_runtime *runtime=phase->script;
 struct ssx3_wscript_process *script=g->actor_registry->script_loan;if(!script)return ssx3_runtime_cancel_pending(c,out,ENODATA);
 if(c->cursor==4){if(runtime&&script->course_reset_error&&script->course_reset_stage&&script->course_reset_stage!=6){
   while(c->index<4){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_script_course_cancel_channel_continue(runtime,c->index,&child);
    ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);++c->index;}}
  c->index=0;c->cursor=5;}
 if(c->cursor==5){if(runtime){while(c->index<2){unsigned i=c->index;if(phase->state10_script_touched&(1u<<i)){
     struct ssx3_sound_cancel_outcome child={0};int e=ssx3_script_course_cancel_channel_continue(runtime,i,&child);ssx3_runtime_cancel_join(c,&child);
     if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);phase->state10_script_touched&=~(1u<<i);}++c->index;}}
  c->index=0;c->cursor=6;}
 if(c->cursor==6){struct ssx3_sound_cancel_outcome speech={0};int stopped=ssx3_gameplay_course_state10_sound_abort_continue(g,phase,&speech);
  ssx3_runtime_cancel_join(c,&speech);if(!speech.completed)return ssx3_runtime_cancel_wait_child(c,out,stopped,&speech);
  if(runtime&&phase->state10_script_phase_owned){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_script_course_end_phase_abort_continue(runtime,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);phase->state10_script_phase_owned=0;}
  phase->state10_script_play_pending=0;c->cursor=7;}
 if(script->course_reset_stage&&script->course_reset_stage!=6){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_wscript_course_initialize_abort_continue(script,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}
 g->state_service.state_one_stage=0;g->state_service.state_one_exit_done=g->state_service.state_one_exit_owned=0;g->state_service.state_one_entry_pending=0;g->state_service.state_one_entry_retirement=(struct ssx3_sound_cancel_outcome){0};g->state_service.entry_incomplete=0;return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_gameplay_state_entry_abort(struct ssx3_native_gameplay_state *g,int *completed)
{if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_state_entry_abort_continue(g,&out);*completed=(int)out.completed;return out.operation_error?out.operation_error:e;}
