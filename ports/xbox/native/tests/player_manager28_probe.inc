#include "player/player_manager_frame.h"
#include "rendering/gameplay_actor_registry.h"
#include "audio/sound_gameplay_queries.h"
/* Real loaded/reset paired Players supply every preceding frame pass. No
 * completion, continuation, tick or countdown is supplied by this fixture. */
static int manager28_pump_frame(struct player_speech_fixture *f,int *done)
{
 double deadline=active_draw_time()+10.0;int e=0;*done=0;
 do{
  e=ssx3_player_manager_frame(f->game.players,done);
  if(*done||e!=EBUSY||f->game.players->frame.error)break;
  e=active_draw_pump(f);if(e)return e;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }while(!*done);
 return e;
}
#include "player_mission28_probe.inc"
#include "player_focus_danger28_probe.inc"
static int player_race_finish28_probe(struct player_speech_fixture *);
static int player_rival28_computer_probe(struct player_speech_fixture *,int *);
static int manager28_restore_selection(struct ssx3_game_services_owner *services,unsigned slot,const struct ssx3_character_selection *selection)
{
 if((!getenv("SSX3_NATIVE_TEST_HUD47_FRAME_PACKAGE")&&!getenv("SSX3_NATIVE_TEST_HUD47_FAILURE")&&!getenv("SSX3_NATIVE_TEST_HUD47_DECLINE"))||slot)return color27_selection(services,slot,selection->character,selection->variant);
 if(selection->identity<0||selection->identity>=4)return ERANGE;
 int native=0,e=0;
 if(!ssx3_game_services_select_provider(services,0,&native))return native?native:EIO;
 if(!ssx3_game_services_character_choice(services,slot,selection->identity,selection->character,selection->variant,&native))e=native?native:EIO;
 if(!ssx3_game_services_select_provider(services,1,&native)&&!e)e=native?native:EIO;
 return e;
}
#include "player_computer28_probe.inc"
#include "player_active_frame28_probe.inc"
static int sound28_threshold_observe(struct player_speech_fixture *);
static int sound28_career_consume(struct player_speech_fixture *);
static int sound28_career_arrivals(struct player_speech_fixture *,unsigned);
static int sound28_career_clock(struct player_speech_fixture *);
#include "player_finish28_probe.inc"
#include "player_sound28_probe.inc"
#include "player_sound28_delayed_probe.inc"
#include "player_sound28_summary_probe.inc"
#include "player_sound28_career.inc"
#include "player_sound28_script_events.inc"
#include "player_sound28_action12.inc"
#include "career_awards28_contact.inc"
#include "career_awards28_challenge.inc"
static int player_manager28_probe(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 if(getenv("SSX3_NATIVE_TEST_COMPUTER28"))return player_computer28_probe(f);
 struct ssx3_player_manager *m=f->game.players;
 if(!m||m->human_count!=2||f->game.actor_registry)return ENODATA;
 f->stage="manager28 real saved/current selection commit";
 int e=0,opened_collectible_effect_groups=0,opened_cc090_crowd3d=0;
 struct ssx3_character_selection selected[2]={f->reset.service_data->current_selections[0],f->reset.service_data->current_selections[1]};
 for(unsigned i=0;i<2;i++){
  e=manager28_restore_selection(f->sound->process->services,i,&selected[i]);if(e)return e;
 }
 f->stage="manager28 real GameMode constructor and HUD publication";
 if(!f->game.process->game_mode.manager){
  e=ssx3_native_game_process_open_game_modes(f->game.process);if(e)return e;
  /* Establish a live single-event Half Pipe owner through real selection,
   * then restore the frontend selection and retain that owner for CD870. */
  struct ssx3_game_mode_process *mode=&f->game.process->game_mode;
  struct ssx3_game_mode_selection saved=mode->selection;
  struct ssx3_game_services_owner *provider=f->sound->process->services;
  int native=0,accepted=0;
  if(!ssx3_game_services_mode_session(provider,1,&native))return native?native:EIO;
  if(!ssx3_game_services_mode_category(provider,3,&accepted,&native)||!accepted)return native?native:ENODATA;
  if(!ssx3_game_services_mode_event(provider,2,&accepted,&native)||!accepted)return native?native:ENODATA;
  if(!ssx3_game_services_mode_variant(provider,0,&accepted,&native)||!accepted)return native?native:ENODATA;
  if(!ssx3_game_services_restore_active_selection_snapshot(provider,&native))return native?native:EIO;
  e=ssx3_game_mode_select_handler0(mode,2,m,provider,f->inputs.characters,f->inputs.service_data);if(e)return e;
  if(!ssx3_game_services_mode_session(provider,saved.session,&native))return native?native:EIO;
  if(!ssx3_game_services_mode_category(provider,saved.category,&accepted,&native)||!accepted)return native?native:ENODATA;
  if(!ssx3_game_services_mode_event(provider,saved.event,&accepted,&native))return native?native:EIO;
  if(!ssx3_game_services_mode_course(provider,saved.course,&native))return native?native:EIO;
  ssx3_game_mode_selection_set_base(&mode->selection,saved.base);
  if(!ssx3_game_services_mode_variant(provider,saved.variant,&accepted,&native)||!accepted)return native?native:ENODATA;
  if(!ssx3_game_services_restore_active_selection_snapshot(provider,&native))return native?native:EIO;
 }
 f->stage="manager28 actual HUD UI owner";
 struct ssx3_game_configuration *config=NULL;int native=0;
 if(!ssx3_game_services_configuration(f->sound->process->services,&config,&native))return native?native:EIO;
 e=ssx3_gameplay_hud_ui_open(&f->gameplay_hud,&f->game,config);if(e)return e;
 f->stage="manager28 actual Course and input owners";
 e=ssx3_native_gameplay_open_course(&f->game);if(e)return e;
 e=ssx3_native_gameplay_open_course_input(&f->game);if(e)return e;
 e=ssx3_sound_gameplay_queries_open(f->sound,&f->game);if(e)return e;
 uint32_t tick=m->tick;int done=0;
 /* A real missing late owner must preserve the real tick and all loans.
  * Retrying must not repeat any completed producer. */
 f->stage="manager28 late Focus owner refusal";
 e=manager28_pump_frame(f,&done);
 if(e!=ENODATA||done||m->tick!=tick||m->frame.stage!=5){
  fprintf(stderr,"MANAGER28_FRAME_FAILURE stage=%u phase=%u index=%u error=%d tick=%u expected=%u input=%d/%d\n",m->frame.stage,m->frame.phase,m->frame.index,e,m->tick,tick,m->humans[0]->physics.input_failure,m->humans[1]->physics.input_failure);
  goto cleanup;
 }
 {
  float pulse=m->humans[0]->physics.effects.pulse.phase;
  if(ssx3_player_manager_frame(m,&done)!=ENODATA||done||m->tick!=tick||m->humans[0]->physics.effects.pulse.phase!=pulse||
     ssx3_player_manager_retire_human(m,1)!=EBUSY||ssx3_player_reset(m->humans[0],&f->reset)!=EBUSY||
     ssx3_native_gameplay_close_view_effects(&f->game)!=EBUSY||ssx3_native_gameplay_close_replay(&f->game)!=EBUSY||ssx3_gameplay_hud_ui_close(&f->gameplay_hud)!=EBUSY){e=EIO;goto cleanup;}
 }
 if(ssx3_player_manager_frame_abort(m)!=ENODATA){e=EIO;goto cleanup;}
 f->stage="manager28 actual Focus registry and Script binding";
 e=ssx3_native_gameplay_open_crowd2d_sound(&f->game,f->sound->process);if(e)goto cleanup;
 if((getenv("SSX3_NATIVE_TEST_COLLECTIBLE28")||getenv("SSX3_NATIVE_TEST_CHALLENGE28")||getenv("SSX3_NATIVE_TEST_SOUND28_WRITERS"))&&!f->game.effect_groups){
  e=ssx3_native_gameplay_open_effect_groups(&f->game);if(e)goto cleanup;
  opened_collectible_effect_groups=1;
 }
 e=ssx3_native_gameplay_open_dynamic_objects(&f->game);if(e)goto cleanup;
 if(getenv("SSX3_NATIVE_TEST_HUD47_CC090")){e=ssx3_native_gameplay_open_crowd3d(&f->game);opened_cc090_crowd3d=f->game.crowd3d!=NULL;if(e)goto cleanup;}
 e=ssx3_native_gameplay_open_actor_registry(&f->game);if(e)goto cleanup;
 e=ssx3_wscript_bind_map(&f->world_scripts,&f->world.maps);if(e)goto cleanup;
 e=ssx3_native_gameplay_bind_actor_script(&f->game,&f->world_scripts);if(e)goto cleanup;
 if(getenv("SSX3_NATIVE_TEST_SOUND28_SUMMARY")){
  e=player_sound28_summary_probe(f);
  if(!e)e=sound28_career_probe(f);
  if(!e&&getenv("SSX3_NATIVE_TEST_SOUND28_WRITERS"))e=sound28_script_events_probe(f,banks);
  if(!e&&getenv("SSX3_NATIVE_TEST_SOUND28_WRITERS"))e=sound28_mode_start_probe(f);
  if(!e)e=finish28_wscript_pending(f);
  goto cleanup;
 }
 if(getenv("SSX3_NATIVE_TEST_SOUND28_DELAYED")){
  e=player_sound28_delayed_probe(f);
  if(!e)e=finish28_wscript_pending(f);
  goto cleanup;
 }
 if(getenv("SSX3_NATIVE_TEST_SOUND28")||getenv("SSX3_NATIVE_TEST_AUDIO46_PAUSE")){
  e=player_sound28_probe(f);
  if(!e)e=finish28_wscript_pending(f);
  goto cleanup;
 }
 if(getenv("SSX3_NATIVE_TEST_CHALLENGE28")){
  int route12=getenv("SSX3_NATIVE_TEST_CHALLENGE28_ROUTE12")!=NULL;
  if(route12){e=career_awards28_collectible_component(f);if(!e)e=finish28_wscript_pending(f);}
  if(!e)e=career_awards28_challenge_component(f,banks,route12);
  goto cleanup;
 }
 if(getenv("SSX3_NATIVE_TEST_COLLECTIBLE28")){
  e=career_awards28_collectible_component(f);
  if(!e)e=finish28_wscript_pending(f);
  goto cleanup;
 }
 if(getenv("SSX3_NATIVE_TEST_SCRIPT65_HIT28")){
  f->stage="manager28 real Script65 selected projection";
  e=player_active_frame28_probe(f);
  if(!e)e=finish28_wscript_pending(f);
  goto cleanup;
 }
 if(getenv("SSX3_NATIVE_TEST_THRESHOLD28")){
  e=threshold28_case(f);
  if(!e)e=finish28_wscript_pending(f);
  goto cleanup;
 }
 if(getenv("SSX3_NATIVE_TEST_MODEFLOWS28")){
  int retired_human=0;
  e=player_finish28_case(f,2,3);
  if(!e)e=finish28_wscript_pending(f);
  if(!e)e=finish28_retire_second_human(f,&retired_human);
  if(!e&&(!retired_human||m->human_count!=1||m->player_count!=1))e=EIO;
  if(!e)e=modeflows28_career(f);
  if(!e)e=finish28_wscript_pending(f);
  if(!e){int32_t selected=-1;e=ssx3_game_mode_selected_handler(&f->game.process->game_mode,&selected);
   if(!e&&selected!=-1)e=ssx3_game_mode_reset_selected(&f->game.process->game_mode);}
  goto cleanup;
 }
 f->stage="manager28 complete real normal frames";
 for(unsigned n=0;n<3;n++){
  e=manager28_pump_frame(f,&done);if(e||!done||m->tick!=tick+1u||m->frame.active){if(!e)e=EIO;goto cleanup;}tick=m->tick;
 }
 /* Paused is an explicit real camera input. It must bypass Player input,
  * Physics and post effects, while still running Focus, Danger and tick. */
 f->stage="manager28 paused branch";
 {
  uint32_t flags=f->game.process->camera.frame_flags;
  float pulse=m->humans[0]->physics.effects.pulse.phase;
  f->game.process->camera.frame_flags=flags|1u;
  e=manager28_pump_frame(f,&done);
  f->game.process->camera.frame_flags=flags;
  if(e||!done||m->tick!=tick+1u||m->humans[0]->physics.effects.pulse.phase!=pulse){if(!e)e=EIO;goto cleanup;}
 }
 e=player_mission28_probe(f,banks,1);if(e)goto cleanup;
 e=player_focus_danger28_probe(f);if(e)goto cleanup;
 f->stage="manager28 actual active Script Player frame";
 e=player_active_frame28_probe(f);if(e)goto cleanup;
 f->stage="manager28 real finish camera owner";
 e=player_finish_camera28_probe(f);if(e)goto cleanup;
 e=player_finish28_probe(f);if(e)goto cleanup;
 fprintf(stderr,"MANAGER28_HUMAN_FRAME_PASS late_owner_no_tick retained_failure abort actual_registry_script_binding normal3 paused1 real_tick_only_after_Focus_Danger Mission_and_AI_unqualified\n");
 cleanup:
 if(e&&m->frame.stage==4){
  unsigned i=m->frame.index;const struct ssx3_character_process *c=f->reset.characters;
  unsigned mapped=c->active_selections[i];int32_t category=-1;
  ssx3_character_selected_category(c,i,&category);
  fprintf(stderr,"MANAGER28_POST_PROFILE player=%u mapped=%u category=%d saved=%d current=%d variant=%d enabled=%u\n",i,mapped,category,c->selections[mapped].character,f->reset.service_data->current_selections[mapped].character,f->reset.service_data->current_selections[mapped].variant,m->frame.roster[i]->bolt_on.enabled);
 }
 if(e)fprintf(stderr,"MANAGER28_FAILURE stage=%s error=%d outer=%u/%u/%u preframe=%u/%u/%u/%d prefix=%u input=%u/%u/%d control=%u/%d animation=%u/%d pose=%u/%u/%d course=%u/%u/%d post=%u/%d\n",f->stage,e,m->frame.stage,m->frame.index,m->frame.phase,m->state3_preframe.stage,m->state3_preframe.index,m->state3_preframe.phase,m->state3_preframe.error,m->state3_prefix_stage,m->state3_input.stage,m->state3_input.index,m->state3_input.error,m->state3_control.stage,m->state3_control.error,m->state3_animation.stage,m->state3_animation.error,m->state3_pose_frame.stage,m->state3_pose_frame.index,m->state3_pose_frame.error,m->state3_course_progress.stage,m->state3_course_progress.index,m->state3_course_progress.error,m->state3_post_effects.stage,m->state3_post_effects.error);
 if(m->frame.active){int a=ssx3_player_manager_frame_abort(m);if(m->frame.active)return a?a:EBUSY;}
 int c=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(!e)e=c;
 c=ssx3_native_gameplay_close_course_input(&f->game);if(!e)e=c;
 c=ssx3_native_gameplay_close_course(&f->game);if(!e)e=c;
 c=ssx3_sound_gameplay_queries_close(f->sound);if(!e)e=c;
 if(f->game.actor_registry){c=ssx3_native_gameplay_close_actor_registry(&f->game);if(!e)e=c;}
 if(opened_cc090_crowd3d){c=ssx3_native_gameplay_close_crowd3d(&f->game);if(!e)e=c;}
 if(opened_collectible_effect_groups){c=ssx3_native_gameplay_close_effect_groups(&f->game);if(!e)e=c;}
 c=ssx3_native_gameplay_close_dynamic_objects(&f->game);if(!e)e=c;
 c=ssx3_native_gameplay_close_crowd2d(&f->game);if(!e)e=c;
 if(f->world_scripts.map_process){c=ssx3_wscript_unbind_map(&f->world_scripts);if(!e)e=c;}
 return e;
}
