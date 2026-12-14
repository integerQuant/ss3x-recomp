#include "scripts/runtime/script_archive_slots.h"
#include "gameplay/course/course.h"
#include "gameplay/session/final_managers.h"
#include "gameplay/states/state_transition.h"
#include "services/process/actor.h"
#include "services/process/execution_manager.h"
#include "scripts/runtime/script_runtime.h"
#include "scripts/runtime/script_course.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "gameplay/hud/ui.h"
#include "replay/replay_owner.h"
#include "services/game/game_services.h"
#include "gameplay/world/snowfall.h"
#include "gameplay/views/viewport_effect.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/process/game_loop.h"
#include "rendering/renderer/owner.h"
#include "rendering/frames/source.h"
#include "player/spray/game_splash.h"
#include "gameplay/states/transition_manager.h"
#include "audio/process/sound_process.h"
#include "audio/world/event.h"
#include "audio/world/triggers.h"
#include "services/process/process_callbacks.h"
#include "services/io/file_channel.h"
#include <errno.h>
#include <string.h>
#include <stdlib.h>

static int construction_actor(struct ssx3_native_gameplay_state *g,struct ssx3_native_file_channel *files)
{
 if(!g||!g->process||!g->process->callbacks||!files)return EINVAL;
 if(g->loading_prefix&&g->loading_prefix->worker_task)return ssx3_gameplay_prefix_is_worker(g)?0:EPERM;
 return ssx3_process_callbacks_is_actor(g->process->callbacks)&&ssx3_native_file_is_designated_actor(files)?0:EPERM;
}
/* CCF75..CD2CE constructs the same task's post-menu graph. Active effect
 * frames and the outer FE admission remain separate. */
