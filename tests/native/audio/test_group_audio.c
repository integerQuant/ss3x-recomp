#include "../lifecycle/lifecycle_host.h"
#include "group/sound.h"
#include "gameplay/ui/choice.h"
#include "gameplay/ui/replay_ui.h"
#include "gameplay/ui/replay_save.h"
#include "services/saves/save_context_base.h"
#include "services/saves/save_manager.h"
#include "replay/replay_file.h"
#include "services/saves/game_save_restore.h"
#include "frontend/startup/owner.h"
#include "services/process/process_state_retirement.h"
#include "frontend/ui/text.h"
#include <openssl/hmac.h>
#include <openssl/crypto.h>
#include "gameplay/ui/pause_options.h"
#include "frontend/options/audio_menus.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/screen.h"
#include "../lifecycle/shared_fixture_selection.h"
#include "services/game/game_music.h"
#include "rendering/startup/graphics_owner.h"
#include "audio/movie/owner.h"
#include "frontend/loading/pre_game.h"
#include "frontend/loading/game.h"
#include "player/speech/speech_identity.h"
#include "player/manager/selection.h"
#include "services/numeric/renderer_numeric.h"
#include "scripts/runtime/script_embedded.h"
#include "scripts/runtime/script_archive_slots.h"
#include "grid/avalanche/snapshot.h"
/* Reused process-fixture component. All process services are the live Source
 * owners; the test positions are held until the group really retires. */
#include "audio/process/sound_process.h"
#include "audio/world/group.h"
#include "audio/world/triggers.h"
#include "grid/resources/property.h"
#include "audio/world/event.h"
#include "services/game/game_start_services.h"
#include "audio/world/crowd.h"
#include "audio/sequence/sound_midi_tick.h"
#include "services/process/game_scheduler.h"
#include "services/process/timer_service.h"
#include "services/numeric/game_random.h"
#include "services/process/game_process_context.h"
#include "audio/process/sound_inherited.h"
#include "audio/device/output_owner.h"
#include "audio/device/buffers.h"
#include "audio/device/engine.h"
#include "audio/mixer/voice_pool.h"
#include "audio/streams/stream_registry.h"
#include "audio/sequence/sound_sequence.h"
#include "audio/music/voice.h"
#include "services/process/process_exit_callbacks.h"
#include "physics/control/human.h"
#include "physics/control/input.h"
#include "physics/control/start_input.h"
#include "player/state/transition.h"
#include "physics/air/bailout.h"
#include "physics/control/button_animation.h"
#include "physics/air/launch.h"
#include "physics/air/landing.h"
#include "physics/ground/ground_contact.h"
#include "physics/ground/ground_frame.h"
#include "physics/air/recovery.h"
#include "physics/air/jump_frame.h"
#include "physics/triggers/proximity.h"
#include "audio/world/sound_spatial.h"
#include "player/speech/metric_speech.h"
#include "player/speech/speech_parameters.h"
#include "audio/speech/player_entity.h"
#include "audio/gameplay/sound_player_stop.h"
#include "physics/sound/player_queue.h"
#include "player/animation/sound.h"
#include "player/state/lifecycle.h"
#include "scripts/player/player_script.h"
#include "gameplay/session/owner.h"
#include "gameplay/hud/ui.h"
#include "services/process/process_ui.h"
#include "gameplay/states/state_transition.h"
#include "input/input_consumer.h"
#include "gameplay/session/stream_frame.h"
#include "gameplay/session/simulation_frame.h"
#include "gameplay/ui/ui_runtime.h"
#include "gameplay/awards/career.h"
#include "gameplay/awards/progress.h"
#include "gameplay/world/world.h"
#include "physics/triggers/course_trigger.h"
#include "scene/lighting/palette_file.h"
#include "gameplay/course/course.h"
#include "rendering/textures/map_textures.h"
#include "gameplay/ui/session_map.h"
#include "gameplay/world/world_map.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/textures.h"
#include "gameplay/session/final_managers.h"
#include "frontend/scenes/particles.h"
#include "gameplay/world/snowfall.h"
#include "services/process/game_loop.h"
#include "services/process/execution_manager.h"
#include "services/process/actor.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "grid/objects/class0_owner.h"
#include "services/io/strm_owner.h"
#include "player/manager/manager.h"
#include "replay/replay_owner.h"
#include "services/game/game_services.h"
#include "services/game/game_configuration.h"
#include "services/game/game_services_data.h"
#include "frontend/riders/character_process.h"
#include "player/loading/load_list.h"
#include "player/loading/asset_paths.h"
#include "gameplay/views/target.h"
#include "gameplay/views/chase.h"
#include "gameplay/views/layout.h"
#include "scripts/runtime/script_scope.h"
#include "scripts/runtime/script_event_value.h"
#include "scripts/runtime/script_program_asset.h"
#include "scripts/player/lifecycle.h"
#include "scripts/player/target.h"
#include "scripts/player/motion.h"
#include "player/loading/load.h"
#include "physics/world/world_owner.h"
#include "player/manager/animation.h"
#include "player/animation/runtime.h"
#include "scene/assets/refpack.h"
#include "frontend/ui/file.h"
#include "grid/resources/descriptor.h"
#include "frontend/scenes/scene_lifetime.h"
#include "rendering/frames/frame.h"
#include "services/game/game_action_owner.h"
#include "scripts/runtime/script_runtime.h"
#include "gameplay/session/loader.h"
#include "gameplay/session/production_game_module.h"
#include "services/startup/startup_states.h"
#include "scripts/sound/script_sound_resources.h"
#include "frontend/animation/owner.h"
#include "player/state/track_regions.h"
#include "physics/routes/track_data.h"
#include "scripts/actions/map.h"
#include "player/state/channels.h"
#include "frontend/animation/update.h"
#include "gameplay/views/view.h"
#include "gameplay/states/transition_manager.h"
#include "services/process/process_startup.h"
#include "rendering/startup/process.h"
#include "scene/spatial/view_matrix_stack.h"
#include "frontend/scenes/scene_draw.h"
#include "scripts/world/process.h"
#include "grid/resources/metadata_parent.h"
#include "player/state/reset_route.h"
#include "physics/contacts/contact_physics.h"
#include "gameplay/metrics/metrics.h"
#include "gameplay/metrics/scores.h"
#include "audio/speech/selection.h"
#include <errno.h>
#include <stddef.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
#include <fenv.h>
#include <xmmintrin.h>
#include "../player/audio/audio46_pcm16_probe.inc"

int ssx3_test_crowd_bank_loop(struct ssx3_script_sound_bank *);
int ssx3_test_player_scene_owner(struct ssx3_player *,struct ssx3_game_services_owner *,
 struct ssx3_native_file_channel *,struct ssx3_command_banks *,const struct ssx3_game_mode_selection *,const int *);
int ssx3_test_player_sound_ready(struct ssx3_player *,struct ssx3_animation_runtime *,const struct ssx3_player_reset_services *);

static int group_file_job(struct ssx3_native_file_channel *files,struct ssx3_native_file_request *q)
{
 int error=0;if(!ssx3_native_file_submit(files,q))return EIO;
 int waited=ssx3_native_file_wait(files,q,&error);
 if(!ssx3_native_file_retire(files,q)){fprintf(stderr,"group audio retained file request\n");_Exit(1);}
 if(!waited)return error?error:EIO;
 return q->result.status==SSX3_NATIVE_FILE_OK?0:(q->result.native_error?q->result.native_error:EIO);
}
#include "group/track.inc"
/* One Source-serialized fixture owns backing across nested UI retirement and
 * the real outer Sound close. This storage never enters production. */
