static int player_fixture_loops(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="persistent Player loops and complete113BA0 recovery";
 struct ssx3_native_sound_context *o=f->sound;
 struct ssx3_audio_voice_pool *pool=o->inherited.effects.voices;
 int e=0;int32_t replay=f->game.replay->state,depth=o->inherited.context.depth;
 int32_t handles[2]={-1,-1};struct ssx3_sound_bank_monitor *monitors[2]={0};
 f->game.replay->state=15;
 #define LOOP_CHECK(x) do{if(!(x)){fprintf(stderr,"Player loops line=%d error=%d\n",__LINE__,e);e=EIO;goto done;}}while(0)
 LOOP_CHECK(pool&&pool->actor&&p->loop_sound[0]==-1&&p->loop_sound[1]==-1);
 unsigned progressed=0,ticked=0;uint8_t phases[2]={0};uint32_t mod_handles[2]={0};
 for(unsigned slot=0;slot<2;slot++){
  /* 18F130 publishes the real event under this recursive actor. Retain it
   * through this event's own group snapshot: a short earlier layer may retire
   * before a later event has even been launched. */
  e=ssx3_native_audio_actor_lock(pool->actor);if(e)goto done;
  e=ssx3_sound_player_loop_begin(o,p,&f->reset,slot);
  if(!e){
   handles[slot]=p->loop_sound[slot];if(handles[slot]<0)e=EIO;
  }
  if(!e)e=ssx3_sound_inherited_find_monitor(&o->inherited,1,handles[slot],&monitors[slot]);
  if(!e){struct ssx3_sound_bank_monitor *m=monitors[slot];
   if(!m||m->close_on_end||m->subject.kind!=SSX3_SOUND_SUBJECT_PLAYER||m->subject.value.player!=p||
      m->instrument!=(int32_t)(51+slot)||m->attachment_owner!=&p->speech_entity->owner||
      m->volume_control!=&o->settings.values[5].effective||m->bank_slot!=o->inherited.effects.states[0].bank_slot)e=EIO;
  }
  if(!e){struct ssx3_audio_voice_group *v=ssx3_audio_voice_pool_lookup(pool,(uint32_t)handles[slot]);
   /* 193940 returns the LAST layer. Its genuine shared event tag selects
    * an earlier modulated group belonging to this same published event. */
   uint8_t tag=v?pool->slots[v->slots[0]].event_tag:0;
   for(struct ssx3_audio_voice_group *q=pool->groups;q;q=q->next)
    if(tag&&pool->slots[q->slots[0]].event_tag==tag&&q->pitch_modulation.entries){
     mod_handles[slot]=q->handle;phases[slot]=q->pitch_phase;break;
    }
  }
  {int unlock=ssx3_native_audio_actor_unlock(pool->actor);if(!e)e=unlock;}
  if(e)goto done;
  e=ssx3_sound_player_loop_begin(o,p,&f->reset,slot);if(e)goto done;
  LOOP_CHECK(p->loop_sound[slot]==handles[slot]&&o->inherited.context.depth==depth&&!p->rider_sound->active);
 }
 LOOP_CHECK(mod_handles[0]&&mod_handles[1]);
 for(unsigned wait=0;wait<3000;wait++){
  e=ssx3_native_audio_actor_lock(pool->actor);if(e)goto done;
  for(unsigned slot=0;slot<2;slot++){
   struct ssx3_audio_voice_group *v=ssx3_audio_voice_pool_lookup(pool,mod_handles[slot]);
   if(v&&v->rate[0].source_position)progressed|=1u<<slot;
   if(v&&v->pitch_phase!=phases[slot])ticked|=1u<<slot;
  }
  e=ssx3_native_audio_actor_unlock(pool->actor);if(e)goto done;
  if(progressed==3&&ticked==3)break;
  int native=0;if(!ssx3_native_file_pump_actor(o->files,&native)){e=native?native:EIO;goto done;}
  ssx3_process_callbacks_dispatch(o->process->callbacks,0);e=atomic_load(&o->process->callbacks->error);if(e)goto done;
  struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);
 }
 LOOP_CHECK(progressed==3&&ticked==3);
 {int taken=1;e=ssx3_player_recovery_handoff(p,&f->reset,0,0,&taken);if(e)goto done;
  LOOP_CHECK(!taken&&p->loop_sound[0]==handles[0]&&p->loop_sound[1]==handles[1]);
  e=ssx3_player_recovery_handoff(p,&f->reset,0,1,&taken);if(e)goto done;
  struct ssx3_transition_manager *m=f->game.transition[p->local_human_index];
  LOOP_CHECK(taken&&p->physics.mode==3&&p->physics.submode==9&&p->physics.recovery.triggered&&
   m&&m->active&&m->mode==1&&m->first&&m->second&&m->fade_in==0.5f&&m->fade_out==0.5f);
  unsigned updates=0;
  while(m->active&&updates++<120){e=ssx3_transition_manager_update_plain(m,f->game.process);if(e)goto done;}
  LOOP_CHECK(updates<120&&!m->active&&!m->first&&!m->second&&!m->mode);
  f->stage="complete recovery frame path reselection placement effects camera and exit";
  unsigned frames=0;
  while(p->physics.submode==9&&frames++<120){
   e=ssx3_player_recovery_frame(p,&f->reset);if(e)goto done;
  }
  LOOP_CHECK(frames<120&&p->physics.mode==1&&p->physics.submode==4&&
   p->physics.recovery.phase==1.0f&&!m->active&&p->track.other_path&&
   p->track.other_distance==p->track.other_distance_previous&&
   p->load_prefix.animation.animation->lists[2].head->transform_parameter==UINT32_C(0x3f800000));
  /*Explicit user-requested recovery exercises the other real34BC0 penalty
   * branch, then drives the actual fade and recovery states in frame order. */
  uint32_t resets=p->metrics->statistics.statistic_24;
  e=ssx3_player_recovery_handoff(p,&f->reset,1,0,&taken);if(e)goto done;
  LOOP_CHECK(taken&&!p->physics.recovery.triggered&&m->active);
  frames=0;
  while(p->physics.submode==9&&frames++<120){
   e=ssx3_player_recovery_frame(p,&f->reset);if(e)goto done;
   e=ssx3_transition_manager_update_plain(m,f->game.process);if(e)goto done;
  }
  LOOP_CHECK(frames<120&&p->physics.mode==1&&p->physics.submode==4&&
   p->metrics->statistics.statistic_24==resets+1&&!m->active&&!m->first&&!m->second&&
   p->load_prefix.animation.animation->lists[2].head->transform_parameter==UINT32_C(0x3f800000));
  /*35630 and35DB0 share the actual2F01AC cell. A zero component input
   *must evaluate the actual retained distance instead of a cached796. */
  struct ssx3_player_process *t=&f->game.process->player;float ahead=t->recovery_track_ahead;
  t->recovery_track_ahead=0.0f;
  e=ssx3_player_reset_track(p,f->reset.track,t,0);
  t->recovery_track_ahead=ahead;if(e)goto done;
  float expected[4];e=ssx3_player_track_point(p->track.other_path,p->track.other_distance,expected,NULL);if(e)goto done;
  LOOP_CHECK(!memcmp(p->track.other_ahead,expected,sizeof expected));
  e=ssx3_player_reset_track(p,f->reset.track,t,0);if(e)goto done;
 }
 LOOP_CHECK(p->loop_sound[0]==-1&&p->loop_sound[1]==-1&&o->inherited.context.depth==depth);
 for(unsigned slot=0;slot<2;slot++)LOOP_CHECK(monitors[slot]->close_on_end&&
  monitors[slot]->notification_state==1&&monitors[slot]->fade_ticks==75);
 {struct ssx3_sound_bank_monitor *cue=NULL;
  for(unsigned i=0;i<64;i++)if(o->inherited.monitors[i].mode==1&&o->inherited.monitors[i].instrument==123&&
   o->inherited.monitors[i].bank_slot==o->inherited.effects.states[0].bank_slot)cue=&o->inherited.monitors[i];
  LOOP_CHECK(cue&&cue->volume_control==&o->settings.values[5].effective);
 }
 for(unsigned wait=0;wait<3000;wait++){
  unsigned retired=0;
  for(unsigned slot=0;slot<2;slot++){
   struct ssx3_sound_bank_monitor *m=NULL;
   e=ssx3_sound_inherited_find_monitor(&o->inherited,1,handles[slot],&m);if(e)goto done;
   if(!m)retired|=1u<<slot;
  }
  if(retired==3)break;
  if(wait==2999){e=ETIMEDOUT;goto done;}
  int native=0;if(!ssx3_native_file_pump_actor(o->files,&native)){e=native?native:EIO;goto done;}
  ssx3_process_callbacks_dispatch(o->process->callbacks,0);e=atomic_load(&o->process->callbacks->error);if(e)goto done;
  struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);
 }
 e=ssx3_sound_player_recovery(o,p,&f->reset);if(e)goto done;
 e=ssx3_player_reset(p,&f->reset);if(e)goto done;
 done:
 f->game.replay->state=replay;
 #undef LOOP_CHECK
 if(!e)puts("PLAYER_LOOPS_PASS real_bank0_51_52 authored_gain_pitch_curves actual_device_source_progress native100Hz_phase_updates persistent_Player_subject_entity_loans idempotent_live_handles real2E2D0_3BCC0_existing_view_TransitionMan_white_shapes WrongWay full3BDE0_35DB0_track_reselection_25610_20CE0_real_effects_selected_camera_WScript_penalty_354F0_sub4_mode1 real113BA0_bank123_both75tick_fades natural_voice_and_monitor_retirement reset_reuse no_full_Player_frame");
 return e;
}
static int player_fixture_grunts(struct player_speech_fixture *f,struct ssx3_player *p,struct ssx3_command_banks *banks)
{
 f->stage="authored117640 grunt banks and actual1195C0 voices";
 struct ssx3_native_sound_context *o=f->sound;int loaded=0,e=ssx3_sound_player_grunt_banks(o,&f->reset,&loaded);
 if(e)return e;if(loaded!=2){fprintf(stderr,"Grunt bank admission loaded=%d\n",loaded);return ENODATA;}
 float gain=o->settings.values[4].requested;int32_t replay=f->game.replay->state;
 struct ssx3_player_human *other=NULL;
 o->settings.values[4].requested=1.0f;f->game.replay->state=15;
 for(unsigned actor=0;actor<2;actor++){
  struct ssx3_player *q=p;
  if(actor){f->stage="grunt second real Human construction/load";e=ssx3_player_human_create(&other,&f->inputs);if(e)goto done;
   e=player_fixture_load_human(f,other,banks,&f->reset);if(e)goto done;q=&other->player;}
  /*The real second retained Human uses this fixture's admitted load index0.
   *Supply virtual+18 index1 only as an explicit Sound component input, so
   *the actual AI-bank branch is tested without claiming a manager load join. */
  if(actor)q->selection_index=1;
  q->velocity[0]=200.0f;q->velocity[1]=q->velocity[2]=q->velocity[3]=0.0f;
  f->stage=actor?"grunt AI-bank1195C0 launch":"grunt first-Player1195C0 launch";
  e=ssx3_sound_player_wipeout_speech(o,q,&f->reset,0,0);if(e){fprintf(stderr,"Grunt launch actor=%u error=%d positional_fault=%d selection=%d\n",actor,e,q->rider_sound->fault,q->selection_index);goto done;}
  struct ssx3_sound_bank_monitor *m=NULL;
  for(unsigned i=0;i<64;i++)if(o->inherited.monitors[i].mode==1&&
   o->inherited.monitors[i].bank_slot==o->inherited.effects.states[actor?15:14].bank_slot&&
   o->inherited.monitors[i].attachment_owner==&q->speech_entity->owner)m=&o->inherited.monitors[i];
  if(!m){fprintf(stderr,"Grunt monitor absent actor=%u selection=%d contact=%g bank14=%d bank15=%d\n",actor,q->selection_index,q->contact_elapsed_4d0,o->inherited.effects.states[14].bank_slot,o->inherited.effects.states[15].bank_slot);e=ENODATA;goto done;}
  f->stage=actor?"grunt AI-bank device progress/retirement":"grunt Player-bank device progress/retirement";
  int32_t handle=m->handle;int queued=0;e=ssx3_sound_player_queue_contains(o,3,0,&queued);if(e)goto done;
  if(!queued){e=EIO;goto done;}
  int progressed=0,finished=0;
  struct ssx3_audio_voice_pool *pool=o->inherited.effects.voices;
  for(unsigned wait=0;wait<3000;wait++){
   e=ssx3_native_audio_actor_lock(pool->actor);if(e)goto done;
   struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(pool,(uint32_t)handle);
   if(voice&&voice->source_frames)progressed=1;if(!voice)finished=1;
   e=ssx3_native_audio_actor_unlock(pool->actor);if(e)goto done;
   if(finished)break;
   int native=0;if(!ssx3_native_file_pump_actor(o->files,&native)){e=native?native:EIO;goto done;}
   ssx3_process_callbacks_dispatch(o->process->callbacks,0);
   e=atomic_load(&o->process->callbacks->error);if(e)goto done;
   struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);
  }
  if(!finished||!progressed){e=finished?EIO:ETIMEDOUT;goto done;}
  struct ssx3_sound_monitor_outcome outcome={0};e=ssx3_sound_monitor_reset(&o->inherited,m,&outcome);if(e)goto done;
  e=ssx3_sound_player_queue_update(o);if(e)goto done;
  e=ssx3_sound_player_queue_contains(o,3,0,&queued);if(e)goto done;if(queued){e=EIO;goto done;}
  if(other){other->player.selection_index=0;e=ssx3_player_human_close(&other);if(e)goto done;}
 }
 e=ssx3_player_reset(p,&f->reset);
 done:o->settings.values[4].requested=gain;f->game.replay->state=replay;
 if(other){other->player.selection_index=0;int close=ssx3_player_human_close(&other);if(!e)e=close;}
 if(!e)puts("PLAYER_GRUNT_PASS actual_117640_first_Player_character_and_AI_authored_banks two_retained_loaded_Humans_explicit_second_Sound_index_1195C0_positional_voices_real_device_source_progress_natural_retirement_handle_queue_Player_loans no_full_bailout_speech_dispatch");
 return e;
}
static int player_fixture_reactions_sound(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="queued reactions and shared crowd/Player Sound ownership";
 struct ssx3_native_sound_context *o=f->sound;int e=0,member=-1,groups_open=0;
 float speech=o->settings.values[4].requested;
 int32_t replay=f->game.replay->state;f->game.replay->state=15;
 #define REACTION_CHECK(x) do{if(!(x)){fprintf(stderr,"Reaction/Sound line=%d error=%d\n",__LINE__,e);e=EIO;goto done;}}while(0)
 o->settings.values[4].requested=0.0f;
 for(int kind=1;kind<=6;kind++){
  e=ssx3_player_reset(p,&f->reset);if(e)goto done;
  e=ssx3_player_physics_change_mode(p,&f->reset,0);if(e)goto done;
  e=ssx3_player_physics_change_submode(p,&f->reset,0);if(e)goto done;
  struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
  struct ssx3_game_random random=*f->reset.random;
  e=ssx3_player_queue_reaction(p,f->game.players,kind,1.0f);if(e)goto done;
  e=ssx3_player_update_reaction(p,&f->reset);if(e)goto done;
  REACTION_CHECK(p->reset.value_3b8==(uint32_t)kind&&!memcmp(&random,f->reset.random,sizeof random));
  e=ssx3_player_queue_reaction(p,f->game.players,kind,-3.0f);if(e)goto done;
  e=ssx3_player_update_reaction(p,&f->reset);if(e)goto done;
  REACTION_CHECK(!p->reset.value_3b8&&!memcmp(&random,f->reset.random,sizeof random));
  if(kind==6)p->channels[SSX3_PLAYER_CHANNEL_1].current=0.75f;
  e=ssx3_player_queue_reaction(p,f->game.players,kind,0.0f);if(e)goto done;
  e=ssx3_player_update_reaction(p,&f->reset);if(e)goto done;
  REACTION_CHECK(!p->reset.value_3b8&&p->reset.value_3b4==-1&&a->mask[0]==UINT32_MAX&&a->mask[1]==UINT32_MAX);
  if(kind==6)REACTION_CHECK(a->current[1]==0x1b6u&&!memcmp(&random,f->reset.random,sizeof random));
  else{
   uint32_t clip=kind==4?0x13au:kind==5?0x13eu:0x13bu;
   REACTION_CHECK(a->current[1]==clip&&a->lists[1].head);
   if(kind<=4){uint64_t mask=p->load_prefix.binding.upper;
    REACTION_CHECK(a->lists[1].head->mask[0]==(uint32_t)mask&&a->lists[1].head->mask[1]==(uint32_t)(mask>>32));}
   /*20DB60 returns category16 here, so the next reaction really waits. */
   e=ssx3_player_queue_reaction(p,f->game.players,3,0.0f);if(e)goto done;
   random=*f->reset.random;e=ssx3_player_update_reaction(p,&f->reset);if(e)goto done;
   REACTION_CHECK(p->reset.value_3b8==3&&!memcmp(&random,f->reset.random,sizeof random));
  }
 }
 e=ssx3_player_reset(p,&f->reset);if(e)goto done;
 /*Actual source group construction/resources and Player position loan. */
 {int loaded=0;e=ssx3_native_sound_context_world_crowd(o,&loaded);if(e)goto done;REACTION_CHECK(loaded);}
 e=ssx3_sound_event_owner_open_groups(&o->events,o,o->files,*f->live_priority,1,5,"CIRCUIT");
 groups_open=o->events.event_groups!=NULL;if(e)goto done;
 e=ssx3_world_audio_group_add(o->events.event_groups,0,&p->speech_entity->position,100,0,&member);if(e)goto done;
 e=ssx3_world_audio_group_update(o->events.event_groups,0);if(e)goto done;
 struct ssx3_world_audio_group *g=&o->events.event_groups->groups[0];
 p->contact_physics->state=1;p->contact_physics->depth=3.0f;
 e=ssx3_sound_player_contact(o,p,&f->reset);if(e)goto done;
 REACTION_CHECK(g->state==1);
 o->player_state_5e40=7;
 e=ssx3_sound_player_score_reaction(o,p,&f->reset,0.0f);if(e)goto done;
 REACTION_CHECK(!g->state&&!o->player_state_5e40);
 static const float amount[3]={0.1f,0.4f,0.7f};
 for(unsigned tier=0;tier<3;tier++){
  e=ssx3_sound_player_score_reaction(o,p,&f->reset,amount[tier]);if(e)goto done;
  if(o->events.crowd.profiles[tier].cue_count[1])
   REACTION_CHECK(g->midi_handle>=0&&g->midi_monitor&&g->action==-1-(int32_t)tier);
 }
 e=ssx3_world_audio_group_remove(o->events.event_groups,member,0.0f);if(e)goto done;member=-1;
 {int consumed=0;f->stage="real crowd cue/callback retirement";
  for(unsigned i=0;i<5000;i++){
   int close=ssx3_sound_event_owner_close_groups(&o->events,&consumed);
   if(consumed){e=close;break;}
   if(close!=EBUSY&&close!=EAGAIN){e=close?close:EIO;break;}
   int native=0;if(!ssx3_native_file_pump_actor(o->files,&native)){e=native?native:EIO;break;}
  }
  if(!consumed&&!e)e=ETIMEDOUT;if(e)goto done;groups_open=0;}
 done:
 o->settings.values[4].requested=speech;f->game.replay->state=replay;
 if(!e)e=ssx3_player_reset(p,&f->reset);
 if(!e)e=ssx3_sound_player_contact(o,p,&f->reset);
 if(e)fprintf(stderr,"Queued reaction/Sound error=%d input=%d member=%d groups=%d\n",e,p->physics.input_failure,member,groups_open);
 if(!e)puts("PLAYER_REACTIONS_SOUND_PASS due_future_stale_queued_reactions actual_animation_categories_upper_masks real_crowd_group_pulse_and_stop real_MIDI_reaction_cues_stat_reset Player_position_loans_retirement no_full_frame_or_positive_reaction_speech");
 #undef REACTION_CHECK
 return e;
}
