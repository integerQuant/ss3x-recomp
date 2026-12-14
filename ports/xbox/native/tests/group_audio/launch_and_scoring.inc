static int player_fixture_launch_replay(struct player_speech_fixture *f,struct ssx3_player *p,struct ssx3_player *q)
{
 f->stage="launch motion, real Replay snapshot owners and Sound Player selection";
 struct ssx3_player_process *t=&f->game.process->player;
 const struct ssx3_render_world *w=f->reset.render_world;
 struct ssx3_native_replay replay={0};int e=ssx3_native_replay_construct(&replay);if(e)return e;
 /*Explicit selection view of two real loaded Humans. This neither adopts
  * the second Human nor substitutes for the manager's production phases. */
 struct ssx3_player_manager view=*f->game.players;
 view.players[0]=p;view.players[1]=q;view.humans[0]=p;view.humans[1]=q;
 view.human_count=view.player_count=2;
 int32_t selections[2]={p->selection_index,q->selection_index},locals[2]={p->local_human_index,q->local_human_index};
 int32_t ranks[2]={p->course_rank_164,q->course_rank_164};
 uint8_t icons[2]={p->view_icon_class,q->view_icon_class},enabled[2]={p->animation_events_enabled,q->animation_events_enabled};
 p->selection_index=7;q->selection_index=9;p->local_human_index=4;q->local_human_index=6;
 p->view_icon_class=q->view_icon_class=p->animation_events_enabled=q->animation_events_enabled=1;
 p->course_rank_164=3;q->course_rank_164=1;
 #define LAUNCH_CHECK(x) do{if(!(x)){fprintf(stderr,"Launch/Replay line=%d error=%d\n",__LINE__,e);e=EIO;goto done;}}while(0)
 struct ssx3_player *selected=NULL;
 e=ssx3_sound_select_player(&view,15,-1,&selected);if(e)goto done;LAUNCH_CHECK(selected==q);
 e=ssx3_sound_select_player(&view,15,6,&selected);if(e)goto done;LAUNCH_CHECK(selected==q);
 e=ssx3_sound_select_player(&view,15,1,&selected);if(e)goto done;LAUNCH_CHECK(selected==p);
 p->animation_events_enabled=0;
 e=ssx3_sound_select_player(&view,15,-2,&selected);if(e)goto done;LAUNCH_CHECK(selected==q);
 for(int32_t state=-1;state<17;state++){
  e=ssx3_sound_select_player(&view,state,6,&selected);if(e)goto done;
  LAUNCH_CHECK(selected==((state!=0&&state<10)?p:q));
 }
 p->animation_events_enabled=1;q->course_rank_164=3;
 e=ssx3_sound_select_player(&view,15,-1,&selected);if(e)goto done;LAUNCH_CHECK(selected==p);
 /*EF890 declines before reading manager/value when its actual gates apply. */
 e=ssx3_native_replay_record_statistics(&replay,NULL,7,NULL);if(e)goto done;
 replay.state=0;
 replay.statistics_gate_60c=1;e=ssx3_native_replay_record_statistics(&replay,NULL,7,NULL);replay.statistics_gate_60c=0;if(e)goto done;
 replay.statistics_gate_60d=1;e=ssx3_native_replay_record_statistics(&replay,NULL,7,NULL);replay.statistics_gate_60d=0;if(e)goto done;
 replay.input_gate_602=1;e=ssx3_native_replay_record_statistics(&replay,NULL,7,NULL);replay.input_gate_602=0;if(e)goto done;
 replay.input_capacity_stop=1;e=ssx3_native_replay_record_statistics(&replay,NULL,7,NULL);replay.input_capacity_stop=0;if(e)goto done;
 e=ssx3_native_replay_record_statistics(&replay,&view,99,&p->metrics->statistics);if(e)goto done;
 LAUNCH_CHECK(ssx3_native_replay_record_statistics(&replay,&view,7,&p->metrics->statistics)==ENODATA);
 e=ssx3_native_replay_reset_statistics(&replay);if(e)goto done;
 LAUNCH_CHECK(ssx3_native_replay_record_statistics(&replay,&view,7,&p->metrics->statistics)==ENODATA);
 e=ssx3_replay_frames_allocate(&replay.frames);if(e)goto done;
 e=ssx3_replay_frames_rebuild_available(&replay.frames);if(e)goto done;
 struct ssx3_replay_frame *frame=ssx3_replay_frame_list_pop(&replay.frames.available);
 ssx3_replay_frame_list_append(&replay.frames.recorded,frame);
 frame->flags=0x80000201u;frame->offsets[2]=19;
 e=ssx3_native_replay_record_statistics(&replay,&view,7,&p->metrics->statistics);if(e)goto done;
 e=ssx3_native_replay_record_statistics(&replay,&view,9,&q->metrics->statistics);if(e)goto done;
 LAUNCH_CHECK(replay.statistics[0].frame==frame&&replay.statistics[1].frame==frame&&frame->flags==0x80030201u&&
  !frame->offsets[0]&&!frame->offsets[1]&&frame->offsets[2]==19&&
  !memcmp(&replay.statistics[0].value,&p->metrics->statistics,sizeof replay.statistics[0].value)&&
  !memcmp(&replay.statistics[1].value,&q->metrics->statistics,sizeof replay.statistics[1].value));
 struct ssx3_game_result changed=p->metrics->statistics;changed.wipeouts^=0x13579bdu;
 e=ssx3_native_replay_record_statistics(&replay,&view,7,&changed);if(e)goto done;
 LAUNCH_CHECK(replay.statistics[0].value.wipeouts==p->metrics->statistics.wipeouts&&ssx3_native_replay_reset_statistics(&replay)==EBUSY);
 ssx3_native_replay_release_statistics(&replay);LAUNCH_CHECK(frame->flags==0x80000201u&&!replay.statistics[0].frame&&!replay.statistics[1].frame);
 e=ssx3_native_replay_reset_statistics(&replay);if(e)goto done;
 e=ssx3_native_replay_record_statistics(&replay,&view,7,&changed);if(e)goto done;
 LAUNCH_CHECK(replay.statistics[0].value.wipeouts==changed.wipeouts&&frame->flags==0x80010201u);
 /*EF8F0/EF940 consume the actual snapshot/frame loans without a codec or
  * timeline advance. Source weights share the two initialized frame words. */
 replay.statistics_limit=2;
 struct ssx3_game_result finished=changed;finished.total_score+=1000;
 e=ssx3_native_replay_finish_statistics(&replay,&view,7,&finished,1,&f->game.process->replay_grab_seconds);if(e)goto done;
 LAUNCH_CHECK(!replay.statistics[0].frame&&frame->offsets[0]==1000&&(frame->flags&0x10000u));
 struct ssx3_replay_frame *next=ssx3_replay_frame_list_pop(&replay.frames.available);
 ssx3_replay_frame_list_append(&replay.frames.recorded,next);
 e=ssx3_native_replay_record_statistics(&replay,&view,7,&changed);if(e)goto done;
 finished.total_score+=1000;
 e=ssx3_native_replay_finish_statistics(&replay,&view,7,&finished,1,&f->game.process->replay_grab_seconds);if(e)goto done;
 /*The protected first frame is counted, but Source1F excludes it from
  * the least-weight search; the new frame loses its own highlight bit. */
 LAUNCH_CHECK(!replay.statistics[0].frame&&next->offsets[0]==2000&&!(next->flags&0x10000u)&&(frame->flags&0x10000u));
 finished=q->metrics->statistics;
 e=ssx3_native_replay_record_statistics(&replay,&view,9,&finished);if(e)goto done;
 finished.wipeout_cost+=55;
 e=ssx3_native_replay_finish_statistics(&replay,&view,9,&finished,0,&f->game.process->replay_grab_seconds);if(e)goto done;
 LAUNCH_CHECK(!replay.statistics[1].frame&&next->offsets[1]==-55&&!(next->flags&0x20000u));
 replay.statistics_limit=5;
 e=ssx3_native_replay_record_statistics(&replay,&view,7,&changed);if(e)goto done;
 finished=changed;finished.total_score+=100;finished.source_138=6.0f;
 e=ssx3_native_replay_finish_statistics(&replay,&view,7,&finished,1,&f->game.process->replay_grab_seconds);if(e)goto done;
 LAUNCH_CHECK(next->offsets[0]==6000&&(next->flags&0x10000u)&&!replay.statistics[0].frame);
 e=ssx3_native_replay_record_statistics(&replay,&view,7,&changed);if(e)goto done;
 finished=changed;finished.wipeout_cost+=99;
 e=ssx3_native_replay_finish_statistics(&replay,&view,7,&finished,1,&f->game.process->replay_grab_seconds);if(e)goto done;
 LAUNCH_CHECK(!replay.statistics[0].frame&&next->offsets[0]==0&&!(next->flags&0x10000u));
 view.human_count=1;replay.highlight_active=next;replay.highlight_score=changed.total_score;
 finished=changed;finished.total_score+=2000;
 e=ssx3_native_replay_finish_statistics(&replay,&view,7,&finished,1,&f->game.process->replay_grab_seconds);if(e)goto done;
 LAUNCH_CHECK(replay.highlight_active&&replay.statistics_request_60e);
 finished.total_score=changed.total_score;
 e=ssx3_native_replay_finish_statistics(&replay,&view,7,&finished,1,&f->game.process->replay_grab_seconds);if(e)goto done;
 LAUNCH_CHECK(!replay.highlight_active&&replay.statistics_request_60e);view.human_count=2;
 view.human_count=1;replay.highlight_active=next;
 e=ssx3_native_replay_record_statistics(&replay,&view,7,&changed);if(e)goto done;
 LAUNCH_CHECK(replay.statistics[0].frame==next&&(next->flags&0x10000u));
 replay.statistics_gate_60c=1;
 e=ssx3_native_replay_cancel_statistics(&replay,&view,7);if(e)goto done;
 LAUNCH_CHECK(replay.statistics[0].frame==next&&replay.highlight_active);
 replay.statistics_gate_60c=0;
 e=ssx3_native_replay_cancel_statistics(&replay,&view,7);if(e)goto done;
 LAUNCH_CHECK(!replay.statistics[0].frame&&!(next->flags&0x10000u)&&!replay.highlight_active&&replay.statistics_request_60e);
 view.human_count=2;
 puts("PLAYER_REPLAY_RESULT_PASS actual_snapshot_frame_weights positive_and_cost_original_limits protected_frame_selection real_float_criterion one_Human_highlight_request actual_EF990_cancel_gates_frame_loan_highlight release_retirement no_full_timeline_or_init_caller");
 for(unsigned side=0;side<2;side++){
  struct ssx3_player *actor=side?q:p;
  struct ssx3_player saved=*actor;struct ssx3_player_process tuning=*t;
  for(unsigned scenario=0;scenario<6;scenario++){
   struct ssx3_player_launch_motion motion;
   actor->physics.mode=scenario==0?4:0;actor->surface_kind=11;actor->speed_limit_350=2000.0f;
   actor->physics.ground.previous_tick=37;
   float velocity[4]={100,0,10,0},normal[4]={0,0,1,0},previous[4]={0,0,1,0},tangent[4]={1,0,-1,0};
   if(scenario==2){normal[0]=0.8f;normal[2]=0.4f;tangent[2]=0.5f;}
   if(scenario==3){normal[2]=0.4f;tangent[2]=0.0f;velocity[2]=0.0f;}
   if(scenario>=4){previous[0]=3.0f;previous[1]=4.0f;previous[2]=0.0f;}
   memcpy(actor->velocity,velocity,16);memcpy(actor->surface_normal,normal,16);
   memcpy(actor->surface_previous_normal,previous,16);memcpy(actor->surface_tangent,tangent,16);
   memcpy(actor->transform+8,w->unit_axes[2],16);memcpy(actor->motion.position,w->homogeneous_origin,16);
   float charge=scenario==1?-1.0f:1.0f;
   int error=ssx3_player_launch_motion_begin(actor,t,w,charge,&motion);
   if(!error&&memcmp(motion.previous_velocity,velocity,16))error=EIO;
   if(!error&&scenario==0&&!(actor->velocity[2]>10.0f&&!motion.redirected))error=EIO;
   if(!error&&scenario==1&&actor->physics.ground.previous_tick!=UINT32_MAX)error=EIO;
   if(!error&&scenario==2&&!(motion.redirected&&isfinite(actor->velocity[0])))error=EIO;
   if(!error&&scenario==3&&!(motion.redirected&&isnan(actor->velocity[0])))error=EIO;
   if(!error)error=ssx3_player_launch_motion_finish(actor,t,w,&view,scenario==5?0x20u:0,&motion);
   if(!error&&scenario>=4&&!(actor->motion.position[0]>2.39f&&actor->motion.position[0]<2.41f&&
     actor->motion.position[1]>3.19f&&actor->motion.position[1]<3.21f&&fabsf(actor->velocity[0]*3.0f+actor->velocity[1]*4.0f)<0.001f))error=EIO;
   if(!error&&actor->reset.flag_608!=(charge>0.0f))error=EIO;
   *actor=saved;*t=tuning;
   if(error){e=error;fprintf(stderr,"Launch motion side=%u scenario=%u error=%d\n",side,scenario,e);goto done;}
  }
 }
 done:
 p->selection_index=selections[0];q->selection_index=selections[1];p->local_human_index=locals[0];q->local_human_index=locals[1];
 p->course_rank_164=ranks[0];q->course_rank_164=ranks[1];p->view_icon_class=icons[0];q->view_icon_class=icons[1];
 p->animation_events_enabled=enabled[0];q->animation_events_enabled=enabled[1];
 {int close=ssx3_native_replay_close(&replay);if(close&&!e)e=close;}
 #undef LAUNCH_CHECK
 if(!e)puts("PLAYER_LAUNCH_REPLAY_PASS two_loaded_Humans actual_impulse_projected_branch_wall_outputs native_Sound_identity_rank_Replay_selection real_frame_snapshot_capture_once_gates_release_reset_reuse_close no_full_2CD00_37B30_scoring_Sound_or_frame_acceptance");
 return e;
}
static int player_fixture_wipeout_impact(struct player_speech_fixture *f,struct ssx3_player *p,struct ssx3_player *q)
{
 f->stage="bailout Human virtual, real wipeout HUD/score and spray impact backing";
 struct ssx3_rider_metrics *m=p->metrics;
 struct ssx3_game_result statistics=m->statistics;struct ssx3_rider_trick_state trick=m->trick;
 uint32_t count=m->chain_count,bonus=m->chain_bonus;float deadline=m->chain_deadline;
 float reserve=p->effect_scalar_364,intensity=p->effect_intensity_35c;uint32_t type=p->effect_value_370;
 struct ssx3_player_human *human=f->game.players->owned_humans[0];
 float measured=human->maximum_measurement;int e=0,accepted;
 #define WIPE_CHECK(x) do {if(!(x)){fprintf(stderr,"Wipeout/impact line=%d error=%d\n",__LINE__,e);e=EIO;goto done;}}while(0)
 ssx3_rider_metrics_clear_hud(m);ssx3_rider_metrics_clear_trick(m);
 ssx3_rider_metrics_begin_ground(m,1);ssx3_rider_metrics_ground_turn(m,1);
 m->chain_bonus=13;m->trick.chain_score=0.25f;m->trick.bonus_score=7;
 m->statistics.wipeouts=UINT32_MAX;m->statistics.wipeout_cost=UINT32_MAX-499;
 p->effect_value_370=1;p->effect_scalar_364=1.0f;p->effect_intensity_35c=3.0f;
 float penalty=123.0f;e=ssx3_player_apply_wipeout_score(p,60.0f,0,&penalty);if(e)goto done;
 WIPE_CHECK(penalty==-0.25f&&p->effect_scalar_364==0.75f&&p->effect_intensity_35c==0.0f&&human->maximum_measurement>=300.0f&&
  m->statistics.wipeouts==0&&m->statistics.wipeout_cost==0&&m->hud[35].kind==37&&m->hud[35].value==500&&
  m->hud[36].kind==39&&m->hud[36].value==13&&m->hud[37].kind==40&&m->hud[37].value==2507&&
  m->trick.score==0.0f&&!m->chain_bonus&&m->chain_deadline==-1.0f);
 ssx3_rider_metrics_clear_hud(m);uint32_t secondary=m->statistics.wipeout_secondary;
 e=ssx3_player_apply_wipeout_score(p,1.0f,257,&penalty);if(e)goto done;
 WIPE_CHECK(penalty==0.0f&&!signbit(penalty)&&p->effect_scalar_364==0.75f&&m->statistics.wipeout_secondary==secondary+1&&m->hud[35].kind==45);
 e=ssx3_player_apply_wipeout_score(p,NAN,0,&penalty);if(e)goto done;WIPE_CHECK(isnan(human->maximum_measurement));
 e=ssx3_player_apply_wipeout_score(p,2.0f,256,&penalty);if(e)goto done;WIPE_CHECK(human->maximum_measurement==10.0f&&m->statistics.wipeout_secondary==secondary+1);
 /*A real full dynamic-HUD owner refuses before score clear/application.
  * The same native operation cannot increment statistics again on retry. */
 struct ssx3_rider_metrics *n=q->metrics;
 for(unsigned i=35;i<n->hud_count;i++){n->hud[i].kind=45;n->hud[i].duration=1.0f;n->hud[i].elapsed=2.0f;}
 secondary=n->statistics.wipeout_secondary;penalty=123.0f;
 e=ssx3_player_apply_wipeout_score(q,3.0f,1,&penalty);
 WIPE_CHECK(e==ERANGE&&n->statistics.wipeout_secondary==secondary+1&&penalty==123.0f);
 e=ssx3_player_apply_wipeout_score(q,5.0f,1,&penalty);
 WIPE_CHECK(e==ERANGE&&n->statistics.wipeout_secondary==secondary+1&&((struct ssx3_player_human *)q)->maximum_measurement==15.0f);e=0;
 ssx3_rider_metrics_clear_hud(n);
 struct ssx3_player_spray *s=&p->physics.effects.spray;
 uint8_t owner=p->effect_owner_active,a87=p->effect_flag_a87,aac=p->effect_flag_aac,aad=p->effect_flag_aad,h=s->human;
 float point[4]={0,0,0,0},normal[4]={0,0,1,0};
 s->maximum=0.0f;memset(s->impact_point,0,sizeof s->impact_point);
 p->effect_owner_active=0;s->human=1;point[3]=100.0f;
 e=ssx3_player_spray_impact(s,p,point,normal,-3.0f,7,0,&accepted);if(e)goto impact_done;WIPE_CHECK(!accepted);
 point[3]=nextafterf(100.0f,INFINITY);
 e=ssx3_player_spray_impact(s,p,point,normal,-3.0f,7,0,&accepted);if(e)goto impact_done;
 WIPE_CHECK(accepted&&s->maximum==6.0f&&s->impact_material==7&&!s->impact_flag&&s->impact_point[3]==point[3]);
 /*Stronger but nearby needs all four live Player flags. */
 p->effect_owner_active=1;p->effect_flag_a87=0;p->effect_flag_aac=p->effect_flag_aad=1;
 e=ssx3_player_spray_impact(s,p,point,normal,7.0f,8,1,&accepted);if(e)goto impact_done;
 WIPE_CHECK(accepted&&s->maximum==7.0f&&s->impact_flag==1&&s->impact_material==8);
 p->effect_flag_a87=1;e=ssx3_player_spray_impact(s,p,point,normal,8.0f,9,1,&accepted);if(e)goto impact_done;WIPE_CHECK(!accepted&&s->maximum==7.0f);
 point[0]=NAN;e=ssx3_player_spray_impact(s,p,point,normal,8.0f,9,1,&accepted);if(e)goto impact_done;WIPE_CHECK(!accepted);
 p->effect_flag_a87=0;e=ssx3_player_spray_impact(s,p,point,normal,8.0f,9,1,&accepted);if(e)goto impact_done;WIPE_CHECK(accepted&&isnan(s->impact_point[0]));
 e=ssx3_player_spray_impact(s,p,point,normal,NAN,9,1,&accepted);if(e)goto impact_done;WIPE_CHECK(!accepted&&s->maximum==8.0f);
 struct ssx3_player_spray *other=&q->physics.effects.spray;uint8_t other_human=other->human;
 other->human=0;other->maximum=0.0f;memset(other->impact_point,0,sizeof other->impact_point);
 point[0]=180.0f;point[3]=0.0f;
 e=ssx3_player_spray_impact(other,q,point,normal,1.0f,3,123,&accepted);other->human=other_human;if(e)goto impact_done;WIPE_CHECK(!accepted);
 other->human=0;point[0]=nextafterf(180.0f,INFINITY);
 e=ssx3_player_spray_impact(other,q,point,normal,1.0f,3,123,&accepted);other->human=other_human;if(e)goto impact_done;
 WIPE_CHECK(accepted&&other->maximum==1.0f&&other->impact_flag==123);
 impact_done:
 p->effect_owner_active=owner;p->effect_flag_a87=a87;p->effect_flag_aac=aac;p->effect_flag_aad=aad;s->human=h;
 if(!e)e=ssx3_player_spray_reset(s,&f->reset.render_world->player_effects_tuning.spray,f->reset.renderer,p);
 done:
 m->statistics=statistics;m->trick=trick;m->chain_count=count;m->chain_bonus=bonus;m->chain_deadline=deadline;
 p->effect_scalar_364=reserve;p->effect_intensity_35c=intensity;p->effect_value_370=type;human->maximum_measurement=measured;
 #undef WIPE_CHECK
 if(!e)puts("PLAYER_WIPEOUT_IMPACT_PASS typed_Human_virtual40 actual_34D00_HUD_statistics_wrap_clear zero_and_negative_2F040_contributions retained_full_HUD_failure 1431B0_owned_spray_four_lane_threshold_flags_NaN reset_reuse no_complete_bailout_or_particle_emission");
 return e;
}
static int player_fixture_score_gain(struct player_speech_fixture *f,struct ssx3_player *p,struct ssx3_player *q)
{
 f->stage="score contribution, retained stat/Sound owners and pending reaction";
 struct ssx3_player_process *t=&f->game.process->player;
 struct ssx3_character_process *c=f->inputs.characters;
 struct ssx3_game_services_data *d=f->inputs.service_data;
 unsigned slot=c->active_selections[p->selection_index];
 float multiplier=t->score_gain_multiplier;uint32_t flags=d->current_selections[slot].flags;
 int32_t replay=f->game.replay->state,other_human=q->local_human_index;
 uint32_t tick=f->game.players->tick;int32_t state_ticks=f->game.players->state_ticks;
 uint16_t pitch[2];memcpy(pitch,f->sound->player_metric_pitch,sizeof pitch);
 int e=0;
 #define GAIN_CHECK(x) do {if(!(x)){fprintf(stderr,"Score gain line=%d reserve=%a mode=%d intensity=%a pending=%u\n",__LINE__,p->effect_scalar_364,p->effect_mode_360,p->effect_intensity_35c,p->reset.value_3b8);e=EIO;goto done;}}while(0)
 #define GAIN(value,mask) do {e=ssx3_player_apply_score_gain(p,value,mask);if(e){fprintf(stderr,"Score gain call line=%d error=%d\n",__LINE__,e);goto done;}}while(0)
 /*Explicit numeric contribution inputs; the enclosing trick finalizer is
  * still open. No PlayerManager clock or completed reaction is supplied. */
 t->score_gain_multiplier=1.0f;p->effect_value_370=3;p->effect_scalar_364=0.25f;
 f->sound->player_metric_pitch[0]=7;GAIN(NAN,1);
 GAIN_CHECK(p->effect_scalar_364==0.25f&&f->sound->player_metric_pitch[0]==7);
 p->effect_value_370=1;GAIN(-0.0f,1);
 GAIN_CHECK(p->effect_scalar_364==0.25f&&f->sound->player_metric_pitch[0]==7);
 GAIN(0.125f,0);GAIN_CHECK(p->effect_scalar_364==0.25f&&f->sound->player_metric_pitch[0]==7);
 /*113D70 has no Replay decline, unlike the boost-loop methods. */
 f->game.replay->state=1;p->effect_mode_360=0;p->effect_intensity_35c=0.0f;
 e=ssx3_player_queue_reaction(p,f->game.players,0,0);if(e)goto done;
 GAIN(0.125f,1);GAIN_CHECK(p->effect_scalar_364==0.375f&&f->sound->player_metric_pitch[0]==0x1000&&
  f->sound->player_metric_pitch[1]==pitch[1]&&!p->reset.value_3b8&&p->reset.value_3b4==-1);
 GAIN(0.75f,1);GAIN_CHECK(p->effect_scalar_364==1.0f&&p->effect_mode_360==1&&p->effect_intensity_35c==20.0f&&
  p->reset.value_3b8==5&&(uint32_t)p->reset.value_3b4==tick);
 /*The real produced reserve is consumed by2CBC0, including actual Sound
  * begin/end. Its shared owner must retire before the surrounding checks. */
 f->game.replay->state=15;
 e=ssx3_player_control_boost(p,t,1,0);if(e)goto done;
 GAIN_CHECK(p->camera_scalar_368==1.0f&&f->sound->player_special.count==1);
 float after_boost=p->effect_scalar_364;
 e=ssx3_player_control_boost(p,t,0,0);if(e)goto done;
 GAIN_CHECK(!p->camera_scalar_368&&!f->sound->player_special.count);
 GAIN(-0.25f,0);GAIN_CHECK(p->effect_scalar_364==ssx3_native_original_sub_f32(after_boost,0.25f)&&!p->effect_intensity_35c&&p->reset.value_3b8==5);
 p->effect_mode_360=10;p->effect_intensity_35c=88.0f;
 GAIN(-20.0f,0);GAIN_CHECK(p->effect_scalar_364==0.0f&&p->effect_intensity_35c==88.0f);
 GAIN(NAN,0);GAIN_CHECK(isnan(p->effect_scalar_364)&&p->effect_intensity_35c==88.0f);
 /*Shared mutable multiplier, independent current-snapshot bit4 and
  * post-stat masking. The saved character/profile is left intact. */
 p->effect_scalar_364=0.0f;t->score_gain_multiplier=3.0f;d->current_selections[slot].flags|=4u;
 GAIN(0.25f,1);GAIN_CHECK(p->effect_scalar_364==0.5f);
 /*2EDC0 wraps the native tick difference and never advances the clock. */
 e=ssx3_player_queue_reaction(p,f->game.players,6,0.5f);if(e)goto done;
 GAIN_CHECK(p->reset.value_3b8==6&&(uint32_t)p->reset.value_3b4==tick+30u&&f->game.players->tick==tick&&f->game.players->state_ticks==state_ticks);
 e=ssx3_player_queue_reaction(p,f->game.players,0,NAN);if(e)goto done;
 GAIN_CHECK(!p->reset.value_3b8&&p->reset.value_3b4==-1);
 /*Explicit native-bound failure on the other actually loaded Human;
  * no fake Sound stop, loan decrement or replayed contribution. */
 q->local_human_index=2;q->effect_value_370=1;q->effect_scalar_364=0.25f;
 int32_t cursor=f->game.players->owned_humans[0]->replay_input->cursor;
 if(ssx3_player_apply_score_gain(q,-0.125f,0)!=ERANGE||q->effect_scalar_364!=0.25f){e=EIO;goto done;}
 q->local_human_index=other_human;
 if(ssx3_player_apply_score_gain(q,-0.125f,0)!=ERANGE||q->effect_scalar_364!=0.25f||
    f->game.players->owned_humans[0]->replay_input->cursor!=cursor){e=EIO;goto done;}
 e=ssx3_player_reset(p,&f->reset);if(!e)e=ssx3_player_reset(q,&f->reset);
 done:
 q->local_human_index=other_human;t->score_gain_multiplier=multiplier;d->current_selections[slot].flags=flags;
 f->game.replay->state=replay;memcpy(f->sound->player_metric_pitch,pitch,sizeof pitch);
 #undef GAIN
 #undef GAIN_CHECK
 if(!e)puts("PLAYER_SCORE_GAIN_PASS actual_2F040_stat_mask_boost_publication_113D70_Sound_pitch_real_boost_consumer queued_manager_tick_reaction_no_completion Replay_and_NaN_rules retained_failure_reset_retirement_not_full_trick_finalizer");
 return e;
}
static int player_fixture_boost_control(struct player_speech_fixture *f,struct ssx3_player *p,struct ssx3_player *q)
{
 f->stage="two loaded Humans boost reserve, actual shared Sound and input stop";
 struct ssx3_native_replay *r=f->game.replay;int32_t replay_state=r->state,manager_state=f->game.players->state;
 struct ssx3_player_process *t=&f->game.process->player;
 struct ssx3_sound_player_special *sound=&f->sound->player_special;
 int e=0;struct ssx3_sound_bank_monitor *monitor=NULL;int32_t depth=f->sound->inherited.context.depth;
 if(sound->count||sound->launch_active||sound->pending_stop)return EBUSY;
 /*The surrounding fixture loaded only WORLD/CROWD. Use the actual banks.inf
  * MAIN producer, never install a test instrument or substitute its handle. */
 int loaded=0;e=ssx3_native_sound_context_world_main(f->sound,&loaded);if(e)return e;
 if(!loaded)return ENODATA;
 r->state=15;ssx3_player_manager_set_state(f->game.players,2);
 /* Explicit reserve/control inputs to2CBC0, not produced gameplay scoring. */
 p->effect_scalar_364=1.0f;q->effect_scalar_364=0.5f;
 e=ssx3_player_control_boost(p,t,1,1);if(e)goto done;
 if(p->camera_scalar_368!=1||sound->count!=1||sound->handle<0||
    !(p->physics.effects.special.flags&0x10)||!(p->effect_scalar_364<1.0f)){e=EIO;goto done;}
 int32_t handle=sound->handle;
 e=ssx3_sound_inherited_find_monitor(&f->sound->inherited,1,handle,&monitor);if(e)goto done;
 if(!monitor||monitor->instrument!=122){e=ENODATA;goto done;}
  e=ssx3_player_control_boost(q,t,1,0);if(e)goto done;
  if(q->camera_scalar_368!=0.625f||sound->count!=2||sound->handle!=handle){e=EIO;goto done;}
  e=player_fixture_speed_limit(f,p,q);if(e)goto done;
 float reserve=p->effect_scalar_364;
 e=ssx3_player_control_boost(p,t,1,0);if(e)goto done;
 if(sound->count!=2||!(p->effect_scalar_364<reserve)){e=EIO;goto done;}
 /*399D0's real stop is now reached through BOTH concrete Human virtuals.
  * State15 leaves live input unchanged; it is not Replay timeline execution. */
 e=ssx3_player_update_input(p,&f->reset,t);if(e)goto done;
 if(p->camera_scalar_368!=0||sound->count!=1||q->camera_scalar_368!=0.625f){e=EIO;goto done;}
 e=ssx3_player_update_input(q,&f->reset,t);if(e)goto done;
 e=ssx3_sound_inherited_find_monitor(&f->sound->inherited,1,handle,&monitor);if(e)goto done;
 if(q->camera_scalar_368!=0||sound->count||monitor){e=EIO;goto done;}
 const float levels[4]={0x1.555556p-2f,0x1.555558p-2f,0x1.555556p-1f,0x1.555558p-1f};
 const float outputs[4]={0.25f,0.625f,0.625f,1.0f};
 for(unsigned i=0;i<4;i++){
  p->effect_scalar_364=levels[i];e=ssx3_player_control_boost(p,t,1,0);if(e)goto done;
  if(p->camera_scalar_368!=outputs[i]||sound->count!=1){e=EIO;goto done;}
  e=ssx3_player_control_boost(p,t,0,0);if(e)goto done;
 }
 /*The original drain may cross below zero; the next press plays108 before
  * ending the shared122 monitor. Do not clamp reserve or fabricate silence. */
 p->effect_scalar_364=0.00001f;e=ssx3_player_control_boost(p,t,1,0);if(e)goto done;
 if(!(p->effect_scalar_364<0)||sound->count!=1){e=EIO;goto done;}
 e=ssx3_player_control_boost(p,t,1,1);if(e)goto done;
 if(p->camera_scalar_368!=0||sound->count){e=EIO;goto done;}
 int empty_monitor=0;
 for(unsigned i=0;i<64;i++)if(f->sound->inherited.monitors[i].mode==1&&
    f->sound->inherited.monitors[i].instrument==108)empty_monitor=1;
 if(!empty_monitor){e=ENODATA;goto done;}
 /*All three original drain gates retain reserve and level. */
 p->effect_scalar_364=0.5f;e=ssx3_player_control_boost(p,t,1,0);if(e)goto done;
 reserve=p->effect_scalar_364;
 p->effect_intensity_354=1.0f;e=ssx3_player_control_boost(p,t,1,0);if(e)goto done;
 if(p->effect_scalar_364!=reserve){e=EIO;goto done;}
 p->effect_intensity_354=0;p->effect_value_370=0;e=ssx3_player_control_boost(p,t,1,0);if(e)goto done;
 if(p->effect_scalar_364!=reserve){e=EIO;goto done;}
 p->effect_value_370=1;p->effect_mode_360=10;e=ssx3_player_control_boost(p,t,1,0);if(e)goto done;
 if(p->effect_scalar_364!=reserve){e=EIO;goto done;}
 p->effect_mode_360=0;e=ssx3_player_control_boost(p,t,0,0);if(e)goto done;
 /*The actual Replay Sound gate declines, retaining no shared reference. */
 r->state=1;p->effect_scalar_364=1.0f;
 e=ssx3_player_control_boost(p,t,1,1);if(e)goto done;
 if(sound->count||p->camera_scalar_368!=1){e=EIO;goto done;}
 e=ssx3_player_control_boost(p,t,0,0);if(e)goto done;
 if(sound->count||p->camera_scalar_368!=0||f->sound->inherited.context.depth!=depth){e=EIO;goto done;}
 r->state=15;
 /*Genuine native stack-capacity failure after scalar publication. The real
  * shared owner retains its failed launch until explicit reset consumes it. */
 struct ssx3_sound_context *context=&f->sound->inherited.context;
 while(context->depth<3){e=ssx3_sound_context_push(context);if(e)goto done;}
 q->effect_scalar_364=1.0f;
 e=ssx3_player_control_boost(q,t,1,1);
 if(e!=EINVAL||q->camera_scalar_368!=1||sound->count||!sound->launch_active||context->depth!=3){e=EIO;goto done;}
 if(ssx3_sound_player_special_begin(f->sound,sound,q,1)!=EBUSY){e=EIO;goto done;}
 int consumed=0;e=ssx3_sound_player_special_reset_attempt(f->sound,sound,&consumed);
 if(e!=EINVAL||!consumed||sound->launch_active||sound->pending_stop||sound->count){e=EIO;goto done;}
 while(context->depth>depth){e=ssx3_sound_context_pop(context);if(e)goto done;}
 e=ssx3_player_control_boost(q,t,0,0);if(e)goto done;
 e=ssx3_player_control_boost(q,t,1,0);if(e)goto done;
 if(sound->count!=1){e=EIO;goto done;}
 e=ssx3_player_control_boost(q,t,0,0);if(e)goto done;
 /*Actual channel smoothing feeds the loaded Player's full pose consumer. */
 p->velocity[0]=400;p->velocity[1]=p->velocity[2]=p->velocity[3]=0;
 ssx3_player_control_steer_channel(p,t,-0.75f);ssx3_player_control_channel_29c(p,t,0.5f);
 ssx3_player_channels_update(p->channels);
 if(!(p->channels[SSX3_PLAYER_BEND_260].current<0)||!(p->channels[SSX3_PLAYER_CHANNEL_5].current>0)){e=EIO;goto done;}
 e=ssx3_player_compose_pose(p,p->load_prefix.animation.animation->scene,f->reset.render_world);if(e)goto done;
 e=ssx3_player_reset(p,&f->reset);if(!e)e=ssx3_player_reset(q,&f->reset);
 done:
 r->state=replay_state;ssx3_player_manager_set_state(f->game.players,manager_state);
 if(e)fprintf(stderr,"Player boost/control: error=%d shared_count=%d handle=%d scalar=%g depth=%d/%d\n",e,sound->count,sound->handle,p->camera_scalar_368,f->sound->inherited.context.depth,depth);
 else puts("PLAYER_BOOST_CONTROL_PASS two_loaded_Humans actual_WORLD_MAIN_shared_bank0_loop122 secondary74 empty108 original_reserve_thresholds_and_drain_gates live_input_stop real_monitor_retirement Replay_Sound_decline genuine_stack_capacity_failure_retained_cleanup_reuse channel_smoothing_loaded_pose reset_reuse no_ground_packet_or_effect_frame_acceptance");
 return e;
}
