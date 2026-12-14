static int player_lifecycle_speech(struct ssx3_native_sound_context *sound,
   struct ssx3_command_banks *banks,const struct ssx3_game_mode_selection *mode,const int *priority,
   struct ssx3_game_services_data *data,struct ssx3_native_game_action_owner *actions,int score_scope)
{
  if(score_scope==2&&getenv("SSX3_NATIVE_TEST_HUD47_READY_GPU")&&
     (!getenv("SSX3_NATIVE_TEST_HUD47_READY")||!getenv("SSX3_NATIVE_TEST_SCRIPT_CHANNEL_FRAME")))return EINVAL;
  const int loader30_scope=score_scope==2&&(getenv("SSX3_NATIVE_TEST_LOADER30")||(getenv("SSX3_NATIVE_TEST_LOADER30_FATAL")||getenv("SSX3_NATIVE_TEST_LOADER30_BACKEND_ERROR")||getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME")));
  const int camera33_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_CAMERA33");
  const char *pulse23=getenv("SSX3_NATIVE_TEST_AUDIO46_PULSE23");
  const int pulse23_scope=score_scope==2&&pulse23&&!strcmp(pulse23,"1");
  const int audio46_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_AUDIO46");
  const int row44_scope=score_scope==2&&ssx3_native_fixture_case();
  if(score_scope==2&&(getenv("SSX3_NATIVE_TEST_AUDIO46_FADE")||getenv("SSX3_NATIVE_TEST_AUDIO46_METER"))&&!pulse23_scope)return EINVAL;
  if(pulse23_scope){
   const char *startup=getenv("SSX3_NATIVE_TEST_STATE3_SOUND_STARTUP");
   const char *hud=getenv("SSX3_NATIVE_TEST_STATE3_HUD_FRAME");
   const char *script=getenv("SSX3_NATIVE_TEST_SCRIPT_SOUND_FRAME");
   if(audio46_scope||!startup||strcmp(startup,"1")||!hud||strcmp(hud,"1")||!script||strcmp(script,"1"))return EINVAL;
  }
  const int audio46_lifetime_scope=score_scope==0&&getenv("SSX3_NATIVE_TEST_AUDIO46_LIFETIME");
  const int hud47_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_HUD47");
  const int camera32_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_CAMERA32");
  const int class37_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_CLASS37");
  const int material35_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_MATERIAL35");
  const int fence36_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_FENCE36");
  const int trail25_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_TRAIL25");
  const int spark26_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_SPARK26");
  const int effects27_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_EFFECTS27");
  const int manager28_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_MANAGER28");
  const int focused_draw_scope=audio46_scope||camera33_scope||camera32_scope||material35_scope||fence36_scope;
  const int input47_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_HUD47_INPUT");
  const int focused_component_scope=row44_scope||input47_scope||pulse23_scope||hud47_scope||class37_scope||focused_draw_scope||trail25_scope||spark26_scope||effects27_scope||manager28_scope;
  if(player_speech_owner)return EBUSY;
  player_speech_owner=calloc(1,sizeof *player_speech_owner);if(!player_speech_owner)return ENOMEM;
  struct player_speech_fixture *f=player_speech_owner;f->sound=sound;f->stage="parents";f->live_priority=priority;
  struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
  struct ssx3_render_world *render=sound->process->world;
  if(!process||!render||process->gameplay)return EINVAL;
  int error=ssx3_native_gameplay_owner_construct(&f->game);if(error)return error;
  error=ssx3_native_gameplay_owner_publish(&f->game,process);if(error)return error;
  if(focused_component_scope&&!process->effect_buckets.opened){
   error=ssx3_game_effect_buckets_open(&process->effect_buckets,9);if(error)return error;
   f->opened_effect_buckets=1;
  }
  if(score_scope!=2){
   if(!process->effect_buckets.opened){error=ssx3_game_effect_buckets_open(&process->effect_buckets,9);if(error)return error;f->opened_effect_buckets=1;}
   error=ssx3_native_gameplay_open_course_triggers(&f->game);if(error)return error;
  }
  const uint32_t counts[3]={0,2,53},sizes[3]={0x4000,0x8000,0x20000};
  if(score_scope!=2){
   error=ssx3_gameplay_world_construct(&f->world,render,sound->files,*priority,counts,sizes,&f->settings);
   f->game.world=&f->world;if(error)return error;
   error=ssx3_native_grid_actor_bind_stream_clock(&f->world.parent.grid,process);if(error)return error;
  }
   ssx3_native_script_runtime_construct(&f->scripts);f->script_owner=&f->scripts;
  struct ssx3_character_process *characters=NULL;int native=0;
  if(!ssx3_game_services_characters(sound->process->services,&characters,&native))return native?native:EIO;
    f->stage="Script archive and runtime index";
    if(score_scope==2){
     if(!dynamic_audio||&dynamic_audio->sound!=sound->process)return EINVAL;
     struct ssx3_native_sound_start_bindings bindings={sound->process,&dynamic_audio->exits,
      sound->process->random,NULL,&dynamic_audio->world_audio};
     if(!ssx3_native_game_start_services_create(&dynamic_audio->start,process->engine,process->frontend,
       sound->files,priority,&f->animation,&bindings,sound->process->services,&native))return native?native:EIO;
     if(!ssx3_native_game_start_services_open_script(dynamic_audio->start,&native))return native?native:EIO;
     if(!ssx3_native_game_start_services_open_world_audio(dynamic_audio->start,&native))return native?native:EIO;
     f->script_owner=ssx3_native_game_start_script(dynamic_audio->start);if(!f->script_owner)return ENODATA;
    }else{
     struct ssx3_native_file_request script_mount={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
      .input.mount={"data/scripts/scdat.big","data/scripts/scdat.big"}};
     error=group_file_job(sound->files,&script_mount);f->script_provider=script_mount.result.provider;if(error)return error;
     if(!ssx3_native_script_runtime_open(&f->scripts,sound->files,priority,&native))return native?native:EIO;
     if(!ssx3_native_script_archive_slots_open(&f->local_script_archives,sound->files,&native))return native?native:EIO;
     f->scripts.archives=&f->local_script_archives;
     ssx3_native_script_embedded_construct(&f->script_embedded);
     f->scripts.observers.embedded=&f->script_embedded;
     for(unsigned i=0;i<2;i++)f->script_embedded.composite[i].runtime=&f->scripts;
    }
    if(score_scope!=2){error=ssx3_native_gameplay_open_script_observers(&f->game,&f->script_owner->observers);if(error)return error;}
    f->inputs=(struct ssx3_player_lifecycle_inputs){.gameplay=&f->game,.scripts=&f->script_owner->observers,
    .sound=sound,.sound_process=sound->process,.services=sound->process->services,.characters=characters,.service_data=data};
    if(score_scope==2){
     /* Real process animation and GameStart Script resources precede Humans. */
     if(ssx3_animation_runtime_open_selection(&f->animation)!=SSX3_ANIMATION_RUNTIME_OK||
        ssx3_animation_runtime_open_mapping(&f->animation)!=SSX3_ANIMATION_RUNTIME_OK||
        ssx3_animation_runtime_open_registry(&f->animation)!=SSX3_ANIMATION_RUNTIME_OK)return EIO;
     f->inputs.animation_assets=ssx3_native_game_start_animations(dynamic_audio->start);
     f->inputs.script_sounds=ssx3_native_game_start_sounds(dynamic_audio->start);
     if(!f->inputs.animation_assets||!f->inputs.script_sounds)return ENODATA;
     if(!ssx3_animation_assets_bind_registry(f->inputs.animation_assets,f->animation.registry,&native))return native?native:EIO;
     /* Material35 uses the fresh dynamic component lifetime below. The
      * unchanged worker/CC990 suites have separate accepted receipts. */
     if(!focused_component_scope){
     /* The prior frontend palette is retired before CC990 reloads irr.dat. */
     if(!ssx3_scene_light_palette_file_close(process->frontend->light_palette,sound->files))return EBUSY;
     f->stage="Sound worker real archive replacement";
     if(!loader30_scope){error=player_sound_worker_probe(f);if(error)return error;}
     f->stage="CC990 prefix, CC370 and CCC84 through CCD60";
     error=player_cc370_probe(f,banks,actions);if(error)return error;
     if(!ssx3_scene_light_palette_file_open(process->frontend->light_palette,sound->files,*priority))return EIO;
     /* The next suite is a fresh GameModule lifetime. The earlier selected
      * phase and pending state remain Source fields until this real close. */
     error=ssx3_native_gameplay_close_debug_font(&f->game);if(error)return error;
     error=ssx3_native_gameplay_close_menu_texture(&f->game);if(error)return error;
     error=ssx3_native_gameplay_close_script_channels(&f->game);if(error)return error;
     error=ssx3_native_gameplay_close_course_triggers(&f->game);if(error)return error;
     error=ssx3_native_gameplay_owner_close(&f->game);if(error)return error;
     if(loader30_scope){f->loader30_completed=1;return 0;}
     if(getenv("SSX3_NATIVE_TEST_SCRIPT_CHANNEL_FRAME")){f->channel_completed=1;return 0;}
     error=ssx3_native_gameplay_owner_construct(&f->game);if(error)return error;
     error=ssx3_native_gameplay_owner_publish(&f->game,process);if(error)return error;
     }
     if(f->game.post_menu||f->loader.post_menu.game||f->loader.post_menu.final_ai||f->loader.post_menu.final_visual||f->loader.post_menu.final_stats)return EBUSY;
     error=ssx3_native_gameplay_open_course_triggers(&f->game);if(error)return error;
     error=ssx3_native_gameplay_open_script_module(&f->game,f->script_owner);if(error)return error;
     error=player_equipment_prepare_probe(sound->process->services,characters,NULL);if(error)return error;
     error=ssx3_gameplay_world_construct(&f->world,render,sound->files,*priority,counts,sizes,&f->settings);
     f->game.world=&f->world;if(error)return error;
     error=ssx3_native_grid_actor_bind_stream_clock(&f->world.parent.grid,process);if(error)return error;
     error=ssx3_gameplay_cc990_effects_open(&f->extracted_fx,&f->game,render->renderer,sound->files,priority);if(error)return error;
     ssx3_wscript_process_initialize_queue(&f->world_scripts);
    }
    error=ssx3_native_gameplay_open_replay(&f->game);if(error)return error;
    error=ssx3_native_gameplay_open_players(&f->game);if(error)return error;
   f->stage="authored AIPaths and reset services";
    error=player_fixture_track(sound->files,&f->game.process->ai_paths,&f->game.process->player,
     &f->original_track,&f->original_track_size,&f->world,&f->world_provider,
     sound->process->services,&process->game_mode.map_catalog,&f->track_ids,f->script_owner);if(error)return error;
    error=ssx3_native_gameplay_open_player_world(&f->game);if(error)return error;
   if(score_scope!=2){
    ssx3_wscript_process_initialize_queue(&f->world_scripts);
    if(ssx3_animation_runtime_open_selection(&f->animation)!=SSX3_ANIMATION_RUNTIME_OK||
       ssx3_animation_runtime_open_mapping(&f->animation)!=SSX3_ANIMATION_RUNTIME_OK||
       ssx3_animation_runtime_open_registry(&f->animation)!=SSX3_ANIMATION_RUNTIME_OK)return EIO;
    error=ssx3_player_animation_source_construct(&f->source,&f->animation);if(error)return error;
    if(ssx3_player_animation_source_load(&f->source,sound->files,priority)!=SSX3_ANIMATION_RUNTIME_OK)return EIO;
    if(!ssx3_animation_assets_open(&f->script_animations,f->animation.registry,16,1))return ENOMEM;
    if(!ssx3_script_sound_resources_open(&f->script_sounds,sound->process,16,10,&native))return native?native:EIO;
    f->inputs.animation_assets=&f->script_animations;f->inputs.script_sounds=&f->script_sounds;
   }
   /* Explicit normal-route component input, through the real mode constructor.
    * No Player state or returned readiness is supplied by this fixture. */
   ssx3_game_mode_selection_initialize(&f->load_mode,mode->title);
    f->reset=(struct ssx3_player_reset_services){.world=f->game.player_world,.renderer=render->renderer,
    .render_world=render,.effects=&render->player_effects_tuning,.settings=&f->settings,
    .module=&f->game,.players=f->game.players,.track=&f->game.process->ai_paths.data,.characters=characters,.service_data=data,
    .mode=&f->load_mode,.courses=&process->game_mode.map_catalog,.animations=f->animation.mapping,
    .catalog=&f->animation.selection->catalog,.random=&process->gameplay_random,
    .course_progress=&process->course_progress,.placement_radius=&process->player.placement_radius,
    .special_lift=&process->player.special_lift,.contact_extent=&process->player.contact_extent,
     .ground_min_factor=&process->player.ground_min_factor};
    f->reset.surfaces=f->game.surfaces;f->reset.scripts=&f->world_scripts;
   if(score_scope==2){
    /* The genuine kind-0 service writes a zero-participant snapshot, then
     * complete 13860 and six admitted empty 11E90 frames produce tick 6. */
    struct ssx3_game_mode_selection *selection=data->mode_selection;
    if(!selection)return ENODATA;
    /* Use actual kind-0 operations to leave the retained category-4 mode.
     * The authored session 1/category 3 row produces delta 0, including its
     * real character/profile side effects; no manager count is assigned. */
    f->stage="dynamic real session/category selection";int selected=0;
    if(!ssx3_game_services_mode_session(sound->process->services,1,&native))return native?native:EIO;
    if(!ssx3_game_services_mode_category(sound->process->services,3,&selected,&native))return native?native:EIO;
    if(!selected||selection->delta)return ENODATA;
    error=ssx3_game_mode_selection_set_variant(selection,0);if(error)return error;
    /* The same real two-player mode setup used below now also admits the
     * source-order Manager factory and its real cleanup/reentry. */
    ssx3_game_mode_selection_set_base(selection,2);
    if(!ssx3_game_services_restore_active_selection_snapshot(sound->process->services,&native))return native?native:EIO;
    int32_t saved_ports[2];
    for(unsigned i=0;i<2;i++){
     if(!ssx3_game_services_active_controller(sound->process->services,i,&saved_ports[i],&native))return native?native:EIO;
     if(!ssx3_game_services_character_controller(sound->process->services,i,(int32_t)i,&native))return native?native:EIO;
    }
    error=player_populated_manager_probe(f,actions,banks);
    for(unsigned i=0;i<2;i++)if(!ssx3_game_services_character_controller(sound->process->services,i,saved_ports[i],&native)&&!error)error=native?native:EIO;
    if(error)return error;
    ssx3_game_mode_selection_set_base(selection,0);
    if(!ssx3_game_services_restore_active_selection_snapshot(sound->process->services,&native))return native?native:EIO;
    struct ssx3_game_configuration *config=NULL;
    if(!ssx3_game_services_configuration(sound->process->services,&config,&native))return native?native:EIO;
    f->stage="dynamic zero-player HUD/state owner";
    error=ssx3_gameplay_hud_ui_open(&f->gameplay_hud,&f->game,config);if(error)return error;
    f->stage="dynamic manager real empty initialization";
    error=ssx3_player_manager_initialize_empty(f->game.players,&f->reset,&f->animation,sound->files,priority);if(error)return error;
    f->stage="dynamic manager six real empty frames";
    /* The full-frame fixture constructs Players before its first frame,
     * preserving the real first Focus snapshot. The separate empty-frame
     * component continues to exercise its six genuine empty updates. */
    if(!manager28_scope&&!hud47_scope)for(unsigned i=0;i<6;i++){error=ssx3_player_manager_frame_empty(f->game.players,&f->reset);if(error)return error;}
    if(f->game.players->tick!=((manager28_scope||hud47_scope)?0u:6u))return EIO;
    f->stage="dynamic empty HUD retirement";
    error=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(error)return error;
    f->stage="dynamic participant selection restore";
    ssx3_game_mode_selection_set_base(selection,2);
    if(!ssx3_game_services_restore_active_selection_snapshot(sound->process->services,&native))return native?native:EIO;
  if(getenv("SSX3_NATIVE_TEST_HUD47_RIVAL")){
   const char *choice=getenv("SSX3_NATIVE_TEST_HUD47_RIVAL");
   int target=!strcmp(choice,"4")?4:!strcmp(choice,"5")?5:0;
   if(!target||!input47_scope||getenv("SSX3_NATIVE_TEST_HUD47_MULTI")||f->script_owner->course.entry_stage)return ENOTSUP;
   f->hud47_prior_session=selection->session;f->hud47_prior_base=selection->base;f->hud47_prior_variant=selection->variant;
   f->hud47_prior_category=selection->category;f->hud47_prior_event=selection->event;f->hud47_prior_course=selection->course;f->restore_hud47_mode=2;
   f->stage="HUD47 rival category selection";
   if(!ssx3_game_services_mode_category(sound->process->services,target==4?5:6,&selected,&native)||!selected)return native?native:ENODATA;
   f->stage="HUD47 rival event selection";
   if(!ssx3_game_services_mode_event(sound->process->services,target,&selected,&native)||!selected)return native?native:ENODATA;
   f->stage="HUD47 rival active selection restore";
   if(!ssx3_game_services_restore_active_selection_snapshot(sound->process->services,&native))return native?native:EIO;
   fprintf(stderr,"HUD47_RIVAL_MODE_SOURCE_PASS category=%d event=%d before_Human_and_Course_filters\n",selection->category,selection->event);
  }
  if(getenv("SSX3_NATIVE_TEST_HUD47_MULTI")){
   if(!input47_scope||process->game_mode.selection.session!=1||process->game_mode.selection.category!=3||f->script_owner->course.entry_stage)return ENOTSUP;
   f->hud47_prior_session=process->game_mode.selection.session;
   f->hud47_prior_base=process->game_mode.selection.base;f->hud47_prior_variant=process->game_mode.selection.variant;
   f->hud47_prior_category=selection->category;f->hud47_prior_event=selection->event;f->hud47_prior_course=selection->course;
   f->restore_hud47_mode=1;int native=0,matched=0;
   f->stage="HUD47 multiplayer session selection";
   if(!ssx3_game_services_mode_session(sound->process->services,2,&native))return native?native:EIO;
   f->stage="HUD47 multiplayer event selection";
   if(!ssx3_game_services_mode_event(sound->process->services,2,&matched,&native)||!matched)return native?native:ENODATA;
   f->stage="HUD47 multiplayer active selection restore";
   if(!ssx3_game_services_restore_active_selection_snapshot(sound->process->services,&native))return native?native:EIO;
   fprintf(stderr,"HUD47_MULTI_MODE_SOURCE_PASS real_FE_session2_event2_setters_and_selection_restore_before_Humans_and_Course_filters\n");
  }
    f->stage="dynamic Human create and load";
    error=ssx3_player_human_create(&f->human,&f->inputs);if(error)return error;
    error=player_fixture_load(f,banks,&f->reset);if(error)return error;
    if(!ssx3_game_services_active_controller(sound->process->services,0,&f->final_controller_port,&native))return native?native:EIO;
    if(!ssx3_game_services_character_controller(sound->process->services,0,0,&native))return native?native:EIO;
    f->restore_controller=1;
    error=ssx3_player_human_bind_input(f->human,actions);if(error)return error;
    error=ssx3_player_manager_adopt_human(f->game.players,&f->human);if(error)return error;
    error=player_fixture_open_views(f,actions,0);if(error)return error;
    struct ssx3_player *player=f->game.players->players[0];
    /* The ordinary route loads WORLD/MAIN before its Rider Sound event.
     * This separate lifetime must use that same actual bank producer. */
    f->stage="dynamic real WORLD/MAIN Sound bank";int main_loaded=0;
    error=ssx3_native_sound_context_world_main(sound,&main_loaded);if(error)return error;
    if(!main_loaded)return ENODATA;
    f->stage="dynamic authored Rider Sound";
    error=ssx3_test_player_sound_ready(player,&f->animation,&f->reset);if(error)return error;
    if(row44_scope){
     const char *which=ssx3_native_fixture_case();
     f->stage="row44 original queue and mission method boundaries";
     struct shared_fixture *shared=&f->shared_fixture;
     int mission=!strcmp(which,"mission");
     int mission39=!strcmp(which,"mission39");
     int mission39_two=!strcmp(which,"mission39-two");
     int replay41=!strcmp(which,"replay41");
     int replay41_surface=!strcmp(which,"replay41-surface");
     int replay41_manager=!strcmp(which,"replay41-manager");
     int replay41_wscript=!strcmp(which,"replay41-wscript");
     unsigned kind=!strcmp(which,"self")?1:!strcmp(which,"predecessor")?2:0;
     if(!mission&&!mission39&&!mission39_two&&!replay41&&!replay41_surface&&!replay41_manager&&!replay41_wscript&&!kind)return EINVAL;
     if(mission39_two||replay41_manager){
      f->stage="Mission39 actual two-Human parents";
      error=player_fixture_two_humans(f,actions,banks,2);if(error)return error;
      error=ssx3_native_gameplay_open_views(&f->game,&f->script_owner->observers,actions,2);if(error)return error;
      error=ssx3_native_gameplay_open_view_effects(&f->game,&f->script_owner->observers);if(error)return error;
      error=ssx3_test_player_sound_ready(f->game.players->players[1],&f->animation,&f->reset);if(error)return error;
     }
     error=(mission39||mission39_two||replay41||replay41_manager||replay41_wscript)?shared_fixture_open(shared,f,banks,-1,0):mission?shared_fixture_qualify_map(shared,f,banks):shared_fixture_open(shared,f,banks,replay41_surface?8:kind==1?11:16,1);
     if(!error){shared->stage=replay41?"Replay41 services":mission39?"Mission39 factory":mission?"mission body":"Sky body";error=replay41_wscript?player_replay41_wscript_probe(shared):replay41_manager?player_replay41_manager_probe(shared):replay41_surface?player_replay41_surface_probe(shared):replay41?player_replay41_probe(shared):mission39_two?player_mission39_two_probe(shared):mission39?player_mission39_probe(shared):mission?row44_mission_method_probe(shared,0,5):row44_sky_fixture(shared,kind);}
     if(error)shared_fixture_fail(shared,error);
     {int x=shared_fixture_close(shared);if(!error)error=x;}
     if(error)return error;
     goto material35_retire;
    }
    if(hud47_scope){
     f->stage="HUD47 actual one-Human frame and score list";
     error=player_hud47_probe(f,banks);if(error)return error;
     goto material35_retire;
    }
    if(trail25_scope){
     f->stage="trail25 real Human reset history";
     error=player_trail25_probe(player,&f->reset);if(error)return error;
     goto material35_retire;
    }
    if(spark26_scope){
     f->stage="spark26 real Human effect update";
     error=player_spark26_probe(player,&f->reset,banks);if(error)return error;
     goto material35_retire;
    }
    if(effects27_scope||manager28_scope){
     f->stage="effects27 actual paired Human resources";
     error=player_fixture_two_humans(f,actions,banks,2);if(error)return error;
     error=ssx3_native_gameplay_open_views(&f->game,&f->script_owner->observers,actions,2);if(error)return error;
     error=ssx3_native_gameplay_open_view_effects(&f->game,&f->script_owner->observers);if(error)return error;
     error=ssx3_test_player_sound_ready(f->game.players->players[1],&f->animation,&f->reset);if(error)return error;
     f->stage="effects27 ordered Physics callbacks";
     if(manager28_scope){error=player_manager28_probe(f,banks);if(error)return error;}
     else {error=player_effects27_probe(f->game.players,&f->reset,banks);if(error)return error;
      error=player_color_effects27_probe(f->game.players,&f->reset,banks);if(error)return error;}
     if(!manager28_scope||!getenv("SSX3_NATIVE_TEST_AUDIO46_PAUSE"))goto material35_retire;
    }
    const char *bam8=ssx3_test_path("SSX3_NATIVE_TEST_BAM8_DIR");if(!bam8||!*bam8)return ENODATA;
    f->stage="dynamic state-4 collision Script owner";
    error=ssx3_gameplay_hud_ui_open(&f->gameplay_hud,&f->game,config);if(error)return error;
    error=ssx3_gameplay_state_request_four(&f->game,0);if(error)return error;
    f->stage="dynamic authored class-4 probe";
    error=ssx3_native_gameplay_open_property_caches(&f->game,f->world.render);if(error)return error;
    error=ssx3_native_gameplay_bind_property_caches(&f->game);if(error)return error;
    if(manager28_scope&&getenv("SSX3_NATIVE_TEST_AUDIO46_PAUSE")){
     f->stage="Sound46 standalone fixed-buffer retirement before World load";
     error=player_world_sound_retire(f);if(error)return error;
     if(sound->world_buffer_stage||sound->world_start.load_stage||sound->world_start.retire_stage||
        sound->events.event_groups||sound->events.crowd.initialized)return EBUSY;
     fprintf(stderr,"AUDIO46_PAUSE_WORLD_PREP real_standalone_fixed_buffers_retired\n");
     const char *bam4=ssx3_test_path("SSX3_NATIVE_TEST_BAM4_COLLISION_DIR");if(!bam4||!*bam4)return ENODATA;
     error=player_property_sound_probe(f,player,bam4);if(error)return error;
     error=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(error)return error;goto material35_retire;
    }
    if(!fence36_scope&&!camera32_scope&&!camera33_scope&&!audio46_scope&&!getenv("SSX3_NATIVE_TEST_HUD47_RIVAL")){f->stage="dynamic authored class-4 probe";error=player_dynamic_probe(f,player,bam8);if(error)return error;}
    if(class37_scope){
     error=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(error)return error;
     goto material35_retire;
    }
    if(focused_draw_scope){
     f->stage=audio46_scope?"audio46 actual DJ7 speech playback":camera33_scope?"camera33 interaction branches":camera32_scope?"camera32 real section and targets":fence36_scope?"fence36 real section active draw":"material35 real section active draw";
     error=player_active_draw_probe(f,player,banks);if(error)return error;
     error=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(error)return error;
     goto material35_retire;
    }
    if(getenv("SSX3_NATIVE_TEST_HUD47_MULTI")){
     f->stage="session2 actual two-Human roster before Course filter activation";
     error=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(error)return error;
     error=player_fixture_two_humans(f,actions,banks,2);if(error)return error;
     error=ssx3_native_gameplay_open_views(&f->game,&f->script_owner->observers,actions,2);if(error)return error;
     error=ssx3_native_gameplay_open_view_effects(&f->game,&f->script_owner->observers);if(error)return error;
     error=ssx3_gameplay_hud_ui_open(&f->gameplay_hud,&f->game,config);if(error)return error;
    }
    f->stage="real section active draw";error=player_active_draw_probe(f,player,banks);if(error)return error;
    const char *bam4=ssx3_test_path("SSX3_NATIVE_TEST_BAM4_COLLISION_DIR");if(!bam4||!*bam4)return ENODATA;
    error=player_property_sound_probe(f,player,bam4);if(error)return error;
    /* The real WScript phase consumes the earlier independent components'
     * actual event queue before the next real-tick component sequence. */
    f->stage="bounded WScript event component frame";
    int script_events=f->world_scripts.event_count;
    error=ssx3_wscript_process_frame(&f->world_scripts,&f->world.parent.grid.world);if(error)return error;
    if(f->world_scripts.event_count||f->world_scripts.current_object||f->world_scripts.mission_current)return EIO;
    fprintf(stderr,"PLAYER_WSCRIPT_FRAME bounded_empty_missions events=%d\n",script_events);
    error=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(error)return error;
    f->stage="dynamic two-Human probe";
    if(getenv("SSX3_NATIVE_TEST_HUD47_MULTI")){
     error=ssx3_gameplay_hud_ui_open(&f->gameplay_hud,&f->game,config);if(error)return error;
     error=player_peer_probe(f,f->game.players->humans[0],f->game.players->humans[1]);if(error)return error;
     error=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(error)return error;
     error=ssx3_native_gameplay_close_view_effects(&f->game);if(error)return error;
     error=ssx3_native_gameplay_close_views(&f->game);if(error)return error;
    }else if(getenv("SSX3_NATIVE_TEST_HUD47_RIVAL")){
     error=ssx3_native_gameplay_close_view_effects(&f->game);if(error)return error;
     error=ssx3_native_gameplay_close_views(&f->game);if(error)return error;
    }else {error=player_fixture_two_humans(f,actions,banks,1);if(error)return error;}
    /*13940's actual12710 resets the manager clock. Run it after the peer
     * component that needs the earlier genuine six empty-frame ticks. */
    f->stage="real common Player course metrics and ranking reset";
    error=ssx3_player_manager_reset_for_course(f->game.players,sound->process->services,1);if(error)return error;
    if(f->game.players->tick||f->game.players->ranking_kind||f->game.players->course_reset_stage)return EIO;
    for(int32_t i=0;i<f->game.players->player_count;i++)if(f->game.players->players[i]->course_rank_164)return EIO;
    fprintf(stderr,"PLAYER_COURSE_RESET_PASS actual_13940_12710_metrics_records_Physics_animation_reset_real_clock_reset_11E30_ranks humans=%d computers=%d\n",f->game.players->human_count,f->game.players->computer_count);

    if(!pulse23_scope&&!input47_scope){
    f->stage="dynamic actual category terrain query and hint lifetime";
    const char *terrain=ssx3_test_path("SSX3_NATIVE_TEST_BAM1_DIR");if(!terrain||!*terrain)return ENODATA;
    error=player_physics_query_probe(f,player,terrain);if(error)return error;
    f->stage="dynamic mode4 terrain response and exit";
    error=player_physics_mode4_terrain_probe(f,player,actions);if(error)return error;
    f->stage="dynamic air actual frame operations";
    error=player_physics_air_probe(f,player,actions);if(error)return error;
    f->stage="dynamic Ground actual frame operations";
    error=player_physics_ground_probe(f,player,actions);if(error)return error;
    f->stage="dynamic Board actual frame operations";
    error=player_physics_board_probe(f,player,actions);if(error)return error;
    f->stage="authored course-trigger callbacks and retirement";
    error=player_course_trigger_probe(f,player,actions,terrain);if(error)return error;
    }
    /* Reconstruct actual live GameViews after the two-Human component has
     * closed its views; positional Sound monitors consume these cameras. */
    f->stage="dynamic Sound listener views";
    int32_t listener_count=f->game.players->human_count;
    if(listener_count<1||listener_count>2)return ENODATA;
    error=ssx3_native_gameplay_open_views(&f->game,&f->script_owner->observers,actions,(unsigned)listener_count);if(error)return error;
    for(int32_t i=0;i<listener_count;i++){
     error=ssx3_game_view_controller_reset(f->game.views->controllers[i],ssx3_player_manager_tick(f->game.players));if(error)return error;
     error=ssx3_game_view_update(f->game.views->owned_views[i]);if(error)return error;
    }
    f->stage="state1/state2 real runtime callbacks and HUD lifecycle";
    error=player_state2_runtime_probe(f,banks);if(error)return error;
    /* Deliver complete Source Sound frames only on observed real scheduler
     * ticks while both Humans and their Physics owners are still live.
     * 11B950/1070F0 may naturally expire an actual retained speech mapping. */
    f->stage="dynamic pre-retirement Sound frames";
    uint32_t sound_tick=atomic_load(&sound->process->callbacks->elapsed_ticks);unsigned sound_frames=0;
    for(unsigned wait=0;wait<5000;wait++){
     int mappings=0;
     error=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(error)return error;
     for(unsigned j=0;j<10;j++)if(sound->speech.timers[j].active){
      for(unsigned i=0;i<2;i++)if(f->game.players->owned_humans[i]&&
       sound->speech.timers[j].entity==f->game.players->owned_humans[i]->player.speech_entity)mappings=1;
     }
     /* Only a real Player position loan requires this Player to stay live.
      * Static position copies and other owners are independent. 110350 in
      * the imminent Player destructor resets that Player's subject monitors;
      * keep their backing until that actual reset, without waiting here for
      * a persistent loop to complete naturally. */
     for(unsigned j=0;j<64;j++){
      const struct ssx3_sound_bank_monitor *m=&sound->inherited.monitors[j];
      if(!m->mode||!m->attachment_owner)continue;
      for(unsigned i=0;i<2;i++)if(f->game.players->owned_humans[i]){
       struct ssx3_player *p=&f->game.players->owned_humans[i]->player;
       if(p->speech_entity&&m->attachment_owner==&p->speech_entity->owner&&
          !(m->subject.kind==SSX3_SOUND_SUBJECT_PLAYER&&m->subject.value.player==p))mappings=1;
      }
     }
     {int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(unlock)return unlock;}
     error=atomic_load(&sound->process->device.tick.error);
     if(error){fprintf(stderr,"PLAYER_SOUND_FRAME device_tick_error=%d completed_frames=%u\n",error,sound_frames);return error;}
     if(!mappings)break;
     if(!ssx3_native_file_pump_actor(sound->files,&native))return native?native:EIO;
     ssx3_process_callbacks_dispatch(sound->process->callbacks,0);
     error=atomic_load(&sound->process->callbacks->error);if(error)return error;
     uint32_t now=atomic_load(&sound->process->callbacks->elapsed_ticks);
     if(now!=sound_tick){sound_tick=now;error=ssx3_native_sound_context_update_initial(sound);if(error){
      unsigned j=sound->inherited.monitor_update_cursor;
      struct ssx3_sound_bank_monitor *m=j<64?&sound->inherited.monitors[j]:NULL;
      struct ssx3_native_game_process_context *source=ssx3_native_game_process_current();
      fprintf(stderr,"PLAYER_SOUND_FRAME phase=%u monitor=%u mode=%d viewport=%d views=%u slots=%u game=%d game_constructed=%d manager=%d manager_constructed=%d player0=%d physics0=%d error=%d\n",
       sound->source_update_phase,j,m?m->mode:-1,m?m->viewport:-1,f->game.views?f->game.views->camera_count:0,
       source?source->state_slots_initialized:0,source&&source->gameplay!=NULL,
       source&&source->gameplay?source->gameplay->constructed:0,
       f->game.players!=NULL,f->game.players?f->game.players->constructed:0,
       f->game.players&&f->game.players->players[0]!=NULL,
       f->game.players&&f->game.players->players[0]?f->game.players->players[0]->physics.constructed:0,error);return error;}++sound_frames;}
     if(wait==4999){
      error=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(error)return error;
      fprintf(stderr,"PLAYER_SOUND_GROUP_FRAME source_frames=%u audio_ticks=%u device_error=%d\n",sound_frames,sound->inherited.clock.actor->time,atomic_load(&sound->process->device.tick.error));
      for(unsigned j=0;j<64;j++){const struct ssx3_sound_bank_monitor *m=&sound->inherited.monitors[j];
       if(m->mode&&m->attachment){
        fprintf(stderr,"PLAYER_SOUND_FRAME retained monitor=%u mode=%d handle=%d close=%u viewport=%d bank=%d instrument=%d dynamic=%d subject=%d\n",j,m->mode,m->handle,m->close_on_end,m->viewport,m->bank_slot,m->instrument,m->attachment_owner!=NULL,m->subject.kind);
        struct ssx3_audio_voice_pool *pool=sound->process->device.tick.pool;
        if(m->mode==1&&m->handle>=0&&pool){
         size_t root=(uint32_t)m->handle&255u;
         if(root<pool->count){
          struct ssx3_audio_channel_slot *initial=&pool->slots[root];
          uint8_t tag=initial->event_tag;
          for(size_t k=0;k<pool->count;k++){
           struct ssx3_audio_channel_slot *slot=&pool->slots[k];
           if(k!=root&&(!tag||slot->event_tag!=tag))continue;
           struct ssx3_audio_voice_group *g=slot->group;
           fprintf(stderr,"PLAYER_SOUND_GROUP monitor=%u slot=%zu state=%u tag=%u last=%u kind=%d handle=%u stopped=%u pitch=%u factor=%u base=%u family=%u count=%u\n",j,k,slot->state,slot->event_tag,slot->event_last,slot->kind,g?g->handle:0,g?g->stopped:0,g?g->final_pitch:0,g?g->source_factor:0,g?g->base_pitch:0,g?g->hardware_family:0,g?g->count:0);
           if(g)for(unsigned c=0;c<g->count&&c<2;c++)fprintf(stderr,"PLAYER_SOUND_CHANNEL monitor=%u slot=%zu channel=%u active=%u paused=%u frequency=%u step=%u position=%u remaining_bytes=%zu pending_samples=%u\n",j,k,c,g->component[c].active,g->rate[c].paused,g->rate[c].frequency,g->rate[c].step,g->rate[c].source_position,g->voice.channel[c].remaining,g->voice.channel[c].pending_count);
          }
         }
        }
       }
      }
      {int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(unlock)return unlock;}
      return ETIMEDOUT;
     }
     struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);
    }
    fprintf(stderr,"PLAYER_SOUND_FRAME complete_source_frames=%u actual_views=%d natural_mapping_non_subject_monitor_retirement=1\n",sound_frames,listener_count);
material35_retire:
    f->stage="dynamic Sound listener view retirement";
    error=ssx3_native_gameplay_close_views(&f->game);if(error)return error;
    error=ssx3_native_gameplay_close_effect_settings(&f->game);if(error)return error;
    /* Complete real Player retirement while Sound and its audio actor remain
     * alive. EBUSY retains the actual reverse loans; only the normal audio
     * producer and file/callback pumps may release them. */
    f->stage="dynamic Human and Sound loan retirement";
    for(unsigned wait=0;wait<5000;wait++){
     /* 1115D0 consumes actual queued handles against the live Sound clock;
      * its liveness checks retire naturally completed monitor backing. */
     error=ssx3_sound_player_queue_update(sound);if(error)return error;
     /* An expired queue entry may have dropped a still-live handle. Query
      * each actual retained Player monitor by its own handle through FF260;
      * FE8F0 consumes it only once its real backend is no longer live. */
     error=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(error)return error;
     for(unsigned j=0;j<64&&!error;j++){
      struct ssx3_sound_bank_monitor *monitor=&sound->inherited.monitors[j];int matches=0;
      for(unsigned i=0;i<2;i++)if(f->game.players->owned_humans[i]){
       struct ssx3_native_speech_entity *entity=f->game.players->owned_humans[i]->player.speech_entity;
       if(entity&&monitor->attachment_owner==&entity->owner)matches=1;
      }
      if(matches&&monitor->mode>=1&&monitor->mode<=3){
       struct ssx3_sound_bank_monitor *actual=NULL;
       error=ssx3_sound_inherited_find_monitor(&sound->inherited,monitor->mode,monitor->handle,&actual);
      }
     }
     {int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(!error)error=unlock;}
     if(error)return error;
     if(getenv("SSX3_NATIVE_TEST_HUD47_RIVAL")&&f->game.players->computer_count){error=ssx3_player_manager_retire_computers_for_phase(f->game.players,0);if(error&&error!=EBUSY)return error;}
     if(f->game.players->owned_humans[1]){error=ssx3_player_manager_retire_human(f->game.players,1);if(error&&error!=EBUSY)return error;}
     if(player_fixture_human(f)){error=player_fixture_close_human(f);if(error&&error!=EBUSY)return error;}
     if(!f->game.players->owned_humans[1]&&!player_fixture_human(f)&&!f->game.players->computer_count&&!f->game.players->computer_actor_count&&!f->game.players->phase_construct.kind&&!f->game.players->phase_rebuild_stage&&!f->game.players->phase_append_stage&&!f->game.players->phase_retire_kind)break;
     if(wait==4999){
      int lock_error=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);
      if(lock_error)return lock_error;
      for(unsigned i=0;i<2;i++)if(f->game.players->owned_humans[i]){
       struct ssx3_player *p=&f->game.players->owned_humans[i]->player;size_t loans=0;
       if(p->speech_entity)ssx3_speech_player_entity_outstanding(p->speech_entity,&loans);
       fprintf(stderr,"PLAYER_DYNAMIC_RETIRE human=%u loans=%zu input=%d physics=%d resources=%d camera=%u\n",
        i,loans,p->input!=NULL,p->physics.constructed,p->resources_started,p->camera_borrowers);
       for(unsigned j=0;j<10;j++){const struct ssx3_sound_speech_mapping *mapping=&sound->speech.timers[j];
        if(mapping->active&&mapping->entity==p->speech_entity)
         fprintf(stderr,"PLAYER_DYNAMIC_RETIRE mapping=%u voice=%d event=%x remaining=%d\n",j,mapping->voice,mapping->event,mapping->remaining);
       }
       for(unsigned j=0;j<64;j++){struct ssx3_sound_bank_monitor *m=&sound->inherited.monitors[j];
        if(p->speech_entity&&m->attachment_owner==&p->speech_entity->owner)
         fprintf(stderr,"PLAYER_DYNAMIC_RETIRE monitor=%u mode=%d handle=%d close=%u notification=%u subject=%d\n",
          j,m->mode,m->handle,m->close_on_end,m->notification_state,m->subject.kind);
       }
      }
      int unlock_error=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);
      return unlock_error?unlock_error:EBUSY;
     }
     if(!ssx3_native_file_pump_actor(sound->files,&native))return native?native:EIO;
     ssx3_process_callbacks_dispatch(sound->process->callbacks,0);
     error=atomic_load(&sound->process->callbacks->error);if(error)return error;
     struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);
    }
    f->stage="dynamic input loan retirement";
    if(actions->player_borrowers)return EBUSY;
    if(f->restore_second_controller){
     if(!ssx3_game_services_character_controller(sound->process->services,1,f->final_second_controller_port,&native))return native?native:EIO;
     f->restore_second_controller=0;
     fprintf(stderr,"HUD47_INPUT_ASSIGNMENT_RETIRE_PASS both_Humans_and_action_loans_retired prior_player1_identity_restored=%d\n",f->final_second_controller_port);
    }
    if(!ssx3_game_services_character_controller(sound->process->services,0,f->final_controller_port,&native))return native?native:EIO;
    f->restore_controller=0;
    error=hud47_restore_mode(f,sound->process->services);if(error)return error;
    f->stage="dynamic manager initialization retirement";
    error=ssx3_player_manager_close_initialization(f->game.players,sound->files);if(error)return error;
    f->stage="dynamic Player World retirement";
    error=ssx3_native_gameplay_close_player_world(&f->game);if(error)return error;
    free(f->original_track);f->original_track=NULL;f->original_track_size=0;
    f->stage="dynamic object pool retirement";
    error=ssx3_native_gameplay_close_dynamic_objects(&f->game);if(error)return error;
    f->stage="dynamic Script marker group retirement";
    error=player_fixture_retire_markers(f);if(error)return error;
    f->stage="dynamic course trigger World loan retirement";
    {struct ssx3_player_course_trigger *trigger=&process->player.course_triggers;
     if((getenv("SSX3_NATIVE_TEST_AUDIO46_CUE104")||row44_scope)&&trigger->world==&f->world){size_t records=trigger->record_count;
      error=ssx3_player_course_trigger_unload(trigger);if(error)return error;
      fprintf(stderr,"AUDIO46_WORLD_TRIGGER_UNLOAD records=%zu real_6BF20_world_loan_retired\n",records);
     }
    }
    f->stage="dynamic World retirement";
    /* 1A28B0 may have submitted the real STRM file-close request. Only
     * resume only its concrete pending or just-completed stream operation. */
    {double deadline=active_draw_time()+30.0;
     for(;;){error=ssx3_gameplay_world_close(&f->world);if(error!=EAGAIN&&error!=EBUSY)break;
      struct ssx3_grid_world *world=&f->world.parent.grid.world;
      struct ssx3_native_strm *stream=world->stream;
      if(!stream||world->stream_request||world->shared||world->close_group<world->group_count||
         world->close_category<world->category_count){struct ssx3_gameplay_world *w=&f->world;
       fprintf(stderr,"AUDIO46_WORLD_CLOSE_RETAINED error=%d closing=%u cc370=%d borrowers=%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u map=%u spatial=%zu,%zu grid=%d close=%zu/%zu,%zu/%zu shared=%d stream=%d request=%d cleanup=%d retiring=%d query=%zu property=%zu actor=%d trigger_world=%d trigger_records=%zu\n",
        error,w->closing,w->cc370_owner!=NULL,w->tail_effect_borrowers,w->effect_groups_borrowers,w->actor_registry_borrowers,w->player_borrowers,w->avalanche_borrowers,w->contact_cache_borrowers,w->view_borrowers,w->effect_setting_borrowers,w->course_trigger_borrowers,w->sky_borrowers,w->course_borrowers,w->maps.script_borrowers,w->spatial.query_owners,w->spatial.world_owners,world->world!=NULL,world->close_group,world->group_count,world->close_category,world->category_count,world->shared!=NULL,stream!=NULL,world->stream_request!=NULL,world->cleanup_uses!=NULL,world->retiring_object!=NULL,world->retiring_object?world->retiring_object->query_readers:0,world->retiring_object?world->retiring_object->property_readers:0,world->retiring_object&&world->retiring_object->actor!=NULL,process->player.course_triggers.world==w,process->player.course_triggers.record_count);
       return error; }
      int lock=pthread_mutex_lock(&stream->lock);if(lock)return lock;
      int stopping=stream->stopping,native=stream->native_error;
      int pending=stream->active||stream->launchers||stream->callbacks;
      int closed=stream->file==NULL;
      int unlock=pthread_mutex_unlock(&stream->lock);if(unlock)return unlock;
      if(native)return native;
      if(!stopping||(error==EBUSY?!pending:(!pending&&!closed)))return error;
      if(active_draw_time()>deadline)return ETIMEDOUT;
      error=active_draw_pump(f);if(error)return error;
     }
     if(error)return error;f->game.world=NULL;
    }
    f->stage="dynamic GameModule property cache retirement";
    if(!f->shared_fixture.f||!f->shared_fixture.property_owned){error=ssx3_native_gameplay_close_property_caches(&f->game);if(error)return error;}
    if(f->shared_fixture.f){error=shared_fixture_finish(&f->shared_fixture);if(error)return error;}
    if(f->world_provider){struct ssx3_native_file_request unmount={.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={f->world_provider}};
     error=group_file_job(sound->files,&unmount);if(error||unmount.input.unmount.provider)return error?error:EBUSY;f->world_provider=NULL;}
    f->stage="dynamic manager and trigger retirement";
    error=ssx3_native_gameplay_close_players(&f->game);if(error)return error;
    error=ssx3_native_gameplay_close_course_triggers(&f->game);if(error)return error;
    if(f->opened_effect_buckets){error=ssx3_game_effect_buckets_close(&process->effect_buckets);if(error)return error;f->opened_effect_buckets=0;}
    error=ssx3_native_gameplay_close_replay(&f->game);if(error)return error;
    f->stage="dynamic real DebugFont and MenuSys texture retirement";
    error=ssx3_native_gameplay_close_debug_font(&f->game);if(error)return error;
    error=ssx3_native_gameplay_close_menu_texture(&f->game);if(error)return error;
    if(!focused_component_scope)fprintf(stderr,"CC990_MENU_PASS real_GameViewMan_DebugFont_MenuSys_controller_menu_xsh_source_name retirement_no_full_menu_frame_or_module_reentry\n");
    f->stage="dynamic real GameModule FX retirement";
    error=ssx3_gameplay_cc990_roster_retire_effects(&f->extracted_fx);if(error)return error;
    f->stage="dynamic GameModule Script channel retirement";
    error=ssx3_native_gameplay_close_script_channels(&f->game);if(error)return error;
    f->stage="dynamic GameModule retirement";
    error=ssx3_native_gameplay_owner_close(&f->game);if(error)return error;
    if(hud47_scope)f->hud47_completed=1;else if(audio46_scope)f->audio46_completed=1;else if(camera33_scope)f->camera33_completed=1;else if(camera32_scope)f->camera32_completed=1;else if(class37_scope)f->class37_completed=1;else if(manager28_scope)f->manager28_completed=1;else if(effects27_scope)f->effects27_completed=1;else if(spark26_scope)f->spark26_completed=1;else if(trail25_scope)f->trail25_completed=1;else if(fence36_scope)f->fence36_completed=1;else if(material35_scope)f->material35_completed=1;else f->dynamic_completed=1;
    return 0;
   }
   /* Actual constructions reuse the same parent owners, registry and Replay
   * input slots. No gameplay load-state, returned pointer or count is forged. */
   if(!audio46_lifetime_scope){
   f->stage="Human constructor";error=ssx3_player_human_create(&f->human,&f->inputs);if(error)return error;
   if(ssx3_player_update_speed_limit(&f->human->player)!=ENODATA)return EIO;
  if(!f->human->replay_input||f->human->player.physics.mode!=6||f->human->player.physics.submode!=14||
     f->human->player.physics.effects.construction_stage!=11||f->human->player.view_icon_class!=1)return EIO;
    if(ssx3_native_gameplay_close_players(&f->game)!=EBUSY||ssx3_native_gameplay_close_replay(&f->game)!=EBUSY||
       ssx3_native_gameplay_close_player_world(&f->game)!=EBUSY||
      ssx3_gameplay_world_close(&f->world)!=EBUSY||f->world.closing)return EIO;
   f->stage="Human load0 through7";error=player_fixture_load(f,banks,&f->reset);if(error)return error;
   if(f->human->player.load_error||f->human->player.reset.failure||f->human->player.physics.submode!=6)return EIO;
   f->stage="Human actual input binding and manager adoption";
   if(!actions||!actions->attached)return ENODATA;
   int32_t old_port;
   if(!ssx3_game_services_active_controller(sound->process->services,0,&old_port,&native))return native?native:EIO;
   if(!ssx3_game_services_character_controller(sound->process->services,0,0,&native))return native?native:EIO;
   error=ssx3_player_human_bind_input(f->human,actions);if(error)return error;
   struct ssx3_player_human *alias=f->human;
   if(!alias->player.input||!alias->player.input->controls||!alias->player.input->actions||
      ssx3_native_game_actions_close(actions))return EIO;
   int blocked=0;if(ssx3_native_process_input_source_controls_close(actions->input,&blocked)||blocked!=EBUSY)return EIO;
   error=ssx3_player_manager_adopt_human(f->game.players,&f->human);if(error)return error;
    if(f->human||f->game.players->human_count!=1||f->game.players->player_count!=1||
      f->game.players->players[0]!=&alias->player||f->game.players->humans[0]!=&alias->player||
       ssx3_player_human_close(&alias)!=EBUSY)return EIO;
     error=player_fixture_replay_input(f);if(error)return error;
     error=player_fixture_start_input(f,banks,actions);if(error)return error;
   error=player_fixture_open_views(f,actions,1);if(error)return error;
   error=player_fixture_camera_reset(f);if(error)return error;
   error=player_fixture_manual_frames(f,banks);if(error)return error;
   error=player_fixture_chase_frames(f,banks);if(error)return error;
   error=player_fixture_weighted_frames(f,banks);if(error)return error;
   error=player_fixture_chase_classes(f,banks);if(error)return error;
   error=player_fixture_reset_routes(f,alias);if(error)return error;
   /* The real 52EC0 producer initializes the kind-13 words consumed by
    * authored pulse7. The same produced career thresholds are used below. */
   const char *career_inputs=ssx3_test_path("SSX3_NATIVE_TEST_BAM40_DIR");
   int qualify_speech7=score_scope&&career_inputs&&*career_inputs;
   if(qualify_speech7){
    f->stage="career threshold initialization before authored Script";int award_present=0;
    error=ssx3_game_services_kind_access(sound->process->services,13,&award_present);if(error)return error;
    if(!award_present)return ENODATA;
    error=ssx3_rider_award_career_initialize(process,sound->process->services);if(error)return error;
   }
   f->stage="authored Script enter/update/leave and reentry";
   error=player_fixture_authored_scope(f,alias,priority,banks,qualify_speech7);if(error)return error;
   f->stage="manager-owned Human active-Script retirement";
   if(ssx3_player_manager_retire_human(f->game.players,0)!=EBUSY||!f->script_task->scopes[2].values.observer)return EIO;
   error=ssx3_native_gameplay_close_view_effects(&f->game);if(error)return error;
   error=ssx3_native_gameplay_close_views(&f->game);if(error)return error;
   error=ssx3_native_gameplay_close_effect_settings(&f->game);if(error)return error;
   error=ssx3_player_manager_retire_human(f->game.players,0);if(error)return error;
   error=player_fixture_script_retire(f);if(error)return error;
   if(f->game.players->owned_humans[0]||f->game.players->humans[0]||f->game.players->players[0]||
      f->game.players->human_count||f->game.players->player_count||actions->player_borrowers)return EIO;
   if(!ssx3_game_services_character_controller(sound->process->services,0,old_port,&native))return native?native:EIO;
    puts("PLAYER_ADOPTION_PASS live_controller_action_map control_owner_retirement_refusal loaded_Human_transfer real_manager_views alias_close_refusal resumable_retirement no_full_139C0_or_Replay_timeline");
   puts("PLAYER_SCRIPT_PASS actual_00000000_ISB_AFL task_observer_target_Human0 enter_animation_event_five_updates leave_reset reentry active_scope_destructor_leave retained_program_animation_retirement_refusal_cleanup");
   puts("PLAYER_GAME_VIEW_PASS real_GameViewMan_outer_identity three_controller_lists Manual_Editor_borrowed_nodes default3_owned_node two_kind1_Script_objects input_loans_without_rebinding unsupported_factory_partial_cleanup Player_reset_camera_then_TransitionMan1 other_view_mode2_preserved retirement_reuse constructor_reset_retirement_scope no_active_Script_camera_execution");
   if(f->game.player_borrowers||f->world.player_borrowers||f->game.replay->player_borrowers)return EIO;
   f->stage="Human load/reset failure and retirement";
   error=ssx3_player_human_create(&f->human,&f->inputs);if(error)return error;
   struct ssx3_player_reset_services missing=f->reset;missing.track=NULL;
   error=player_fixture_load(f,banks,&missing);
   if(error!=ENODATA||f->human->player.load_state!=7||f->human->player.load_error!=ENODATA||
      f->human->player.reset.failure!=ENODATA)return EIO;
   struct ssx3_game_random random_before=process->gameplay_random;
   struct ssx3_player_reset_state failed_reset=f->human->player.reset;
   int failed_ready=1;error=ssx3_player_human_load(f->human,sound->files,&f->reset,&failed_ready);
   if(error!=ENODATA||failed_ready||memcmp(&random_before,&process->gameplay_random,sizeof random_before)||
      memcmp(&failed_reset,&f->human->player.reset,sizeof failed_reset))return EIO;
   error=ssx3_player_human_close(&f->human);if(error||f->human)return error?error:EIO;
   }
  f->stage="Human reuse";error=ssx3_player_human_create(&f->human,&f->inputs);if(error)return error;
  struct ssx3_game_view_target target={0};error=ssx3_game_view_target_bind(&target,&f->human->player);if(error)return error;
  if(ssx3_player_human_close(&f->human)!=EBUSY||!f->human->player.physics.constructed)return EIO;
  error=ssx3_game_view_target_close(&target);if(error)return error;
  /* Explicit selection input to the actual load0..6 service, not readiness. */
  f->human->player.selection_index=0;
  f->stage="Human scene and authored Rider";
   error=ssx3_test_player_scene_owner(&f->human->player,sound->process->services,sound->files,banks,mode,priority);
   if(error)return error;
   f->human->player.local_human_index=0;
   error=ssx3_player_prepare_focus(&f->human->player,f->game.players->focus);if(error)return error;
   error=ssx3_player_prepare_metrics(&f->human->player);if(error)return error;
   f->stage="state6 adoption and actual264E0 reset";
   int ready=0;error=ssx3_player_human_load(f->human,sound->files,&f->reset,&ready);if(error)return error;
   struct ssx3_player *p=&f->human->player;
   if(!ready||p->load_state!=7||p->reset.failure||p->physics.mode!=3||p->physics.submode!=6||
      !p->track.course_path||!p->track.other_path||!p->motion.rider||!p->motion.rider->configured||
      p->contact_elapsed_4d0!=-1.0f||p->contact_start_tick_4d4!=ssx3_player_manager_tick(f->game.players)||
      p->physics.effects.board_wake.tracks!=5)return EIO;
   if(!ssx3_menu_particles_resolve_bones(p->attached_effects.collection))return EIO;
   if(audio46_lifetime_scope)puts("AUDIO46_FIRST_HUMAN_LOAD actual_scene_reset_Physics_Rider_owners");
   else puts("PLAYER_LOAD_RESET_PASS real_BAM_AIPaths Human_load0_through7 state6_scene_adoption Rider_pose_collision state7_264E0_normal_route Physics6 effects_Focus_course_dirty missing_track_failure_latched_no_replay cleanup_reuse no_gameplay_readiness");
   f->stage="reused loaded-Human adoption and actual camera-owner reconstruction";
   if(!ssx3_game_services_active_controller(sound->process->services,0,&f->final_controller_port,&native))return native?native:EIO;
   if(!ssx3_game_services_character_controller(sound->process->services,0,0,&native))return native?native:EIO;
   f->restore_controller=1;
   error=ssx3_player_human_bind_input(f->human,actions);if(error)return error;
   struct ssx3_player_human *speech_human=f->human;
   error=ssx3_player_manager_adopt_human(f->game.players,&f->human);if(error)return error;
    error=player_fixture_open_views(f,actions,0);if(error)return error;
    if(audio46_lifetime_scope){
     f->stage="audio46 first Sound real WORLD/MAIN bank";int loaded=0;
     error=ssx3_native_sound_context_world_main(sound,&loaded);if(error)return error;
     if(!loaded)return ENODATA;
    }
    if(audio46_lifetime_scope&&getenv("SSX3_NATIVE_TEST_AUDIO46_GATES")){
     f->stage="audio46 constructed hardware PCM16";error=ssx3_test_audio46_pcm16(sound);if(error)return error;
    }
    f->stage="authored Rider Sound with genuine loaded-Human and GameView owners";
    error=ssx3_test_player_sound_ready(&speech_human->player,&f->animation,&f->reset);if(error)return error;
    if(getenv("SSX3_NATIVE_TEST_AUDIO46_LIFETIME")&&!score_scope){
     f->stage="audio46 first Sound actual cue";
     error=audio46_first_lifetime_cue(sound,&speech_human->player);if(error)return error;
    }
    if(!score_scope&&!audio46_lifetime_scope){
     error=player_fixture_jump_sound(f,&speech_human->player);if(error)return error;
     error=player_fixture_jump_scoring(f,&speech_human->player);if(error)return error;
     error=player_fixture_ground_handoffs(f,&speech_human->player);if(error)return error;
    }
    const char *route_inputs=ssx3_test_path("SSX3_NATIVE_TEST_BAM40_DIR");
    if(route_inputs&&*route_inputs&&!score_scope&&!audio46_lifetime_scope){
     f->stage="baseline BAM40 Player route";
     error=player_bam40_probe(&f->world,&f->world.parent.grid.descriptor,&speech_human->player,&f->reset,route_inputs,0);if(error)return error;
    }
    if(route_inputs&&*route_inputs&&score_scope){
     /* The CD06F HUD context and CB080 request are real component operations;
      * no Source state word, animation event or manager tick is assigned. */
     f->stage="actual gameplay HUD activation";struct ssx3_game_configuration *hud_config=NULL;
     if(!ssx3_game_services_configuration(sound->process->services,&hud_config,&native))return native?native:EIO;
     error=ssx3_gameplay_hud_ui_open(&f->gameplay_hud,&f->game,hud_config);if(error)return error;
     /* Consume the thresholds produced by the actual 52EC0 operation
      * before authored Script; its enclosing game-state callers stay open. */
     struct ssx3_character_process *award_characters=NULL;
     if(!ssx3_game_services_characters(sound->process->services,&award_characters,&native))return native?native:EIO;
     int32_t award_profile=-1,award_selection=speech_human->player.selection_index;
     if(award_selection<0||award_selection>=19||!ssx3_character_selected_category(award_characters,(unsigned)award_selection,&award_profile))return ENODATA;
     uint32_t award_mapped=award_characters->active_selections[award_selection];if(award_mapped>=6)return ERANGE;
     int32_t award_character=award_characters->selections[award_mapped].character;
     uint32_t before_progress=0;error=ssx3_rider_award_progress_get(award_characters,award_profile,award_character,&before_progress);if(error)return error;
     uint32_t threshold=process->rider_award_next_threshold;
     if(award_profile!=0||threshold<=before_progress||threshold-before_progress>INT32_MAX)return ENODATA;
     f->stage="actual gameplay state 4 request";error=ssx3_gameplay_state_request_four(&f->game,0);if(error)return error;
     /* The amount is the explicit 33E40 component input; its boundary is
      * computed by the real 52EC0/profile producer above. */
     f->stage="career threshold award";
     error=ssx3_player_award_special(&speech_human->player,0,(int32_t)(threshold-before_progress));if(error)return error;
     uint32_t after_progress=0;error=ssx3_rider_award_progress_get(award_characters,award_profile,award_character,&after_progress);if(error)return error;
     if(after_progress!=threshold||process->rider_award_next_threshold==threshold)return EIO;
     fprintf(stderr,"PLAYER_CAREER_THRESHOLD before=%u reached=%u next=%u\n",before_progress,threshold,process->rider_award_next_threshold);
     f->stage="actual BAM40 Player ground probe and World loan retirement";
     error=player_bam40_probe(&f->world,&f->world.parent.grid.descriptor,&speech_human->player,&f->reset,route_inputs,1);if(error)return error;
     error=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(error)return error;
     if(f->game.ui||process->hud.course.instances||f->game.state_service.initialized)return EIO;
     f->stage="actual gameplay HUD reuse";
     error=ssx3_gameplay_hud_ui_open(&f->gameplay_hud,&f->game,hud_config);if(error)return error;
     error=ssx3_gameplay_state_request_four(&f->game,0);if(error)return error;
     error=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(error)return error;
     if(f->game.ui||process->hud.course.instances||f->game.state_service.initialized)return EIO;
     fprintf(stderr,"PLAYER_SCORE_HUD_REUSE close_reopen_state4_close=1\n");
    }
    if(score_scope){
     /* The surrounding real input session is about to retire. Join the
      * actual view/controller borrowers and begin the Human destructor while
      * that session remains alive; any Sound-held loan remains owned. */
     f->stage="scoring input and view retirement";
     error=ssx3_native_gameplay_close_view_effects(&f->game);if(error)return error;
     error=ssx3_native_gameplay_close_views(&f->game);if(error)return error;
     error=ssx3_native_gameplay_close_effect_settings(&f->game);if(error)return error;
     error=player_fixture_close_human(f);if(error&&error!=EBUSY)return error;
     if(actions->player_borrowers)return EBUSY;
     if(!ssx3_game_services_character_controller(sound->process->services,0,f->final_controller_port,&native))return native?native:EIO;
     f->restore_controller=0;f->score_completed=1;return 0;
    }
   if(!audio46_lifetime_scope){
    error=player_fixture_loops(f,&speech_human->player);if(error)return error;
    error=player_fixture_grunts(f,&speech_human->player,banks);if(error)return error;
    error=player_fixture_reactions_sound(f,&speech_human->player);if(error)return error;
  /* A real incomplete scope enter (missing owning task) must unwind through
   * the actual Player module on close. This is a failure fixture, not an
   * authored command accepted or a fabricated Script completion. */
  error=player_fixture_lean_warning(f,&speech_human->player);if(error)return error;
  error=player_fixture_mode_results(f,&speech_human->player);if(error)return error;
  error=player_fixture_two_humans(f,actions,banks,0);if(error)return error;
  f->stage="partial scope attachment";
  struct ssx3_player_script_lifecycle_inputs lifecycle={0};struct ssx3_player_script_motion_inputs motion={0};
   error=ssx3_player_human_bind_script(speech_human,&lifecycle,&motion);if(error)return error;
  if(!ssx3_native_script_arena_open(&f->arena,&native))return native?native:EIO;
  if(!ssx3_native_script_scope_open_program(&f->scope,&f->arena,&f->command,0,&native))return native?native:EIO;
  struct ssx3_native_script_handler *handler=ssx3_player_human_script_handler(speech_human);
   if(!handler||handler->registry_slot>=30||f->script_owner->observers.entries[handler->registry_slot].handler!=handler||
      ssx3_native_script_observer_attach(&f->script_owner->observers,handler,&f->scope,0,&native)||native!=EINVAL||
      f->scope.observer!=handler||handler->scope!=&f->scope)return EIO;
   /* The outer Sound test outlives this real input session. Its own context
    * borrow is distinct from Human's forward loan and Sound's position loan. */
   }
   error=ssx3_native_sound_context_acquire_player(sound);if(error)return error;f->sound_loan=1;
   if(!audio46_lifetime_scope){
    f->stage="voice and mapping";error=ssx3_test_group_speech_loan(sound,speech_human,speech_human->player.speech_entity);if(error)return error;
   }
   const char *gate_carrier=getenv("SSX3_NATIVE_TEST_AUDIO46_GATE_CARRIER");
   if(getenv("SSX3_NATIVE_TEST_AUDIO46_GATES")&&getenv("SSX3_NATIVE_TEST_AUDIO46_LIFETIME")&&!score_scope&&gate_carrier&&!strcmp(gate_carrier,"music")){
    f->stage="audio46 music post-voice failure";error=audio46_music_postvoice_failure(f,&speech_human->player);if(error)return error;
   }
   f->stage="last camera/input use before the surrounding input session retires";
   error=ssx3_native_gameplay_close_view_effects(&f->game);if(error)return error;
   error=ssx3_native_gameplay_close_views(&f->game);if(error)return error;
   error=ssx3_native_gameplay_close_effect_settings(&f->game);if(error)return error;
   if(getenv("SSX3_NATIVE_TEST_AUDIO46_LIFETIME")&&!score_scope){
    if(getenv("SSX3_NATIVE_TEST_AUDIO46_NATIVE_FAILURE")){
     f->stage="audio46 real callback shared-context refusal";
     const char *carrier=getenv("SSX3_NATIVE_TEST_AUDIO46_GATE_CARRIER");
     if(getenv("SSX3_NATIVE_TEST_AUDIO46_GATES")&&carrier&&!strcmp(carrier,"delayed"))error=audio46_delayed_postvoice_failure(sound,&speech_human->player);
     else if(getenv("SSX3_NATIVE_TEST_AUDIO46_GATES")&&carrier&&!strcmp(carrier,"music"))error=0;
     else error=audio46_real_callback_failure(sound,&speech_human->player);if(error)return error;
    }else{
     f->stage="audio46 real queued cue before Human retirement";
     error=audio46_queue_for_stop(sound,&speech_human->player);if(error)return error;
    }
   }
   error=player_fixture_close_human(f);
   if(audio46_lifetime_scope){
    if(error&&error!=EBUSY)return error;
    struct ssx3_player_human *held=player_fixture_human(f);
    if((!error&&held)||(error==EBUSY&&(!held||held!=speech_human||held->player.input||
       held->player.physics.constructed||held->player.resources_started))||actions->player_borrowers)return EIO;
   }else if(error!=EBUSY||player_fixture_human(f)!=speech_human||speech_human->player.input||
      speech_human->player.physics.constructed||speech_human->player.resources_started||
      f->scope.observer||actions->player_borrowers)return EIO;
   if(!ssx3_game_services_character_controller(sound->process->services,0,f->final_controller_port,&native))return native?native:EIO;
   f->restore_controller=0;
   f->checked=1;return 0;
}
