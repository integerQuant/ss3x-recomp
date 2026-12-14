static int player_cc370_probe(struct player_speech_fixture *f,struct ssx3_command_banks *banks,
 struct ssx3_native_game_action_owner *actions)
{
 struct ssx3_native_game_process_context *process=f->game.process;
 struct ssx3_game_services_owner *services=process->frontend->services;
 const uint32_t counts[3]={0,2,53},sizes[3]={0x4000,0x8000,0x20000};
 struct ssx3_game_mode_selection *selection=&process->game_mode.selection;
 int32_t saved=selection->course,saved_session=selection->session,saved_category=selection->category,saved_event=selection->event;
 int32_t saved_base=selection->base,saved_variant=selection->variant,ports[2]={0,0};
 int e=0,native=0,changed=0,mode_changed=0,ports_saved=0,selected=0;
 /* The earlier extracted component has already retired its real Players
  * and World, but its process singleton is still loaded. Perform CC705's
  * actual retirement before entering a fresh CC370 lifetime. */
 e=ssx3_ai_paths_close(&process->ai_paths);
 if(e){fprintf(stderr,"CC370_FAILURE error=%d stage=previous-track-retirement manager=%d borrowers=%u replacing=%u\n",e,process->ai_paths.manager!=NULL,process->ai_paths.world_borrowers,process->ai_paths.replacing);return e;}
 if(!process->game_mode.event_selected){fprintf(stderr,"CC370_FAILURE error=%d stage=normal-map-selection\n",ENOTSUP);return ENOTSUP;}
 const struct ssx3_frontend_map_event *trick_event=NULL;
 if(getenv("SSX3_NATIVE_TEST_HUD47_TRICK_OBSERVE")||getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10")){
  if(getenv("SSX3_NATIVE_TEST_HUD47_MAP_PRODUCTION")||getenv("SSX3_NATIVE_TEST_HUD47_GROUP_REJECT"))return EINVAL;
  trick_event=&process->game_mode.map_catalog.second[2];
  if(trick_event->id!=11||trick_event->mode!=3||trick_event->argument!=2||
     strcmp(process->game_mode.map_catalog.course_section[trick_event->id],"BHP1"))return ENODATA;
 }
 if(!ssx3_game_services_mode_course(services,trick_event?trick_event->id:0,&native))return native?native:EIO;changed=1;
 /* Mode and controller producers run before CC370, so World and roster
  * consume one live selection for the entire original caller sequence. */
 int map_fixture=getenv("SSX3_NATIVE_TEST_HUD47_MAP_PRODUCTION")!=NULL;
 int two_human_fixture=!map_fixture&&getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME")!=NULL;
 if(two_human_fixture&&!getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10"))fprintf(stderr,"HUD47_PRODUCTION_MODE_SETUP prior_session=%d prior_category=%d prior_variant=%d prepared=%u target_session=2 category_enabled=%u\n",selection->session,selection->category,selection->variant,process->game_mode.prepared,selection->title?selection->title->category_enabled[2][3]:0);
 mode_changed=1;
 if(!ssx3_game_services_mode_session(services,getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10")?0:two_human_fixture?2:1,&native)){e=native?native:EIO;goto done;}
 if(!ssx3_game_services_mode_category(services,getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10")?4:trick_event?trick_event->mode:map_fixture?4:3,&selected,&native)||!selected){e=native?native:ENODATA;goto done;}
 if(!ssx3_game_services_mode_event(services,getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10")?12:trick_event?trick_event->argument:map_fixture?12:2,&selected,&native)||!selected){
  e=native?native:ENODATA;
  fprintf(stderr,"CC370_FAILURE error=%d stage=mode-event category=%d event=%d catalog=%d matched=%d\n",
   e,selection->category,selection->event,selection->title->event_category[map_fixture?12:2],selected);goto done;
 }
 if(!process->game_mode.manager){e=ssx3_native_game_process_open_game_modes(process);if(e)goto done;}
 if(!map_fixture){e=ssx3_game_mode_selection_set_variant(selection,0);if(e)goto done;
  if(getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10"))ssx3_game_mode_selection_set_base(selection,1);
  else if(!two_human_fixture)ssx3_game_mode_selection_set_base(selection,2);}
 if(getenv("SSX3_NATIVE_TEST_HUD47_GROUP_REJECT")){
  if(map_fixture){e=EINVAL;goto done;}
  if(!ssx3_game_services_mode_session(services,1,&native)||!ssx3_game_services_mode_category(services,3,&selected,&native)||!selected||
     !ssx3_game_services_mode_event(services,2,&selected,&native)||!selected){e=native?native:ENODATA;goto done;}
  ssx3_game_mode_selection_set_base(selection,2);
 }
 if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)){e=native?native:EIO;goto done;}
 if(trick_event)fprintf(stderr,"HUD47_TRICK_VENUE course=%d category=%d event=%d section=%s descriptor_second2\n",selection->course,selection->category,selection->event,process->game_mode.map_catalog.course_section[selection->course]);
 if(getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10"))fprintf(stderr,"REPLAY41_RESULTS_SETUP session=%d category=%d event=%d humans=%d\n",selection->session,selection->category,selection->event,selection->base);
 unsigned fixture_humans=(unsigned)selection->base;
 if(fixture_humans<1||fixture_humans>2){e=ENOTSUP;goto done;}
 for(unsigned i=0;i<fixture_humans;i++){
  if(!ssx3_game_services_active_controller(services,i,&ports[i],&native)){e=native?native:EIO;goto done;}
  ++ports_saved;if(!ssx3_game_services_character_controller(services,i,(int32_t)i,&native)){e=native?native:EIO;goto done;}
 }
 for(unsigned i=0;i<fixture_humans;i++){
  struct ssx3_player_load_list list={0};struct ssx3_player_asset_paths paths={0};
  e=ssx3_player_load_list_open(&list,f->inputs.characters,i);if(e)goto done;
  e=ssx3_player_asset_paths_prepare(&paths,&list);
  if(!e&&(!list.count||!paths.model_count))e=ENODATA;
  ssx3_player_load_list_close(&list);if(e)goto done;
 }
 if((getenv("SSX3_NATIVE_TEST_LOADER30")||(getenv("SSX3_NATIVE_TEST_LOADER30_FATAL")||getenv("SSX3_NATIVE_TEST_LOADER30_BACKEND_ERROR")||getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME")))){
  e=production_module_constructor_probe(f);goto done;
 }
 if(!getenv("SSX3_NATIVE_TEST_SCRIPT_CHANNEL_FRAME")){
  e=player_prefix_worker_probe(f);
  if(!e)e=player_roster_worker_probe(f,actions);
  if(!e)e=production_module_constructor_probe(f);
 }
 if(!e)e=ssx3_gameplay_loader_begin(&f->loader,&f->game,&f->world,&f->settings,&f->inputs,&f->animation,actions,f->live_priority,counts,sizes);
 if(!e&&ssx3_gameplay_loader_begin(&f->loader,&f->game,&f->world,&f->settings,&f->inputs,&f->animation,actions,f->live_priority,counts,sizes)!=EBUSY)e=EIO;
 if(!e)e=player_equipment_prepare_probe(services,f->inputs.characters,&f->loader);
 if(!e&&(f->loader.prefix.stage!=10||!f->game.player_world||!f->game.debug_font||!f->game.script_channels||
    f->game.world||f->game.process_registry_owned||f->game.stream_pause))e=EIO;
 {int close=player_cc370_close(f);if(!e)e=close;}
 if(!e&&(f->loader.prefix.game||f->game.player_world||f->game.script_channels||f->game.debug_font||process->effect_buckets.opened))e=EIO;
 if(!e)e=ssx3_native_gameplay_owner_close(&f->game);
 if(!e)e=ssx3_native_gameplay_owner_construct(&f->game);
 if(!e)e=ssx3_native_gameplay_owner_publish(&f->game,process);
 if(!e)fprintf(stderr,"CC990_PARTIAL_PREFIX_CANCEL_PASS actual_Script_Nash_DebugFont_equipment_retired fresh_GameModule\n");
 for(unsigned pass=getenv("SSX3_NATIVE_TEST_SCRIPT_CHANNEL_FRAME")?3u:0u;pass<4&&!e;pass++){
  int ready=0,saw_request=0;double deadline=active_draw_time()+180.0;
  e=ssx3_gameplay_loader_begin(&f->loader,&f->game,&f->world,&f->settings,&f->inputs,&f->animation,actions,f->live_priority,counts,sizes);
  if(!e)e=player_equipment_prepare_probe(services,f->inputs.characters,&f->loader);
  if(e){fprintf(stderr,"CC990_PREFIX_FAILURE error=%d stage=%u pass=%u\n",e,f->loader.prefix.stage,pass);break;}
  while(!e&&!ready){
   e=ssx3_gameplay_loader_step(&f->loader,&ready);
   if(f->world.parent.grid.world.stream_request)saw_request=1;
   if(e||(pass==0&&saw_request))break;
   if(f->loader.stage==2)break;
   if(active_draw_time()>deadline){e=ETIMEDOUT;break;}
   if(!ready)e=active_draw_pump(f);
  }
  if(!e&&(!saw_request||(pass>0&&(f->loader.stage!=2||!f->game.course||
    f->game.course->mapping.selection!=0||!f->world.parent.grid.world.stream_pacing->enabled||
    !f->game.fog||!f->game.lens||!f->game.effect_settings||
    !f->world.render->lens_enabled||!f->world.render->renderer->frame_tail_callback))))e=EIO;
  if(!e&&pass>0){
   struct ssx3_native_grid_actor *grid=&f->world.parent.grid;
   int32_t category=f->game.course->mapping.section_by_name[0];
   if(category<0||(size_t)category>=grid->descriptor.section_count)e=ENODATA;
   else{size_t group=grid->descriptor.sections[category].group_index;
    if(group>=grid->descriptor.group_count||grid->scheduler.groups[group].state!=3||
       !grid->world.groups[group].count)e=ENODATA;}
  }
  if(!e&&pass>0){
   /* Consume the installed constructor-default LensFX hook through the real
    * renderer frame. This is no claim of an active gameplay/effect frame. */
   ssx3_native_renderer_frame(f->world.render->renderer,banks);
   if(ssx3_renderer_has_error(f->world.render->renderer))e=f->world.render->renderer->native_error?f->world.render->renderer->native_error:EIO;
  }
  if(!e&&pass>0){
   if(!e&&pass==1&&!ssx3_game_services_character_controller(services,0,-1,&native))e=native?native:EIO;
   int roster_ready=0;
   if(!e)e=ssx3_gameplay_loader_step(&f->loader,&roster_ready);
   if(!e&&(roster_ready||f->loader.stage!=3))e=EIO;
   if(!e)f->reset=f->loader.reset; /* Existing pumps use the live renderer. */
   int observed_cancel=0;double roster_deadline=active_draw_time()+180.0;
   while(!e&&f->loader.stage!=4){
    e=ssx3_gameplay_loader_step(&f->loader,&roster_ready);
    if(pass==1&&e){
     int again=0;int latched=ssx3_gameplay_loader_step(&f->loader,&again);
     if(e!=ERANGE||latched!=ERANGE||again||!f->game.players||!f->game.players->owned_humans[0])e=EIO;
     else {e=0;observed_cancel=1;}break;
    }
    if(!e&&pass==2&&f->game.players&&f->game.players->owned_humans[0]){
     if(roster_ready||f->game.players->owned_humans[0]->player.load_state>=7)e=EIO;
     else observed_cancel=1;break;
    }
    if(!e&&f->loader.stage!=4){if(active_draw_time()>roster_deadline){e=ETIMEDOUT;break;}e=populated_manager_pump(f,banks);}
   }
   if(!e&&pass<3&&!observed_cancel)e=EIO;
   if(!e&&pass==3&&(!f->game.replay||!f->game.replay->recording_initialized||f->game.replay->frames.frame_count!=10||
      !f->game.players||f->game.players->human_count!=2||!ssx3_native_gameplay_course_input_ready(&f->game)||
      f->world.parent.grid.world.track_manager!=f->game.players||process->ai_paths.manager!=f->game.players))e=EIO;
   if(!e&&pass==3){
    int again=0;if(ssx3_gameplay_cc990_roster_step(&f->loader.roster,&again)||!again||
      ssx3_gameplay_cc370_close(&f->loader.prefix.course)!=EBUSY||ssx3_gameplay_cc990_roster_retire_effects(&f->loader.roster)!=EBUSY||
      ssx3_native_gameplay_close_players(&f->game)!=EBUSY||
      ssx3_native_gameplay_close_replay(&f->game)!=EBUSY)e=EIO;
   }
   if(!e&&pass==3){
    {int pending=0;e=ssx3_gameplay_loader_step(&f->loader,&pending);if(!e&&(pending||f->loader.stage!=5))e=EIO;}
    if(!e){float action=0.0f;int32_t texture=-1;
     e=ssx3_native_gameplay_menu_input(&f->game,62,&action);
     if(!e)e=ssx3_native_gameplay_menu_texture(&f->game,&texture);
     if(!e&&(!f->game.views||!f->game.menu||texture<0||
        !ssx3_renderer_texture_selector_present(f->world.render->renderer,texture)||
        !f->world.render->renderer->textures.entry[texture]->source_name||
        strcmp(f->world.render->renderer->textures.entry[texture]->source_name,"menu")||
        ssx3_native_gameplay_open_menu_component(&f->game,&f->script_owner->observers,actions)!=EBUSY||
        ssx3_native_gameplay_close_views(&f->game)!=EBUSY||
        ssx3_native_gameplay_close_debug_font(&f->game)!=EBUSY))e=EIO;
    }
   }
   if(!e&&pass==3&&!f->game.timer)e=ENODATA;
   if(!e&&pass==3&&getenv("SSX3_NATIVE_TEST_SCRIPT_CHANNEL_FRAME")&&getenv("SSX3_NATIVE_TEST_SCRIPT_PUBLICATION")){
    f->stage="real course filter and archive publication before post-menu phase";e=player_script_publication_probe(f);
   }
   if(!e&&pass==3){
    int ready=0;e=ssx3_gameplay_loader_step(&f->loader,&ready);
    if(!e&&(ready||f->loader.stage!=6))e=EIO;
    double phase_deadline=active_draw_time()+180.0;
    while(!e&&!ready){
     e=ssx3_gameplay_loader_step(&f->loader,&ready);
     if(!e&&!ready){if(active_draw_time()>phase_deadline)e=ETIMEDOUT;
      else e=populated_manager_pump(f,banks);}
    }
    int font_error=0,locale_error=0;
    if(!e){int again=0;
     if(!ready||f->loader.stage!=7||ssx3_gameplay_loader_step(&f->loader,&again)||!again||
        f->game.loading_prefix!=&f->loader.prefix||f->game.roster!=&f->loader.roster||
        f->game.post_menu!=&f->loader.post_menu)e=EIO;
    }
    if(!e){
     struct ssx3_native_script_runtime *script=f->script_owner;
     struct ssx3_script_channel *ch=&script->course.channels[0];
     if(strcmp(script->course.section,"ARA1")||ch->state!=2||ch->field_b4!=1||ch->queue_read>=5)e=EIO;
     if(!e){
      struct ssx3_script_channel_item *first=&ch->queue[ch->queue_read];
      struct ssx3_script_channel_item *next=&ch->queue[(ch->queue_read+1)%5];
      if(first->filter_group!=4||next->filter_group!=5||first->handle<0||first->handle>=16||next->handle<0||next->handle>=16)e=EIO;
      else{
       struct ssx3_native_script_context *a=&script->contexts[first->handle],*b=&script->contexts[next->handle];
       if(a->source_state!=2||b->source_state!=2||!a->task||!b->task||a->started||b->started||
          (a->source_slot!=89&&a->source_slot!=96)||b->source_slot!=73||
          !a->task->program_owner||!b->task->program_owner||
          a->task->program_owner->asset.resource_id!=(uint32_t)a->source_slot||
          b->task->program_owner->asset.resource_id!=73)e=EIO;
       else{
        unsigned found=0;for(unsigned i=2;i<10;i++)if(script->archives->slots[i].number==a->source_slot&&script->archives->slots[i].publication)++found;
        if(found!=1)e=EIO;
       }
      }
     }
     if(!e)fprintf(stderr,"SCRIPT_ARA1_PREFETCH_PASS actual_group4_89_or_96_numbered_archive group5_73_course_archive two_loaded_contexts no_frames\n");
     if(!e&&getenv("SSX3_NATIVE_TEST_SCRIPT_CHANNEL_FRAME"))e=player_script_channel_probe(f,banks);
    }
    if(!e){
     struct ssx3_final_effect_process *effects=&process->final_effects;
     if(!ssx3_final_managers_owned(&f->loader.post_menu)||!effects->path_initialized||
        f->world.render->weather.count||process->avalanche.definition_count||
        ssx3_final_ai_close(&f->loader.post_menu)!=EBUSY||ssx3_final_visual_close(&f->loader.post_menu)!=EBUSY||
        ssx3_final_stats_close(&f->loader.post_menu)!=EBUSY)e=EIO;
     for(unsigned i=0;!e&&i<256;i++)if(process->avalanche.definition_lookup[i])e=EIO;
     for(unsigned i=0;!e&&i<2080;i++){
      const struct ssx3_final_effect_record *r=&effects->ai_records[i];
      uint32_t red=i<2048?((i&1u)?255u:0u):255u;
      uint32_t blue=i<2048?red:0u;
      if(r->field_00||r->field_04||r->field_08!=1.0f||r->field_0c||
         r->field_10!=red||r->field_14!=red||r->field_18!=blue||r->field_1c!=255)e=EIO;
     }
     for(unsigned i=0;!e&&i<8;i++){
      const struct ssx3_final_effect_record *r=&effects->path_records[i];
      if(r->field_00||r->field_04||r->field_08!=1.0f||r->field_0c||
         r->field_10!=effects->path_source_0||r->field_14!=effects->path_source_1||
         r->field_18!=effects->path_color_0||r->field_1c!=effects->path_color_1)e=EIO;
     }
     struct ssx3_game_effect_draw_context draw={.gameplay=&f->game,
      .renderer=f->world.render->renderer,.banks=banks};
     if(!e&&(ssx3_game_effect_bucket_draw(&process->effect_buckets,3,&draw)!=ENOTSUP||
        ssx3_game_effect_bucket_draw(&process->effect_buckets,6,&draw)!=ENOTSUP))e=EIO;
    }
    if(!e&&(!ready||process->published_game_module!=&f->game||
       f->game.state_service.current_present||f->game.state_service.phase_pending||
       !f->game.state_service.phase_present||f->game.state_service.phase!=10||
       f->game.state_service.pending!=10||f->game.state_service.pending_argument||
       f->game.course_phase.script!=f->script_owner||f->game.course_phase.state!=5||
       f->game.course_phase.entry_stage!=6||f->game.course_phase.ticks<5||
       f->script_owner->phase_borrowers!=1||f->game.replay->state!=10||
       !f->game.snowfall||!f->game.surface_effects||!f->game.viewport_effect||
       !f->game.transition[0]||!f->game.transition[1]||!f->game.splash.splash[0]||!f->game.splash.splash[1]||
       f->game.field_a8||atomic_load(&process->frontend->game_loop->transition.target)!=99.0f||
       !f->game.ui||!f->loader.post_menu.ui_owner||!f->loader.post_menu.ui_owner->hud.hud||
       f->game.ui->textures!=&f->loader.post_menu.ui_owner->textures||!f->game.ui->sound||
       f->game.ui->input!=f->loader.post_menu.ui_owner->input||
       f->game.ui->locale!=process->frontend->locale||f->game.ui->fonts!=process->frontend->fonts||
       !f->sound->events.event_groups||!f->sound->events.crowd.complete||f->sound->world_buffer_stage!=2||
       ssx3_gameplay_hud_ui_close(f->loader.post_menu.ui_owner)!=EBUSY||
       ssx3_native_process_fonts_close(process->frontend,&font_error)||font_error!=EBUSY||
       ssx3_native_process_locale_close(process->frontend,&locale_error)||locale_error!=EBUSY||
       !f->loader.post_menu.ui_owner->game||f->game.ui!=f->loader.post_menu.ui_owner->hud.hud->context.engine||
       ssx3_native_gameplay_close_menu_component(&f->game)!=EBUSY||
       ssx3_gameplay_cc990_roster_retire_children(&f->loader.roster)!=EBUSY||
       ssx3_gameplay_post_menu_begin(&f->loader.post_menu,&f->loader.roster,f->sound,&f->script_owner->observers)!=EBUSY))e=EIO;
   }
   if(!e&&pass==3){
    /* Component CA830 call after the real CD20C prefix; final manager
     * constructors and the outer virtual dispatch remain independently open. */
    struct ssx3_native_grid_actor *grid=&f->world.parent.grid;
    struct ssx3_grid_object *sample=NULL;uint32_t before=0;
    for(size_t i=0;!sample&&i<grid->descriptor.section_count;i++){
     if(grid->sections.sections[i].state!=5&&grid->sections.sections[i].state!=6)continue;
     struct ssx3_world_resource_collection *c=grid->world.categories[i];if(!c)continue;
     int count=grid->descriptor.sections[i].resource_counts[3];
     for(int j=0;j<count;j++)if(c->slots[3][j].object){sample=c->slots[3][j].object;before=sample->draw.lighting_subject.flags;break;}
    }
    int ready=0,script_ready=0,canceled=0,cancel_pending=0;if(!sample)e=ENODATA;
    double activation_deadline=active_draw_time()+180.0;
    while(!e&&!ready){
     if(cancel_pending){
      e=ssx3_native_gameplay_abort_activation(&f->game);
      if(e==EBUSY&&f->game.activation.stage)e=0;
      else if(!e){cancel_pending=0;canceled=1;}
     }else{
      e=ssx3_native_gameplay_activate(&f->game,&ready);
      if(e==EBUSY&&!f->game.activation.error){
       e=0;
       /* Cancel only a genuinely outstanding 10C110 operation. */
       if(!canceled&&f->sound->gameplay_query_start.stage)cancel_pending=1;
      }
     }
     if(!e&&!ready){if(active_draw_time()>activation_deadline)e=ETIMEDOUT;
      else e=populated_manager_pump(f,banks);}
    }
    if(!e){uint32_t high=before&0xffff0000u,bits=high|0x20000u;
     uint32_t expected=high|(bits>>16)|((bits&0x80000000u)?0xffff0000u:0u);
     const uint16_t *actual_text=NULL;int text_error=0;
     struct ssx3_ui_locale *locale=process->frontend->locale;
     if(!locale||locale->language!=0||locale->disabled||!locale->slots[0]||
        !ssx3_ui_locale_lookup(locale,ssx3_ui_name_id("kT_ovrcmnloading"),&actual_text,&text_error)||
        actual_text!=f->game.timer->text.text||f->game.timer->text.slot!=locale->slots[0]||
        sample->draw.lighting_subject.flags!=expected||sample->spatial.kind!=expected||
        !f->game.timer->text.locale||!f->game.timer->text.text||
        !f->game.timer->font.entry||!f->game.timer->font.font||
        f->game.timer->flags||f->game.timer->elapsed!=0.0f||
        atomic_load(&f->script_owner->input_gate)||
        ssx3_script_course_input_ready(f->script_owner,&script_ready)||!script_ready||
        !f->sound->gameplay_queries||!f->world.render->globals.environment.fog_enabled||
        process->debug_enable_30a5ec!=1||process->debug_enable_30a674!=1)e=EIO;
    }
    if(!e)fprintf(stderr,"GAMEPLAY_CA830_COMPONENT_PASS real_locale_font_World_objects_Sound_10C110 cancellation=%d initial_phase_and_final_managers outer_dispatch_open\n",canceled);
    int first=e;
    while(f->game.activation.stage){int x=ssx3_native_gameplay_abort_activation(&f->game);
     if(!f->game.activation.stage){if(!first)first=x;break;}
     if(x!=EBUSY&&x!=EAGAIN){if(!first)first=x?x:EIO;break;}
     if(active_draw_time()>activation_deadline){if(!first)first=ETIMEDOUT;break;}
     x=populated_manager_pump(f,banks);if(x){if(!first)first=x;break;}
    }
    if(!f->game.activation.stage&&!f->sound->gameplay_query_start.stage&&f->sound->gameplay_queries){
     int x=player_state3_sound_retire(f);if(!first)first=x;
     x=ssx3_sound_gameplay_queries_close(f->sound);if(!first)first=x;
    }
    e=first;
   }
   if(e&&f->loader.post_menu.game)fprintf(stderr,
    "CC990_JOIN_STOP error=%d post=%u/%d initial=%u phase=%d entry=%u update=%u ticks=%u script_entry=%u activation=%u/%d Sound=%u/%d\n",
    e,f->loader.post_menu.stage,f->loader.post_menu.error,f->loader.post_menu.initial_phase_stage,
    f->game.course_phase.state,f->game.course_phase.entry_stage,f->game.course_phase.update_stage,
    f->game.course_phase.ticks,f->script_owner->course.entry_stage,
    f->game.activation.stage,f->game.activation.error,
    f->sound->gameplay_query_start.stage,f->sound->gameplay_query_start.error);
   if(pass==1&&!ssx3_game_services_character_controller(services,0,0,&native)&&!e)e=native?native:EIO;
  }
  /* Failure-only capture before retirement consumes the real Script owners. */
  if(e&&f->script_owner){
   struct ssx3_native_script_runtime *r=f->script_owner;struct ssx3_script_course *c=&r->course;
   struct ssx3_script_channel *ch=&c->channels[0];
   fprintf(stderr,"CC370_SCRIPT_FAILURE error=%d section=%s path=%s groups=%zu group4=%zu group5=%zu entry=%u finishing=%u channel_state=%d read=%u write=%u full=%u slot1_op=%d slot1_archive=%d slot1_publication=%d pending=%u source_key=%d\n",
    e,c->section,c->filter_path,c->group_count,c->group_count>4?c->groups[4].count:0,
    c->group_count>5?c->groups[5].count:0,c->entry_stage,(unsigned)c->archive_finishing,
    ch->state,ch->queue_read,ch->queue_write,ch->queue_full,
    r->archives&&r->archives->slots[1].operation!=NULL,r->archives&&r->archives->slots[1].archive!=NULL,
    r->archives&&r->archives->slots[1].publication!=NULL,r->archives?r->archives->pending:0,
    c->source_key?*c->source_key:-1);
   if(ch->queue_read<5&&ch->queue_write<5){
    uint32_t q=ch->queue_read;unsigned full=ch->queue_full;
    while(q!=ch->queue_write||full){struct ssx3_script_channel_item *item=&ch->queue[q];
     fprintf(stderr,"CC370_SCRIPT_QUEUE slot=%u group=%d task=%d control=%d handle=%d\n",q,item->filter_group,item->task,item->control,item->handle);
     q=(q+1)%5;full=0;
    }
   }
  }
  /* Capture the actual in-flight record before real retirement clears it. */
  struct ssx3_grid_world *stream=&f->world.parent.grid.world;
  unsigned failed_stage=f->loader.prefix.course.stage,failed_kind=stream->record_kind;
  unsigned failed_header=stream->header_used,failed_admitted=stream->record_admitted;
  size_t failed_group=stream->stream_group,failed_read=stream->record_read,failed_size=stream->record_size;
  uint32_t failed_selector=stream->record_selector,failed_remaining=stream->records_remaining;
  int failed_stream_error=stream->stream_error,failed_request=stream->stream_request!=NULL,failed_world=stream->world!=NULL;
  {int close=player_cc370_close(f);if(!e)e=close;}
  if(!e&&pass==3&&!f->loader.prefix.course.game){
   for(unsigned i=0;i<16;i++)if(f->script_owner->contexts[i].active)e=EBUSY;
   for(unsigned i=2;i<10;i++)if(f->script_owner->archives->slots[i].operation||
      f->script_owner->archives->slots[i].archive||f->script_owner->archives->slots[i].publication)e=EBUSY;
   if(!e)fprintf(stderr,"SCRIPT_ARA1_RETIRE_PASS both_contexts_and_numbered_archive_retired\n");
  }
  if(!e&&pass==3&&(f->loader.post_menu.game||f->sound->world_start.load_stage||
     f->sound->world_start.retire_stage||f->sound->events.event_groups||f->sound->world_buffer_stage||
     f->script_owner->phase_borrowers||f->script_owner->course.groups||
     f->script_owner->archives->slots[1].publication))e=EIO;
  if(!e&&pass==3)fprintf(stderr,"CC990_POST_MENU_PASS real_OV_UI_and_initial_course_phase_loop pending_state10 Script_retained_through_World Sound_retired_after_World three_real_bucket_managers_constructed_and_retired active_frames_unsupported\n");
  if(e&&failed_world)fprintf(stderr,"CC370_FAILURE error=%d stage=%u pass=%u group=%zu kind=%u selector=%u pending=%d header=%u admitted=%u read=%zu size=%zu remaining=%u stream_error=%d\n",
   e,failed_stage,pass,failed_group,failed_kind,failed_selector,failed_request,
   failed_header,failed_admitted,failed_read,failed_size,failed_remaining,failed_stream_error);
  else if(e)fprintf(stderr,"CC370_FAILURE error=%d stage=%u pass=%u stream=not-created\n",e,failed_stage,pass);
  if(f->loader.prefix.course.game)break;
  if(!e&&pass>0&&(f->sound->process->world->lens_enabled||
    f->sound->process->world->renderer->frame_tail_callback||
    f->sound->process->world->player_effects.constructed))e=EBUSY;
  if(!e&&pass==3)fprintf(stderr,"CC370_CCD60_PASS selected_BAM full_World real_Replay_FX_two_Humans_input_recording split_retirement no_outer_dispatch\n");
  if(!e&&pass<3){
   e=ssx3_native_gameplay_owner_close(&f->game);
   if(!e)e=ssx3_native_gameplay_owner_construct(&f->game);
   if(!e)e=ssx3_native_gameplay_owner_publish(&f->game,process);
  }
 }
 done:
 if(f->loader.prefix.game){int close=player_cc370_close(f);if(!e)e=close;}
 if(mode_changed){int accepted=0;
  if(!ssx3_game_services_mode_session(services,saved_session,&native)&&!e)e=native?native:EIO;
  if(!ssx3_game_services_mode_category(services,saved_category,&accepted,&native)&&!e)e=native?native:EIO;
  if(!accepted&&!e)e=ENODATA;
  if(!ssx3_game_services_mode_event(services,saved_event,&accepted,&native)&&!e)e=native?native:EIO;
  ssx3_game_mode_selection_set_base(selection,saved_base);
  int c=ssx3_game_mode_selection_set_variant(selection,saved_variant);if(c!=ERANGE&&c&&!e)e=c;
  if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)&&!e)e=native?native:EIO;
 }
 for(int i=ports_saved;i-->0;)if(!ssx3_game_services_character_controller(services,(unsigned)i,ports[i],&native)&&!e)e=native?native:EIO;
 if(changed&&!ssx3_game_services_mode_course(services,saved,&native)&&!e)e=native?native:EIO;
 return e;
}