int ssx3_gameplay_post_menu_begin(struct ssx3_gameplay_post_menu *o,
 struct ssx3_gameplay_cc990_roster *roster,struct ssx3_native_sound_context *sound,
 struct ssx3_native_script_observer_registry *observers)
{
 if(!o||!roster||!sound||!observers||!roster->game||!roster->files)return EINVAL;
 struct ssx3_native_gameplay_state *g=roster->game;
 int admission=construction_actor(g,roster->files);if(admission)return admission;
 if(o->game||g->post_menu)return EBUSY;
 if(!roster->course||roster->stage!=10||roster->error||roster->closing||g->roster!=roster||
    !ssx3_native_gameplay_menu_ready(g)||!g->views||!g->world||!g->world->render||!g->world->render->renderer||
    !g->process->frontend||!g->process->frontend->game_loop||!g->process->frontend->services||!g->players||
    roster->reset.players!=g->players||sound->process!=roster->course->sound||
    sound->world_start.load_stage||sound->world_start.retire_stage)return ENODATA;
 if(g->ui||g->snowfall||g->surface_effects||g->viewport_effect||g->transition[0]||g->transition[1]||
    g->splash.splash[0]||g->splash.splash[1])return EBUSY;
 o->game=g;o->roster=roster;o->sound=sound;o->observers=observers;o->stage=1;g->post_menu=o;return 0;
}
static int fail(struct ssx3_gameplay_post_menu *o,int e)
{o->error=e?e:EIO;return o->error;}
struct module_publication_call {struct ssx3_native_gameplay_state *game;int error;};
static void module_publication_on_source(void *context)
{
 struct module_publication_call *c=context;struct ssx3_native_gameplay_state *g=c->game;
 if(g->process->published_game_module&&g->process->published_game_module!=g){c->error=EBUSY;return;}
 g->process->published_game_module=g; /* CD1C1, independent of process+74. */
}
int ssx3_gameplay_post_menu_step(struct ssx3_gameplay_post_menu *o,int *ready)
{
 if(!o||!ready||!o->game||!o->roster||!o->sound)return EINVAL;*ready=0;
 struct ssx3_native_gameplay_state *g=o->game;
 int admission=construction_actor(g,o->roster->files);if(admission)return admission;
 if(g->post_menu!=o||g->roster!=o->roster)return EINVAL;
 if(o->error)return o->error;if(o->closing)return ECANCELED;
 int e;
 if(o->stage==1){struct ssx3_native_game_loop *loop=g->process->frontend->game_loop;
  ssx3_native_game_transition_set_target(&loop->transition,93.0f,&loop->game_updates);o->stage=2;}
 if(o->stage==2){e=ssx3_native_gameplay_open_view_effects(g,o->observers);if(e)return fail(o,e);o->stage=3;}
 if(o->stage==3){e=ssx3_native_gameplay_open_viewport_effect(g,g->world->render->renderer);if(e)return fail(o,e);o->stage=4;}
 if(o->stage==4){e=ssx3_native_gameplay_open_surface_effects(g,g->world->render);if(e)return fail(o,e);o->stage=5;}
 if(o->stage==5){e=ssx3_gameplay_snowfall_open(g);if(e)return fail(o,e);o->stage=6;}
 if(o->stage==6){g->field_a8=0;g->field_a8_ready=1;o->stage=7;}
 if(o->stage==7){e=ssx3_native_sound_context_load_world(o->sound,&o->roster->reset);
  if(o->sound->world_start.load_stage||o->sound->world_start.error||o->sound->world_buffer_error)o->sound_started=1;
  if(e){if((e==EBUSY||e==EAGAIN)&&!o->sound->world_start.error&&!o->sound->world_buffer_error&&o->sound->world_start.load_stage<11&&
    !o->sound->source_stopped&&!o->sound->process->retiring&&!o->sound->world_start.retire_stage&&!o->sound->world_crowd_phase)return 0;return fail(o,e);}o->stage=8;}
 if(o->stage==8){struct ssx3_native_game_loop *loop=g->process->frontend->game_loop;
  ssx3_native_game_transition_set_target(&loop->transition,99.0f,&loop->game_updates);o->stage=9;}
 if(o->stage==9){
  if(!o->ui_owner){o->ui_owner=calloc(1,sizeof *o->ui_owner);if(!o->ui_owner)return fail(o,ENOMEM);}
  struct ssx3_game_configuration *configuration=NULL;int native_error=0;
  if(!ssx3_game_services_configuration(g->process->frontend->services,&configuration,&native_error)||!configuration)
   return fail(o,native_error?native_error:ENODATA);
  e=ssx3_gameplay_hud_ui_open(o->ui_owner,g,configuration);if(e)return fail(o,e);o->stage=10;}
 if(o->stage==10){
  struct module_publication_call call={g,0};int native=0;
  if(!ssx3_renderer_source_call(g->world->render->renderer,module_publication_on_source,&call,&native)){if(native==EBUSY||native==EAGAIN)return 0;return fail(o,native?native:EIO);}
  if(call.error){if(call.error==EBUSY||call.error==EAGAIN)return 0;return fail(o,call.error);}
  o->stage=11;
 }
 if(o->stage==11){int initial_ready=0;e=ssx3_gameplay_post_menu_initial_phase(o,&initial_ready);
  if(e)return e;if(!initial_ready)return 0;o->stage=12;}
 if(o->stage==12){e=ssx3_final_ai_open(o);if(e)return fail(o,e);o->stage=13;}
 if(o->stage==13){e=ssx3_final_visual_open(o);if(e)return fail(o,e);o->stage=14;}
 if(o->stage==14){e=ssx3_final_stats_open(o);if(e)return fail(o,e);o->stage=15;}
 if(o->stage==15){*ready=1;return 0;}return fail(o,EINVAL);
}
/* One actual CAC90 / alertable yield / readiness iteration per call. The
 * caller publishes CD1C1 before calling and retains this owner until teardown. */
