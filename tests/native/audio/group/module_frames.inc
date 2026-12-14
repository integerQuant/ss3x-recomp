static int production_frame_run(struct player_speech_fixture *f,struct ssx3_native_game_process_context *p,unsigned cycle)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;
 const char *live=getenv("SSX3_NATIVE_TEST_REPLAY41_MODULE_LIVE");
 replay41_live_target=live?atoi(live):0;replay41_live_seen=replay41_live_left=0;replay41_live_fixture=replay41_live_target?f:NULL;
 replay41_saved_seen=replay41_saved_playback=replay41_saved_return=replay41_result10_seen=replay41_camera_seen=0;replay41_saved_script=NULL;replay41_saved_frame=NULL;
 if(getenv("SSX3_NATIVE_TEST_REPLAY_UI_FILE")&&(!getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10")||getenv("SSX3_NATIVE_TEST_REPLAY41_MODULE_LIVE")||getenv("SSX3_NATIVE_TEST_REPLAY41_RESTORE")||getenv("SSX3_NATIVE_TEST_REPLAY41_SAVED_SEVEN")||getenv("SSX3_NATIVE_TEST_REPLAY41_ACTORS48")))return EINVAL;
 if(replay41_live_target&&replay41_live_target!=5&&replay41_live_target!=7&&replay41_live_target!=13&&replay41_live_target!=14&&replay41_live_target!=15)return EINVAL;
 if(!g||p->published_game_module!=g||!g->field_a8_ready||!g->players||!g->replay||!p->frontend->actions)return ENODATA;
 if(replay41_live_target==7&&getenv("SSX3_NATIVE_TEST_REPLAY41_SAVED_SEVEN")){
  if(g->replay->timeline_observer)return EBUSY;replay41_observer_error=replay41_auto_initial=0;g->replay->timeline_observer=replay41_timeline_observe;g->replay->timeline_observer_context=f;
 }
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 struct ssx3_renderer *renderer=p->frontend->renderer;
 struct ssx3_native_ui_controller *controller=p->frontend->actions->controller_slots[0];
 if(!controller||!ssx3_native_controller_has_handle(controller->device))return ENODATA;
 double deadline=active_draw_time()+120.0;
 if(getenv("SSX3_NATIVE_TEST_HUD47_MAP_PRODUCTION")){
  while(!g->state_service.current_present||(g->state_service.current!=3&&g->state_service.current!=4)||g->state_service.entry_incomplete||g->state_two.active){
   int e=production_loop_frame(p);if(e)return e;if(p->gameplay!=g||loop->current!=g->module_parent||loop->mode)return EIO;if(active_draw_time()>deadline)return ETIMEDOUT;}
  int32_t expected=p->game_mode.selection.base,humans=g->players->human_count;
  if(expected<1||expected>2||humans!=expected||g->players->player_count<humans||!g->players->humans[0]||!g->views||g->views->camera_count!=(unsigned)humans){
   fprintf(stderr,"HUD47_MAP_ELIGIBILITY_STOP source_base=%d total=%d delta=%d variant=%d actual_humans=%d actual_players=%d actual_views=%u\n",expected,p->game_mode.selection.total,p->game_mode.selection.delta,p->game_mode.selection.variant,humans,g->players->player_count,g->views?g->views->camera_count:0);return ENOTSUP;}
  int32_t selected_port=-1;int native=0;
  if(!ssx3_game_services_active_controller(p->frontend->services,0,&selected_port,&native))return native?native:EIO;
  if(selected_port!=0||!g->players->humans[0]->animation_events_enabled){
   fprintf(stderr,"HUD47_MAP_INPUT_ELIGIBILITY_STOP controller=%d animation_events=%d\n",selected_port,g->players->humans[0]->animation_events_enabled);return ENOTSUP;}
  fprintf(stderr,"HUD47_MAP_SOURCE_ROSTER base=%d total=%d humans=%d players=%d views=%u controller=%d animation_events=%d\n",expected,p->game_mode.selection.total,humans,g->players->player_count,g->views->camera_count,selected_port,g->players->humans[0]->animation_events_enabled);
  uint32_t updates=atomic_load_explicit(&loop->game_updates,memory_order_relaxed),players=g->players->tick,frames=renderer->frame_number;
  while(g->players->tick-players<2u||renderer->frame_number-frames<2u){int e=production_loop_frame(p);if(e)return e;
   if(p->gameplay!=g||loop->current!=g->module_parent||loop->mode)return EIO;if(active_draw_time()>deadline)return ETIMEDOUT;}
  if(atomic_load_explicit(&loop->game_updates,memory_order_relaxed)==updates)return EIO;
  if(getenv("SSX3_NATIVE_TEST_HUD47_EFFECT_OBSERVE")){int e=production_hud_effect_observe(p,cycle);if(e)return e;}
  int e=production_pause_run(p,cycle);production_map_watch_target=0;if(e)return e;
  if(getenv("SSX3_NATIVE_TEST_REPLAY41_ACTORS48")&&production_map_destination_live){e=replay41_enclosing_probe(f,p);if(e)return e;}
  fprintf(stderr,"HUD47_PRODUCTION_INPUT_PASS cycle=%u real_SDL_controller_Pause_autonomous_freeride_HUD\n",cycle);
  fprintf(stderr,"HUD47_PRODUCTION_FRAME_PASS cycle=%u actual_CC290_D3840_game_loop manager_ticks=%u Vulkan_frames=%u replay=%d state=%d pending=%d\n",cycle,g->players->tick-players,renderer->frame_number-frames,g->replay->state,g->state_service.current,g->state_service.pending);
  return 0;
 }
 if(getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10")){int e=replay41_authored_trigger(p,cycle);if(e)return e;}
 while(!g->state_two.active||g->state_two.stage!=25||!g->state_two.hud_child||
       ((g->state_two.hud_child->state_flags>>8)&63u)!=5u){
  int e=production_loop_frame(p);if(e)return e;
  if(p->gameplay!=g||loop->current!=g->module_parent||loop->mode)return EIO;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 fprintf(stderr,"HUD47_PRODUCTION_SOURCE_STATE cycle=%u current_present=%d current=%d pending=%d phase_present=%d phase=%d phase_pending=%d entry=%d replay=%d field_a8_ready=%d humans=%d players=%d session=%d category=%d event=%d\n",cycle,
  g->state_service.current_present,g->state_service.current,g->state_service.pending,g->state_service.phase_present,g->state_service.phase,g->state_service.phase_pending,g->state_service.entry_incomplete,g->replay->state,g->field_a8_ready,g->players->human_count,g->players->player_count,p->game_mode.selection.session,p->game_mode.selection.category,p->game_mode.selection.event);
 uint32_t updates=atomic_load_explicit(&loop->game_updates,memory_order_relaxed),players=g->players->tick,frames=renderer->frame_number;
 if(getenv("SSX3_NATIVE_TEST_REPLAY41_RESTORE"))return replay41_enclosing_probe(f,p);
 if(loop->input_observer||loop->input_observer_context||loop->input_sample_observer||loop->input_sample_observer_context)return EBUSY;
 if(!controller->controls||controller->controls->count<=8)return ENODATA;
 if(controller->controls->controls[8].active||controller->controls->controls[8].value>0.0f)return EBUSY;
 struct production_button_observer observation={.process=p,.game=g,.loop=loop,.pad=controller,.device=controller->device,.cycle=cycle};
 loop->input_observer_context=&observation;loop->input_observer=production_button_observe;
 loop->input_sample_observer_context=&observation;loop->input_sample_observer=production_button_sample;
 fprintf(stderr,"HUD47_PRODUCTION_BUTTON_READY cycle=%u\n",cycle);fflush(stderr);
 deadline=active_draw_time()+120.0;int button_error=0;
 while(!observation.released||!observation.seen_state_three||!g->state_service.current_present||
       !((getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10")&&!getenv("SSX3_NATIVE_TEST_REPLAY_UI_FILE")&&(g->state_service.pending==5||g->state_service.current==5||g->state_service.current==7))||
         ((g->state_service.current==3||(g->state_service.current==4&&g->state_service.previous_present&&g->state_service.previous==3))&&
          g->state_service.pending!=5&&!g->state_service.entry_incomplete&&!g->state_two.active))||
       g->players->tick-players<2u||renderer->frame_number-frames<2u){
  int e=production_loop_frame(p);if(e){button_error=e;break;}
  if(p->gameplay!=g||loop->current!=g->module_parent||loop->mode){button_error=EIO;break;}
  if(observation.error){button_error=observation.error;break;}
  if(active_draw_time()>deadline){button_error=ETIMEDOUT;break;}
 }
 loop->input_sample_observer=NULL;loop->input_sample_observer_context=NULL;
 loop->input_observer=NULL;loop->input_observer_context=NULL;
 if(button_error)return button_error;
 if(atomic_load_explicit(&loop->game_updates,memory_order_relaxed)==updates)return EIO;
 if(getenv("SSX3_NATIVE_TEST_REPLAY41_RESTORE")){int e=replay41_enclosing_probe(f,p);if(e)return e;}
 if(getenv("SSX3_NATIVE_TEST_REPLAY_UI_FILE"))return replay_ui_file_run(f,p,cycle);
 if(getenv("SSX3_NATIVE_TEST_HUD47_SCORE_OBSERVE")){int e=production_hud_score_observe(p,cycle);if(e)return e;}
 if(getenv("SSX3_NATIVE_TEST_HUD47_TRICK_OBSERVE")){int e=production_hud_trick_observe(f,p,cycle);if(e)return e;}
 if(replay41_live_target==7&&getenv("SSX3_NATIVE_TEST_REPLAY41_SAVED_SEVEN")){
  int admission=replay41_results_admit(p);if(admission)return admission;
  deadline=active_draw_time()+360.0;
  while(!replay41_saved_playback){int e=production_loop_frame(p);if(e)return e;
   if(p->gameplay!=g||loop->current!=g->module_parent||loop->mode)return EIO;
   if(active_draw_time()>deadline)return ETIMEDOUT;}
  if(!replay41_auto_initial)return EIO;
  int component_error=replay41_final_five_probe(f,p);if(component_error)return component_error;
  unsigned step=0;int invoked=0;
  for(unsigned attempt=0;attempt<12&&!invoked;attempt++){
   struct ssx3_ui_context *context=NULL;for(struct ssx3_ui_context *c=g->ui->first_primary_context;c;c=c->next)if(ssx3_gameplay_screen10_is_context(g,c)){context=c;break;}
   struct ssx3_ui_object *node=production_map_node(context,"overlayMenu");struct ssx3_ui_object *selected=production_map_selected_item(node);
   if(!selected)return ENODATA;
   if(selected->command==1){int e=production_pad_action(p,cycle,&step,"a",8);if(e)return e;invoked=1;}
   else {int e=production_pad_action(p,cycle,&step,"down",1);if(e)return e;}
  }
  if(!invoked)return ENOENT;
  deadline=active_draw_time()+120.0;
  while(!replay41_saved_return){int e=production_loop_frame(p);if(e)return e;
   if(p->gameplay!=g||loop->current!=g->module_parent||loop->mode)return EIO;
   if(active_draw_time()>deadline)return ETIMEDOUT;}
  if(!replay41_result10_seen)return ENODATA;
  if(getenv("SSX3_NATIVE_TEST_REPLAY41_CAMERA")){
   if(!replay41_camera_seen||!g->views||!g->views->camera_count||!g->views->controllers[0]||(g->views->controllers[0]->flags&2u))return EIO;
   fprintf(stderr,"REPLAY41_CAMERA_PASS cycle=%u actual_default_override_pose_and_release\n",cycle);}
  fprintf(stderr,"REPLAY41_SAVED_SEVEN_PASS cycle=%u actual_result10_auto_first natural5 final5_component saved7_return\n",cycle);
  g->replay->timeline_observer=NULL;g->replay->timeline_observer_context=NULL;replay41_live_fixture=NULL;return 0;
 }
 if(replay41_live_target==5&&getenv("SSX3_NATIVE_TEST_REPLAY41_SAVED_FIVE")){
  deadline=active_draw_time()+240.0;
  while(!replay41_saved_return){int e=production_loop_frame(p);if(e)return e;
   if(p->gameplay!=g||loop->current!=g->module_parent||loop->mode)return EIO;
   if(active_draw_time()>deadline)return ETIMEDOUT;}
  if(!replay41_live_seen)return ENODATA;
  fprintf(stderr,"REPLAY41_SAVED_FIVE_PASS cycle=%u actual_saved_frame_playback_return_script_owner\n",cycle);
  replay41_live_fixture=NULL;return 0;
 }
 if(replay41_live_target==5&&getenv("SSX3_NATIVE_TEST_REPLAY41_FINISHOV")){
  deadline=active_draw_time()+240.0;
  while(!replay41_live_left||ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("finishov"))){
   int e=production_loop_frame(p);if(e)return e;if(p->gameplay!=g||loop->current!=g->module_parent||loop->mode)return EIO;
   if(active_draw_time()>deadline)return ETIMEDOUT;
  }
  if(!replay41_live_seen)return ENODATA;
  fprintf(stderr,"REPLAY41_FINISHOV_LIFECYCLE_PASS cycle=%u real_state5_result_state7_or12 overlay_retired\n",cycle);
  replay41_live_fixture=NULL;return 0;
 }
 int pause_error=production_pause_run(p,cycle);production_map_watch_target=0;if(pause_error)return pause_error;
 fprintf(stderr,"HUD47_PRODUCTION_INPUT_PASS cycle=%u real_SDL_A_press_release actual_loop_consumption pre_event_phase5_Continue_state3\n",cycle);
 fprintf(stderr,"HUD47_PRODUCTION_FRAME_PASS cycle=%u actual_CC290_D3840_game_loop manager_ticks=%u Vulkan_frames=%u replay=%d state=%d pending=%d\n",cycle,g->players->tick-players,renderer->frame_number-frames,g->replay->state,g->state_service.current,g->state_service.pending);
 return 0;
}
static int production_frame_retire_body(void *payload)
{
 struct player_speech_fixture *f=payload;struct ssx3_native_game_process_context *p=f->production_retirement.process;
 if(f->production_retirement.observed_consumed)return f->replay41_restore||replay41_final_five_retained||replay41_live_retained?EBUSY:0;
 replay41_live_fixture=NULL;if(p&&p->gameplay&&p->gameplay->replay){p->gameplay->replay->timeline_observer=NULL;p->gameplay->replay->timeline_observer_context=NULL;}
 int final_error=replay41_final_five_cleanup();if(replay41_final_five_retained)return final_error?final_error:EBUSY;
 int live_error=replay41_live_module_retire(f);if(replay41_live_retained)return live_error?live_error:EBUSY;
 if(final_error)(void)shared_fixture_error(&f->shared_fixture,final_error);
 if(live_error)(void)shared_fixture_error(&f->shared_fixture,live_error);
 if(!p||!p->frontend||!p->frontend->game_loop)return EINVAL;
 int replay_error=replay41_enclosing_cleanup(f);if(f->replay41_restore)return replay_error?replay_error:EBUSY;
 if(replay_error)(void)shared_fixture_error(&f->shared_fixture,replay_error);
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 struct ssx3_native_game_state *module=f->production_retirement.module;
 if(!module){module=loop->current;
  if(!module)return p->gameplay||p->published_game_module?EBUSY:0;
  if(!ssx3_native_production_game_module_is(module))return p->gameplay||p->published_game_module?EBUSY:0;
  f->production_retirement.module=module;f->production_retirement.game=p->gameplay?p->gameplay:p->published_game_module;
 }
 if(loop->current!=module){
  if(!loop->current&&!p->gameplay&&!p->published_game_module){f->production_retirement.module=NULL;f->production_retirement.game=NULL;return 0;}
  return EBUSY;
 }
 struct ssx3_native_gameplay_state *g=f->production_retirement.game;
 if(!g){g=p->gameplay?p->gameplay:p->published_game_module;f->production_retirement.game=g;}
 struct ssx3_renderer_process *render=p->startup?p->startup->renderer_process:NULL;
 if(render&&render->renderer&&!render->renderer->fatal_quiesced&&
    (ssx3_renderer_has_error(&render->renderer->renderer)||render->renderer->renderer.graphics->failed)){
  int e=ssx3_renderer_process_quiesce_failure(render);if(e)return e;
 }
 struct ssx3_native_game_state_result result=ssx3_native_production_game_module_abort(module);
 if(result.consumed){loop->current=NULL;f->production_retirement.module=NULL;f->production_retirement.game=NULL;
  if(getenv("SSX3_NATIVE_TEST_HUD47_GROUP_REJECT"))production_rejection_abort_error=result.native_error;
  if(result.native_error)(void)shared_fixture_error(&f->shared_fixture,result.native_error);return 0;}
 if(result.native_error!=EBUSY&&result.native_error!=EAGAIN)return result.native_error?result.native_error:EIO;
  if(!f->production_retirement.reported){
   if(render&&render->renderer&&render->renderer->fatal_quiesced&&g&&g->players){struct ssx3_player_manager *m=g->players;
    fprintf(stderr,"FATAL_ROSTER_RETIRE shutdown=%u/%u initial=%u counts=%d/%d players=%u populated=%u phase=%u/%u reset=%u sound=%u registry=%u borrower=%u\n",
     m->shutdown_stage,m->shutdown_index,g->roster?g->roster->initial_phase_started:0,m->player_count,m->human_count,m->owned_humans[0]!=NULL,
     m->populated_init.stage,m->phase_construct.kind,m->phase_retire_kind,m->course_reset_stage,m->sound_start_borrowers,m->actor_registry_borrowers,g->player_borrowers);
    fprintf(stderr,"FATAL_ROSTER_GUARDS phase_rebuild=%u append=%u transition=%u mission=%u frame=%u physics=%u/%u preframe=%u input=%u control=%u anim=%u pose=%u course=%u effect=%u post=%u wake=%u spark=%u state=%u/%u/%u/%u one=%u/%u course_input=%u camera=%u replay_input=%u scene=%u\n",
     m->phase_rebuild_stage,m->phase_append_stage,m->transition_reset_stage,m->mission_construct.stage,m->frame.active,m->state3_physics_effects.active,m->state3_through_physics_effects.stage,m->state3_preframe.stage,m->state3_input.stage,m->state3_control.stage,m->state3_animation.stage,m->state3_pose_frame.stage,m->state3_course_progress.stage,m->state3_effect_frame.stage,m->state3_post_effects.stage,m->state3_wake_frame.stage,m->state3_spark_frame.stage,g->state_two.active,g->state_three.stage,g->state_three_update.stage,g->state_service.state_four_stage,g->state_service.state_one_stage,g->state_service.state_one_update_stage,g->course_input!=NULL,m->owned_humans[0]?m->owned_humans[0]->player.camera_borrowers:0,m->owned_humans[0]&&m->owned_humans[0]->replay_input_owner!=NULL,m->owned_humans[0]&&m->owned_humans[0]->player.scene_lifetime!=NULL);
   }
   if(g&&g->players){struct ssx3_player_manager *m=g->players;
    fprintf(stderr,"REPLAY41_RETIRE_MANAGER shutdown=%u populated=%u counts=%d/%d/%d/%d/%d focus=%u/%zu/%u/%u danger=%u/%u anim=%d ai=%u phases=%u/%u/%u/%u frame=%u reset=%u/%u mission=%u sound=%u registry=%u player=%u input=%d two=%u one=%u/%u restore=%u/%u\n",m->shutdown_stage,m->populated_init.stage,m->player_count,m->human_count,m->computer_count,m->computer_actor_count,m->mission_count,m->focus?m->focus->snapshot_active:0,m->focus?m->focus->count:0,m->focus?m->focus->frame.stage:0,m->focus?m->focus->state:0,m->danger?m->danger->avalanche_borrowers:0,m->danger?m->danger->frame_stage:0,m->animation.owner.registry!=NULL,m->ai_paths_world_borrowers,m->phase_construct.kind,m->phase_retire_kind,m->phase_rebuild_stage,m->phase_append_stage,m->frame.active,m->course_reset_stage,m->transition_reset_stage,m->mission_construct.stage,m->sound_start_borrowers,m->actor_registry_borrowers,g->player_borrowers,g->course_input!=NULL,g->state_two.active,g->state_service.state_one_stage,g->state_service.state_one_update_stage,g->replay_restore_active,g->replay_restore_damaged);
   }
if(g&&g->script_channels){struct ssx3_native_script_runtime *r=g->script_channels;struct ssx3_script_channel *ch=&r->course.channels[1];
    struct ssx3_native_script_context *c=NULL;if(ch->queue_read<5){int handle=ch->queue[ch->queue_read].handle;if(handle>=0&&handle<16)c=&r->contexts[handle];}
    struct ssx3_native_script_task *task=c?c->task:NULL;struct ssx3_player_script *rider=NULL;
    if(g->players&&g->players->humans[0]){int e=ssx3_player_script_owned(g->players->humans[0],&rider);if(e)rider=NULL;}
    fprintf(stderr,"HUD47_MAP_ABORT_DETAIL state14=%u/%u/%u preload=%u/%u channel=%d cancel=%u task_retiring=%u context_retire=%u context_stopping=%u script_loan=%u rider=%u/%u sound_loans=%u pair=%u/%u course_transition=%u course_entry=%u stream=%u/%d\n",g->state_fourteen.active,g->state_fourteen.stage,g->state_fourteen.channels_touched,g->state_fourteen.preload_owned,g->state_fourteen.preload_started,ch->state,ch->cancel_stage,task?task->retiring:0,c?c->retire_phase:0,c?c->stopping:0,r->phase_borrowers,rider?rider->entry_stage:0,rider?rider->leave.stage:0,g->players?g->players->sound_start_borrowers:0,r->observers.embedded?r->observers.embedded->four_channel.world_pair_count:0,r->observers.embedded?r->observers.embedded->four_channel.world_pair_cursor:0,g->state_service.course_transition_stage,g->state_service.course_entry_stage,g->stream_frame.stage,g->stream_frame.error);
   }
   struct ssx3_gameplay_cc990_prefix *prefix=g?g->loading_prefix:NULL;
   struct ssx3_wscript_process *script=g?g->wscript_queue:NULL;
   struct ssx3_native_sound_context *sound=p->frontend->audio?p->frontend->audio->owner:NULL;
   unsigned sounds=0;if(sound)for(unsigned i=0;i<30;i++)if(sound->gameplay_active_sounds[i].active)sounds++;
   fprintf(stderr,"HUD47_PRODUCTION_RETIRE_PENDING error=%d prefix=%u early=%u post=%u world=%d players=%d registry=%d wscript=%d vm=%zu/%d SoundContext=%d sounds=%u banks=%zu/%zu\n",result.native_error,prefix?prefix->close_stage:0,prefix?prefix->early_stage:0,g&&g->post_menu?g->post_menu->retire_stage:0,g&&g->world!=NULL,g&&g->players!=NULL,g&&g->actor_registry!=NULL,script!=NULL,script?script->vm_depth:0,script&&script->vm_continuation,sound?sound->inherited.context.depth:-99,sounds,p->frontend->renderer_owner->commands.bank[0].used,p->frontend->renderer_owner->commands.bank[1].used);f->production_retirement.reported=1;
  }
 return result.native_error;
}
static int production_frame_admit(struct player_speech_fixture *f,struct ssx3_native_game_process_context *p)
{
 if(!f||!p||!p->frontend||!p->frontend->renderer_owner)return EINVAL;
 if(f->production_retirement.process||f->shared_fixture.f)return EBUSY;
 int e=shared_fixture_admit_body(&f->shared_fixture,f,&p->frontend->renderer_owner->commands,f,production_frame_retire_body);
 if(e)return e;f->production_retirement.process=p;return 0;
}
static int production_frame_join(struct player_speech_fixture *f,struct ssx3_native_game_process_context *p,int first)
{
 struct shared_fixture *s=&f->shared_fixture;
 if(!s->f&&getenv("SSX3_NATIVE_TEST_REPLAY_UI_FILE")&&p->frontend->game_loop->current&&!ssx3_native_production_game_module_is(p->frontend->game_loop->current))return first;
 if(!s->f){struct ssx3_native_game_state *current=p->frontend->game_loop->current;
  if(!p->gameplay&&!p->published_game_module&&(!current||!ssx3_native_production_game_module_is(current)))return first;
  int e=production_frame_admit(f,p);if(e)return first?first:e;}
 if(s->f!=f||!s->body_only||f->production_retirement.process!=p)return first?first:EBUSY;
 if(first)(void)shared_fixture_error(s,first);
 if(!f->production_retirement.deadline)f->production_retirement.deadline=active_draw_time()+90.0;
 for(;;){int e=shared_fixture_close(s);
  if(s->closed){e=shared_fixture_finish(s);if(s->f)return first?first:e?e:EBUSY;
   memset(&f->production_retirement,0,sizeof f->production_retirement);return first?first:e;}
  if(e!=EBUSY&&e!=EAGAIN)return first?first:e?e:EIO;
  if(active_draw_time()>f->production_retirement.deadline){
   struct ssx3_native_gameplay_state *g=f->production_retirement.game;struct ssx3_player_manager *m=g?g->players:NULL;
   if(m)fprintf(stderr,"FATAL_ROSTER_TIMEOUT shutdown=%u/%u initial=%u humans=%d owned=%u borrowers=%u\n",m->shutdown_stage,m->shutdown_index,g->roster?g->roster->initial_phase_started:0,m->human_count,m->owned_humans[0]!=NULL,g->player_borrowers);
   return first?first:ETIMEDOUT;
  }
  e=active_draw_pump(f);if(e){struct ssx3_process_callbacks *callbacks=f->sound->process->callbacks;
   fprintf(stderr,"HUD47_RETIRE_PUMP_FAILURE pump=%d first=%d callback=%d timer=%d\n",e,first,atomic_load(&callbacks->error),callbacks->timers?ssx3_native_timer_service_status(callbacks->timers):-1);return first?first:e;}
 }
}
static int production_frame_rules_check(const struct ssx3_frontend_rules *rules,const struct ssx3_frontend_rules *snapshot,unsigned cycle)
{
 if(!rules||!snapshot)return EINVAL;
 fprintf(stderr,"HUD47_PRODUCTION_RULES cycle=%u equal=%d flags=%08x value=%08x p0=%08x/%08x/%08x p1=%08x/%08x/%08x\n",
  cycle,memcmp(rules,snapshot,sizeof *rules)==0,(unsigned)rules->flags,(unsigned)rules->value,
  (unsigned)rules->player[0].flags,(unsigned)rules->player[0].word4,(unsigned)rules->player[0].word8,
  (unsigned)rules->player[1].flags,(unsigned)rules->player[1].word4,(unsigned)rules->player[1].word8);
 return memcmp(rules,snapshot,sizeof *rules)?EBUSY:0;
}
static int production_module_constructor_probe(struct player_speech_fixture *f)
{
 struct ssx3_native_game_process_context *p=f->game.process;
 const int32_t initial_course=p->game_mode.selection.course;
 struct ssx3_native_first_state_process *front=p->frontend;
 struct ssx3_native_game_loop *loop=front->game_loop;
 if(!dynamic_audio||!dynamic_audio->start||!p->startup||!p->startup->screen||
    p->startup->input!=p->engine||!front->ui_object_initial||!front->fonts||
    front->animation||front->start_services||loop->current||loop->next)return EBUSY;
 int e=ssx3_native_gameplay_owner_close(&f->game);if(e)return e;
 front->animation=&f->animation;front->start_services=dynamic_audio->start;
 struct ssx3_native_startup_state_context context={p->startup,front,front->start_services};
 struct ssx3_frontend_rules *rules=&front->frontend_rules,saved_rules=*rules;
 ssx3_frontend_rules_clear(rules);ssx3_frontend_rules_set(rules,2,750);
 ssx3_frontend_rules_set(rules,3,1);ssx3_frontend_rules_set(rules,6,1);
 ssx3_frontend_rules_set(rules,7,1);ssx3_frontend_rules_set(rules,8,1);
 struct ssx3_native_game_state *first=NULL;int native=0;
 const char *previous_stage=f->stage;f->stage="E1A00 queued module cancellation";
 /* Preserve the pre-submission module cancellation case: E1A00 has
  * published its real owner and parent loan, but no task has entered. */
 uint32_t layer=p->scene_settings.current_layer;
 e=ssx3_native_production_game_module_publish(&context);
 struct ssx3_native_game_state *queued=loop->next;
 if(!e&&(!ssx3_native_production_game_module_is(queued)||!p->gameplay||p->published_game_module))e=EIO;
 if(!e&&(ssx3_native_game_start_services_close_script(dynamic_audio->start,&native)||native!=EBUSY))e=EIO;
 if(!e){struct ssx3_native_game_state_result r=queued->ops->ready(queued);
  if(r.native_error!=EBUSY||r.value)e=EIO;
 }
 if(queued){struct ssx3_native_game_state_result r=ssx3_native_production_game_module_abort(queued);
  if(!r.consumed){fprintf(stderr,"queued production module retained: %d\n",r.native_error);_Exit(1);}
  loop->next=NULL;if(!e)e=r.native_error;
 }
 if(!e&&(p->gameplay||p->published_game_module||p->scene_settings.current_layer!=layer))e=EIO;
 /* A real UI worker may be cancelled while it is only the queued next
  * owner. Join its task and destroy it without starting a module, then use
  * fresh allocations for the complete handoff below. */
 struct ssx3_native_game_state *cancelled=NULL;
 f->stage="D9950 queued UI worker cancellation";
 if(!e&&!ssx3_native_loading_game_construct(&cancelled,&context,&native))e=native?native:EIO;
 if(!e&&!ssx3_native_execution_manager_submit(loop->execution,&cancelled->task,&native))e=native?native:EIO;
 double cancel_deadline=active_draw_time()+180.0;
 while(cancelled&&ssx3_native_execution_manager_pending(loop->execution)){
  if(!ssx3_native_execution_manager_service_callback(loop->execution,&native)&&!e)e=native?native:EIO;
  int pump=active_draw_pump(f);if(pump&&!e)e=pump;
  if(active_draw_time()>cancel_deadline){fprintf(stderr,"loading cancellation retained worker: %d\n",e);_Exit(1);}
 }
 if(!e&&cancelled&&(cancelled->task.native_error||ssx3_native_execution_manager_status(loop->execution)))
  e=cancelled->task.native_error?cancelled->task.native_error:ssx3_native_execution_manager_status(loop->execution);
 if(cancelled){struct ssx3_native_game_state_result r=cancelled->ops->destroy(cancelled);
  if(!r.consumed){fprintf(stderr,"loading cancellation retained UI: %d\n",r.native_error);_Exit(1);}
  if(!e)e=r.native_error;
 }
 if(!e&&getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME")){
  *rules=saved_rules;e=production_frame_rules_check(rules,&saved_rules,0);
 }
 int active_sound=getenv("SSX3_NATIVE_TEST_LOADER30")&&!(getenv("SSX3_NATIVE_TEST_LOADER30_FATAL")||getenv("SSX3_NATIVE_TEST_LOADER30_BACKEND_ERROR")||getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME"));
 if(!e&&!active_sound&&!ssx3_native_loading_pre_game_construct(&first,&context,&native))e=native?native:EIO;
 f->stage="D7D40 UI and production module loop";
 if(!e&&!active_sound){loop->next=first;
  if(getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME")){
   e=production_frame_attach(f,p);if(!e)e=production_frame_admit(f,p);if(!e)e=production_loop_begin(p,first);
   if(!e){f->production_retirement.module=loop->current;f->production_retirement.game=p->gameplay;e=shared_fixture_body_ready(&f->shared_fixture);}
  }else {e=production_loop_begin(p,first);
   if(!e&&(!p->gameplay->post_menu||!p->gameplay->post_menu->sound||
      !p->gameplay->post_menu->sound->gameplay_queries))e=EIO;
  }
  /* D6E10's loading-UI snapshot may retire only its own generation. The
   * constructor's actual World images must survive until module retirement. */
  if(!e){struct ssx3_grid_crowd2d *crowd=p->gameplay->crowd2d;
   if(!crowd||!crowd->animation.opened)e=ENODATA;
   for(unsigned i=0;!e&&i<16;i++){
    int32_t id=crowd->animation.texture[i];
    if(id<0||!ssx3_renderer_texture_image(&front->renderer->textures,(unsigned)id))e=EIO;
   }
  }
 }
 if(!e&&getenv("SSX3_NATIVE_TEST_LOADER30_BACKEND_ERROR"))e=production_module_backend_error(f,p);
 else if(!e&&!active_sound&&getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME")){
  int rejection=getenv("SSX3_NATIVE_TEST_HUD47_GROUP_REJECT")!=NULL;
  int actors48=getenv("SSX3_NATIVE_TEST_REPLAY41_ACTORS48")!=NULL;int32_t actors48_course=p->game_mode.selection.course;
  unsigned cycles=getenv("SSX3_NATIVE_TEST_REPLAY_UI_FILE")?1u:!actors48&&getenv("SSX3_NATIVE_TEST_HUD47_MAP_PRODUCTION")?4u:2u;
  for(unsigned i=0;i<cycles;i++){
   if(!e&&i){if(rejection)e=production_rejection_reselect(p);else if(getenv("SSX3_NATIVE_TEST_HUD47_MAP_PRODUCTION"))e=production_map_reselect(p,initial_course);
    if(!e&&actors48){int native=0;if(!ssx3_game_services_mode_course(p->frontend->services,actors48_course,&native))e=native?native:EIO;}
    if(!e)e=production_frame_rules_check(rules,&saved_rules,i);
    if(!e&&getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10")){struct ssx3_game_services_owner *services=p->frontend->services;int matched=0;
     if(!ssx3_game_services_mode_category(services,4,&matched,&native)||!matched)e=native?native:ENODATA;
     if(!e&&(!ssx3_game_services_mode_event(services,12,&matched,&native)||!matched))e=native?native:ENODATA;
     if(!e&&!ssx3_game_services_restore_active_selection_snapshot(services,&native))e=native?native:EIO;
    }
    if(!e)e=production_frame_admit(f,p);if(!e)e=ssx3_native_production_game_module_publish(&context);
    if(!e)e=production_loop_begin(p,loop->next);
    if(!e){f->production_retirement.module=loop->current;f->production_retirement.game=p->gameplay;e=shared_fixture_body_ready(&f->shared_fixture);}}
   if(!e&&rejection){production_rejection_abort_error=0;int failure=production_frame_run(f,p,i);e=production_rejection_verify(p,i,failure);
    int cleanup=production_frame_join(f,p,0);if(!e)e=production_rejection_retired(p,i,cleanup);}
   else {if(!e)e=production_frame_run(f,p,actors48?i*2u:i);int retained=production_map_abort_retained;e=production_frame_join(f,p,e);if(!e&&retained)fprintf(stderr,"HUD47_MAP_PRELOAD_ABORT_PASS cycle=%u actual_module_body_retired\n",i);}if(e)break;
  }
 }else if(!e&&!active_sound)e=production_module_normal_stop(p);
 if(!e&&!getenv("SSX3_NATIVE_TEST_LOADER30_BACKEND_ERROR")&&!getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME"))e=production_module_fresh_reuse(f,&context,active_sound);
 if(!e&&getenv("SSX3_NATIVE_TEST_LOADER30_FATAL"))e=production_module_fatal_loader(f,&context);
 if(e)fprintf(stderr,"LOADING_GAME_HANDOFF_FAIL error=%d native=%d mode=%u current=%p next=%p published=%d manager=%d\n",
  e,native,loop->mode,(void *)loop->current,(void *)loop->next,p->published_game_module!=NULL,
  loop->execution?ssx3_native_execution_manager_status(loop->execution):0);
 if(getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME"))e=production_frame_join(f,p,e);
 if(e&&p->gameplay&&p->gameplay->loading_prefix&&!ssx3_native_execution_manager_pending(loop->execution)){
  struct ssx3_gameplay_loader *failed=(void *)p->gameplay->loading_prefix;
  fprintf(stderr,"LOADER30_STOP loader=%u/%d prefix=%u/%d course=%u/%d roster=%u/%d post_menu=%u/%d early=%u\n",
   failed->stage,failed->error,failed->prefix.stage,failed->prefix.error,
   failed->prefix.course.stage,failed->prefix.course.error,failed->roster.stage,failed->roster.error,
   failed->post_menu.stage,failed->post_menu.error,failed->prefix.early_stage);
 }
 /* On any failure, join the actual submitted task before retiring either
  * Source state. The task manager and input timer remain the same owners. */
 struct ssx3_native_execution_manager *manager=loop->execution;
 double deadline=active_draw_time()+180.0;
 while(manager&&ssx3_native_execution_manager_pending(manager)){
  if(!ssx3_native_execution_manager_service_callback(manager,&native)&&!e)e=native?native:EIO;
  int pump=active_draw_pump(f);if(pump&&!e)e=pump;
  if(active_draw_time()>deadline){fprintf(stderr,"loading handoff retained worker: %d\n",e);_Exit(1);}
 }
 struct ssx3_native_process_state_retirement states={0};int consumed=0;
 deadline=active_draw_time()+180.0;
 while(!consumed){
  int cleanup=ssx3_native_process_state_retirement_continue(&states,p->engine,front,&consumed);
  if(!e&&states.consumed_error)e=states.consumed_error;
  if(consumed){if(!e)e=cleanup;break;}
  if((cleanup!=EBUSY&&cleanup!=EAGAIN)||active_draw_time()>deadline){
   fprintf(stderr,"LOADING_GAME_STATE_RETIRE_RETAINED first=%d cleanup=%d stage=%u\n",e,cleanup,states.stage);_Exit(1);
  }
  int pump=active_draw_pump(f);if(pump){fprintf(stderr,"LOADING_GAME_STATE_RETIRE_PUMP first=%d cleanup=%d\n",e,pump);_Exit(1);}
 }
 {int cleanup=ssx3_native_process_state_retirement_close(&states);if(cleanup){fprintf(stderr,"LOADING_GAME_STATE_OWNER_RETAINED error=%d\n",cleanup);_Exit(1);}}
 if(!e&&(p->module_owner||p->gameplay||p->published_game_module||p->scene_settings.layers||p->scene_settings.queries))e=EIO;
 *rules=saved_rules;front->start_services=NULL;front->animation=NULL;
 if(!e)e=ssx3_native_gameplay_owner_construct(&f->game);
 if(!e)e=ssx3_native_gameplay_owner_publish(&f->game,p);
 if(!e&&getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME"))fprintf(stderr,"HUD47_PRODUCTION_MODULE_RETIRE_PASS actual_modules_full_parent_retirement\n");
 if(!e&&active_sound)fprintf(stderr,"LOADING_GAME_QUEUED_TASK_PASS real_292FD4_UI_worker_retirement\n");
 if(!e&&!active_sound)fprintf(stderr,"LOADING_GAME_HANDOFF_PASS D7D40 real_292FD4_UI ARA1 CC990 real_timer_source_retirement CA830_activated %s\n",getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME")?"actual_CC290_D3840_qualified":"activation_component");
 if(!e)f->stage=previous_stage;
 return e;
}