struct dynamic_audio_owner {
 struct ssx3_native_sound_process sound;
 struct ssx3_process_exit_callbacks exits;
 struct ssx3_world_audio_process world_audio;
 struct ssx3_native_game_start_services *start;
 struct ssx3_native_file_provider *audio_provider,*speech_provider;
 struct ssx3_native_file_channel *files;
 struct ssx3_game_services_owner *services;
 struct ssx3_native_game_scheduler *scheduler;
};
static struct dynamic_audio_owner *dynamic_audio;
#include "../lifecycle/shared_fixture_types.inc"
static struct player_speech_fixture {
  struct shared_fixture shared_fixture;
  struct replay41_restore_probe *replay41_restore;
  struct {struct ssx3_native_game_process_context *process;struct ssx3_native_game_state *module;struct ssx3_native_gameplay_state *game;double deadline;unsigned reported,observed_consumed;} production_retirement;
  struct ssx3_player_human *human;
  struct ssx3_gameplay_hud_ui gameplay_hud;
  struct ssx3_native_gameplay_state game;
  struct ssx3_gameplay_world world;
  struct ssx3_gameplay_loader loader;
  struct ssx3_gameplay_cc990_roster extracted_fx;
  struct ssx3_avalanche_restore avalanche_restore;
  struct ssx3_scene_setting_world settings;
   unsigned opened_effect_buckets,restore_controller,restore_second_controller,sound_loan;
   int32_t final_controller_port,final_second_controller_port;
   unsigned restore_hud47_mode;int32_t hud47_prior_session,hud47_prior_base,hud47_prior_variant,hud47_prior_category,hud47_prior_event,hud47_prior_course;
   struct ssx3_native_script_runtime scripts;
   struct ssx3_native_script_embedded script_embedded;
   struct ssx3_native_script_archive_slots local_script_archives;
   struct ssx3_native_script_runtime *script_owner;
   struct ssx3_native_file_provider *script_provider;
   struct ssx3_animation_assets script_animations;
   struct ssx3_script_sound_resources script_sounds;
   struct ssx3_native_owned_archive *script_archive;
   const struct ssx3_native_archive_node *script_program;
   struct ssx3_native_script_task *script_task;
   struct ssx3_native_script_context *transition_context,*descriptor_contexts[10];
   int32_t script_course_id,saved_script_course;unsigned script_course_changed;
  struct ssx3_player_lifecycle_inputs inputs;
  struct ssx3_native_script_arena arena;
  struct ssx3_native_script_scope scope;
  struct ssx3_script_program_command command;
   struct ssx3_native_sound_context *sound;
    struct ssx3_native_file_provider *world_provider;
    struct ssx3_wscript_process world_scripts;
   struct ssx3_player_track_identifiers track_ids;unsigned char *original_track;size_t original_track_size;
   struct ssx3_animation_runtime animation;
   struct ssx3_player_animation_source source;
   struct ssx3_game_mode_selection load_mode;
   struct ssx3_player_reset_services reset;
  const char *stage;const int *live_priority;
  unsigned checked,score_completed,dynamic_completed,channel_completed,material35_completed,fence36_completed,class37_completed,camera32_completed,camera33_completed,audio46_completed,hud47_completed,loader30_completed,trail25_completed,spark26_completed,effects27_completed,manager28_completed;
} *player_speech_owner;
/* The grid owns marker records and the Script runtime owns their table.
 * Retire the real group before unbinding either borrowed owner. */
static int player_fixture_retire_markers(struct player_speech_fixture *f)
{
 struct ssx3_grid_world *grid=&f->world.parent.grid.world;
 if(!grid->world||!grid->script_markers)return 0;
 if(!f->script_owner||grid->script_markers!=&f->script_owner->markers||grid->script_identifiers!=&f->track_ids)return EINVAL;
 if(grid->groups&&grid->group_count>2&&!ssx3_grid_world_retire_group(grid,2))return EBUSY;
 for(unsigned i=0;i<50;i++)if(f->track_ids.identifier[i]==1){
  if(f->script_owner->markers.groups[i])return EBUSY;break;
 }
 return ssx3_grid_world_unbind_script_markers(grid);
}
static int player_fixture_rider_tick(struct player_speech_fixture *,struct ssx3_player *);
static struct ssx3_player_human *player_fixture_human(struct player_speech_fixture *f)
{return f->human?f->human:(f->game.players?f->game.players->owned_humans[0]:NULL);}
static int player_fixture_close_human(struct player_speech_fixture *f)
{
 if(f->game.players&&f->game.players->owned_humans[0])return ssx3_player_manager_retire_human(f->game.players,0);
 return f->human?ssx3_player_human_close(&f->human):0;
}
#include "group/views_and_input.inc"
#include "group/script_camera.inc"
#include "../player/scripts/script_camera_remaining_probe.inc"
#include "../player/scripts/script_camera_shake_probe.inc"
#include "../player/scripts/script_speech7_probe.inc"
#include "group/script_scope.inc"
#include "group/movement.inc"
#include "grid/actors/actor_process.h"
#include "grid/actors/actor_change_queue.h"
#include "grid/class4/owner.h"
#include "grid/objects/basic_owner.h"
#include "physics/rails/owner.h"
#include "physics/rails/construct.h"
#include "grid/class4/controller.h"
#include "grid/class4/attachments.h"
#include "grid/motion/spline_instance.h"
#include "grid/actors/script_actor_ops.h"
#include "physics/control/manager_empty.h"
#include "gameplay/course/course_input.h"
#include "frontend/menus/rules.h"
#include "audio/music/countdown_music.h"
#include "audio/gameplay/sound_gameplay_begin_tail.h"
#include "../player/route_probe.inc"
#include "../player/avalanche_resource_probe.inc"
#include "physics/contacts/contact_script.h"
#include "../player/physics/collision_response_probe.inc"
#include "../player/physics/collision_special77_probe.inc"
#include "../player/dynamic_probe.inc"
#include "../player/active_draw_probe.inc"
#include "../player/physics/physics_query_probe.inc"
#include "../player/physics/physics_air_probe.inc"
#include "../player/physics/physics_ground_probe.inc"
#include "../player/physics/physics_board_probe.inc"
#include "../player/course_trigger_probe.inc"
#include "../player/peer_probe.inc"
#include "../player/audio/audio46_meter_probe.inc"
#include "../player/state2_runtime_probe.inc"
static int shared_fixture_open(struct shared_fixture *,struct player_speech_fixture *,struct ssx3_command_banks *,int,int);
static int shared_fixture_close(struct shared_fixture *);
static void shared_fixture_fail(struct shared_fixture *,int);
#include "../player/hud47_probe.inc"
#include "../player/trail25_probe.inc"
#include "../player/spark26_probe.inc"
#include "../player/mode_results.inc"
static int player_fixture_two_humans(struct player_speech_fixture *f,struct ssx3_native_game_action_owner *actions,struct ssx3_command_banks *banks,int dynamic)
{
 f->stage="two actual Human indices, manager sensing and view lifetimes";
 struct ssx3_player_manager *m=f->game.players;struct ssx3_player_human *other=NULL;
 int e=0,native=0,restore_port=0;int32_t old_port=0;int single_closed=0;
 #define TWO_CHECK(x) do{if(!(x)){fprintf(stderr,"Two Humans line=%d error=%d\n",__LINE__,e);e=EIO;goto done;}}while(0)
 TWO_CHECK(m->human_count==1&&m->player_count==1&&m->owned_humans[0]);
 /*Actual139C0 loads both Humans before CCE9F constructs their views.
  *A prior one-view fixture cannot supply Human1's reset callback. */
 e=ssx3_native_gameplay_close_view_effects(&f->game);if(e)goto done;
 e=ssx3_native_gameplay_close_views(&f->game);if(e)goto done;single_closed=1;
 e=ssx3_player_human_create(&other,&f->inputs);if(e)goto done;
 e=player_fixture_load_human_index(f,other,banks,&f->reset,1);
 if(e){fprintf(stderr,"Human1 load state=%d load=%d prefix=%d pose=%d reset=%d\n",other->player.load_state,other->player.load_error,
  other->player.load_prefix.failure,other->player.load_prefix.pose.failure,other->player.reset.failure);goto done;}
 TWO_CHECK(other->player.selection_index==1&&other->player.local_human_index==1&&other->player.load_state==7);
 if(!ssx3_game_services_active_controller(f->sound->process->services,1,&old_port,&native)){e=native?native:EIO;goto done;}
 if(!ssx3_game_services_character_controller(f->sound->process->services,1,1,&native)){e=native?native:EIO;goto done;}restore_port=1;
 e=ssx3_player_human_bind_input(other,actions);if(e)goto done;
 e=ssx3_player_manager_adopt_human(m,&other);if(e)goto done;
 struct ssx3_player *first=m->players[0],*second=m->players[1];
 TWO_CHECK(!other&&m->human_count==2&&m->player_count==2&&first!=second&&
  first->selection_index==0&&second->selection_index==1&&first->input!=second->input);
 e=ssx3_native_gameplay_open_views(&f->game,&f->script_owner->observers,actions,2);if(e)goto done;
 e=ssx3_native_gameplay_open_view_effects(&f->game,&f->script_owner->observers);if(e)goto done;
 TWO_CHECK(f->game.views->camera_count==2&&first->camera_borrowers&&second->camera_borrowers);
 e=ssx3_player_manager_initialize_proximity(m);if(e)goto done;
 TWO_CHECK(first->proximity[1].active&&second->proximity[0].active&&
  first->proximity[1].other_human&&second->proximity[0].other_human);
 uint32_t tick=m->tick;TWO_CHECK((dynamic||((int32_t)tick%6==0&&!m->ranking_kind)));
 /* Mode2 retains the actual pair for the separate effect component. */
 if(dynamic==2)goto done;
 if(dynamic){
  struct ssx3_game_configuration *config=NULL;
  if(!ssx3_game_services_configuration(f->sound->process->services,&config,&native)){e=native?native:EIO;goto done;}
  e=ssx3_gameplay_hud_ui_open(&f->gameplay_hud,&f->game,config);if(e)goto done;
  e=player_peer_probe(f,first,second);goto done;
 }
 e=ssx3_player_manager_update_proximity(m,&f->reset);if(e)goto done;
 int kind=0;e=ssx3_player_proximity_relationship(&f->reset,0,1,&kind);if(e)goto done;
 TWO_CHECK(m->tick==tick&&first->proximity[1].distance==second->proximity[0].distance&&
  isfinite(first->proximity[1].distance)&&first->proximity[1].contact==(kind>1)&&!second->proximity[0].contact&&
  first->reset.value_154==-50000.0f&&second->reset.value_158==50000.0f);
 e=ssx3_player_update_nearby_reaction(first,&f->reset);if(!e)e=ssx3_player_update_nearby_reaction(second,&f->reset);if(e)goto done;
 TWO_CHECK(ssx3_player_manager_retire_human(m,1)==EBUSY&&m->owned_humans[1]);
 done:
 if(dynamic&&!e)f->stage="peer HUD retirement";
 if(dynamic&&f->gameplay_hud.game){int close=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(!e)e=close;}
 if(dynamic&&!e)f->stage="peer view and transition retirement";
 {int close=ssx3_native_gameplay_close_view_effects(&f->game);if(!e)e=close;
  if(!close){close=ssx3_native_gameplay_close_views(&f->game);if(!e)e=close;}}
 if(dynamic&&!e)f->stage="peer second Human retirement";
 /* In the dynamic lifetime both real Humans remain intact until their
  * positional Sound monitors finish. The earlier view-owned EBUSY check
  * has already exercised the real premature-retirement refusal. */
 if(!dynamic&&m->owned_humans[1]){int close=ssx3_player_manager_retire_human(m,1);if(!e)e=close;}
 if(other){int close=ssx3_player_human_close(&other);if(!e)e=close;}
 if(restore_port&&dynamic&&m->owned_humans[1]&&getenv("SSX3_NATIVE_TEST_HUD47_INPUT")){
  f->final_second_controller_port=old_port;f->restore_second_controller=1;restore_port=0;
  fprintf(stderr,"HUD47_INPUT_ASSIGNMENT_RETAINED player=1 current=1 prior=%d live_Human_and_UI_loan\n",old_port);
 }
 if(restore_port&&!ssx3_game_services_character_controller(f->sound->process->services,1,old_port,&native)&&!e)e=native?native:EIO;
 if(!e&&single_closed&&!dynamic)e=player_fixture_open_views(f,actions,0);
 #undef TWO_CHECK
 if(!e&&!dynamic)puts("PLAYER_TWO_HUMANS_PASS actual_index0_1_load7 input_owners manager_adoption real_two_views_TransitionMan lifetime14030_14400_original_profile_relation_distance_asymmetric_flag_both_reset_limits actual_nearby_Rider_consumer active_view_retirement_refusal close_views_then_last_Human_reuse no_full_manager_frame_or_physical_second_controller_claim");
 return e;
}
#include "../player/effects27_probe.inc"
#include "../player/color_effects27_probe.inc"
#include "../player/manager28_probe.inc"
#include "../lifecycle/shared_fixture_lifecycle.inc"
#include "../player/row44_sky_probe.inc"
#include "../player/row44_mission_probe.inc"
#include "../player/mission39_probe.inc"
#include "../player/replay/replay41_probe.inc"
#include "../player/replay/replay41_surface_probe.inc"
#include "../player/replay/replay41_manager_probe.inc"
#include "../player/replay/replay41_wscript_probe.inc"
#include "group/player_sound.inc"
#include "group/launch_and_scoring.inc"
#include "group/special_effects.inc"
#include "group/balance.inc"
#include "group/rider_and_manager.inc"
#include "group/loader_workers.inc"
#include "group/roster_and_equipment.inc"

