/* Exercise the real D4CF0/FB930 ARA1 queue and its authored durations.
 * All queue selections, callbacks, effects and retirement come from the port.
 * Real renderer/file/audio pumping continues at the existing process rate. */
static int player_script_channel_frames(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 struct ssx3_native_script_runtime *r=f->script_owner;struct ssx3_script_channel *ch=&r->course.channels[0];
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 int e=ssx3_game_services_player_state_borrow_marshaled(f->inputs.services,&characters,&data);if(e)return e;
 struct ssx3_script_selection_services services={.players=f->game.players,.characters=characters,
  .service_data=data,.render=f->world.render,.sound=f->sound};
 size_t focus=f->game.players->focus->count;
 struct hud47_ready_observation hud_ready={.previous=-1};
 const int observe_hud=getenv("SSX3_NATIVE_TEST_HUD47_READY")!=NULL;
 for(unsigned cycle=0;cycle<2;cycle++){
  hud_ready=(struct hud47_ready_observation){.previous=-1};
  f->stage="real channel FC0C0 prepared-context frame";
  e=ssx3_script_course_frame(r,&services);if(e)return e;
  if(ch->state!=2||ch->field_b4!=1||atomic_load(&r->execution_phase)!=2)return EIO;
  struct ssx3_script_channel_item *head=&ch->queue[ch->queue_read];
  struct ssx3_native_script_context *first=&r->contexts[head->handle];
  int32_t original=first->source_slot;
  if(original!=89&&original!=96)return EIO;
  uint32_t used=r->index.entries[original].key,next_used=r->index.entries[73].key;
  f->stage="real channel FA1A0 start and natural FC0C0 progression";
  e=ssx3_script_course_play(r,0,0,0,&services);if(e)return e;
  if(ch->state!=3||!first->started||first->source_state!=3||atomic_load(&r->execution_phase)!=0)return EIO;
  unsigned frames=0;double deadline=active_draw_time()+30.0,next_frame=active_draw_time();
  while(ch->state){
   e=ssx3_script_course_frame(r,&services);++frames;
   if(!e)e=ssx3_native_gameplay_viewport_frame(&f->game);
   if(!e&&f->game.transition[0])e=ssx3_transition_manager_update_plain(f->game.transition[0],f->game.process);
   if(e){
    struct ssx3_script_channel_item *item=&ch->queue[ch->queue_read];
    struct ssx3_native_script_context *c=item->handle>=0&&item->handle<16?&r->contexts[item->handle]:NULL;
    fprintf(stderr,"SCRIPT_CHANNEL_STOP error=%d cycle=%u frames=%u head=%d state=%d pause=%d next=%d transition=%u resume=%u count=%d\n",e,cycle,frames,c?c->source_slot:-1,ch->state,ch->field_bc,ch->field_b4,ch->flag_b,ch->playing,ch->field_b0);
    if(c&&c->task)for(size_t i=0;i<c->task->scope_count;i++)fprintf(stderr,"SCRIPT_CHANNEL_SCOPE index=%zu key=%u ready=%u error=%d\n",i,
     c->task->scopes[i].current_command->observer_key,c->task->scopes[i].ready,c->task->scopes[i].values.native_error);
    int close=ssx3_script_course_cancel_channel(r,0);if(close)fprintf(stderr,"SCRIPT_CHANNEL_CANCEL error=%d\n",close);
    return e;
   }
   if(observe_hud){e=hud47_ready_observe(f,banks,&hud_ready);if(e)return e;}
   e=populated_manager_pump(f,banks);if(e)return e;
   if(active_draw_time()>deadline||frames>1200)return ETIMEDOUT;
   next_frame+=1.0/60.0;
   while(active_draw_time()<next_frame){
    e=active_draw_pump(f);if(e)return e;
    struct timespec delay={.tv_nsec=1000000};if(nanosleep(&delay,NULL))return errno;
   }
  }
  if(observe_hud){
   fprintf(stderr,"HUD47_READY_OBSERVED cycle=%u positive=%u resets=%u rollovers=%u phase=%d channel=%d timer=%g\n",
    cycle,hud_ready.positive,hud_ready.resets,hud_ready.rollovers,atomic_load(&r->execution_phase),ch->state,(double)hud_ready.previous);
   if(!hud_ready.positive||!hud_ready.rollovers||!hud_ready.resets||
      (getenv("SSX3_NATIVE_TEST_HUD47_READY_GPU")&&!hud_ready.drawn))return ENODATA;
  }
  if(frames<420||r->index.entries[original].key!=used+1u||r->index.entries[73].key!=next_used+1u||
     ch->queue_read!=ch->queue_write||ch->queue_full||r->course.frame_error||
     atomic_load(&r->execution_phase)!=2||atomic_load(&r->input_gate)||
     f->game.players->focus->count!=focus)return EIO;
  for(unsigned i=0;i<16;i++)if(r->contexts[i].active)return EBUSY;
  fprintf(stderr,"SCRIPT_CHANNEL_NATURAL_PASS cycle=%u original=%d successor=73 frames=%u Focus_retired=1\n",cycle,original,frames);
  f->stage="real channel FB930 reload and reuse";
  e=ssx3_script_course_enqueue_session(r,f->game.process->game_mode.selection.session);if(e)return e;
  e=ssx3_script_course_activate(r,0,&services);if(e)return e;
  deadline=active_draw_time()+30.0;
  for(;;){struct ssx3_native_file_result result={0};int32_t state=0;int native=0;
   if(!ssx3_script_course_channel_state(r,0,&state,&result,&native))return native?native:EIO;
   int ready=state==2;
   for(unsigned i=0;i<16;i++)if(r->contexts[i].active&&r->contexts[i].source_state==1)ready=0;
   if(ready)break;
   if(active_draw_time()>deadline)return ETIMEDOUT;
   e=populated_manager_pump(f,banks);if(e)return e;
  }
 }
 if(observe_hud)fprintf(stderr,"HUD47_READY_NATURAL_PASS genuine_ARA1_channel_original_89_or_96_to73 F8D10_A7170_UI_real_clock positive_reset_rollover_two_channel_cycles_one_HUD_lifetime_no_physical_input_claim\n");
 fprintf(stderr,"SCRIPT_CHANNEL_LIFECYCLE_PASS actual_ARA1_producer FA1A0_FC0C0 natural_89_or_96_to_73 callbacks Focus_HUD_viewport retirement_reload_reuse no_physical_skip_claim\n");
 return 0;
}
static int player_script_channel_probe(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 if(!getenv("SSX3_NATIVE_TEST_HUD47_READY"))return player_script_channel_frames(f,banks);
 struct ssx3_native_gameplay_state *g=&f->game;
 int e=0,map_owned=0,actor_owned=0;
 if(!f->world_scripts.map_process){e=ssx3_wscript_bind_map(&f->world_scripts,&f->world.maps);if(e)return e;map_owned=1;}
 if(!g->actor_registry){e=ssx3_native_gameplay_open_actor_registry(g);actor_owned=g->actor_registry!=NULL;if(e)goto done;}
 if(!g->actor_registry->script_loan){if(!actor_owned){e=ENODATA;goto done;}e=ssx3_native_gameplay_bind_actor_script(g,&f->world_scripts);if(e)goto done;}
 else if(g->actor_registry->script_loan!=&f->world_scripts){e=EBUSY;goto done;}
 e=player_script_channel_frames(f,banks);
done:
 if(e){double deadline=active_draw_time()+15;
  for(;;){int x=ssx3_script_course_cancel_channel(f->script_owner,0);
   if(!x||(x!=EBUSY&&x!=EAGAIN))break;
   if(active_draw_time()>deadline)break;x=active_draw_pump(f);if(x)break;
  }
 }
 if(actor_owned){int x=ssx3_native_gameplay_close_actor_registry(g);if(!e)e=x;}
 if(map_owned){int x=ssx3_wscript_unbind_map(&f->world_scripts);if(!e)e=x;}
 return e;
}
static int production_rejection_abort_error;
static int production_rejection_verify(struct ssx3_native_game_process_context *p,unsigned cycle,int failure)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;struct ssx3_native_sound_context *sound=p->frontend->audio?p->frontend->audio->owner:NULL;
 if(failure!=EINVAL||!g||!sound||!sound->process||!sound->process->world_audio||!sound->events.event_groups)return failure?failure:ENODATA;
 if(p->game_mode.selection.session!=1||p->game_mode.selection.category!=3||p->game_mode.selection.event!=2||p->game_mode.selection.base!=2||
    !g->players||g->players->human_count!=2||!g->views||g->views->camera_count!=2)return ENODATA;
 struct ssx3_world_audio_process *w=sound->process->world_audio;if(atomic_exchange_explicit(&w->operation_active,1,memory_order_acquire))return EBUSY;
 int found=0;struct ssx3_world_audio_triggers *owner=w->published;
 if(owner&&owner->instances&&sound->events.event_groups->count==1&&sound->world_frame_error==EINVAL&&sound->inherited.context.depth>=0){
  for(unsigned i=0;i<40;i++){struct ssx3_world_audio_instance *v=&owner->instances[i];
   if(v->active&&v->grouped&&v->property_listener==1&&v->group_launch_phase==1&&v->group_launch_error==EINVAL&&v->group_context_pushed&&
      v->sound_handle<0&&v->property_object&&v->property_source&&v->property_source==g->property_caches&&v->property_source->audio_borrows){found=1;break;}}
 }
 atomic_store_explicit(&w->operation_active,0,memory_order_release);
 if(!found)return ENODATA;
 fprintf(stderr,"HUD47_GROUP_REJECTION_SEEN cycle=%u actual_group_add_EINVAL_one_group_listener1_pushed_context\n",cycle);fflush(stderr);return 0;
}
static int production_rejection_reselect(struct ssx3_native_game_process_context *p)
{
 struct ssx3_game_services_owner *services=p->frontend->services;int native=0,matched=0;
 if(!ssx3_game_services_mode_session(services,1,&native))return native?native:EIO;
 if(!ssx3_game_services_mode_category(services,3,&matched,&native)||!matched)return native?native:ENODATA;
 if(!ssx3_game_services_mode_event(services,2,&matched,&native)||!matched)return native?native:ENODATA;
 ssx3_game_mode_selection_set_base(&p->game_mode.selection,2);
 if(!ssx3_game_services_restore_active_selection_snapshot(services,&native))return native?native:EIO;return 0;
}
static int production_rejection_retired(struct ssx3_native_game_process_context *p,unsigned cycle,int result)
{
 struct ssx3_native_sound_context *sound=p->frontend->audio?p->frontend->audio->owner:NULL;
 if(result!=EINVAL||production_rejection_abort_error!=EINVAL||p->gameplay||p->published_game_module||p->frontend->game_loop->current||!sound||!sound->process||!sound->process->world_audio)return EIO;
 if(sound->world_frame_error||sound->inherited.context.depth!=-1)return EBUSY;
 struct ssx3_world_audio_process *w=sound->process->world_audio;if(atomic_exchange_explicit(&w->operation_active,1,memory_order_acquire))return EBUSY;
 int error=0;struct ssx3_world_audio_triggers *owner=w->published;
 if(w->tick_active||w->retirement_error)error=EBUSY;
 if(owner&&owner->instances)for(unsigned i=0;i<40;i++){struct ssx3_world_audio_instance *v=&owner->instances[i];
  if(v->property_source||v->property_object||v->group_context_pushed||v->group_launch_phase||v->group_launch_error||v->group_retiring){error=EBUSY;break;}}
 atomic_store_explicit(&w->operation_active,0,memory_order_release);if(error)return error;
 fprintf(stderr,"HUD47_GROUP_REJECTION_ABORT_PASS cycle=%u actual_consumed_module_error=%d context_depth=%d World_cache_and_audio_loans_retired\n",cycle,result,sound->inherited.context.depth);return 0;
}
static int production_module_constructor_probe(struct player_speech_fixture *);
static int player_script_publication_probe(struct player_speech_fixture *f)
{
 struct ssx3_native_gameplay_state *g=&f->game;
 struct ssx3_native_script_runtime *r=f->script_owner;
 struct ssx3_gameplay_course_phase *phase=&g->course_phase;
 struct ssx3_native_file_result result={0};
 const char *stage="owner admission";
 int e=0,native=0,acquired=0;unsigned polls=0;
 if(!g->process||!g->process->frontend||!g->process->frontend->services||!g->course||!g->players||!g->replay||
    !r||r!=g->script_channels||!r->archives||!r->archives->channel||!r->course.channels_constructed||
    !r->course.animations||!r->course.sounds||!r->course.source_key||
    phase->script||r->phase_borrowers||r->index.count<=148||!r->index.slots||r->index.slots[148].object||r->index.slots[73].object||
    r->course.filter_operation||r->course.filter_bytes||r->course.archive_finishing||r->archives->pending||*r->course.source_key!=10){e=ENODATA;goto report;}
 stage="idle publication";
 if(!ssx3_script_course_publish_frame(r,&result,&native)){e=native?native:EIO;goto report;}
 if(r->archives->pending||r->course.filter_operation||*r->course.source_key!=10){e=EIO;goto report;}
 fprintf(stderr,"SCRIPT_PUBLICATION_IDLE_PASS actual_zero_pending_before_course_entry no_publication_or_key_mutation\n");
 stage="phase acquire";e=ssx3_gameplay_course_phase_acquire(g,phase);if(e)goto report;acquired=1;
 stage="phase entry";e=ssx3_gameplay_course_phase_enter(g,phase);if(e)goto report;
 stage="pending request admission";
 if(!r->course.filter_operation||!r->archives->slots[1].operation||!r->archives->pending){e=ENODATA;goto report;}
 stage="parent retirement refusal";
 if(ssx3_native_script_runtime_close(r,&native)||native!=EBUSY){e=EIO;goto report;}
 stage="pending request retention";
 if(!r->course.filter_operation||!r->archives->slots[1].operation||!r->archives->pending||phase->script!=r){e=EIO;goto report;}
 stage="worker publication";double deadline=active_draw_time()+30.0;
 while(!e&&(r->course.filter_operation||r->course.filter_bytes||r->course.archive_finishing||r->archives->pending)){
  ++polls;if(!ssx3_script_course_publish_frame(r,&result,&native))e=native?native:EIO;
  if(!e&&(r->course.filter_operation||r->archives->pending))e=active_draw_pump(f);
  if(!e&&active_draw_time()>deadline)e=ETIMEDOUT;
 }
 if(e)goto report;
 stage="ARA1 published owners";
 if(strcmp(r->course.section,"ARA1")||r->course.group_count!=28||!r->course.groups||r->course.groups[4].count!=2||r->course.groups[5].count!=1||
    !r->archives->slots[1].archive||!r->archives->slots[1].publication||!r->index.slots[73].object||
    r->index.slots[73].object->asset.resource_id!=73||r->index.slots[73].object->asset.source_key!=1||
    r->index.slots[73].object->asset.archive!=r->archives->slots[1].archive||*r->course.source_key!=10){e=EIO;goto report;}
 stage="published idle";
 if(!ssx3_script_course_publish_frame(r,&result,&native)){e=native?native:EIO;goto report;}
 fprintf(stderr,"SCRIPT_PUBLICATION_FRAME_PASS pending_parent_retire_ebusy real_filter_and_archive publication_idle_noop source_key_restored\n");
 report:
 if(e){
  struct ssx3_native_script_archive_slot *slot=r&&r->archives?&r->archives->slots[1]:NULL;
  struct ssx3_native_script_object *program=r&&r->index.slots&&r->index.count>73?r->index.slots[73].object:NULL;
  fprintf(stderr,"SCRIPT_PUBLICATION_STOP stage=%s error=%d native=%d file_status=%d file_error=%d polls=%u phase_entry=%u phase_loan=%d borrowers=%u section=%s filter=%d filter_bytes=%zu groups=%zu group4=%zu group5=%zu slot_op=%d slot_archive=%d slot_publication=%d pending=%u finishing=%u source=%d program73=%d program73_id=%u program73_key=%u program73_archive_match=%d\n",
   stage,e,native,result.status,result.native_error,polls,phase->entry_stage,phase->script!=NULL,r?r->phase_borrowers:0,
   r?r->course.section:"",r&&r->course.filter_operation!=NULL,r?r->course.filter_size:0,r?r->course.group_count:0,
   r&&r->course.groups&&r->course.group_count>4?r->course.groups[4].count:0,
   r&&r->course.groups&&r->course.group_count>5?r->course.groups[5].count:0,
   slot&&slot->operation!=NULL,slot&&slot->archive!=NULL,slot&&slot->publication!=NULL,r&&r->archives?r->archives->pending:0,
   r?r->course.archive_finishing:0,r&&r->course.source_key?*r->course.source_key:-1,program!=NULL,
   program?program->asset.resource_id:0,program?program->asset.source_key:0,program&&slot&&program->asset.archive==slot->archive);
 }
 if(acquired&&phase->script){
  double close_deadline=active_draw_time()+30.0;
  while(phase->script){
   int close=ssx3_gameplay_course_phase_leave(g,phase);
   if(!close)break;
   if(close!=EBUSY&&close!=EAGAIN){if(!e)e=close;break;}
   if(active_draw_time()>close_deadline){if(!e)e=ETIMEDOUT;break;}
   int pump=active_draw_pump(f);if(pump){if(!e)e=pump;break;}
  }
  if(phase->script)fprintf(stderr,"SCRIPT_PUBLICATION_RETAINED error=%d stage=%u leaving=%u pending=%u finishing=%u\n",e,phase->entry_stage,phase->leaving,r->archives->pending,r->course.archive_finishing);
 }
 if(!e&&(phase->script||r->phase_borrowers||r->course.filter_operation||r->archives->slots[1].operation||
    r->archives->slots[1].publication||r->index.slots[73].object||*r->course.source_key!=10)){
  fprintf(stderr,"SCRIPT_PUBLICATION_RETIRE_STOP loan=%d borrowers=%u filter=%d slot_op=%d publication=%d program73=%d source=%d\n",
   phase->script!=NULL,r->phase_borrowers,r->course.filter_operation!=NULL,r->archives->slots[1].operation!=NULL,
   r->archives->slots[1].publication!=NULL,r->index.slots[73].object!=NULL,*r->course.source_key);e=EIO;
 }
 if(!e)fprintf(stderr,"SCRIPT_PUBLICATION_RETIRE_PASS real_D4090_course_archive_and_phase_loan_released next_loader_entry_reuses_owner\n");
 return e;
}
