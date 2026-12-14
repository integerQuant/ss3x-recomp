static int hud47_restore_mode(struct player_speech_fixture *f,struct ssx3_game_services_owner *services)
{
 if(!f->restore_hud47_mode)return 0;
 if(f->gameplay_hud.game||(f->game.players&&(f->game.players->human_count||f->game.players->computer_count||f->game.players->computer_actor_count||f->game.players->player_count||f->game.players->phase_construct.kind||f->game.players->phase_rebuild_stage||f->game.players->phase_append_stage||f->game.players->phase_retire_kind||f->game.players->sound_start_borrowers)))return EBUSY;
 struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();if(!p)return ENODATA;
 int native=0,matched=0;
 if(!ssx3_game_services_mode_session(services,f->hud47_prior_session,&native))return native?native:EIO;
 {
  if(!ssx3_game_services_mode_category(services,f->hud47_prior_category,&matched,&native)||!matched)return native?native:ENODATA;
  if(!ssx3_game_services_mode_event(services,f->hud47_prior_event,&matched,&native))return native?native:EIO;
  if(p->game_mode.selection.event!=(int8_t)(uint8_t)f->hud47_prior_event)return EIO;
  if(!ssx3_game_services_mode_course(services,f->hud47_prior_course,&native))return native?native:EIO;
 }
 ssx3_game_mode_selection_set_base(&p->game_mode.selection,f->hud47_prior_base);
 if(!ssx3_game_services_mode_variant(services,f->hud47_prior_variant,&matched,&native))return native?native:EIO;
 if(!matched)return ENODATA;
 if(!ssx3_game_services_restore_active_selection_snapshot(services,&native))return native?native:EIO;
 f->restore_hud47_mode=0;
 fprintf(stderr,"HUD47_MULTI_MODE_RESTORE_PASS actual_session_base_variant_and_selection_owners\n");return 0;
}
static int hud47_rival_failure_retire(struct player_speech_fixture *f,int *first)
{
 if(!f||!first)return EINVAL;
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_player_manager *m=g->players;
 if(!g->constructed||!m)return 0;
 int e=0;
 if(g->state_two.active){e=ssx3_gameplay_state_abort_two(g);if(e&&g->state_two.active)return e;if(e&&!*first)*first=e;}
 if(g->state_service.phase_present||g->state_service.phase_pending){
  e=ssx3_gameplay_state_cancel_course_phase(g);
  if(e&&(g->state_service.phase_present||g->state_service.phase_pending))return e;if(e&&!*first)*first=e;
 }
 if(g->course_phase.script)return EBUSY;
 if(m->phase_construct.kind||m->phase_rebuild_stage||m->phase_append_stage){e=ssx3_player_manager_cancel_phase_construction(m);
  if(e&&(m->phase_construct.kind||m->phase_rebuild_stage||m->phase_append_stage))return e;if(e&&!*first)*first=e;}
 if(m->course_reset_stage||m->transition_reset_stage){e=ssx3_player_manager_cancel_course_reset(m);
  if(e&&(m->course_reset_stage||m->transition_reset_stage))return e;if(e&&!*first)*first=e;}
 if(g->state_service.state_one_update_stage||g->state_service.state_one_stage)return EBUSY;
 if(f->gameplay_hud.game){e=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);
  if(e&&f->gameplay_hud.game)return e;if(e&&!*first)*first=e;}
 e=ssx3_native_gameplay_close_view_effects(g);if(e)return e;
 e=ssx3_native_gameplay_close_views(g);if(e)return e;
 e=ssx3_native_gameplay_close_course_input(g);if(e)return e;
 if(m->computer_actor_count||m->phase_retire_kind==2){e=ssx3_player_manager_retire_computers_for_phase(m,1);
  if(e&&(m->computer_actor_count||m->phase_retire_kind))return e;if(e&&!*first)*first=e;}
 if(m->computer_count||m->phase_retire_kind==1){e=ssx3_player_manager_retire_computers_for_phase(m,0);
  if(e&&(m->computer_count||m->phase_retire_kind))return e;if(e&&!*first)*first=e;}
 if(m->computer_count||m->computer_actor_count||m->phase_construct.kind||m->phase_rebuild_stage||m->phase_append_stage||m->phase_retire_kind)return EBUSY;
 return 0;
}