#include "group/script_publication.inc"
#include "group/course_loader.inc"
#include "group/module_lifetime.inc"
#include "../replay/replay41_live_module_probe.inc"
#include "group/frame_observers.inc"
#include "group/pause_and_map.inc"
#include "group/hud.inc"
#include "../replay/replay41_enclosing_probe.inc"
#include "group/replay_results.inc"
#include "group/replay_ui.inc"

#include "group/module_frames.inc"
#include "group/hud_retirement.inc"
#include "group/player_lifecycle.inc"
int ssx3_test_player_speech_loan(struct ssx3_native_sound_context *sound,
   struct ssx3_command_banks *banks,const struct ssx3_game_mode_selection *mode,const int *priority,
   struct ssx3_game_services_data *data,struct ssx3_native_game_action_owner *actions,int score_scope)
{
 /* Material drawing has its own real dynamic lifetime below. The independent
  * baseline/scoring Player suites retain their ordinary coverage and coupled
  * teardown; they are not prerequisites or acceptance for this selector. */
 const char *pulse23=getenv("SSX3_NATIVE_TEST_AUDIO46_PULSE23");
 if(((pulse23&&!strcmp(pulse23,"1"))||getenv("SSX3_NATIVE_TEST_HUD47_INPUT")||ssx3_native_fixture_case())&&score_scope!=2)return 0;
 if(((getenv("SSX3_NATIVE_TEST_LOADER30")||(getenv("SSX3_NATIVE_TEST_LOADER30_FATAL")||getenv("SSX3_NATIVE_TEST_LOADER30_BACKEND_ERROR")||getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME")))||getenv("SSX3_NATIVE_TEST_AUDIO46")||getenv("SSX3_NATIVE_TEST_CAMERA33")||getenv("SSX3_NATIVE_TEST_CAMERA32")||getenv("SSX3_NATIVE_TEST_CLASS37")||getenv("SSX3_NATIVE_TEST_MATERIAL35")||getenv("SSX3_NATIVE_TEST_FENCE36")||getenv("SSX3_NATIVE_TEST_TRAIL25")||getenv("SSX3_NATIVE_TEST_SPARK26")||getenv("SSX3_NATIVE_TEST_EFFECTS27")||getenv("SSX3_NATIVE_TEST_MANAGER28"))&&score_scope!=2){
  if(!(getenv("SSX3_NATIVE_TEST_AUDIO46_LIFETIME")&&score_scope==0)){
   fprintf(stderr,"FOCUSED_COMPONENT_SKIP independent_baseline_or_score_Player_suite\n");return 0;}
 }
   int e=player_lifecycle_speech(sound,banks,mode,priority,data,actions,score_scope);
 if(e)fprintf(stderr,"Human fixture stage=%s error=%d\n",player_speech_owner?player_speech_owner->stage:"allocation",e);
 return e;
}
/* Proposed caller supplies the already-published game process and these real
 * Source service owners; this function never manufactures a sound process. */
int ssx3_test_group_audio(struct ssx3_native_file_channel *files,
 struct ssx3_native_game_scheduler *scheduler,struct ssx3_game_services_owner *services,
 struct ssx3_game_random *random,const int *priority,const ssx3_native_output_settings *settings,
 int (*check_ui)(struct ssx3_native_sound_context *,void *),void *ui_context)
{
 if(!files||!scheduler||!services||!random||!priority||!settings)return EINVAL;
 struct ssx3_process_callbacks *callbacks=ssx3_native_game_scheduler_callbacks(scheduler);
 if(!callbacks||!ssx3_process_callbacks_is_actor(callbacks))return EPERM;
 struct ssx3_native_game_process_context *game=ssx3_native_game_process_current();
 if(!game||game->gameplay)return EINVAL;
 struct ssx3_process_exit_callbacks exits={0};struct ssx3_native_sound_process process={0};
 struct ssx3_native_file_provider *provider=NULL,*speech_provider=NULL;
 struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
  .input.mount={.path="data/audio/audio.big",.prefix="data/audio/audio.big"}};
 struct ssx3_sound_context_attachment a={.values={0,0,0,1}},b={.values={1,0,0,1}};
 a.vector=a.values;b.vector=b.values;
 int error=0,consumed=0,loaded=0,handle_a=-1,handle_b=-1,pushed=0;int32_t nonspatial=-1;const char *stage="mount";
 error=group_file_job(files,&q);if(q.result.status==SSX3_NATIVE_FILE_OK)provider=q.result.provider;
 if(error||!provider){if(!error)error=EIO;goto done;}
 /*175670 startup owns this actual provider before Sound reads CHAR headers.
  * Without it, the optional missing-header branch genuinely creates no banks. */
 q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
  .input.mount={.path="data/audio/speech.big",.prefix="data/audio/speech.big"}};
 error=group_file_job(files,&q);if(q.result.status==SSX3_NATIVE_FILE_OK)speech_provider=q.result.provider;
 if(error||!speech_provider){if(!error)error=EIO;goto done;}
 stage="construct";error=ssx3_native_sound_process_construct(&process,callbacks,&exits,files,services,random,priority,settings,0);
 if(error)goto done;
 struct ssx3_native_sound_context *sound=process.published;
 if(!sound){error=EIO;goto done;}
 stage="WORLD CROWD bank";error=ssx3_native_sound_context_world_crowd(sound,&loaded);
 if(error||!loaded){if(!error)error=ENODATA;goto done;}
 stage="real Crowd loop boundary and rate";
 struct ssx3_audio_channel_actor *bank_actor=process.device.tick.actor;
 error=ssx3_native_audio_actor_lock(bank_actor);if(error)goto done;
 int32_t crowd_slot=sound->inherited.effects.states[5].bank_slot;
 if(crowd_slot<0||(size_t)crowd_slot>=process.device.banks.capacity||!process.device.banks.slots[crowd_slot].bank)error=ENODATA;
 else error=ssx3_test_crowd_bank_loop(process.device.banks.slots[crowd_slot].bank);
 {int e=ssx3_native_audio_actor_unlock(bank_actor);if(!error)error=e;}
 if(error)goto done;
 stage="groups and real crowd cues";
 error=ssx3_sound_event_owner_open_groups(&sound->events,sound,files,*priority,1,5,"CIRCUIT");if(error)goto done;
 struct ssx3_sound_context *context=&sound->inherited.context;
 error=ssx3_sound_context_push(context);if(error)goto done;pushed=1;
 stage="members and cluster";
 error=ssx3_world_audio_group_add(sound->events.event_groups,0,&a,100,0,&handle_a);if(error||handle_a<0){if(!error)error=ENODATA;goto done;}
 error=ssx3_world_audio_group_add(sound->events.event_groups,0,&b,96,0,&handle_b);if(error||handle_b<0){if(!error)error=ENODATA;goto done;}
 struct ssx3_world_audio_group *group=&sound->events.event_groups->groups[0];
 if(group->count!=2||group->cluster_count!=1||group->clusters[0].count!=2||!group->clusters[0].monitor||group->clusters[0].monitor->previous_distance!=1.0f||group->clusters[0].monitor->volume!=100){error=EIO;goto done;}
 /* The real aggregate updates the raw monitor volume but does not perform
  * the unadmitted gameplay listener update. */
 error=ssx3_world_audio_group_update(sound->events.event_groups,0);if(error)goto done;
 if(group->volume!=124||group->clusters[0].monitor->volume!=124){error=EIO;goto done;}
 stage="standalone effect spatial range retirement/restart";
 error=ssx3_test_group_check_effect_range(sound,group->clusters[0].monitor->bank_slot,group->clusters[0].event);
 if(error)goto done;
 stage="real MIDI cue";error=ssx3_sound_event_owner_group_play(&sound->events,0,0,0);if(error)goto done;
 if(group->midi_handle<0||!group->midi_monitor||group->midi_monitor->previous_distance!=1.0f||group->midi_monitor->volume!=124){error=ENODATA;goto done;}
 struct ssx3_audio_channel_actor *audio_actor=sound->events.midi_tick.ticks->actor;
 error=ssx3_native_audio_actor_lock(audio_actor);if(error)goto done;
 unsigned positional_index=(unsigned)group->midi_handle&15u;
 struct ssx3_sound_midi_player *positional=&sound->events.midi_tick.players[positional_index];
 int positional_ok=positional->handle==group->midi_handle&&positional->volume_q16==0;
 {int e=ssx3_native_audio_actor_unlock(audio_actor);if(e)error=e;}
 if(error)goto done;if(!positional_ok){error=EIO;goto done;}
 /* Exercise FEAB0 with explicit scalar distances on the real producer's
  * retained cue. The normal group producer requests external volume, so this
  * is a component check and does not claim that its ordinary frame uses it. */
 stage="MIDI spatial range retirement/restart";
 struct ssx3_sound_bank_monitor *range_monitor=group->midi_monitor;
 int32_t old_midi=range_monitor->handle;float range_limit=1.0f;
 range_monitor->external_volume=0;range_monitor->close_on_end=0;
 memcpy(&range_monitor->vanish,&range_limit,sizeof range_limit);
 int in_range=0;
 error=ssx3_sound_monitor_update_range(&sound->inherited,range_monitor,2.0f,&in_range);
 if(error||in_range||range_monitor->enabled||!range_monitor->notification_state){if(!error)error=EIO;goto done;}
 error=ssx3_test_group_wait_midi_retired(sound,old_midi);if(error)goto done;
 if(!range_monitor->midi_recipe.source){error=ENODATA;goto done;}
 error=ssx3_sound_monitor_update_range(&sound->inherited,range_monitor,0.0f,&in_range);
 if(error||!in_range||range_monitor->handle<0||range_monitor->handle==old_midi||!range_monitor->enabled){if(!error)error=EIO;goto done;}
 int32_t replacement=range_monitor->handle;
 error=ssx3_native_audio_actor_lock(audio_actor);if(error)goto done;
 struct ssx3_sound_midi_player *restarted=&sound->events.midi_tick.players[(unsigned)replacement&15u];
 int real_restart=restarted->handle==replacement&&restarted->state==3&&restarted->cue==range_monitor->midi_recipe.cue;
 error=ssx3_native_audio_actor_unlock(audio_actor);if(error)goto done;
 if(!real_restart){error=EIO;goto done;}
 struct ssx3_sound_monitor_outcome range_outcome={0};
 error=ssx3_sound_monitor_reset(&sound->inherited,range_monitor,&range_outcome);
 if(error||!range_outcome.backend_completed||range_monitor->midi_recipe.source){if(!error)error=EIO;goto done;}
 error=ssx3_test_group_wait_midi_retired(sound,replacement);if(error)goto done;
 error=ssx3_sound_event_owner_group_play(&sound->events,0,0,0);if(error)goto done;
 if(!group->midi_monitor||group->midi_monitor!=range_monitor||group->midi_handle<0){error=EIO;goto done;}
 fprintf(stderr,"GROUP_MIDI_SPATIAL_RANGE_PASS scalar_distance real_cue stop_tick_retire_restart_monitor_reset_reuse\n");
 /* The attached 1024E0 lower request is genuinely muted until FEB00.
  * Exercise the same real cue/bank independently with a nonspatial request,
  * leaving the positional player and its monitor untouched. */
 stage="nonspatial real MIDI";
 struct ssx3_world_crowd_profile *profile=&sound->events.crowd.profiles[0];
 if(!profile->cue_count[0]){error=ENODATA;goto done;}
 struct ssx3_audio_event_request request=context->current[context->depth];
 request.layer.volume=100;
 struct ssx3_script_sound_effect *crowd=&sound->inherited.effects.states[5];
 if(crowd->state!=1){error=ENODATA;goto done;}
 error=ssx3_sound_midi_start(&sound->events.midi_tick,&sound->events.crowd,&profile->cues[0][0],
  (int16_t)crowd->bank_slot,-1,&request,&nonspatial);
 if(error||nonspatial<0){if(!error)error=ENODATA;goto done;}
 stage="nonspatial MIDI output PCM";int nonzero=0,note_seen=0;
 for(unsigned i=0;i<5000&&!(nonzero&&note_seen);i++){
  int e=0;if(!ssx3_native_file_pump_actor(files,&e)){error=e?e:EIO;goto done;}
  error=atomic_load(&process.device.tick.error);if(!error)error=atomic_load(&callbacks->error);if(error)goto done;
  error=ssx3_native_audio_actor_lock(audio_actor);if(error)goto done;
  for(unsigned n=0;n<24;n++){
   struct ssx3_sound_midi_channel *channel=&sound->events.midi_tick.channels[n];
   if(channel->player==(int8_t)((unsigned)nonspatial&15u)&&channel->handle>=0&&channel->pressed)note_seen=1;
  }
  error=ssx3_native_audio_actor_unlock(audio_actor);if(error)goto done;
  error=ssx3_test_group_ring_nonzero(&process.device,&nonzero);if(error)goto done;
  if(!(nonzero&&note_seen)){struct timespec d={0,1000000};if(nanosleep(&d,NULL)){error=errno;goto done;}}
 }
 if(!nonzero||!note_seen){error=ETIMEDOUT;goto done;}
 error=ssx3_test_group_stop_nonspatial(sound,&nonspatial);if(error)goto done;
 stage="last member";error=ssx3_world_audio_group_remove(sound->events.event_groups,handle_a,0.0f);if(error)goto done;handle_a=-1;
 if(group->count!=1||group->clusters[0].count!=1){error=EIO;goto done;}
 error=ssx3_world_audio_group_remove(sound->events.event_groups,handle_b,0.0f);if(error)goto done;handle_b=-1;
 if(group->count||group->cluster_count){error=EIO;goto done;}
 stage="callback retirement and reuse";
 for(unsigned i=0;i<5000;i++){
  int e=ssx3_sound_event_owner_close_groups(&sound->events,&consumed);
  if(consumed){if(e)error=e;break;}if(e!=EBUSY&&e!=EAGAIN){error=e?e:EIO;break;}
  int p=0;if(!ssx3_native_file_pump_actor(files,&p)){error=p?p:EIO;break;}
  struct timespec d={0,1000000};if(nanosleep(&d,NULL)){error=errno;break;}
 }
 if(!consumed&&!error)error=ETIMEDOUT;if(error)goto done;
 error=ssx3_sound_event_owner_open_groups(&sound->events,sound,files,*priority,1,5,"CIRCUIT");if(error)goto done;
 handle_a=-1;error=ssx3_world_audio_group_add(sound->events.event_groups,0,&a,100,0,&handle_a);
 if(error||handle_a<0){if(!error)error=ENODATA;goto done;}
 error=ssx3_world_audio_group_remove(sound->events.event_groups,handle_a,0.0f);if(error)goto done;handle_a=-1;
 consumed=0;error=ssx3_sound_event_owner_close_groups(&sound->events,&consumed);if(error||!consumed){if(!error)error=EBUSY;goto done;}
 if(check_ui){stage="real frontend UI/movie callers";error=check_ui(sound,ui_context);if(error)goto done;
  if(!(getenv("SSX3_NATIVE_TEST_LOADER30")||(getenv("SSX3_NATIVE_TEST_LOADER30_FATAL")||getenv("SSX3_NATIVE_TEST_LOADER30_BACKEND_ERROR")||getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME")))&&!ssx3_native_fixture_case()&&!getenv("SSX3_NATIVE_TEST_AUDIO46")&&!getenv("SSX3_NATIVE_TEST_AUDIO46_PULSE23")&&!getenv("SSX3_NATIVE_TEST_HUD47_INPUT")&&!getenv("SSX3_NATIVE_TEST_CAMERA33")&&!getenv("SSX3_NATIVE_TEST_CAMERA32")&&!getenv("SSX3_NATIVE_TEST_CLASS37")&&!getenv("SSX3_NATIVE_TEST_MATERIAL35")&&!getenv("SSX3_NATIVE_TEST_FENCE36")&&!getenv("SSX3_NATIVE_TEST_TRAIL25")&&!getenv("SSX3_NATIVE_TEST_SPARK26")&&!getenv("SSX3_NATIVE_TEST_EFFECTS27")&&!getenv("SSX3_NATIVE_TEST_MANAGER28")&&
     (!player_speech_owner||(!player_speech_owner->checked&&!player_speech_owner->score_completed))){error=ENODATA;goto done;}}
done:
 if(error)fprintf(stderr,"group audio fixture %s: %d\n",stage,error);
 if(process.published&&process.published->events.event_groups){int consumed=0;
  int e=ssx3_world_audio_group_quiesce(process.published->events.event_groups,&consumed);
  if(!error)error=e;
  if(!consumed){fprintf(stderr,"group audio fixture retained nested launch: %d\n",e);_Exit(1);}
 }
 if(process.published&&nonspatial>=0){int e=ssx3_test_group_stop_nonspatial(process.published,&nonspatial);if(!error)error=e;}
 if(process.published&&nonspatial>=0){fprintf(stderr,"group audio fixture retained MIDI owner\n");_Exit(1);}
 if(process.published&&pushed){int e=ssx3_sound_context_pop(&process.published->inherited.context);if(!error)error=e;}
 if(player_speech_owner&&player_speech_owner->loader.prefix.game){
  struct player_speech_fixture *f=player_speech_owner;
  int e=player_cc370_close(f);if(f->loader.prefix.game){fprintf(stderr,"CC990 prefix retained real parents: %d\n",e);_Exit(1);}
  if(!error)error=e;
  e=ssx3_native_gameplay_close_occlusion(&f->game);if(e){fprintf(stderr,"CC370 retained occlusion: %d\n",e);_Exit(1);}
 }
  if(getenv("SSX3_NATIVE_TEST_HUD47_RIVAL")&&player_speech_owner&&player_speech_owner->game.constructed){
   int cleanup=0;double deadline=active_draw_time()+30.0;
   do{
    cleanup=hud47_rival_failure_retire(player_speech_owner,&error);
    if(cleanup!=EBUSY&&cleanup!=EAGAIN)break;
    if(!player_speech_owner->sound){cleanup=ENODATA;break;}
    int pump=active_draw_pump(player_speech_owner);if(pump){cleanup=pump;break;}
    if(active_draw_time()>deadline){cleanup=ETIMEDOUT;break;}
   }while(1);
   if(cleanup){if(!error)error=cleanup;fprintf(stderr,"HUD47_RIVAL_RETAINED first_error=%d cleanup=%d state2_abort_error=%d Computer_and_parents_retained\n",error,cleanup,player_speech_owner->game.state_two.abort_error);_Exit(1);}
  }
  if(process.published){int e=ssx3_native_sound_context_stop_source(process.published);if(!error)error=e;
   if(!error&&getenv("SSX3_NATIVE_TEST_AUDIO46_NATIVE_FAILURE")&&audio46_retirement_observed&&!audio46_first_lifetime_closed){
    struct ssx3_sound_clock *clock=&process.published->inherited.clock;
    e=ssx3_native_audio_actor_lock(clock->actor);if(!e){
     if(!process.published->source_stopped||!clock->source_stopped||clock->dispatch_depth||clock->resume_pending||clock->resume_faulted||
        atomic_load(&process.device.tick.error)!=EINVAL)e=EIO;
     for(unsigned i=0;!e&&i<48;i++)if(clock->entries[i].target||clock->entries[i].payload_owner)e=EIO;
     int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!e)e=unlock;
    }
    if(!error)error=e;
    if(!error)fprintf(stderr,"AUDIO46_CALLBACK_ERROR_SOURCE_RETIRE clock_loans=0 resume=0 tick_error=EINVAL\n");
   }}
   if(player_speech_owner&&player_speech_owner->sound_loan&&!player_fixture_human(player_speech_owner)){
    struct ssx3_native_sound_context *held=player_speech_owner->sound;
    int e=ssx3_native_sound_process_close(&process);
    if(e!=EBUSY||process.published!=held){fputs("Audio46 fixture lost borrowed Sound context\n",stderr);_Exit(1);}
    e=ssx3_native_sound_context_release_player(held);if(e)abort();player_speech_owner->sound_loan=0;
   }
   if(player_speech_owner&&player_fixture_human(player_speech_owner)){
    /*Source no longer reads the layout. Retire the real camera target before
     * Human's destructor; Sound's retained position loans are separate. */
     int camera_error=0;
     if(player_speech_owner->transition_context){int native=0;
      if(!ssx3_native_script_stop_loaded(&player_speech_owner->scripts,player_speech_owner->transition_context,&native))camera_error=native?native:EIO;
      else player_speech_owner->transition_context=NULL;
     }
     if(!camera_error&&player_speech_owner->script_course_changed){int native=0;
      if(!ssx3_game_services_mode_course(player_speech_owner->sound->process->services,player_speech_owner->saved_script_course,&native))camera_error=native?native:EIO;
      else player_speech_owner->script_course_changed=0;
     }
     if(!camera_error)camera_error=ssx3_native_gameplay_close_view_effects(&player_speech_owner->game);
     if(!camera_error)camera_error=ssx3_native_gameplay_close_views(&player_speech_owner->game);
     if(!camera_error)camera_error=ssx3_native_gameplay_close_effect_settings(&player_speech_owner->game);
    if(camera_error){fprintf(stderr,"Player camera close: %d\n",camera_error);_Exit(1);}
   if(player_speech_owner->checked&&!player_speech_owner->sound_loan){
    fputs("Player fixture lost its explicit Sound loan\n",stderr);_Exit(1);
   }
   if(player_speech_owner->sound_loan){
   /* This real fixture caller still owns its forward Sound borrow. Once
    * Source is stopped, that loan alone must prevent context destruction.
    * Drop it at our last Sound call, before waiting on the reverse position
    * loans released by actual Sound retirement. No loan count is forged. */
    struct ssx3_native_sound_context *held=player_speech_owner->sound;
    int e=ssx3_native_sound_process_close(&process);
    if(e!=EBUSY||process.published!=held){fputs("Player fixture lost borrowed Sound context\n",stderr);_Exit(1);}
    /* Source really stopped; another constructor must retain/unwind the
     * partial parents when its Sound loan is now genuinely refused. */
    struct ssx3_player_human *partial=NULL;
    e=ssx3_player_human_create(&partial,&player_speech_owner->inputs);
    if(e!=EBUSY||!partial){fprintf(stderr,"Player stopped-Sound admission: %d\n",e);_Exit(1);}
    e=ssx3_player_human_close(&partial);
    if(e!=EBUSY||partial){fprintf(stderr,"Player failed-constructor unwind: %d\n",e);_Exit(1);}
     struct ssx3_player_human *human=player_fixture_human(player_speech_owner);
     e=player_fixture_close_human(player_speech_owner);
     if(player_speech_owner->checked&&(e!=EBUSY||player_fixture_human(player_speech_owner)!=human||human->player.resources_started||human->player.physics.constructed||
       player_speech_owner->scope.observer||!player_speech_owner->game.player_borrowers||!player_speech_owner->world.player_borrowers)){
      fprintf(stderr,"Player genuine scope/resource/Sound retirement: %d\n",e);_Exit(1);}
     if(player_speech_owner->sound_loan){
      e=ssx3_native_sound_context_release_player(held);if(e)abort();player_speech_owner->sound_loan=0;
     }
   }else{
    /* The scoring scope already began Human retirement while its input
     * session was alive. Resume it before Sound retirement if necessary;
     * the reverse speech loan can legitimately keep the Human alive. */
    int e=player_fixture_close_human(player_speech_owner);
    if(e&&e!=EBUSY&&!error)error=e;
   }
   }
 for(unsigned i=0;process.published||process.constructing||process.device.callbacks;i++){
  int e=ssx3_native_sound_process_close(&process);if(!e)break;
  if(e!=EAGAIN&&e!=EBUSY){if(!error)error=e;break;}
  if(i==5000){if(!error)error=ETIMEDOUT;break;}
  int p=0;if(!ssx3_native_file_pump_actor(files,&p)){if(!error)error=p?p:EIO;break;}
  struct timespec d={0,1000000};(void)nanosleep(&d,NULL);
 }
 if(!error&&getenv("SSX3_NATIVE_TEST_AUDIO46_NATIVE_FAILURE")&&audio46_retirement_observed&&!audio46_first_lifetime_closed){
  if(process.published||process.constructing||process.device.thread||
     atomic_load(&process.device.tick.error)!=EINVAL||process.device.thread_error!=EINVAL)error=EIO;
  else fprintf(stderr,"AUDIO46_CALLBACK_ERROR_JOIN tick_error=EINVAL audio_thread_error=EINVAL joined=1\n");
 }
 /* The higher sound destructor shuts down the device; the actual process
  * exit owner then retires its installed callback before device disposal. */
 if(!process.published&&!process.constructing&&process.device.callbacks){
  int e=process.device.exit_installed?ssx3_process_exit_dispatch(&exits):0;
  if(!error)error=e;
  if(!e){e=ssx3_sound_device_dispose(&process.device);if(!error)error=e;}
 }
 if(process.published||process.constructing||process.device.callbacks){fprintf(stderr,"group audio fixture retained process during %s\n",stage);_Exit(1);}
  if(player_speech_owner){struct player_speech_fixture *f=player_speech_owner;
    int e=0;
    if(f->shared_fixture.f){e=shared_fixture_close(&f->shared_fixture);if(e){fprintf(stderr,"SHARED_FIXTURE_CLEANUP_RETAINED error=%d first=%d stage=%s first_stage=%s\n",e,f->shared_fixture.first_error,f->shared_fixture.stage,f->shared_fixture.first_stage?f->shared_fixture.first_stage:"none");_Exit(1);}}
    if(f->shared_fixture.qualification_map_owned){e=shared_fixture_qualification_unbind(&f->shared_fixture);if(e){fprintf(stderr,"SHARED_FIXTURE_CALLER_MAP_RETAINED error=%d first=%d\n",e,f->shared_fixture.first_error);_Exit(1);}}
    if(f->gameplay_hud.game){e=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(!error)error=e;}
    e=player_fixture_close_human(f);if(!error)error=e;
    if(player_fixture_human(f)){fprintf(stderr,"group audio fixture retained Human backing: %d\n",e);_Exit(1);}
    int native=0;
    if(f->restore_controller&&!ssx3_game_services_character_controller(services,0,f->final_controller_port,&native))abort();
    if(f->restore_second_controller){
     if(f->game.players&&f->game.players->owned_humans[1]){fputs("HUD47 input retains live second Human controller assignment\n",stderr);_Exit(1);}
     if(!ssx3_game_services_character_controller(services,1,f->final_second_controller_port,&native))abort();
     f->restore_second_controller=0;
    }
    {int restored=hud47_restore_mode(f,services);if(restored&&!error)error=restored;}
   if(f->scope.arena&&!ssx3_native_script_scope_close_curves(&f->scope,&native)){fprintf(stderr,"Player scope close: %d\n",native);_Exit(1);}
    if(f->arena.backing&&!ssx3_native_script_arena_close(&f->arena)){fputs("Player scope retained arena\n",stderr);_Exit(1);}
    for(unsigned i=0;i<10;i++)if(f->descriptor_contexts[i]){if(!ssx3_native_script_stop_loaded(&f->scripts,f->descriptor_contexts[i],&native))abort();f->descriptor_contexts[i]=NULL;}
    if(f->transition_context){if(!ssx3_native_script_stop_loaded(&f->scripts,f->transition_context,&native))abort();f->transition_context=NULL;}

    if(f->game.player_world&&(ssx3_gameplay_world_close(&f->world)!=EBUSY||f->world.closing))abort();
    e=ssx3_native_gameplay_close_player_world(&f->game);if(e)abort();
    e=player_fixture_retire_markers(f);if(e){fprintf(stderr,"Player Script marker retirement: %d\n",e);_Exit(1);}
    e=ssx3_native_gameplay_close_script_channels(&f->game);if(e)abort();
    if(f->scripts.channel&&!ssx3_native_script_runtime_close(&f->scripts,&native))abort();
    if(f->scripts.observers.embedded==&f->script_embedded&&!ssx3_native_script_embedded_remove(&f->script_embedded,&f->scripts,&native))abort();
    if(f->local_script_archives.channel&&!ssx3_native_script_archive_slots_close(&f->local_script_archives,&native))abort();f->scripts.archives=NULL;
    if(f->script_provider){struct ssx3_native_file_request unmount={.job=SSX3_NATIVE_FILE_UNMOUNT,
     .priority=100,.input.unmount={f->script_provider}};
     if(group_file_job(files,&unmount))abort();f->script_provider=NULL;}
    if(f->script_sounds.sound&&!ssx3_script_sound_resources_close(&f->script_sounds,&native))abort();
    struct ssx3_animation_asset_shutdown assets_closed={0};
    if(f->script_animations.constructed&&!ssx3_animation_assets_close(&f->script_animations,&assets_closed))abort();
    if(f->source.owner.registry&&ssx3_player_animation_source_close(&f->source,files)!=SSX3_ANIMATION_RUNTIME_OK)abort();
    if(f->animation.registry&&ssx3_animation_runtime_close_registry(&f->animation)!=SSX3_ANIMATION_RUNTIME_OK)abort();
    if(f->animation.mapping&&ssx3_animation_runtime_close_mapping(&f->animation)!=SSX3_ANIMATION_RUNTIME_OK)abort();
    ssx3_animation_runtime_close_selection(&f->animation);
    free(f->original_track);f->original_track=NULL;f->original_track_size=0;
    e=ssx3_native_gameplay_close_dynamic_objects(&f->game);if(e){fprintf(stderr,"Player dynamic pool close: %d\n",e);_Exit(1);}
   e=ssx3_gameplay_world_close(&f->world);if(!error)error=e;
    if(e){fprintf(stderr,"Player World close: %d\n",e);_Exit(1);}f->game.world=NULL;
    if(!f->shared_fixture.f||!f->shared_fixture.property_owned){e=ssx3_native_gameplay_close_property_caches(&f->game);if(!error)error=e;}
    if(f->shared_fixture.f){e=shared_fixture_finish(&f->shared_fixture);if(!error)error=e;}
    if(f->world_provider){struct ssx3_native_file_request unmount={.job=SSX3_NATIVE_FILE_UNMOUNT,
     .priority=100,.input.unmount={f->world_provider}};
     if(group_file_job(files,&unmount))abort();f->world_provider=NULL;}
    e=ssx3_native_gameplay_close_players(&f->game);if(!error)error=e;
    e=ssx3_native_gameplay_close_course_triggers(&f->game);if(!error)error=e;
    if(f->opened_effect_buckets){int closed=ssx3_game_effect_buckets_close(&f->game.process->effect_buckets);if(!error)error=closed;}
   if(!e)e=ssx3_native_gameplay_close_replay(&f->game);if(!error)error=e;
   if(!e)e=ssx3_native_gameplay_owner_close(&f->game);if(!error)error=e;
   if(e){fprintf(stderr,"Player parents close: %d\n",e);_Exit(1);}
   unsigned score_completed=f->score_completed;
   free(player_speech_owner);player_speech_owner=NULL;
   if(!error){if(getenv("SSX3_NATIVE_TEST_AUDIO46_LIFETIME"))fprintf(stderr,"AUDIO46_FIRST_HUMAN_PARENTS_PASS actual_load_adoption_Rider_Sound_borrow_retirement\n");
    else if(score_completed)fprintf(stderr,"PLAYER_SCORE_LIFETIME_PASS real_Human_HUD_World_Script_Sound_parent_retirement\n");
    else fprintf(stderr,"PLAYER_LIFECYCLE_PASS real_Human_Physics11_Replay_Script_partial_scope_leave camera_borrow stopped_Sound_constructor_failure authored_Rider_dispatch real_voice_progress_retained_position_Sound_retirement parent_cleanup_reuse no_gameplay_readiness\n");}
 }
 if(speech_provider&&!process.published&&!process.constructing&&!process.device.callbacks){
  q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={speech_provider}};
  int e=group_file_job(files,&q);if(!error)error=e;
  if(q.input.unmount.provider){fprintf(stderr,"group audio fixture retained speech archive\n");_Exit(1);}
 }
 if(provider&&!process.published&&!process.constructing&&!process.device.callbacks){
  q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={provider}};
  int e=group_file_job(files,&q);if(!error)error=e;
  if(q.input.unmount.provider){fprintf(stderr,"group audio fixture retained archive\n");_Exit(1);}
 }
 if(!error&&getenv("SSX3_NATIVE_TEST_AUDIO46_LIFETIME")&&audio46_retirement_observed&&!audio46_first_lifetime_closed){
  if(audio46_cancel_pending_slot>=0||process.published||process.constructing||process.device.callbacks)return EBUSY;
  audio46_first_lifetime_closed=1;
  fprintf(stderr,"AUDIO46_FIRST_SOUND_RETIRED genuine_process_and_parent_cleanup=1\n");
 }
 return error;
}