static void module_playback_controller_on_source(void *context)
{
 struct module_publication_call *c=context;struct ssx3_native_gameplay_state *g=c->game;
 if(!g->process||!g->process->frontend||!g->replay||!g->replay->constructed||!g->replay->recording_initialized||g->replay->state!=8||!g->replay->input_gate_601){c->error=ENODATA;return;}
 int32_t selected=g->process->frontend->settings_controller;
 if(selected<0||selected>=4){c->error=ERANGE;return;}
 g->replay->reset_24=selected;
}
int ssx3_gameplay_post_menu_initial_phase(struct ssx3_gameplay_post_menu *o,int *ready)
{
 if(!o||!ready||!o->game||o->stage!=11||o->closing)return EINVAL;
 *ready=0;struct ssx3_native_gameplay_state *g=o->game;
 if(o->error)return o->error;
 int admission=construction_actor(g,o->roster?o->roster->files:NULL);if(admission)return admission;
 int e=0,native=0;
 if(o->roster->playback){
  if(!o->initial_phase_stage)o->initial_phase_stage=5;
  if(o->initial_phase_stage==5){struct module_publication_call call={g,0};
   if(!ssx3_renderer_source_call(g->world->render->renderer,module_playback_controller_on_source,&call,&native)){if(native==EBUSY||native==EAGAIN)return 0;return fail(o,native?native:EIO);}
   if(call.error)return fail(o,call.error);o->initial_phase_stage=6;}
  if(o->initial_phase_stage==6){e=ssx3_gameplay_state_request_deferred(g,16,0);
   if(e){if((e==EBUSY||e==EAGAIN)&&!g->replay_restore_damaged&&!g->state_service.module_snapshot_damaged)return 0;return fail(o,e);}o->initial_phase_stage=4;}
  if(o->initial_phase_stage==4){*ready=1;return 0;}return fail(o,EINVAL);
 }
 if(!o->initial_phase_stage){
  e=ssx3_gameplay_state_request_course_phase(g);if(e)return fail(o,e);
  o->initial_phase_stage=1;o->roster->initial_phase_started=1;
 }
 if(o->initial_phase_stage==1){
  e=ssx3_gameplay_state_step_course_transition(g);if(e)return fail(o,e);
  o->initial_phase_stage=2;
 }
 if(o->initial_phase_stage==2){
  struct ssx3_native_actor *actor=g->process->callbacks->actor;
  if(ssx3_gameplay_prefix_is_worker(g)){
   actor=ssx3_native_execution_manager_task_actor(g->loading_prefix->worker_manager,g->loading_prefix->worker_task);
   if(!actor)return EPERM;
  }
  if(!ssx3_native_actor_delay_zero(actor,&native))return fail(o,native);
  o->initial_phase_stage=3;
 }
 if(o->initial_phase_stage==3){
  int phase_ready=0;e=ssx3_native_gameplay_course_transition_ready(g,&phase_ready);if(e)return fail(o,e);
  if(!phase_ready){o->initial_phase_stage=1;return 0;}
  e=ssx3_gameplay_state_request_deferred(g,10,0);if(e)return fail(o,e);
  o->initial_phase_stage=4;
 }
 if(o->initial_phase_stage==4){*ready=1;return 0;}
 return fail(o,EINVAL);
}
/* Remember the first real native cleanup error while retries continue.
 * Busy/again describe retained work, not a consumed cleanup failure. */
static int cleanup_result(struct ssx3_gameplay_post_menu *o,int e)
{
 if(e&&e!=EBUSY&&e!=EAGAIN&&!o->cleanup_error)o->cleanup_error=e;
 return e;
}
/* Keep the actual loader's partial Sound, menu, bucket children and their
 * borrowed World/views live until each genuine destructor consumes them. */
