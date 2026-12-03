#include "native_gameplay_state_transition.h"
#include "native_gameplay_owner.h"
#include "native_game_process_context.h"
#include "native_first_state_owner.h"
#include "native_gameplay_world.h"
#include "native_game_view_layout.h"
#include "native_game_view.h"
#include "native_game_services.h"
#include "native_game_music.h"
#include "native_player_manager.h"
#include "native_replay_owner.h"
#include "native_sound_process.h"
#include "native_sound_player_special.h"
#include "native_gameplay_course_wscript.h"
#include "native_fe_ui_context.h"
#include "native_ui_update.h"
#include <errno.h>

/* CAC90 selects the already-requested child only after the enclosing real
 * state2 update has run. D65B0 is resumed in Source order; native errors
 * after an effect retain their stage and parent loans. */
int ssx3_gameplay_state_enter_three(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->state_service.initialized||!g->process||!g->process->frontend)return EINVAL;
 struct ssx3_native_first_state_process *f=g->process->frontend;
 if(!g->players||!g->replay||!g->views||!g->world||!g->ui||!g->course||!g->actor_registry||!f->services||!f->renderer||!f->audio||!f->audio->owner)return ENODATA;
 if(!g->state_three.stage){
  if(!g->state_service.current_present||g->state_service.current!=2||!g->state_two.active||g->state_two.stage!=25||
     g->state_service.pending!=3||g->state_service.pending_argument||g->state_service.entry_incomplete||
     g->state_service.phase_present||g->state_service.phase_pending||g->state_service.hud_closing)return ENOTSUP;
  if(((g->process->game_mode.selection.category!=3||(g->process->game_mode.selection.session<0||g->process->game_mode.selection.session>2))&&(g->process->game_mode.selection.category!=4||g->process->game_mode.selection.session!=1))||g->replay->state!=13)return ENOTSUP;
  int e=ssx3_native_sound_context_acquire_player(f->audio->owner);if(e)return e;
  g->state_three.sound=f->audio->owner;g->state_three.session=g->process->game_mode.selection.session;g->state_three.category=g->process->game_mode.selection.category;g->state_three.stage=1;
 }
 if(g->state_three.error)return g->state_three.error;
 if(g->state_three.sound!=f->audio->owner||g->process->game_mode.selection.session!=g->state_three.session||g->process->game_mode.selection.category!=g->state_three.category)return EBUSY;
 int e=0,native=0,present=0;
 if(g->state_three.stage==1){e=ssx3_gameplay_state_exit_two(g);if(e){if(!g->state_two.active)g->state_three.error=e;return e;}g->state_three.stage=2;}
 if(g->state_three.stage==2){
  g->state_service.previous=g->state_service.current;g->state_service.previous_present=g->state_service.current_present;
  g->state_service.current=3;g->state_service.current_present=1;g->state_service.pending=g->state_service.pending_argument=0;
  g->state_service.entry_incomplete=1;g->state_three.stage=3;
 }
 if(g->state_three.stage==3){unsigned second=0;
  if(g->views->camera_count==2){if(!g->views->owned_views[1]||g->views->owned_views[1]->view_index<0)return ENODATA;second=(unsigned)g->views->owned_views[1]->view_index;}
  e=ssx3_native_game_view_layout_update(g->views,f->renderer,&g->world->parent.grid.sections,3,g->replay->state,second);
  if(e){g->state_three.error=e;return e;}g->state_three.stage=4;
 }
 if(g->state_three.stage==4){g->players->state_flag_8c=0;g->state_three.stage=5;}
 if(g->state_three.stage==5){if(!ssx3_game_services_select_provider(f->services,0,&native))return native?native:EIO;g->state_three.stage=6;}
 if(g->state_three.stage==6){e=ssx3_native_replay_reset_recording(g->replay,g->players->human_count);if(e)return e;g->state_three.stage=7;}
 if(g->state_three.stage==7){e=ssx3_native_replay_start_recording(g->replay);if(e)return e;g->state_three.stage=8;}
 if(g->state_three.stage==8){e=ssx3_game_services_kind_access(f->services,0,&present);if(e)return e;g->state_three.stage=9;}
 if(g->state_three.stage==9){if(g->state_three.category==4){if(g->state_service.state_three_target){g->state_service.pending=g->state_service.state_three_target;g->state_service.pending_argument=g->state_service.state_three_argument;}g->state_three.stage=13;}else{ssx3_player_manager_set_state(g->players,4);g->state_three.stage=10;}}
 if(g->state_three.stage==10){int consumed=0;e=ssx3_sound_state3_begin_cue(g->state_three.sound,&consumed);
  if(consumed)g->state_three.stage=11;if(e){g->state_three.error=e;return e;}if(!consumed)return EBUSY;}
 if(g->state_three.stage==11){e=ssx3_native_gameplay_course_wscript_named(g,ssx3_ui_name_id("StartlightBegin"));
  if(e){g->state_three.error=e;return e;}g->state_three.stage=12;}
 if(g->state_three.stage==12){e=ssx3_native_ui_mark_primary_for_state(g->ui);if(e){g->state_three.error=e;return e;}g->state_three.stage=13;}
 if(g->state_three.stage==13){e=ssx3_native_sound_context_release_player(g->state_three.sound);if(e)return e;
  g->state_three.sound=NULL;g->state_three.stage=0;g->state_service.entry_incomplete=0;}
 return 0;
}
/* Native fatal cleanup; never replays a failed Source entry or undoes its
 * prior effects. A partial FF870 launch has its own real abort. */
int ssx3_gameplay_state_abort_three(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->state_three.stage)return EINVAL;
 int e=0,done=0,first=g->state_three.error;
 if(g->state_three.sound){e=ssx3_sound_state3_begin_cue_cancel(g->state_three.sound,&done);if(!done)return e?e:EBUSY;if(e&&!first)first=e;}
 if(g->state_two.active){e=g->module_stop_active?ssx3_gameplay_state_retire_two(g):ssx3_gameplay_state_abort_two(g);
  if(g->state_two.active){if(e&&e!=EBUSY&&e!=EAGAIN&&!g->state_three.error)g->state_three.error=e;return e?e:EBUSY;}
  if(e&&!first)first=e;if(first&&!g->state_three.error)g->state_three.error=first;}
 if(g->state_three.sound){e=ssx3_native_sound_context_release_player(g->state_three.sound);if(e)return e;}
 g->state_three.sound=NULL;g->state_three.stage=0;g->state_three.error=0;
 return first;
}