/* A separate real Sound/GameStart lifetime spans the renderer's outer
 * retirement order. The actual process, Script and provider allocations stay
 * at stable addresses across all three Source cleanup phases. */
int ssx3_test_audio46_first_state_stop(struct ssx3_native_sound_context *sound)
{return audio46_first_state_stop_with_pending(sound);}
int ssx3_test_dynamic_audio_begin(struct ssx3_native_file_channel *files,
 struct ssx3_native_game_scheduler *scheduler,struct ssx3_game_services_owner *services,
 struct ssx3_game_random *random,const int *priority,const ssx3_native_output_settings *settings,
 int (*check_ui)(struct ssx3_native_sound_context *,void *),void *context)
{
 if(dynamic_audio||player_speech_owner||!files||!scheduler||!services||!random||!priority||!settings||!check_ui)return EINVAL;
 dynamic_audio=calloc(1,sizeof *dynamic_audio);if(!dynamic_audio)return ENOMEM;
 struct dynamic_audio_owner *d=dynamic_audio;d->files=files;d->services=services;d->scheduler=scheduler;int error=0;
 struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
  .input.mount={.path="data/audio/audio.big",.prefix="data/audio/audio.big"}};
 error=group_file_job(files,&q);d->audio_provider=q.result.provider;if(error)return error;
 q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
  .input.mount={.path="data/audio/speech.big",.prefix="data/audio/speech.big"}};
 error=group_file_job(files,&q);d->speech_provider=q.result.provider;if(error)return error;
 error=ssx3_native_sound_process_construct(&d->sound,ssx3_native_game_scheduler_callbacks(scheduler),
  &d->exits,files,services,random,priority,settings,0);if(error)return error;
 if(!d->sound.published)return ENODATA;
 error=check_ui(d->sound.published,context);if(error)return error;
 if(!player_speech_owner||(!player_speech_owner->dynamic_completed&&!player_speech_owner->channel_completed&&!player_speech_owner->material35_completed&&!player_speech_owner->fence36_completed&&!player_speech_owner->class37_completed&&!player_speech_owner->camera32_completed&&!player_speech_owner->audio46_completed&&!player_speech_owner->camera33_completed&&!player_speech_owner->hud47_completed&&!player_speech_owner->loader30_completed&&!player_speech_owner->trail25_completed&&!player_speech_owner->spark26_completed&&!player_speech_owner->effects27_completed&&!player_speech_owner->manager28_completed))return EIO;
 return 0;
}
int ssx3_test_dynamic_audio_retire_script(void)
{
 if(!dynamic_audio||!dynamic_audio->start)return EINVAL;int error=0;
 if(!ssx3_native_game_start_services_close_script(dynamic_audio->start,&error))return error?error:EIO;
 struct player_speech_fixture *f=player_speech_owner;if(!f||(!f->dynamic_completed&&!f->channel_completed&&!f->material35_completed&&!f->fence36_completed&&!f->class37_completed&&!f->camera32_completed&&!f->audio46_completed&&!f->camera33_completed&&!f->hud47_completed&&!f->loader30_completed&&!f->trail25_completed&&!f->spark26_completed&&!f->effects27_completed&&!f->manager28_completed))return EBUSY;
 if(f->animation.registry&&ssx3_animation_runtime_close_registry(&f->animation)!=SSX3_ANIMATION_RUNTIME_OK)return EBUSY;
 if(f->animation.mapping&&ssx3_animation_runtime_close_mapping(&f->animation)!=SSX3_ANIMATION_RUNTIME_OK)return EBUSY;
 ssx3_animation_runtime_close_selection(&f->animation);return 0;
}
int ssx3_test_dynamic_audio_retire_data(void)
{
 if(!dynamic_audio||!dynamic_audio->start)return EINVAL;int error=0;
 return ssx3_native_game_start_services_close_data(dynamic_audio->start,&error)?0:error?error:EIO;
}
int ssx3_test_dynamic_audio_finish(void)
{
 if(!dynamic_audio)return EINVAL;struct dynamic_audio_owner *d=dynamic_audio;
 struct player_speech_fixture *f=player_speech_owner;int error=0,native=0;
 int pending_tick_error=getenv("SSX3_NATIVE_TEST_AUDIO46_PENDING_ABORT")?atomic_load(&d->sound.device.tick.error):0;
 int pending_callback_error=getenv("SSX3_NATIVE_TEST_AUDIO46_PENDING_ABORT")?atomic_load(&d->sound.callbacks->error):0;
 if(getenv("SSX3_NATIVE_TEST_AUDIO46_PAUSE")&&d->sound.published){int completed=0;
  error=ssx3_sound_gameplay_pause(d->sound.published,1,&completed);if(error||!completed)return error?error:EBUSY;
  if(ssx3_native_sound_context_stop_source(d->sound.published)!=EBUSY)return EIO;
  completed=0;error=ssx3_sound_gameplay_pause_abort(d->sound.published,&completed);if(error||!completed)return error?error:EBUSY;
  fprintf(stderr,"AUDIO46_PAUSE_RETIRE_PASS real_paused_source_stop_conflict_resume_cleanup\n");
 }
 if(d->sound.world_audio){
  if(d->sound.published){int consumed=0;
   if(d->sound.published->events.event_groups){error=ssx3_world_audio_group_quiesce(d->sound.published->events.event_groups,&consumed);if(error||!consumed)return error?error:EBUSY;}
   consumed=0;error=ssx3_world_audio_group_retire_all(d->sound.published,&d->world_audio,&consumed);if(error||!consumed)return error?error:EBUSY;
  }
  error=ssx3_world_audio_unbind_sound(&d->world_audio,&d->sound);if(error){fprintf(stderr,"PLAYER_DYNAMIC_RETIRE Sound/world-audio unbind=%d\n",error);return error;}
  error=ssx3_world_audio_triggers_close(&d->world_audio);if(error){fprintf(stderr,"PLAYER_DYNAMIC_RETIRE world-audio close=%d\n",error);return error;}
 }
 if(d->sound.published){error=ssx3_native_sound_context_stop_source(d->sound.published);if(error)return error;}
 for(unsigned i=0;d->sound.published||d->sound.constructing||d->sound.device.callbacks;i++){
  int e=ssx3_native_sound_process_close(&d->sound);if(!e)break;
  if(e!=EAGAIN&&e!=EBUSY)return e;if(i==5000)return ETIMEDOUT;
  int n=0;if(!ssx3_native_file_pump_actor(d->files,&n))return n?n:EIO;
  struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);
 }
 if(!d->sound.published&&!d->sound.constructing&&d->sound.device.callbacks){
  int e=d->sound.device.exit_installed?ssx3_process_exit_dispatch(&d->exits):0;if(e)return e;
  e=ssx3_sound_device_dispose(&d->sound.device);if(e)return e;
 }
 if(d->sound.published||d->sound.constructing||d->sound.device.callbacks)return EBUSY;
 if(f&&!f->dynamic_completed&&!f->channel_completed&&!f->material35_completed&&!f->fence36_completed&&!f->class37_completed&&!f->camera32_completed&&!f->audio46_completed&&!f->camera33_completed&&!f->hud47_completed&&!f->loader30_completed&&!f->trail25_completed&&!f->spark26_completed&&!f->effects27_completed&&!f->manager28_completed)return EBUSY;
 if(d->start){
  if(!ssx3_native_game_start_services_close_audio_archives(d->start,&native))return native?native:EIO;
  if(!ssx3_native_game_start_services_close(&d->start,&native))return native?native:EIO;
 }
 if(f){free(f);player_speech_owner=NULL;}
 struct ssx3_native_file_provider **providers[]={&d->speech_provider,&d->audio_provider};
 for(unsigned i=0;i<2;i++)if(*providers[i]){struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={*providers[i]}};
  error=group_file_job(d->files,&q);if(error||q.input.unmount.provider)return error?error:EBUSY;*providers[i]=NULL;}
 free(d);dynamic_audio=NULL;
 if(getenv("SSX3_NATIVE_TEST_AUDIO46_PENDING_ABORT")){
  if(audio46_pending_local_error!=EINVAL||audio46_pending_first_complete||pending_tick_error||pending_callback_error)return pending_tick_error?pending_tick_error:pending_callback_error?pending_callback_error:EIO;
  audio46_pending_first_complete=1;fprintf(stderr,"AUDIO46_PENDING_FIRST_PARENTS_PASS local_error=EINVAL Sound_GameStart_World_Human_retired=1\n");
 }
 if(ssx3_native_fixture_case())puts(!strncmp(ssx3_native_fixture_case(),"replay41",8)?"REPLAY41_PARENTS_PASS real_GameStart_Script_Sound_Human_World_retirement":(!strcmp(ssx3_native_fixture_case(),"mission39")||!strcmp(ssx3_native_fixture_case(),"mission39-two"))?"MISSION39_PARENTS_PASS real_GameStart_Script_Sound_Human_World_retirement":"ROW44_PARENTS_PASS real_GameStart_Script_Sound_Human_World_retirement");
 if(getenv("SSX3_NATIVE_TEST_AUDIO46_PAUSE"))puts("AUDIO46_PAUSE_PARENTS_PASS real_GameStart_Script_Sound_two_Humans_World_retirement");
 if(getenv("SSX3_NATIVE_TEST_AUDIO46_CHARTUNE"))puts("AUDIO46_CHARTUNE_PARENTS_PASS real_GameStart_Script_Sound_two_Humans_World_retirement");
 if(getenv("SSX3_NATIVE_TEST_AUDIO46_PULSE23")&&!strcmp(getenv("SSX3_NATIVE_TEST_AUDIO46_PULSE23"),"1"))puts("AUDIO46_PULSE23_PARENTS_PASS real_GameStart_Script_Sound_two_Humans_World_retirement");
 if(getenv("SSX3_NATIVE_TEST_HUD47_INPUT"))puts("HUD47_HOST_INPUT_PARENTS_PASS real_GameStart_Script_Sound_two_Humans_World_retirement");
 else if(getenv("SSX3_NATIVE_TEST_HUD47"))puts("HUD47_PARENTS_PASS real_GameStart_Script_Sound_one_Human_World_UI_font_texture_GPU_retirement bounded_frame_text_method_no_full_row_claim");
 else if(getenv("SSX3_NATIVE_TEST_EFFECTS27"))puts("EFFECTS27_PARENTS_PASS real_GameStart_Script_Sound_paired_Human_World_retirement no_full_Manager_tick_claim");
 else if(getenv("SSX3_NATIVE_TEST_SPARK26"))puts("SPARK26_PARENTS_PASS real_GameStart_Script_Sound_Human_World_retirement no_full_Manager_claim");
 else if(getenv("SSX3_NATIVE_TEST_TRAIL25"))puts("TRAIL25_PARENTS_PASS real_GameStart_Script_Sound_Human_World_retirement no_full_Manager_or_emission_claim");
 else if(getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME"))puts("HUD47_PRODUCTION_PARENTS_PASS actual_outer_parent_retirement");
 else if(getenv("SSX3_NATIVE_TEST_LOADER30_BACKEND_ERROR"))puts("LOADER30_BACKEND_PARENTS_PASS real_failed_renderer_outer_parent_retirement");
 else if(getenv("SSX3_NATIVE_TEST_LOADER30_FATAL"))puts("LOADER30_FATAL_PARENTS_PASS consumed_terminal_manager real_outer_parent_retirement");
 else if(getenv("SSX3_NATIVE_TEST_LOADER30"))puts("LOADER30_PARENTS_PASS real_UI_CC990_CA830_active_Sound_cancel_CAC00_CC650_full_retirement no_CC290_frame_acceptance");
 else if(getenv("SSX3_NATIVE_TEST_AUDIO46")){
  const char *music=getenv("SSX3_NATIVE_TEST_AUDIO46_MUSIC_LOOP"),*career=getenv("SSX3_NATIVE_TEST_AUDIO46_CAREER"),*producer107=getenv("SSX3_NATIVE_TEST_AUDIO46_PRODUCER107");
  if(producer107&&!strcmp(producer107,"only"))puts("AUDIO46_PARENTS_PASS producer107_only actual_113810_cue_speech_Player_timer_Sound_Human_World_retirement");
  else if(music&&!strcmp(music,"only"))puts("AUDIO46_PARENTS_PASS music_only actual_Deep_sequence_Sound_Human_World_retirement");
  else if(career&&!strcmp(career,"only"))puts("AUDIO46_PARENTS_PASS career_only actual_20C0_Speech_Sound_Human_World_retirement");
  else puts("AUDIO46_PARENTS_PASS actual_DJ7_Speech_playback_completion_real_GameStart_Sound_Human_World_retirement_component_only");
 }
 else if(getenv("SSX3_NATIVE_TEST_CAMERA33"))puts("CAMERA33_PARENTS_PASS real_GameStart_Script_Sound_Human_World_retirement interaction_component_no_full_Script_or_GameModule_frame_claim");
 else if(getenv("SSX3_NATIVE_TEST_CAMERA32"))puts("CAMERA32_PARENTS_PASS real_GameStart_Script_Sound_Human_World_retirement camera_component_no_full_Script_or_GameModule_frame_claim");
 else if(getenv("SSX3_NATIVE_TEST_CLASS37"))puts("CLASS37_PARENTS_PASS real_GameStart_Script_Sound_Human_World_retirement actor_stream_component_no_full_Replay_timeline_claim");
 else if(getenv("SSX3_NATIVE_TEST_FENCE36"))puts("FENCE36_PARENTS_PASS real_GameStart_Script_Sound_Human_World_retirement no_CC990_or_full_dynamic_suite_claim");
 else if(getenv("SSX3_NATIVE_TEST_MATERIAL35"))puts("MATERIAL35_PARENTS_PASS real_GameStart_Script_Sound_Human_World_retirement no_CC990_or_full_dynamic_suite_claim");
 else puts(getenv("SSX3_NATIVE_TEST_SCRIPT_CHANNEL_FRAME")?"SCRIPT_CHANNEL_PARENTS_PASS real_CC990_GameStart_Script_Sound_World_retirement":"PLAYER_DYNAMIC_LIFETIME_PASS real_GameStart_Script_Sound_Human_World_retirement");return 0;
}
