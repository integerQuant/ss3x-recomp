static int player_fixture_ground_lean(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="ground lean signed packet branch, Rider sampling and Physics1-submode exit";
 const struct ssx3_player_reset_services *s=&f->reset;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 struct ssx3_player_channel *lean=&p->channels[SSX3_PLAYER_CHANNEL_10];
 struct ssx3_player_channel *wake=&p->channels[SSX3_PLAYER_WAKE_2E4];
 struct ssx3_player_process *t=&f->game.process->player;
 uint32_t initial_selection=a->current[2];
 struct ssx3_replay_input_record packet={0xabc,0x1fu<<6};
 float saved_velocity[4],saved_tangent[4],exit_rate=t->lean_exit_rate;
 memcpy(saved_velocity,p->velocity,sizeof saved_velocity);memcpy(saved_tangent,p->surface_tangent,sizeof saved_tangent);
 int taken=0,e=0;
 #define LEAN_CHECK(condition) do {if(!(condition)){fprintf(stderr,"Ground lean check line=%d selection=%u taken=%d\n",__LINE__,a->current[2],taken);e=EIO;goto done;}} while(0)
 #define LEAN_CALL() do {e=ssx3_player_ground_lean(p,s,&packet,&taken);if(e)goto done;} while(0)
 #define RIDER_SAMPLE(elapsed) do {e=ssx3_player_animation_update(a,s->animations,s->catalog,s->random, \
  p->load_prefix.character_mask,p->animation_filter,elapsed,s->render_world->identity_transform,p); \
  if(e){fprintf(stderr,"Ground lean Rider update line=%d error=%d\n",__LINE__,e); \
   for(unsigned list=0;list<6;list++)for(const struct ssx3_menu_animation_node *live=a->lists[list].head;live;live=live->next) \
    fprintf(stderr,"  list=%u selection=%u mode=%u time=%g fade=%g remap=%u\n",list,live->identifier,live->channel[0].mode, \
     live->channel[0].time,live->transition_remaining,live->transform_enabled);goto done;}} while(0)
 /*Explicit numeric inputs; these do not qualify World contact production.
  * X/Y/Z sum to zero. W alone makes the projection negative. */
 memset(p->surface_tangent,0,sizeof p->surface_tangent);p->surface_tangent[3]=1.0f;
 memset(p->velocity,0,sizeof p->velocity);p->velocity[3]=-1.0f;
 struct ssx3_game_random rng=*s->random;
 LEAN_CALL();LEAN_CHECK(!taken&&p->physics.submode==0&&a->current[2]==initial_selection&&!memcmp(&rng,s->random,sizeof rng));
 p->velocity[3]=1.0f;p->reset.value_390=4;
 LEAN_CALL();LEAN_CHECK(!taken&&p->physics.submode==0);
 p->reset.value_390=3;
 LEAN_CALL();LEAN_CHECK(!taken&&p->physics.submode==0);
 p->reset.value_390=0;packet.second=(31u<<12)|63u;
 LEAN_CALL();LEAN_CHECK(!taken&&p->physics.submode==0);
 packet.second=31u<<6;
 p->physics.ground_lean.phase=3;p->physics.ground_lean.first=1.0f;
 p->physics.ground_lean.second=2.0f;p->physics.ground_lean.third=3.0f;
 p->physics.ground_lean.flag=1;p->reset.physics_3c0=1.0f;
 LEAN_CALL();LEAN_CHECK(taken&&p->physics.mode==0&&p->physics.submode==1&&p->animation_state_398==1&&
  !p->physics.ground_lean.phase&&!p->physics.ground_lean.flag&&!p->physics.ground_lean.first&&
  !p->physics.ground_lean.second&&!p->physics.ground_lean.third&&!p->reset.physics_3c0);
 struct ssx3_menu_animation_node *n=a->lists[2].head;
 LEAN_CHECK(n&&a->current[2]==0x18u&&n->identifier==0x18u&&n->channel[0].enabled);
 lean->current=0.375f;
 RIDER_SAMPLE(1.0f);
 LEAN_CHECK(n->channel[0].time==ssx3_native_original_mul_f32(n->channel[0].end_time,0.375f)&&!n->events_wrapped);
 float sample=n->channel[0].time;
 RIDER_SAMPLE(3.0f);LEAN_CHECK(n->channel[0].time==sample);
 /*An explicit different submode request exercises the genuine exit,
  * not the missing381B0 update or its gameplay transition decision. */
 t->lean_exit_rate=2.0f;wake->current=0.25f;wake->target=1.0f;lean->target=1.0f;
 e=ssx3_player_physics_change_submode(p,s,0);if(e)goto done;
 LEAN_CHECK(p->physics.submode==0&&!p->animation_state_398&&!wake->target&&wake->current==0.25f&&
  wake->step==0x1.111112p-5f&&!lean->target&&lean->current==0.375f&&lean->step==0x1.111112p-5f);
 /*Signed -32 must select the other authored clip. An unordered projection
  * does not behave as a negative projection in the source branch. */
 p->velocity[3]=NAN;packet.second=32u<<6;
 LEAN_CALL();LEAN_CHECK(taken&&p->physics.submode==1&&p->animation_state_398==2);
 n=a->lists[2].head;LEAN_CHECK(n&&n->identifier==0x20u&&a->current[2]==0x20u);
 lean->current=0.625f;
 RIDER_SAMPLE(1.0f);
 LEAN_CHECK(n->channel[0].time==ssx3_native_original_mul_f32(n->channel[0].end_time,0.625f));
 e=ssx3_player_physics_change_submode(p,s,0);if(e)goto done;
 done:
 t->lean_exit_rate=exit_rate;
 memcpy(p->velocity,saved_velocity,sizeof saved_velocity);memcpy(p->surface_tangent,saved_tangent,sizeof saved_tangent);
 #undef LEAN_CHECK
 #undef LEAN_CALL
 #undef RIDER_SAMPLE
 if(!e)puts("PLAYER_GROUND_LEAN_PASS signed_packet_branch four_lane_projection_early_gates actual_Rider18_and20 absolute_pose_channel_sampling 36890_entry_36BB0_exit live_exit_tuning no_38690_or_381B0_dispatch");
 return e;
}
static int player_fixture_lean_begin(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="lean phase zero, metric ground entry and authored reversal completion";
 const struct ssx3_player_reset_services *s=&f->reset;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 struct ssx3_player_process *t=&f->game.process->player;
 struct ssx3_player_channel *lean=&p->channels[SSX3_PLAYER_CHANNEL_10],*wake=&p->channels[SSX3_PLAYER_WAKE_2E4];
 struct ssx3_player_channel *balance=&p->channels[SSX3_PLAYER_CHANNEL_12];
 float rate=t->lean_exit_rate,scale=p->reset.value_36c;
 float velocity[4],tangent[4];memcpy(velocity,p->velocity,sizeof velocity);memcpy(tangent,p->surface_tangent,sizeof tangent);
 struct ssx3_rider_trick_state trick=p->metrics->trick;float deadline=p->metrics->chain_deadline;
 int e=0,taken;struct ssx3_replay_input_record packet={0};
 #define BEGIN_CHECK(x) do {if(!(x)){fprintf(stderr,"Lean begin line=%d phase=%d selection=%u\n",__LINE__,p->physics.ground_lean.phase,a->current[2]);e=EIO;goto done;}}while(0)
 #define BEGIN_CALL() do {e=ssx3_player_ground_lean_begin(p,s,&packet);if(e){fprintf(stderr,"Lean begin call line=%d error=%d phase=%d selection=%u\n",__LINE__,e,p->physics.ground_lean.phase,a->current[2]);goto done;}}while(0)
 #define BEGIN_TICK() do {e=ssx3_player_animation_update(a,s->animations,s->catalog,s->random,p->load_prefix.character_mask,p->animation_filter,1.0f,s->render_world->identity_transform,p);if(e){fprintf(stderr,"Lean begin Rider line=%d error=%d selection=%u balance=%a lean=%a\n",__LINE__,e,a->current[2],balance->current,lean->current);goto done;}}while(0)
 memset(p->velocity,0,sizeof p->velocity);memset(p->surface_tangent,0,sizeof p->surface_tangent);
 p->velocity[0]=p->surface_tangent[0]=1.0f;t->lean_exit_rate=1.25f;p->reset.value_36c=1.5f;
 for(unsigned side=0;side<2;side++){
  packet.second=(side?32u:31u)<<6;
  e=ssx3_player_ground_lean(p,s,&packet,&taken);if(e)goto done;BEGIN_CHECK(taken);
  /*The six-bit neighbors straddle exactly0.5. Neutral forward with15
   * releases, while16 continues. The low12 repetition bits are irrelevant. */
  packet.first=0xfff;packet.second=16u<<6;lean->current=nextafterf(1.0f,0.0f);
  p->metrics->trick.ground_time=side?2.5f:NAN;p->metrics->chain_deadline=2.0f;
  BEGIN_CALL();BEGIN_CHECK(!p->physics.ground_lean.phase&&lean->target==1.0f&&
   lean->step==0x1.99999cp-5f&&wake->target==0.5f&&wake->step==0x1p-5f&&p->metrics->chain_deadline==2.0f);
  ssx3_player_channels_update(p->channels);BEGIN_CHECK(lean->current==1.0f);
  BEGIN_CALL();BEGIN_CHECK(p->physics.ground_lean.phase==1&&a->current[2]==(side?0x24u:0x1cu)&&
   p->metrics->trick.previous_ground==(side?2:1)&&p->metrics->trick.ground_state==(side?2:1)&&
   p->metrics->trick.ground_time==(side?2.5f:0.0f)&&p->metrics->chain_deadline==-1.0f&&
   balance->current==(side?1.0f:0.0f)&&balance->target==balance->current&&balance->step==0.0f);
  /*The authenticated dispatch is kind15 ->28480 ->27A80. Wake selects
   * three real clips; the primary clock advances and the secondary follows.
   * Balance is a distinct input to kind13 and must not drive this handler. */
  balance->current=-0.375f;wake->current=0.25f;BEGIN_TICK();
  struct ssx3_menu_animation_node *node=a->lists[2].head;
  BEGIN_CHECK(node&&node->identifier==(side?0x24u:0x1cu)&&node->channel[0].clip_selector==s->animations->selector[side?0x3a:0x30]&&
   node->channel[1].clip_selector==s->animations->selector[side?0x3c:0x31]&&node->channel[0].weight==0.5f&&node->channel[1].weight==0.5f&&
   node->channel[0].time>0.0f&&node->channel[1].time==ssx3_native_original_mul_f32(node->channel[1].end_time,
    ssx3_native_original_div_f32(node->channel[0].time,node->channel[0].end_time)));
  float advanced=node->channel[0].time;
  balance->current=-2.0f;wake->current=1.25f;BEGIN_TICK();
  BEGIN_CHECK(node->channel[0].weight==0.0f&&node->channel[1].weight==1.0f&&node->channel[0].time!=advanced&&
   node->channel[1].clip_selector==s->animations->selector[side?0x3b:0x32]);
  balance->current=-0.0f;wake->current=-0.25f;BEGIN_TICK();
  BEGIN_CHECK(node->channel[0].weight==0.0f&&node->channel[1].weight==1.0f&&
   node->channel[1].clip_selector==s->animations->selector[side?0x3c:0x31]);
  /*37790 drives the actual wake fade, then380F0's tail selects the
   * return clip. The loop advances real smoothing/Rider operations only. */
  wake->current=wake->target=0.75f;wake->step=0.0f;packet.second=0;
  unsigned release_ticks=0;taken=0;
  while(!taken&&release_ticks++<60){
   e=ssx3_player_ground_lean_release(p,s,&packet,&taken);if(e)goto done;
   BEGIN_TICK();if(!taken)ssx3_player_channels_update(p->channels);
  }
  BEGIN_CHECK(taken&&release_ticks>20&&release_ticks<60&&p->physics.ground_lean.phase==3&&
   wake->target==0.0f&&wake->current<0.5f&&lean->target==0.0f&&a->current[2]==(side?0x21u:0x19u));
  /*371B0 waits at a real active return and admits only the matching signed
   * direction above0.5. Neither decline performs the scoring finish. */
  int waiting=0,resumed=0;struct ssx3_game_random before_resume=*s->random;
  packet.second=side?49u:15u;
  e=ssx3_player_ground_lean_resume(p,s,&packet,&waiting,&resumed);if(e)goto done;
  BEGIN_CHECK(waiting&&!resumed&&p->physics.ground_lean.phase==3&&!memcmp(&before_resume,s->random,sizeof before_resume));
  packet.second=side?31u:32u;
  e=ssx3_player_ground_lean_resume(p,s,&packet,&waiting,&resumed);if(e)goto done;
  BEGIN_CHECK(waiting&&!resumed&&p->physics.ground_lean.phase==3);
  packet.second=side?48u:16u;
  e=ssx3_player_ground_lean_resume(p,s,&packet,&waiting,&resumed);if(e)goto done;
  BEGIN_CHECK(waiting&&resumed&&!p->physics.ground_lean.phase&&a->current[2]==(side?0x20u:0x18u)&&lean->target==1.0f);
  BEGIN_TICK();packet.second=16u<<6;BEGIN_CALL();
  BEGIN_CHECK(p->physics.ground_lean.phase==1&&a->current[2]==(side?0x24u:0x1cu));
  /*Signed packet neighbors straddle0.8. Exactly0.5 wake still waits;
   * its immediately smaller neighbor allows the real phase transition. */
  wake->current=wake->target=0.5f;wake->step=0.0f;
  packet.second=side?24u:40u;
  e=ssx3_player_ground_lean_release(p,s,&packet,&taken);if(e)goto done;
  BEGIN_CHECK(!taken&&wake->target==0.5f&&!p->physics.ground_lean.third);
  packet.second=side?25u:39u;
  e=ssx3_player_ground_lean_release(p,s,&packet,&taken);if(e)goto done;
  BEGIN_CHECK(!taken&&wake->target==0.0f&&p->physics.ground_lean.phase==1);
  wake->current=nextafterf(0.5f,0.0f);
  e=ssx3_player_ground_lean_release(p,s,&packet,&taken);if(e)goto done;
  BEGIN_CHECK(taken&&p->physics.ground_lean.phase==3);
  packet.second=side?48u:16u;
  e=ssx3_player_ground_lean_resume(p,s,&packet,&waiting,&resumed);if(e)goto done;
  BEGIN_CHECK(waiting&&resumed&&!p->physics.ground_lean.phase);
  packet.second=16u<<6;BEGIN_CALL();BEGIN_TICK();
  BEGIN_CHECK(p->physics.ground_lean.phase==1);
  /*Fresh numeric contact inputs produce a real stance reversal, followed
   * by the unedited recovery clip's natural63 ->27620 ->1C/24 completion. */
  p->velocity[0]=-200.0f;p->channels[SSX3_PLAYER_BEND_284].current=0.0f;p->rotation_348=0.0f;
  e=ssx3_player_ground_lean_reverse(p,s,&taken);if(e)goto done;
  BEGIN_CHECK(taken&&a->current[2]==(side?0x1fu:0x17u)&&p->animation_state_398==(side?1:2));
  struct ssx3_game_random rng=*s->random;
  e=ssx3_player_ground_lean_reverse(p,s,&taken);if(e)goto done;
  BEGIN_CHECK(taken&&!memcmp(&rng,s->random,sizeof rng));
  unsigned ticks=0;
  while((a->current[2]==0x17u||a->current[2]==0x1fu)&&ticks++<180){BEGIN_TICK();}
  BEGIN_CHECK(ticks<180&&a->current[2]==(side?0x1cu:0x24u));
  /*The later phase1 consumer remains guarded. A real exit/reentry checks
   * the phase-zero automatic-release producer and complemented return clip. */
  e=ssx3_player_physics_change_submode(p,s,0);if(e)goto done;
  p->velocity[0]=p->surface_tangent[0]=1.0f;
  packet.second=(side?32u:31u)<<6;
  e=ssx3_player_ground_lean(p,s,&packet,&taken);if(e)goto done;BEGIN_CHECK(taken);
  packet.second=15u<<6;lean->current=0.375f;wake->target=0.25f;
  BEGIN_CALL();BEGIN_CHECK(p->physics.ground_lean.phase==3&&lean->target==0.0f&&wake->target==0.25f&&a->current[2]==(side?0x21u:0x19u));
  BEGIN_TICK();node=a->lists[2].head;
  BEGIN_CHECK(node&&node->channel[0].time==ssx3_native_original_mul_f32(node->channel[0].end_time,0.625f));
  e=ssx3_player_physics_change_submode(p,s,0);if(e)goto done;
 }
 done:
 t->lean_exit_rate=rate;p->reset.value_36c=scale;p->metrics->trick=trick;p->metrics->chain_deadline=deadline;
 memcpy(p->velocity,velocity,sizeof velocity);memcpy(p->surface_tangent,tangent,sizeof tangent);
 #undef BEGIN_CHECK
 #undef BEGIN_CALL
 #undef BEGIN_TICK
 if(!e)puts("PLAYER_LEAN_BEGIN_PASS real_36F90_channels_32760_metric_entry both_sides_kind15_28480_wake_three_clip_blend_actual_clocks 37790_timed_directional_release_real_channel_fade 371B0_active_return_wait_and_resume 368C0_stance_reverse_natural_completion9 no_scoring_finish_or_381B0_dispatch");
 return e;
}
static int player_fixture_lean_steer(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="lean steering, future Rider stance, true kind13 and ground rotation score";
 const struct ssx3_player_reset_services *s=&f->reset;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 struct ssx3_player_channel *balance=&p->channels[SSX3_PLAYER_CHANNEL_12];
 float velocity[4],tangent[4];memcpy(velocity,p->velocity,sizeof velocity);memcpy(tangent,p->surface_tangent,sizeof tangent);
 struct ssx3_rider_trick_state trick=p->metrics->trick;float deadline=p->metrics->chain_deadline;
 uint32_t state=p->reset.value_390;int e=0,taken;
 #define STEER_CHECK(x) do {if(!(x)){fprintf(stderr,"Lean steer line=%d selection=%u balance=%a stance=%u\n",__LINE__,a->current[2],balance->current,p->current_stance);e=EIO;goto done;}}while(0)
 #define STEER_TICK() do {e=ssx3_player_animation_update(a,s->animations,s->catalog,s->random,p->load_prefix.character_mask,p->animation_filter,1.0f,s->render_world->identity_transform,p);if(e){fprintf(stderr,"Lean steer Rider line=%d error=%d\n",__LINE__,e);goto done;}}while(0)
 memset(p->velocity,0,sizeof p->velocity);memset(p->surface_tangent,0,sizeof p->surface_tangent);
 p->velocity[0]=p->surface_tangent[0]=1.0f;
 for(unsigned side=0;side<2;side++){
  struct ssx3_replay_input_record packet={0,(side?32u:31u)<<6};
  e=ssx3_player_ground_lean(p,s,&packet,&taken);if(e)goto done;STEER_CHECK(taken);
  p->channels[SSX3_PLAYER_CHANNEL_10].current=1.0f;
  e=ssx3_player_ground_lean_begin(p,s,&packet);if(e)goto done;
  STEER_CHECK(p->physics.ground_lean.phase==1&&p->animation_state_398==(side?2:1));
  p->metrics->trick.rotation_primary=p->metrics->trick.score=0.0f;p->reset.value_390=1;
  float orientation[4],old_node[8];memcpy(orientation,p->orientation,sizeof orientation);
  struct ssx3_menu_animation_node *outgoing=a->lists[2].head;memcpy(old_node,outgoing->transform,sizeof old_node);
  uint8_t stance=p->current_stance;
  /*Actual signed packet axes produce a turn clip and36C10's future-only
   * stance change. These contact vectors are explicit component inputs. */
  packet.second=(p->current_stance?33u:31u)<<6;
  e=ssx3_player_ground_lean_steer(p,s,&packet,&taken);if(e)goto done;
  STEER_CHECK(taken&&a->current[2]==(side?0x25u:0x1du)&&p->current_stance==(uint8_t)!stance&&
   p->reset.value_390==2&&!memcmp(orientation,p->orientation,sizeof orientation)&&
   !memcmp(old_node,outgoing->transform,sizeof old_node)&&p->velocity[0]==1.0f&&p->surface_tangent[0]==1.0f);
  STEER_TICK();struct ssx3_menu_animation_node *node=a->lists[2].head;
  STEER_CHECK(node&&node->identifier==(side?0x25u:0x1du)&&s->animations->metadata[node->identifier].update_kind==13&&
   fabsf(node->channel[0].time-ssx3_native_original_mul_f32(node->channel[0].end_time,0.15f))<0.00001f);
  float authored_balance=balance->current;
  balance->current=-2.0f;STEER_TICK();
  STEER_CHECK(node->channel[0].time==(side?0.0f:node->channel[0].end_time));
  balance->current=authored_balance;STEER_TICK();
  /*Drive both halves through actual continuous steering.379A0 must see
   * its real produced clip/balance; no finished balance or score is supplied. */
  packet.second=side?31u:33u;unsigned turn_ticks=0;
  while((a->current[2]==0x1du||a->current[2]==0x1eu||a->current[2]==0x25u||a->current[2]==0x26u)&&turn_ticks++<200){
   e=ssx3_player_ground_lean_steer(p,s,&packet,&taken);if(e)goto done;
   STEER_TICK();ssx3_player_channels_update(p->channels);
  }
  STEER_CHECK(turn_ticks>1&&turn_ticks<200&&!taken&&a->current[2]==(side?0x1cu:0x24u)&&p->animation_state_398==(side?1:2)&&
   p->metrics->trick.ground_state==(side?2:1)&&p->metrics->trick.rotation_primary==0x1.921fb6p+1f&&
   p->metrics->trick.score>0.04999f&&p->metrics->trick.score<0.05001f);
  STEER_TICK();
  e=ssx3_player_physics_change_submode(p,s,0);if(e)goto done;
 }
 done:
 p->reset.value_390=state;p->metrics->trick=trick;p->metrics->chain_deadline=deadline;
 memcpy(p->velocity,velocity,sizeof velocity);memcpy(p->surface_tangent,tangent,sizeof tangent);
 #undef STEER_CHECK
 #undef STEER_TICK
 if(!e)puts("PLAYER_LEAN_STEER_PASS actual_37C50_packet_driven_both_half_turns_36C10_future_only_stance kind13_absolute_balance_endpoints 379A0_327B0_real_rotation_score no_full_380F0_or_packet_admission");
 return e;
}
static int player_fixture_lean_warning(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="actual lean balance to117AB0 positional speech mapping and queue";
 struct ssx3_native_sound_context *sound=f->sound;struct ssx3_player_process *t=&f->game.process->player;
 float gain=sound->settings.values[4].requested,range=t->script_listener_range;
 float curve_time=t->lean_balance_curve_seconds,bailout_time=t->lean_balance_bailout_seconds;
 int e=0,ready=0,taken=0;
 #define WARNING_CHECK(x) do {if(!(x)){fprintf(stderr,"Lean warning line=%d error=%d\n",__LINE__,e);e=EIO;goto done;}}while(0)
 e=ssx3_sound_speech_voice_ready(&sound->speech,1,&ready);if(e)goto done;WARNING_CHECK(!ready);
 e=ssx3_sound_speech_voice_ready(&sound->speech,0,&ready);if(e)goto done;WARNING_CHECK(ready);
 uint16_t sequence=sound->process->speech_schedule.sequence;
 sound->settings.values[4].requested=0.0f;
 e=ssx3_player_lean_warning(sound,p,f->inputs.service_data);if(e)goto done;
 WARNING_CHECK(sequence==sound->process->speech_schedule.sequence);
 sound->settings.values[4].requested=1.0f;t->script_listener_range=0.0f;
 e=ssx3_player_lean_warning(sound,p,f->inputs.service_data);if(e)goto done;
 WARNING_CHECK(sequence==sound->process->speech_schedule.sequence);
 t->script_listener_range=100000.0f;t->lean_balance_curve_seconds=1.0f;t->lean_balance_bailout_seconds=100.0f;
 e=ssx3_player_physics_change_mode(p,&f->reset,0);
 if(!e)e=ssx3_player_physics_change_submode(p,&f->reset,0);if(e)goto done;
 struct ssx3_replay_input_record packet={0,31u<<6};
 e=ssx3_player_ground_lean(p,&f->reset,&packet,&taken);if(e)goto done;WARNING_CHECK(taken);
 for(unsigned i=0;p->physics.ground_lean.phase==0&&i<100;i++){
  e=ssx3_player_ground_lean_begin(p,&f->reset,&packet);if(e)goto done;
  ssx3_player_channels_update(p->channels);e=player_fixture_rider_tick(f,p);if(e)goto done;
 }
 WARNING_CHECK(p->physics.ground_lean.phase==1);
 size_t before=0,after=0;e=ssx3_speech_player_entity_outstanding(p->speech_entity,&before);if(e)goto done;
 packet.second=31u;
 for(unsigned i=0;i<150;i++){
  e=ssx3_player_ground_lean_balance(p,&f->reset,&packet,&taken);if(e)goto done;WARNING_CHECK(!taken);
  ssx3_player_channels_update(p->channels);e=player_fixture_rider_tick(f,p);if(e)goto done;
 }
 struct ssx3_sound_speech_mapping *mapping=NULL;
 for(unsigned i=0;i<10;i++)if(sound->speech.timers[i].active&&sound->speech.timers[i].voice==0&&sound->speech.timers[i].event==0x20b8)mapping=&sound->speech.timers[i];
 unsigned selection=f->inputs.characters->active_selections[p->selection_index];
 const struct ssx3_character_selection *character=&f->inputs.service_data->current_selections[selection];
 WARNING_CHECK(mapping&&mapping->entity==p->speech_entity&&mapping->category==character->character&&mapping->remaining==180);
 e=ssx3_speech_player_entity_outstanding(p->speech_entity,&after);if(e)goto done;WARNING_CHECK(after==before+1);
 unsigned found=0;
 for(unsigned i=0;i<16;i++){
  const struct ssx3_speech_pending_event *event=&sound->process->speech_schedule.pending[i];
  if(event->active&&event->request.event_id==UINT32_C(0x010020b8)){
   WARNING_CHECK(event->request.parameter_count==1&&(uint32_t)event->request.parameters[0]==ssx3_player_speech_character_mask(character->character,character->variant));++found;
  }
 }
 WARNING_CHECK(found==1);
 sequence=sound->process->speech_schedule.sequence;
 e=ssx3_player_lean_warning(sound,p,f->inputs.service_data);if(e)goto done;
 WARNING_CHECK(sequence==sound->process->speech_schedule.sequence&&mapping->remaining==180);
 done:
 sound->settings.values[4].requested=gain;t->script_listener_range=range;
 t->lean_balance_curve_seconds=curve_time;t->lean_balance_bailout_seconds=bailout_time;
 #undef WARNING_CHECK
 if(!e)puts("PLAYER_LEAN_WARNING_PASS actual_balance_to_117AB0 live_speech_stream_readiness muted_and_no_listener_decline real_GameView_distance mapped_character_mask positional_Player_loan duplicate_suppression queue_admission_not_warning_playback");
 return e;
}
static int player_fixture_lean_balance(struct player_speech_fixture *f,struct ssx3_player *p,struct ssx3_command_banks *banks)
{
 f->stage="lean balance curves, actual wake smoothing and complete bailout";
 const struct ssx3_player_reset_services *s=&f->reset;struct ssx3_player_process *t=&f->game.process->player;
 struct ssx3_player_balance_curve curves[2];memcpy(curves,t->lean_balance_curve,sizeof curves);
 float ramp=t->lean_balance_ramp_seconds,blend=t->lean_balance_curve_seconds,bailout=t->lean_balance_bailout_seconds;
 float scale=p->reset.value_36c,gain=f->sound->settings.values[4].requested;
 struct ssx3_rider_trick_state trick=p->metrics->trick;float deadline=p->metrics->chain_deadline;
 struct ssx3_player_human *other=NULL;int e=0,taken=0;
 #define BALANCE_CHECK(x) do {if(!(x)){fprintf(stderr,"Lean balance line=%d error=%d\n",__LINE__,e);e=EIO;goto done;}}while(0)
 #define BALANCE_CALL(q) do {e=ssx3_player_ground_lean_balance(q,s,&packet,&taken);if(e)goto done;BALANCE_CHECK(!taken);}while(0)
 p->reset.value_36c=1.0f;t->lean_balance_curve_seconds=1.0f;t->lean_balance_bailout_seconds=100.0f;
 /*Real mutable speech setting declines117AB0 here; this fixture has not
  * constructed views yet. Its positive mapping is checked with real views below. */
 f->sound->settings.values[4].requested=0.0f;
 for(unsigned side=0;side<2;side++){
  struct ssx3_replay_input_record packet={0,(side?32u:31u)<<6};
  e=ssx3_player_ground_lean(p,s,&packet,&taken);if(e)goto done;BALANCE_CHECK(taken);
  p->channels[SSX3_PLAYER_CHANNEL_10].current=1.0f;
  e=ssx3_player_ground_lean_begin(p,s,&packet);if(e)goto done;
  struct ssx3_player_channel *wake=&p->channels[SSX3_PLAYER_WAKE_2E4];
  wake->current=0.5f;packet.second=side?33u:31u;
  BALANCE_CALL(p);
  BALANCE_CHECK(fabsf(wake->target-0.508333325f)<0.0000001f&&fabsf(wake->step-0.00672222255f)<0.00000001f);
  for(unsigned i=0;i<150;i++){
   ssx3_player_channels_update(p->channels);BALANCE_CALL(p);
   e=player_fixture_rider_tick(f,p);if(e)goto done;
  }
  BALANCE_CHECK(wake->current==1.0f&&wake->target==1.0f&&p->physics.ground_lean.first>2.5f&&p->physics.ground_lean.second>0.0f);
  /*Late input uses the dominant magnitude and strict half threshold. */
  packet.second=16u<<6;BALANCE_CALL(p);BALANCE_CHECK(wake->target==1.0f);
  packet.second=15u<<6;BALANCE_CALL(p);BALANCE_CHECK(wake->target==0.0f&&wake->step==ssx3_native_original_mul_f32(t->lean_exit_rate,0x1.111112p-6f));
  wake->current=0.0f;packet.second=0;BALANCE_CALL(p);BALANCE_CHECK(!p->physics.ground_lean.second&&wake->target==0.0f);
  /*At an exactly repeated first X,36A00 takes the interpolation and keeps
   * its original0/0 result. A newly added endpoint clamp would hide this bug. */
  t->lean_balance_curve[0].point[1][0]=0.0f;BALANCE_CALL(p);BALANCE_CHECK(isnan(wake->step));
  memcpy(t->lean_balance_curve,curves,sizeof curves);
  wake->current=NAN;BALANCE_CALL(p);BALANCE_CHECK(isnan(wake->step)&&!p->physics.ground_lean.second);
  wake->current=0.0f;wake->step=0.0f;
  e=ssx3_player_physics_change_submode(p,s,0);if(e)goto done;
 }
 /*A second real loaded Human takes the complete terminal bailout. Its
  * speech gain is deliberately muted, while crash voice, Rider pose, Replay
  * result, WScript and Physics transitions execute on retained owners. */
 e=ssx3_player_human_create(&other,&f->inputs);if(e)goto done;
 e=player_fixture_load_human(f,other,banks,s);if(e)goto done;
 struct ssx3_player *q=&other->player;
 e=ssx3_player_physics_change_mode(q,s,0);if(!e)e=ssx3_player_physics_change_submode(q,s,0);if(e)goto done;
 struct ssx3_replay_input_record packet={0,31u<<6};
 e=ssx3_player_ground_lean(q,s,&packet,&taken);if(e)goto done;BALANCE_CHECK(taken);
 q->channels[SSX3_PLAYER_CHANNEL_10].current=1.0f;
 e=ssx3_player_ground_lean_begin(q,s,&packet);if(e)goto done;
 q->channels[SSX3_PLAYER_WAKE_2E4].current=1.0f;packet.second=0;t->lean_balance_bailout_seconds=0.025f;
 BALANCE_CALL(q);
 int32_t events=f->world_scripts.event_count;
 e=ssx3_player_ground_lean_balance(q,s,&packet,&taken);if(e)goto done;
 BALANCE_CHECK(taken&&!q->physics.input_failure&&q->physics.mode==2&&q->physics.submode==8&&
  !q->reset.value_390&&!q->animation_state_398&&f->world_scripts.event_count==events+1&&
  f->world_scripts.events[events].kind==SSX3_WSCRIPT_WIPEOUT);
 for(unsigned i=0;i<64;i++){
  struct ssx3_sound_bank_monitor *monitor=&f->sound->inherited.monitors[i];
  if(monitor->attachment_owner==&q->speech_entity->owner){
   struct ssx3_sound_monitor_outcome outcome={0};e=ssx3_sound_monitor_reset(&f->sound->inherited,monitor,&outcome);if(e)goto done;
  }
 }
 e=ssx3_player_physics_change_submode(q,s,13);if(e)goto done;
 BALANCE_CHECK(q->physics.submode==13);

 e=0;
 done:
 memcpy(t->lean_balance_curve,curves,sizeof curves);t->lean_balance_ramp_seconds=ramp;t->lean_balance_curve_seconds=blend;t->lean_balance_bailout_seconds=bailout;
 f->sound->settings.values[4].requested=gain;p->reset.value_36c=scale;p->metrics->trick=trick;p->metrics->chain_deadline=deadline;
 if(other){int close=ssx3_player_human_close(&other);if(!e)e=close;}
 #undef BALANCE_CALL
 #undef BALANCE_CHECK
 if(!e)puts("PLAYER_LEAN_BALANCE_PASS actual_37380_signed_packets_mutable_36A00_curves startup_clamp_dominant_late_axis live_wake_channel_and_Rider_progress both_sides NaN_repeated_coordinate_original_bug actual_second_Human_2F5B0_Rider_root_crash_voice_Replay_WScript_Physics8_Board_entry_and_exit no_full_dispatch_or_positive_wipeout_speech");
 return e;
}
static int player_fixture_reverse_stance(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="ground reverse stance, Rider nodes and live Player orientation";
 const struct ssx3_render_world *w=f->reset.render_world;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 const unsigned channels[]={SSX3_PLAYER_BEND_260,SSX3_PLAYER_CHANNEL_1,SSX3_PLAYER_BEND_278,
  SSX3_PLAYER_BEND_284,SSX3_PLAYER_CHANNEL_12};
 /*Produce a real outgoing fade here: the longer balance operation has
  * already retired earlier nodes through normal Rider updates. */
 int taken,e=ssx3_player_initial_animation_select(&p->load_prefix.animation,f->reset.animations,
  f->reset.catalog,f->reset.random,p->load_prefix.character_mask,a->current[2]==0x1cu?0x24u:0x1cu,w->identity_transform);
 if(e)return e;
 struct ssx3_menu_animation_node *head=a->lists[2].head,*outgoing=head?head->next:NULL;
 if(!outgoing)return ENODATA;
 float original[16];memcpy(original,p->transform,sizeof original);
 float pos[4];memcpy(pos,p->motion.position,sizeof pos);
 uint8_t stance=p->current_stance;
 uint8_t head_enabled=head->transform_enabled,outgoing_enabled=outgoing->transform_enabled;
 uint32_t selection=a->current[2];
 /*Explicit distinct translations check that existing nodes turn too. */
 head->transform[0]=3;head->transform[1]=4;
 outgoing->transform[0]=5;outgoing->transform[1]=6;
 for(unsigned i=0;i<sizeof channels/sizeof *channels;i++){
  struct ssx3_player_channel *c=&p->channels[channels[i]];
  c->current=(float)i+1;c->target=-(float)i-2;c->step=0.125f;
 }
 memcpy(p->surface_tangent,(const float[4]){0,0,0,1},sizeof p->surface_tangent);
 memcpy(p->surface_lateral,(const float[4]){7,8,9,10},sizeof p->surface_lateral);
 memcpy(p->velocity,(const float[4]){0,0,0,-0x1.bc71c8p+6f},sizeof p->velocity);
 e=ssx3_player_reverse_stance(p,w,&taken);if(e)return e;
 if(taken||p->current_stance!=stance||memcmp(original,p->transform,sizeof original))return EIO;
 p->channels[SSX3_PLAYER_BEND_284].current=-0.0f;
 p->velocity[3]=nextafterf(-0x1.bc71c8p+6f,0);
 e=ssx3_player_reverse_stance(p,w,&taken);if(e)return e;
 if(taken||p->current_stance!=stance||memcmp(original,p->transform,sizeof original))return EIO;
 p->velocity[3]=-0x1.bc71c8p+6f;
 e=ssx3_player_reverse_stance(p,w,&taken);if(e)return e;
 if(!taken||p->current_stance==stance||a->transform_enabled!=p->current_stance||
    a->lists[2].head!=head||head->next!=outgoing||a->current[2]!=selection||
    head->transform_enabled!=head_enabled||outgoing->transform_enabled!=outgoing_enabled||
    fabsf(head->transform[0]+3)>0.00002f||fabsf(head->transform[1]+4)>0.00002f||
    fabsf(outgoing->transform[0]+5)>0.00002f||fabsf(outgoing->transform[1]+6)>0.00002f||
    memcmp(pos,p->motion.position,sizeof pos)||p->velocity[3]!=-0x1.bc71c8p+6f)return EIO;
 for(unsigned i=0;i<3;i++){
  if(fabsf(original[i]+p->transform[i])>0.00001f||fabsf(original[4+i]+p->transform[4+i])>0.00001f||
     fabsf(original[8+i]-p->transform[8+i])>0.00001f)return EIO;
 }
 if(p->surface_tangent[3]!=-1||p->surface_lateral[0]!=-7||p->surface_lateral[3]!=-10)return EIO;
 for(unsigned i=0;i<sizeof channels/sizeof *channels;i++){
  const struct ssx3_player_channel *c=&p->channels[channels[i]];
  if(c->current!=(i==3?0.0f:-(float)i-1)||c->target!=(float)i+2||c->step!=0.125f)return EIO;
 }
 /*Unordered takes the real turn, without sanitizing velocity. */
 p->velocity[3]=NAN;
 e=ssx3_player_reverse_stance(p,w,&taken);if(e)return e;
 if(!taken||p->current_stance!=stance||!isnan(p->velocity[3])||
    fabsf(head->transform[0]-3)>0.00003f||fabsf(outgoing->transform[1]-6)>0.00003f)return EIO;
 puts("PLAYER_REVERSE_STANCE_PASS four_lane_gate original_half_turn Player_matrix_and_outgoing_Rider_nodes stance_and_channels explicit_contact_inputs no_ground_packet_dispatch");
 return 0;
}
