static int start_packet(struct ssx3_player_human *human,struct ssx3_native_replay *replay,int axis,unsigned count)
{
 /* Explicit serialized input to the real RLE recorder/playback, not a
  * fabricated physical-controller event or Replay timeline advancement. */
 ssx3_replay_input_channel_reset(human->replay_input);
 struct ssx3_replay_input_record packet={((uint32_t)axis&63u)<<12,0};
 for(unsigned i=0;i<count;i++){int e=ssx3_replay_input_record(human->replay_input,replay,&packet);if(e)return e;}
 return 0;
}
static int player_fixture_speed_limit(struct player_speech_fixture *f,struct ssx3_player *p,struct ssx3_player *q)
{
 f->stage="loaded Humans speed producer and real boost levels";
 struct ssx3_player_process *t=&f->game.process->player;
 float table[2][3][4][2];memcpy(table,t->speed_table,sizeof table);
 float old_p=p->speed_limit_350,old_q=q->speed_limit_350;
 uint32_t value_p=p->reset.value_600,value_q=q->reset.value_600;
 int32_t selection=p->selection_index;
 uint32_t tick=f->game.players->tick;int32_t state_ticks=f->game.players->state_ticks;
 int e=0;
 if(p->physics.mode!=3||q->physics.mode!=3||p->camera_scalar_368!=1||q->camera_scalar_368!=0.625f)return EINVAL;
 p->speed_limit_350=q->speed_limit_350=0;
 e=ssx3_player_update_speed_limit(p);if(!e)e=ssx3_player_update_speed_limit(q);if(e)goto done;
 if(p->speed_limit_350||q->speed_limit_350){e=EIO;goto done;}
 /*The original36520 initializer is a component input, not a fabricated
  * call from the unfinished manager/frame or presumed game startup. */
 ssx3_player_speed_table_initialize(t);
 e=ssx3_player_update_speed_limit(p);if(!e)e=ssx3_player_update_speed_limit(q);if(e)goto done;
 float first=p->speed_limit_350,second=q->speed_limit_350;
 if(!(first>second&&second>0)||fabsf(first-second-27.777786f)>0.001f||
    p->reset.value_600||q->reset.value_600){e=EIO;goto done;}
 /*Both loaded actors read the SAME live table, rather than cached copies. */
 for(unsigned i=0;i<2;i++)for(unsigned j=0;j<3;j++)for(unsigned k=0;k<4;k++)for(unsigned l=0;l<2;l++)
  t->speed_table[i][j][k][l]+=20;
 p->speed_limit_350=q->speed_limit_350=0;
 e=ssx3_player_update_speed_limit(p);if(!e)e=ssx3_player_update_speed_limit(q);if(e)goto done;
 if(fabsf(p->speed_limit_350-first-55.55557f)>0.001f||fabsf(q->speed_limit_350-second-55.55557f)>0.001f){e=EIO;goto done;}
 /*An admission error has consumed no state. Repairing the selection may
  * retry this producer, unlike the effectful input/special operations. */
 float published=p->speed_limit_350;p->selection_index=-1;p->reset.value_600=97;
 e=ssx3_player_update_speed_limit(p);
 if(e!=EINVAL||p->speed_limit_350!=published||p->reset.value_600!=97){e=EIO;goto done;}
 p->selection_index=selection;e=ssx3_player_update_speed_limit(p);if(e)goto done;
 if(p->reset.value_600||f->game.players->tick!=tick||f->game.players->state_ticks!=state_ticks){e=EIO;goto done;}
 done:
 p->selection_index=selection;p->speed_limit_350=old_p;q->speed_limit_350=old_q;
 p->reset.value_600=value_p;q->reset.value_600=value_q;memcpy(t->speed_table,table,sizeof table);
 if(e)fprintf(stderr,"Player speed: error=%d\n",e);
 else puts("PLAYER_SPEED_LIMIT_PASS two_loaded_Humans retained_character_current_stat_and_material_owners actual_distinct_boost_levels zero_BSS_then_explicit_36520_component_input shared_mutable_coefficients real_350_600_publication admission_error_no_clock_advance no_full_frame_or_ground_packet_acceptance");
 return e;
}
static int player_fixture_air_rotation(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="actual submode5 entry, angular stat/rates, live pose consumer and exit";
 const struct ssx3_player_reset_services *s=&f->reset;
 struct ssx3_player_process *t=&f->game.process->player;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 float animation=t->air_rotation_animation_multiplier;t->air_rotation_animation_multiplier=1.0f;
 int e=0;
 #define AIR_CHECK(x) do {if(!(x)){fprintf(stderr,"Air rotation line=%d submode=%d error=%d\n",__LINE__,p->physics.submode,e);e=EIO;goto done;}}while(0)
 static const float input[4][2]={{0,0},{1,0},{-0.25f,0},{0,-1}};
 for(unsigned i=0;i<4;i++){
  e=ssx3_player_physics_change_submode(p,s,13);if(e)goto done;
  e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,p->load_prefix.character_mask,5,s->render_world->identity_transform);if(e)goto done;
  e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,p->load_prefix.character_mask,6,s->render_world->identity_transform);if(e)goto done;
  e=ssx3_player_physics_change_mode(p,s,1);if(e)goto done;
  p->channels[SSX3_PLAYER_ANIMATION_314].current=input[i][0];
  p->channels[SSX3_PLAYER_ANIMATION_320].current=input[i][1];
  float rate=3.0f;memcpy(&a->lists[2].head->transform_parameter,&rate,4);
  float gain=a->lists[2].head->gain;
  e=ssx3_player_physics_change_submode(p,s,5);if(e)goto done;
  struct ssx3_player_rotation_pose *r=&p->physics.rotation_pose;
  AIR_CHECK(p->physics.submode==5&&r->selection==-1&&r->trick_phase==0&&r->next_time==1.0e30f);
  memcpy(&rate,&a->lists[2].head->transform_parameter,4);
  if(!i)AIR_CHECK(!r->phase&&r->state==3&&!p->rotation_348&&!p->rotation_34c&&rate==3.0f);
  else{
   AIR_CHECK(r->phase==1&&!r->state&&rate>0.0f&&a->lists[2].head->gain==gain);
   if(i==1)AIR_CHECK(p->rotation_348==s->render_world->player_rotation_speed_scale&&p->rotation_34c==0.0f&&rate==1.0f&&r->angle_goal[1]==0x1.921fb6p+1f);
   if(i==2)AIR_CHECK(p->rotation_348==t->air_rotation_minimum&&r->angle_goal[1]==-0x1.921fb6p+1f);
   if(i==3)AIR_CHECK(p->rotation_348==0.0f&&p->rotation_34c>0.0f&&r->angle_goal[0]==-0x1.921fb6p+2f);
  }
  /*Explicit intermediate angular inputs to the real3CAB0 pose consumer;
   * this does not claim the still-unconverted airborne frame produced them. */
  r->angle_current[0]=0.25f;r->angle_current[1]=-0.125f;
  e=player_fixture_rider_tick(f,p);if(e)goto done;
  e=ssx3_player_compose_pose(p,a->scene,s->render_world);if(e)goto done;
  float orientation[4];memcpy(orientation,p->orientation,sizeof orientation);
  e=ssx3_player_physics_change_submode(p,s,0);if(e)goto done;
  AIR_CHECK(p->physics.submode==0&&a->current[1]==0x1b6u&&memcmp(orientation,p->orientation,sizeof orientation)&&
   !p->channels[SSX3_PLAYER_ANIMATION_314].current&&!p->channels[SSX3_PLAYER_ANIMATION_314].target&&!p->channels[SSX3_PLAYER_ANIMATION_314].step&&
   !p->channels[SSX3_PLAYER_ANIMATION_320].current&&!p->channels[SSX3_PLAYER_ANIMATION_320].target&&!p->channels[SSX3_PLAYER_ANIMATION_320].step&&p->rotation_34c==0.0f);
  if(i==1)AIR_CHECK(p->rotation_348==0x1.f6a7a2p+2f);
  if(i==2)AIR_CHECK(p->rotation_348==-0x1.2d97c8p+2f);
  if(i==0||i==3)AIR_CHECK(p->rotation_348==0.0f);
 }
 e=ssx3_player_reset(p,s);
 done:t->air_rotation_animation_multiplier=animation;
 #undef AIR_CHECK
 if(!e)puts("PLAYER_AIR_ROTATION_PASS actual_3C810_571C0_channel_to_rate_goals_Rider_playback_parameter shared_3C700_3CAB0_pose actual_3F1C0_root_publication_quantized_rates_channel_clear exit_reset_reuse intermediate_angle_inputs_not_full_airborne_frame_or_jump_dispatch");
 return e;
}
static int player_fixture_jump_sound(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="actual LAND jump/crash Sound and retained event queue";
 struct ssx3_native_sound_context *o=f->sound;int e,loaded=0;
 e=ssx3_native_sound_context_world_land(o,&loaded);if(e)return e;if(!loaded)return ENODATA;
 int32_t replay=f->game.replay->state,material=p->surface_material_index;
 float vertical=p->vertical_speed;int32_t depth=o->inherited.context.depth;
 f->game.replay->state=15;
 e=ssx3_player_physics_change_mode(p,&f->reset,1);if(e)goto done;
 p->surface_material_index=0;p->vertical_speed=0.0f;
 for(unsigned i=0;i<2;i++){
  e=ssx3_sound_player_jump(o,p,&f->reset);if(e)goto done;
  if(o->player_jump_handle<0||o->inherited.context.depth!=depth||p->rider_sound->active||
    !o->player_sound_enabled[p->selection_index]){e=EIO;goto done;}
  struct ssx3_sound_bank_monitor *m=NULL;
  e=ssx3_sound_inherited_find_monitor(&o->inherited,1,o->player_jump_handle,&m);if(e)goto done;
  if(!m||m->instrument!=2||m->volume!=(i?127:64)||
     m->attachment_owner!=&p->speech_entity->owner||m->bank_slot!=o->inherited.effects.states[10].bank_slot){e=EIO;goto done;}
  if(i){
   e=ssx3_sound_player_queue_add(o,3,o->player_jump_handle,-1,0,0);if(e)goto done;
   int found=0;e=ssx3_sound_player_queue_contains(o,3,0,&found);if(e)goto done;if(!found){e=EIO;goto done;}
   e=ssx3_sound_player_queue_update(o);if(e)goto done;
   e=ssx3_sound_player_queue_contains(o,3,0,&found);if(e)goto done;if(!found){e=EIO;goto done;}
  }
  struct ssx3_sound_monitor_outcome outcome={0};e=ssx3_sound_monitor_reset(&o->inherited,m,&outcome);if(e)goto done;
  p->vertical_speed=1.0f;
 }
 /*Dead native handle is discarded by1115D0 rather than made live by the queue. */
 e=ssx3_sound_player_queue_update(o);if(e)goto done;
 {int found=1;e=ssx3_sound_player_queue_contains(o,3,0,&found);if(e)goto done;if(found){e=EIO;goto done;}}
 p->surface_material_index=2;
 e=ssx3_sound_player_crash(o,p,&f->reset);if(e)goto done;
 {struct ssx3_sound_bank_monitor *m=NULL;
  for(unsigned i=0;i<64;i++)if(o->inherited.monitors[i].mode==1&&o->inherited.monitors[i].instrument==9&&
    o->inherited.monitors[i].attachment_owner==&p->speech_entity->owner)m=&o->inherited.monitors[i];
  if(!m||m->bank_slot!=o->inherited.effects.states[10].bank_slot){e=EIO;goto done;}
  struct ssx3_sound_monitor_outcome outcome={0};e=ssx3_sound_monitor_reset(&o->inherited,m,&outcome);if(e)goto done;
 }
 done:
 p->surface_material_index=material;p->vertical_speed=vertical;f->game.replay->state=replay;
 if(!e)e=ssx3_player_reset(p,&f->reset);
 if(!e)puts("PLAYER_JUMP_SOUND_PASS actual_WORLD_LAND_bank10 positional_jump_and_crash voices_monitor_Player_loans volume_clamp real_event_ring_live_query_retire no_full_jump_or_bailout_dispatch");
 return e;
}
static int player_fixture_jump_scoring(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="complete scoring finalizers and lean jump with retained native parents";
 int e=0,taken=0;struct ssx3_native_replay *r=f->game.replay;
 int32_t saved_state=r->state;struct ssx3_game_mode_selection *mode=&f->game.process->game_mode.selection;
 int32_t category=mode->category,session=mode->session;
 struct ssx3_rider_metrics *m=p->metrics;float result;
 #define JUMP_CHECK(x) do{if(!(x)){fprintf(stderr,"Jump/scoring line=%d error=%d\n",__LINE__,e);e=EIO;goto done;}}while(0)
 r->state=15;mode->category=0;mode->session=0;
 /* Real scalar trick inputs, real descriptor/text/queue/history consumers. */
 ssx3_rider_metrics_clear_trick(m);ssx3_rider_metrics_clear_chain(m);
 uint32_t count=m->statistics.source_108,rotation=m->statistics.rotation_degrees[0];
 int32_t score=m->statistics.total_score,events=f->world_scripts.event_count;
 m->trick.score=1.0f;m->trick.multiplier=2.0f;m->trick.rotation_primary=0x1.921fb6p+1f;
 e=ssx3_player_finish_jump_score(p,1,0,&result);if(e)goto done;
 JUMP_CHECK(result==1.0f&&m->statistics.total_score==score+20000&&m->statistics.source_108==count+1&&
  m->statistics.rotation_degrees[0]==rotation+180&&m->chain_count==1&&m->history_cursor==1&&
  m->hud[0].kind==0&&m->hud[0].text[0]&&m->hud[24].kind==24&&
  f->world_scripts.event_count==events+1&&f->world_scripts.events[events].kind==SSX3_WSCRIPT_TRICK&&
  m->trick.flags[0]==1&&!m->trick.flags[1]&&m->trick.score==0.0f);
 /* Exercise the live category4 route through actual kind13/profile owners.
  * BSS next-threshold0 is retained; the separate career initializer is not
  * synthesized in this fixture or in Player construction. */
 mode->category=4;mode->session=0;
 uint32_t awards=f->game.process->rider_awards.progress_total;
 m->trick.score=1.0f;
 e=ssx3_player_finish_lean_score(p,&result);if(e)goto done;
 int notice=0;for(size_t i=0;i<m->hud_count;i++)if(m->hud[i].kind==47)notice=1;
 JUMP_CHECK(result==1.0f&&f->game.process->rider_awards.progress_total==awards+20&&notice);
 mode->category=0;
 /*353B0 clears the nonzero trick owner, preserving the independent chain. */
 ssx3_rider_metrics_clear_trick(m);m->trick.ground_state=2;m->trick.flags[1]=1;
 m->trick.rotation_primary=0x1.921fb6p+0f;m->trick.value_64=7.0f;m->trick.secondary_time=3.0f;
 uint32_t old_chain=m->chain_count,old_history=m->history_cursor;
 e=ssx3_player_finish_wall_score(p,&result);if(e)goto done;
 JUMP_CHECK(m->trick.ground_state==0&&!m->trick.flags[1]&&m->trick.rotation_primary==0.0f&&
  m->trick.value_64==-1.0f&&m->trick.secondary_time==0.0f&&m->chain_count==old_chain&&m->history_cursor==old_history);
 for(unsigned side=0;side<2;side++){
  e=ssx3_player_reset(p,&f->reset);if(e)goto done;
  e=ssx3_player_physics_change_mode(p,&f->reset,0);if(e)goto done;
  e=ssx3_player_physics_change_submode(p,&f->reset,0);if(e)goto done;
  struct ssx3_replay_input_record packet={0,(side?33u:31u)<<6};
  e=ssx3_player_ground_lean(p,&f->reset,&packet,&taken);if(e)goto done;JUMP_CHECK(taken);
  /*37B30 handles either active lean phase; bit17 arms before release. */
  packet.first=0x20000u;struct ssx3_game_random random=*f->reset.random;
  e=ssx3_player_ground_lean_jump(p,&f->reset,&packet,&taken);if(e)goto done;
  JUMP_CHECK(!taken&&p->physics.ground_lean.flag&&!memcmp(f->reset.random,&random,sizeof random));
  p->channels[SSX3_PLAYER_CHANNEL_12].current=side?0.75f:0.25f;
  p->speed_limit_350=2000.0f;p->surface_material_index=0;
  memcpy(p->surface_normal,f->reset.render_world->unit_axes[2],sizeof p->surface_normal);
  memcpy(p->surface_previous_normal,p->surface_normal,sizeof p->surface_previous_normal);
  memcpy(p->surface_tangent,f->reset.render_world->unit_axes[1],sizeof p->surface_tangent);
  p->velocity[0]=0;p->velocity[1]=100;p->velocity[2]=p->velocity[3]=0;
  events=f->world_scripts.event_count;packet.first=0;
  e=ssx3_player_ground_lean_jump(p,&f->reset,&packet,&taken);if(e)goto done;
  JUMP_CHECK(taken&&p->physics.mode==1&&p->physics.submode==5&&
   p->load_prefix.animation.animation->current[2]==(side?0x23u:0x1bu)&&
   f->world_scripts.event_count==events+1&&f->world_scripts.events[events].kind==SSX3_WSCRIPT_JUMP&&
   p->reset.flag_608&&p->velocity[2]>0&&!p->physics.input_failure);
  struct ssx3_sound_bank_monitor *monitor=NULL;
  e=ssx3_sound_inherited_find_monitor(&f->sound->inherited,1,f->sound->player_jump_handle,&monitor);if(e)goto done;
  JUMP_CHECK(monitor&&monitor->attachment_owner==&p->speech_entity->owner);
  struct ssx3_sound_monitor_outcome outcome={0};e=ssx3_sound_monitor_reset(&f->sound->inherited,monitor,&outcome);if(e)goto done;
  if(!side){
   struct ssx3_player_ground_contact contact={.surface_index=0};
   memcpy(contact.point,p->motion.position,sizeof contact.point);
   memcpy(contact.normal,f->reset.render_world->unit_axes[2],sizeof contact.normal);
   m->trick.score=6.0f;m->trick.rotation_primary=0x1.921fb6p+1f;
   int32_t prior=m->statistics.total_score;
   e=ssx3_player_finish_landing(p,&f->reset,&f->game.process->player,0,0,0,&contact,1200.0f);if(e)goto done;
   JUMP_CHECK(m->statistics.total_score==prior+60000&&m->trick.score==0.0f&&
    ((struct ssx3_player_human *)p)->maximum_measurement>=600.0f&&p->air_stream_intensity==0.0f);
   monitor=NULL;e=ssx3_sound_inherited_find_monitor(&f->sound->inherited,1,f->sound->player_landing_handle,&monitor);if(e)goto done;
   JUMP_CHECK(monitor&&monitor->instrument==1&&monitor->volume==10&&monitor->radius==0x41f00000&&
    monitor->attachment_owner==&p->speech_entity->owner);
   e=ssx3_sound_monitor_reset(&f->sound->inherited,monitor,&outcome);if(e)goto done;
  }
  e=ssx3_player_physics_change_mode(p,&f->reset,2);if(e)goto done;
  struct ssx3_player_collision_body *board=p->motion.board;
  JUMP_CHECK(board&&p->physics.board.state==1&&
   !memcmp(p->physics.board.previous_position,p->motion.position,sizeof p->motion.position)&&
   !memcmp(p->physics.board.initial_position,p->motion.position,sizeof p->motion.position)&&
   p->contact_physics->extent==ssx3_native_original_mul_f32(120.0f,0x1.bc71c8p+4f));
  e=ssx3_player_physics_change_mode(p,&f->reset,0);if(e)goto done;
  p->velocity[2]=2.0f;p->rotation_348=3.0f;p->rotation_34c=-4.0f;
  e=ssx3_player_physics_change_mode(p,&f->reset,2);if(e)goto done;
  JUMP_CHECK(p->motion.board==board&&!p->physics.board.state&&!p->physics.board.flag&&
   p->velocity[2]==0.0f&&p->rotation_348==0.0f&&p->rotation_34c==0.0f);
 }
 done:
 mode->category=category;mode->session=session;r->state=saved_state;
 if(!e)e=ssx3_player_reset(p,&f->reset);
 if(e)fprintf(stderr,"Complete jump/scoring stage error=%d input=%d\n",e,p->physics.input_failure);
 if(!e)puts("PLAYER_JUMP_SCORING_PASS real_finalizer_descriptor_text_history_statistics_WScript actual_award_services_profile_progress lean_release_both_sides full_2CD00_order Physics1_submode5 full_2F410_explicit_contact_input LAND_voice_Player_loans_retirement_reset no_positive_World_or_full_ground_dispatch");
 #undef JUMP_CHECK
 return e;
}
static int player_fixture_ground_handoffs(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="connected lean-air, contact recovery and bailout root handoffs";
 struct ssx3_native_sound_context *sound=f->sound;const struct ssx3_player_reset_services *r=&f->reset;
 float gain=sound->settings.values[4].requested;int32_t replay=f->game.replay->state;
 sound->settings.values[4].requested=0.0f;f->game.replay->state=15;
 int e=0,taken=0;
 #define HANDOFF_CHECK(x) do{if(!(x)){fprintf(stderr,"Ground handoff line=%d error=%d\n",__LINE__,e);e=EIO;goto done;}}while(0)
 /*38690's final selection uses actual loaded Rider nodes. Numeric inputs
  * are explicit component cases, not a simulated Player or injected contact. */
 static const struct {float speed,camera,bend,special;int material;uint32_t selection;} ground_choices[]={
  {1000,0,0,0,0,5},{2000,1,0,0,0,6},{2000,1,0,0,2,7},{2000,1,0,1,0,8},
  {1000,0,0,0,4,14},{1000,1,0,0,4,15},{100,0,0.9f,0,0,13},{100,0,-0.9f,0,0,12}
 };
 for(size_t i=0;i<sizeof ground_choices/sizeof ground_choices[0];i++){
  e=ssx3_player_reset(p,r);if(e)goto done;
  e=ssx3_player_initial_animation_select(&p->load_prefix.animation,r->animations,r->catalog,r->random,
   p->load_prefix.character_mask,5,r->render_world->identity_transform);if(e)goto done;
  p->rotation_348=0.2f;p->current_stance=0;p->camera_scalar_368=ground_choices[i].special;
  p->channels[SSX3_PLAYER_BEND_260].current=0.0f;p->channels[SSX3_PLAYER_BEND_284].current=ground_choices[i].bend;
  p->channels[SSX3_PLAYER_CAMERA_290].current=ground_choices[i].camera;
  p->velocity[0]=ground_choices[i].speed;p->velocity[1]=p->velocity[2]=p->velocity[3]=0.0f;
  p->surface_material_index=ground_choices[i].material;
  e=ssx3_player_ground_select_animation(p,r,0.0f,0.0f);if(e)goto done;
  HANDOFF_CHECK(p->load_prefix.animation.animation->current[2]==ground_choices[i].selection);
 }
 for(unsigned side=0;side<2;side++){
  e=ssx3_player_reset(p,r);if(e)goto done;
  e=ssx3_player_physics_change_mode(p,r,0);if(!e)e=ssx3_player_physics_change_submode(p,r,0);if(e)goto done;
  struct ssx3_replay_input_record packet={0,(side?32u:31u)<<6};
  e=ssx3_player_ground_lean(p,r,&packet,&taken);if(e)goto done;HANDOFF_CHECK(taken);
  p->channels[SSX3_PLAYER_CHANNEL_10].current=1.0f;
  e=ssx3_player_ground_lean_begin(p,r,&packet);if(e)goto done;
  /*Explicit phase/angle component inputs exercise both actual36D30 turn
   *branches; this does not claim a full381B0 packet dispatch. */
  p->physics.ground_lean.phase=2;
  p->channels[SSX3_PLAYER_CHANNEL_12].current=side?0.1f:0.9f;
  e=ssx3_player_initial_animation_select(&p->load_prefix.animation,r->animations,r->catalog,r->random,
   p->load_prefix.character_mask,side?0x25u:0x1du,r->render_world->identity_transform);if(e)goto done;
  e=ssx3_player_physics_change_mode(p,r,1);if(e)goto done;
  e=ssx3_player_ground_lean_air(p,r,&taken);if(e)goto done;
  HANDOFF_CHECK(taken&&p->physics.mode==1&&p->physics.submode==5&&
   p->load_prefix.animation.animation->current[2]==0x11fu);
 }
 for(unsigned branch=0;branch<3;branch++){
  e=ssx3_player_reset(p,r);if(e)goto done;
  p->contact_elapsed_4d0=branch==0?-1.0f:branch==1?NAN:0.0f;
  p->rotation_348=0.0f;p->surface_normal[2]=1.0f;
  e=ssx3_player_contact_recovery(p,r,&taken);if(e)goto done;
  HANDOFF_CHECK(taken==(branch==2));
  if(branch==2)HANDOFF_CHECK(p->physics.submode==10&&p->physics.contact_recovery_phase==1);
 }
 for(unsigned branch=3;branch<=4;branch++){
  e=ssx3_player_reset(p,r);if(e)goto done;
  e=ssx3_player_physics_change_mode(p,r,0);if(!e)e=ssx3_player_physics_change_submode(p,r,0);if(e)goto done;
  p->surface_material_index=2;p->reset.value_390=branch;
  struct ssx3_player_bailout_contact contact={.normal={0,0,1,0},.strength=1.0f};
  memcpy(contact.point,p->motion.position,sizeof contact.point);
  int32_t events=f->world_scripts.event_count;
  e=ssx3_player_bailout(p,r,branch==3?0x166u:0x167u,0,2,&contact);if(e)goto done;
  HANDOFF_CHECK(p->physics.mode==2&&p->physics.submode==8&&!p->physics.input_failure&&
   !p->reset.value_390&&!p->animation_state_398&&f->world_scripts.event_count==events+1&&
   f->world_scripts.events[events].kind==SSX3_WSCRIPT_WIPEOUT);
  for(unsigned i=0;i<64;i++){
   struct ssx3_sound_bank_monitor *m=&sound->inherited.monitors[i];
   if(m->attachment_owner==&p->speech_entity->owner){struct ssx3_sound_monitor_outcome outcome={0};
    e=ssx3_sound_monitor_reset(&sound->inherited,m,&outcome);if(e)goto done;}
  }
  e=ssx3_player_physics_change_submode(p,r,13);if(e)goto done;
 }
 for(unsigned buttons=1;buttons<=3;buttons++){
  e=ssx3_player_reset(p,r);if(e)goto done;
  e=ssx3_player_physics_change_mode(p,r,0);if(!e)e=ssx3_player_physics_change_submode(p,r,0);if(e)goto done;
  uint8_t first=(uint8_t)(buttons&1u),second=(uint8_t)((buttons>>1)&1u);int active=0;
  e=ssx3_player_update_button_animation(p,r,first,second,&active);if(e)goto done;
  struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
  uint32_t initial=buttons==3?0x142u:first?0x144u-p->current_stance:0x143u+p->current_stance;
  HANDOFF_CHECK(active&&a->current[1]==initial&&a->mask[0]==UINT32_MAX&&a->mask[1]==UINT32_MAX);
  unsigned frame=0;uint32_t wanted=buttons==3?0x145u:initial==0x143u?0x146u:0x147u;
  while(a->current[0]!=wanted&&frame++<180){
   e=player_fixture_rider_tick(f,p);if(e)goto done;
   e=ssx3_player_update_button_animation(p,r,first,second,&active);if(e)goto done;
  }
  HANDOFF_CHECK(frame<180&&active&&a->current[0]==wanted);
  e=ssx3_player_update_button_animation(p,r,0,0,&active);if(e)goto done;
  HANDOFF_CHECK(a->current[0]==0x1b6u);
 }
 /*2E430/3ACD0: exercise the real special-event owner and mutable table
  *through a retained Rider. Inputs here are explicit component inputs. */
 for(unsigned kind=0;kind<5;kind++)for(unsigned side=0;side<2;side++){
  e=ssx3_player_reset(p,r);if(e)goto done;
  e=ssx3_player_physics_change_mode(p,r,0);if(!e)e=ssx3_player_physics_change_submode(p,r,0);if(e)goto done;
  p->reset.value_390=kind;p->current_stance=(uint8_t)side;
  p->channels[SSX3_PLAYER_ANIMATION_314].current=0.0f;
  p->channels[SSX3_PLAYER_ANIMATION_320].current=0.0f;
  p->reset.physics_3c0=0.0f;
  e=ssx3_player_jump_buttons(p,r,1,0,&taken);if(e)goto done;
  struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
  HANDOFF_CHECK(taken&&p->physics.submode==2&&a->current[2]==f->game.process->player.jump_animation[0][kind]&&
   p->channels[SSX3_PLAYER_CHANNEL_1].target==0.0f&&p->channels[SSX3_PLAYER_CHANNEL_1].step==0x1.111112p-5f);
  struct ssx3_game_random random_before=*r->random;
  e=ssx3_player_select_orientation_animation(p,r,f->game.process->player.jump_animation);if(e)goto done;
  HANDOFF_CHECK(!memcmp(&random_before,r->random,sizeof random_before));
  e=ssx3_player_physics_change_submode(p,r,0);if(e)goto done;
  p->reset.physics_3c0=NAN;
  e=ssx3_player_jump_buttons(p,r,1,0,&taken);if(e)goto done;
  HANDOFF_CHECK(!taken&&p->physics.submode==0&&p->reset.physics_3c0==1.0f);
  e=ssx3_player_jump_buttons(p,r,0,1,&taken);if(e)goto done;
  HANDOFF_CHECK(taken&&p->physics.submode==2&&(p->physics.effects.special.flags&0x20u));
  /*Full3AD00 held and released frames, on the SAME live jump owner. */
  const struct ssx3_replay_input_record held={0x2000u|(31u<<15),31u};
  e=ssx3_player_jump_frame(p,r,&held);if(e)goto done;
  HANDOFF_CHECK(p->physics.submode==2&&!p->physics.input_failure);
  e=player_fixture_rider_tick(f,p);if(e)goto done;
  const struct ssx3_replay_input_record released={0};
  e=ssx3_player_jump_frame(p,r,&released);if(e)goto done;
  HANDOFF_CHECK(p->physics.mode==1&&p->physics.submode==5&&!p->reset.value_390&&!p->physics.input_failure);
  for(unsigned i=0;i<64;i++){
   struct ssx3_sound_bank_monitor *monitor=&sound->inherited.monitors[i];
   if(monitor->attachment_owner==&p->speech_entity->owner){struct ssx3_sound_monitor_outcome outcome={0};
    e=ssx3_sound_monitor_reset(&sound->inherited,monitor,&outcome);if(e)goto done;}
  }
 }
 e=ssx3_player_reset(p,r);
 done:sound->settings.values[4].requested=gain;f->game.replay->state=replay;
 #undef HANDOFF_CHECK
 if(!e)puts("PLAYER_GROUND_HANDOFF_PASS actual_2E430_3ACD0_all5classes_both_stances_special_event_NaN_decline_same_selection_RNG_preserved_2E870_button_pairs_authored_Rider_events_base_transitions_36D30_both_turn_score_handoffs_38E40_elapsed_contact_decline_NaN_recovery_2F5B0_lean3_4_hips_root_real_Rider_crash_Replay_WScript_Board_exit_reset explicit_phase_inputs_no_full_ground_dispatch_or_positive_bailout_speech");
 return e;
}
