/*Numeric component inputs to13FC70, NOT positive World-contact qualification.
 * The surrounding loaded Human has actually unlocked the source state machine. */
static int player_fixture_special_vectors(struct ssx3_player *p)
{
 float target=p->effect_scalar_378,steer=p->effect_scalar_37c,gain=p->effect_scalar_380;
 int e=0;float vector[4];
 #define SPECIAL_VECTOR_CHECK(condition) do {e=ssx3_player_update_special_effect(p);if(!e&&!(condition))e=EIO;if(e){fprintf(stderr,"Special vector line=%d error=%d velocity=%g,%g,%g,%g\n",__LINE__,e,p->velocity[0],p->velocity[1],p->velocity[2],p->velocity[3]);goto done;}} while(0)
 memset(p->surface_tangent,0,sizeof p->surface_tangent);p->surface_tangent[1]=1.0f;
 memset(p->velocity,0,sizeof p->velocity);p->velocity[3]=100.0f;
 SPECIAL_VECTOR_CHECK(p->velocity[0]==0&&fabsf(p->velocity[1]-28.53f)<0.001f&&
  p->velocity[2]==0&&fabsf(p->velocity[3]-129.97f)<0.001f);
 memset(p->velocity,0,sizeof p->velocity);
 SPECIAL_VECTOR_CHECK(p->velocity[0]==0&&p->velocity[1]==0&&p->velocity[2]==0&&p->velocity[3]==0);
 p->velocity[0]=-100.0f;p->effect_scalar_37c=0.0f;
 SPECIAL_VECTOR_CHECK(fabsf(p->velocity[0]+158.5f)<0.001f&&p->velocity[1]==0);
 p->velocity[0]=5000.0f;memcpy(vector,p->velocity,sizeof vector);
 SPECIAL_VECTOR_CHECK(!memcmp(vector,p->velocity,sizeof vector));
 p->velocity[0]=4000.0f;memcpy(vector,p->velocity,sizeof vector);
 SPECIAL_VECTOR_CHECK(!memcmp(vector,p->velocity,sizeof vector));
 p->velocity[0]=100.0f;p->effect_scalar_378=NAN;memcpy(vector,p->velocity,sizeof vector);
 SPECIAL_VECTOR_CHECK(!memcmp(vector,p->velocity,sizeof vector));
 p->effect_scalar_378=target;p->effect_scalar_37c=steer;
 p->velocity[0]=NAN;memcpy(vector,p->velocity,sizeof vector);
 SPECIAL_VECTOR_CHECK(!memcmp(vector,p->velocity,sizeof vector));
 p->velocity[0]=100.0f;p->surface_tangent[1]=NAN;
 SPECIAL_VECTOR_CHECK(fabsf(p->velocity[0]-158.5f)<0.001f&&p->velocity[1]==0);
 p->velocity[0]=100.0f;p->surface_tangent[1]=0.001f;
 SPECIAL_VECTOR_CHECK(fabsf(p->velocity[0]-158.5f)<0.001f&&p->velocity[1]==0);
 p->effect_scalar_378=0.0f;p->surface_tangent[1]=1.0f;p->velocity[0]=0.0001f;
 memcpy(vector,p->velocity,sizeof vector);
 SPECIAL_VECTOR_CHECK(!memcmp(vector,p->velocity,sizeof vector));
 p->effect_scalar_378=target;p->velocity[0]=100.0f;p->surface_tangent[1]=INFINITY;
 SPECIAL_VECTOR_CHECK(p->velocity[0]==0&&p->velocity[1]==0&&p->velocity[2]==0&&p->velocity[3]==1);
 /*No introduced clamp on either authored blend coefficient, and the final
  * unordered check must not erase a genuine finite negative velocity. */
 p->effect_scalar_378=0;p->effect_scalar_37c=1.5f;p->velocity[0]=100;p->velocity[3]=0;
 p->surface_tangent[0]=-1;p->surface_tangent[1]=0;
 SPECIAL_VECTOR_CHECK(fabsf(p->velocity[0]+200.0f)<0.001f&&p->velocity[1]==0);
 p->effect_scalar_378=target;p->effect_scalar_37c=0;p->effect_scalar_380=2;p->velocity[0]=100;
 SPECIAL_VECTOR_CHECK(fabsf(p->velocity[0]-7900.0f)<0.002f);
 const float gates[3]={NAN,-0.0f,-1.0f};
 for(unsigned i=0;i<3;i++){
  p->camera_scalar_368=gates[i];p->velocity[0]=100;memcpy(vector,p->velocity,sizeof vector);
  SPECIAL_VECTOR_CHECK(!memcmp(vector,p->velocity,sizeof vector));
 }
 done:
 #undef SPECIAL_VECTOR_CHECK
 p->camera_scalar_368=1;p->effect_scalar_378=target;p->effect_scalar_37c=steer;p->effect_scalar_380=gain;
 return e;
}
static int player_fixture_special_edge(struct ssx3_player *p,unsigned mask)
{
 for(int i=0;i<3;i++)if(mask&(1u<<(unsigned)i))ssx3_player_special_event(&p->physics.effects.special,i);
 int e=ssx3_player_update_special_effect(p);return e?e:ssx3_player_update_special_effect(p);
}
static int player_fixture_special_effect(struct player_speech_fixture *f,struct ssx3_player_human *human,struct ssx3_player_human *other)
{
 f->stage="loaded Humans special input consumer, shared cooldown and actual velocity";
 struct ssx3_player *p=&human->player,*q=&other->player;
 struct ssx3_player_special_mode *s=&p->physics.effects.special,*sq=&q->physics.effects.special;
 struct ssx3_render_world *world=f->game.world->render;
 struct ssx3_player_special_process *shared=&world->player_effects_tuning.special,saved=*shared;
 struct ssx3_game_mode_process *mode=&f->game.process->game_mode;
 struct ssx3_player_process *t=&f->game.process->player;
 uint8_t replay=mode->replay_active;int e=0;
 int32_t replay_state=f->game.replay->state;
 int32_t cursor=human->replay_input->cursor,remaining=human->replay_input->remaining;
 float tangent[4];memcpy(tangent,p->surface_tangent,sizeof tangent);
 if(s->state||s->index||s->taps||s->flags!=0x10||shared->cooldown||mode->replay_active)return EIO;
 /*Explicit Sound/input-switch selector, not execution of Replay entry. The
  * surrounding start-input check left1 selected; that genuinely declines Sound. */
 f->game.replay->state=15;
 /*Consume the REAL2CBC0 press left by the preceding control test;264E0's
  * effect reset intentionally did not discard this pending special input. */
 e=ssx3_player_update_special_effect(p);if(e)goto done;
 if(s->taps!=1||s->flags!=1||p->effect_mode_360){e=EIO;goto done;}
 e=ssx3_player_update_special_effect(p);if(e)goto done;
 static const uint8_t taps[9]={5,1,0,4,1,0,3,1,0};
 for(unsigned i=0;i<9;i++){
  for(unsigned j=i?0:1;j<taps[i];j++){
   e=ssx3_player_control_boost(p,t,1,1);if(e)goto done;
   e=ssx3_player_update_special_effect(p);if(e)goto done;
   e=ssx3_player_control_boost(p,t,0,0);if(e)goto done;
   e=ssx3_player_update_special_effect(p);if(e)goto done;
  }
  /*Commit/reset edges are explicit component inputs; their missing trick/
   * animation producers are NOT claimed as gameplay execution. */
  e=player_fixture_special_edge(p,2);if(e)goto done;
 }
 if(s->state!=1||s->index||s->taps||p->effect_mode_360!=11||p->effect_flag_374||
    p->effect_scalar_364!=1||p->effect_intensity_354!=60||p->air_stream_intensity!=60||
    p->effect_intensity_35c!=60||p->effect_value_370){e=EIO;goto done;}
 /*The actual enclosing264E0 reset calls empty13FA50, not13FA60. */
 e=ssx3_player_reset(p,&f->reset);if(e)goto done;
 if(s->state!=1||p->effect_mode_360){e=EIO;goto done;}
 e=ssx3_player_update_special_effect(p);if(e)goto done;
 if(p->effect_mode_360!=11||p->effect_scalar_364!=1){e=EIO;goto done;}
 e=ssx3_player_control_boost(p,t,1,0);if(e)goto done;
 if(p->camera_scalar_368!=1||p->effect_scalar_364!=1||f->sound->player_special.count!=1){e=EIO;goto done;}
 f->stage="special effect four-lane velocity, thresholds and nonfinite behavior";
 e=player_fixture_special_vectors(p);if(e)goto done;
 f->stage="special effect independent Human state, shared cooldown and Replay clear";
 /*Both actors share ONLY the process cooldown/table, not unlocked state. */
 e=ssx3_player_update_special_effect(q);if(e)goto done;
 if(sq->state||sq->taps!=1||q->effect_mode_360||q->effect_flag_374!=1){e=EIO;goto done;}
 e=player_fixture_special_edge(p,4);if(e)goto done;
 if(s->state!=1||p->effect_flag_374!=1){e=EIO;goto done;}
 e=player_fixture_special_edge(p,4);if(e)goto done;
 if(p->effect_flag_374){e=EIO;goto done;}
 ssx3_player_special_event(s,1);ssx3_player_special_event(s,2);
 e=ssx3_player_update_special_effect(p);if(e)goto done;
 if(shared->cooldown!=8||s->state!=1||p->effect_mode_360!=11){e=EIO;goto done;}
 e=ssx3_player_update_special_effect(q);if(e)goto done;
 if(shared->cooldown!=7||sq->state||sq->taps||sq->flags){e=EIO;goto done;}
 e=ssx3_player_update_special_effect(p);if(e)goto done;
 if(shared->cooldown!=6||s->state||p->effect_mode_360||p->effect_scalar_364||
    p->effect_intensity_354||p->air_stream_intensity||p->effect_intensity_35c||p->effect_value_370!=1){e=EIO;goto done;}
 e=ssx3_player_control_boost(p,t,0,0);if(e)goto done;
 for(int n=5;n>=1;n--){
  e=ssx3_player_update_special_effect(n&1?q:p);if(e)goto done;
  if(shared->cooldown!=n){e=EIO;goto done;}
 }
 e=ssx3_player_update_special_effect(p);if(e)goto done;
 if(shared->cooldown!=1){e=EIO;goto done;}
 /*Mutating the actual process table is a tuning input, not a shortcut return.
  * Nine real commits still run, and Replay clears state only AFTER consumption. */
 memset(shared->sequence,0,sizeof shared->sequence);
 for(unsigned i=0;i<9;i++){e=player_fixture_special_edge(q,2);if(e)goto done;}
 if(sq->state!=1||q->effect_mode_360!=11){e=EIO;goto done;}
 mode->replay_active=1;e=player_fixture_special_edge(q,4);if(e)goto done;
 if(sq->state||sq->flags!=2||q->effect_mode_360||q->effect_scalar_364||q->effect_value_370!=1){e=EIO;goto done;}
 mode->replay_active=replay;
 /*A native table-bound failure retains the consumed prefix and the bound
  * caller latches it. Repairing backing must NOT replay those input effects. */
 ssx3_player_special_reset(sq);sq->index=-1;ssx3_player_special_event(sq,1);
 if(ssx3_player_update_special_effect(q)!=ERANGE||sq->flags!=1||sq->index!=-1){e=EIO;goto done;}
 sq->index=0;ssx3_player_special_event(sq,0);
 if(ssx3_player_update_special_effect(q)!=ERANGE||sq->flags!=0x11||sq->taps){e=EIO;goto done;}
 if(human->replay_input->cursor!=cursor||human->replay_input->remaining!=remaining){e=EIO;goto done;}
 e=ssx3_player_reset(p,&f->reset);
 done:
 mode->replay_active=replay;f->game.replay->state=replay_state;*shared=saved;memcpy(p->surface_tangent,tangent,sizeof tangent);
 if(e)fprintf(stderr,"Player special: stage=%s error=%d state=%d index=%d taps=%u flags=%x cooldown=%d mode=%d\n",f->stage,e,s->state,s->index,s->taps,s->flags,shared->cooldown,p->effect_mode_360);
 else puts("PLAYER_SPECIAL_EFFECT_PASS actual_boost_press_consumer authored_sequence debounce wrap reset_persistence two_loaded_Humans shared_per_call_cooldown Replay_state_only_clear mutable_table four_lane_velocity original_unclamped_blends thresholds_NaNs finite_negative_and_fallback latched_native_bound_failure retirement_reuse_not_full_effect_frame_or_ground_contact");
 return e;
}