int ssx3_gameplay_post_menu_retire_ui(struct ssx3_gameplay_post_menu *o)
{
 if(!o)return EINVAL;if(!o->game)return 0;
 struct ssx3_native_gameplay_state *g=o->game;
 if(!g->process||!g->process->callbacks||!o->roster||!o->roster->files)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks)||!ssx3_native_file_is_designated_actor(o->roster->files))return EPERM;
 if(g->post_menu!=o)return EINVAL;
 if(g->activation.stage)return EBUSY;
 /* No earlier UI, phase, or MenuSys teardown may run while a bucket
  * merge is suspended. Its real caller must resume it first. */
 if(g->process->effect_buckets.merge_active||g->process->effect_buckets.merging)return EBUSY;
 o->closing=1;
 if(o->stage!=15&&!o->error)o->error=ECANCELED;
 int e;
 /* Keep the actual Script loan and partial phase until its real cleanup. */
 if(o->initial_phase_stage){
  if(g->course_phase.script)o->script_archive_retire=1;
  struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_course_phase_shutdown_channels_continue(g,&g->course_phase,&child);
  if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
  if(!child.completed)return e?e:EBUSY;o->initial_phase_stage=0;
 }
 /* CC68F UI retirement precedes MenuSys and bucket/World retirement. */
 if(o->ui_owner){if(o->ui_owner->game){e=ssx3_gameplay_hud_ui_close(o->ui_owner);if(e)return cleanup_result(o,e);}
  free(o->ui_owner);o->ui_owner=NULL;}
 return 0;
}
static int retire_post_menu(struct ssx3_gameplay_post_menu *o,struct ssx3_grid_retirement_outcome *out)
{
 int e=ssx3_gameplay_post_menu_retire_ui(o);if(e)return e;
 if(!o||!o->game)return 0;
 struct ssx3_native_gameplay_state *g=o->game;
 if(o->retire_stage==0){e=ssx3_native_gameplay_close_menu_sys(g);if(e)return cleanup_result(o,e);o->retire_stage=1;}
 /* 1D4B10 visits bucket 2 before 3; 1D4440 walks each list backwards.
  * These are this component's later insertions; earlier owners remain live. */
 if(o->retire_stage==1){
  if(g->process->effect_buckets.merge_active||g->process->effect_buckets.retiring||g->process->effect_buckets.merging)return EBUSY;
  e=ssx3_gameplay_snowfall_close(g);if(e){cleanup_result(o,e);if(g->snowfall)return e;}
  e=ssx3_native_gameplay_close_surface_effects(g);if(e){cleanup_result(o,e);if(g->surface_effects)return e;}
  for(unsigned i=2;i-->0;)ssx3_game_splash_close(&g->splash.splash[i]);o->retire_stage=2;}
 if(o->retire_stage==2){
  if(g->process->effect_buckets.merge_active||g->process->effect_buckets.retiring||g->process->effect_buckets.merging)return EBUSY;
  e=ssx3_final_visual_close(o);if(e)return cleanup_result(o,e);
  e=ssx3_native_gameplay_close_viewport_effect(g);if(e){cleanup_result(o,e);if(g->viewport_effect)return e;}
  for(unsigned i=2;i-->0;){e=ssx3_transition_manager_close(&g->transition[i]);if(e){cleanup_result(o,e);if(g->transition[i])return e;}}
  o->retire_stage=3;}
 if(o->retire_stage==3){e=ssx3_final_stats_close(o);if(e)return cleanup_result(o,e);o->retire_stage=4;}
 if(o->retire_stage==4){e=ssx3_final_ai_close(o);if(e)return cleanup_result(o,e);o->retire_stage=5;}
 /* CC962 is after World retirement. The Sound owner and actor remain live;
  * neither an in-flight Sound load nor its buffers are silently discarded. */
 if(g->world)return 0;
 /* CC839: release the roster's FX while retaining its file/priority loan
  * until the post-menu Sound and Script continuations are finished. */
 e=ssx3_gameplay_cc990_roster_release_effects(o->roster);if(e)return cleanup_result(o,e);
 /* CC94C/11E280 precedes the distinct CC957/10C2F0 and CC962/10A590.
  * The process audio service survives the destroyed World and Players. */
 if(o->sound_started&&o->sound_retire_stage==0){struct ssx3_sound_cancel_outcome child={0};
  if(!o->sound->process||!o->sound->process->world_audio)return ENODATA;
  e=ssx3_world_audio_group_retire_all_continue(o->sound,o->sound->process->world_audio,&child);
  if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
  if(!child.completed)return e?e:EBUSY;o->sound_retire_stage=1;
 }
 if(o->sound_started&&o->sound_retire_stage==1){
  e=ssx3_world_audio_clear_selected(o->sound->process->world_audio);if(e)return e;o->sound_retire_stage=2;
 }
 if(o->sound_started&&o->sound_retire_stage==2){struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_native_sound_context_retire_gameplay_continue(o->sound,&child);
  if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
  if(!child.completed)return e?e:EBUSY;o->sound_retire_stage=3;
 }
 if(o->sound_started){struct ssx3_sound_cancel_outcome child={0};e=ssx3_native_sound_context_retire_world_continue(o->sound,&child);
  if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
  if(!child.completed)return e?e:EBUSY;o->sound_started=0;}
 if(o->script_archive_retire){
  int native=0;struct ssx3_native_file_result result={0};
  if(!g->script_channels)return cleanup_result(o,ENODATA);
  struct ssx3_script_close_outcome closed={0};native=ssx3_script_course_close_continue(g->script_channels,&result,&closed);
  if(closed.operation_error&&!o->error)o->error=closed.operation_error;
  if(closed.cleanup_error&&!o->cleanup_error)o->cleanup_error=closed.cleanup_error;
  if(!closed.completed)return native?native:EBUSY;o->script_archive_retire=0;
 }
 g->post_menu=NULL;out->operation_error=o->error;out->cleanup_error=o->cleanup_error;out->completed=1;memset(o,0,sizeof *o);return out->cleanup_error;
}

int ssx3_gameplay_post_menu_retire_continue(struct ssx3_gameplay_post_menu *o,struct ssx3_grid_retirement_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_grid_retirement_outcome){0};if(!o)return EINVAL;
 if(!o->game){out->completed=1;return 0;}int error=retire_post_menu(o,out);
 if(!out->completed){out->operation_error=o->error;out->cleanup_error=o->cleanup_error;}return error;
}
int ssx3_gameplay_post_menu_retire(struct ssx3_gameplay_post_menu *o)
{
 struct ssx3_grid_retirement_outcome out={0};return ssx3_gameplay_post_menu_retire_continue(o,&out);
}
