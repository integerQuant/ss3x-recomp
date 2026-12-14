static int player_fixture_rider_tick(struct player_speech_fixture *f,struct ssx3_player *p)
{
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 const struct ssx3_player_reset_services *s=&f->reset;
 return ssx3_player_animation_update(a,s->animations,s->catalog,s->random,p->load_prefix.character_mask,
  p->animation_filter,1.0f,s->render_world->identity_transform,p);
}
static int player_fixture_start_input(struct player_speech_fixture *f,struct ssx3_command_banks *banks,
 struct ssx3_native_game_action_owner *actions)
{
 f->stage="loaded Player start input, actual animation and Physics exits";
 struct ssx3_player_human *human=player_fixture_human(f),*other=NULL;
 struct ssx3_player *p=&human->player;
 struct ssx3_native_replay *r=f->game.replay;
 struct ssx3_player_process *t=&f->game.process->player;
 struct ssx3_player_manager *manager=f->game.players;
 int32_t saved_state=manager->state;uint32_t saved_tick=manager->tick;
 float saved_gain=t->start_pump_gain;int e=0;unsigned pump_steps=0,release_steps=0;
 if(p->physics.submode!=6||p->physics.animation_state.selection_state||p->physics.input_failure)return EIO;
 /* Real state selector inputs; no fabricated manager clock or frame. */
 ssx3_player_manager_set_state(manager,2);r->state=1;
 e=start_packet(human,r,-31,1);if(e)goto done;
 e=ssx3_player_update_input(p,&f->reset,t);if(e)goto done;
 if(p->physics.animation_state.current!=0.0f||p->physics.submode!=6){e=EIO;goto done;}
 e=start_packet(human,r,0,1);if(e)goto done;
 e=ssx3_player_update_input(p,&f->reset,t);if(e)goto done;
 if(fabsf(p->physics.animation_state.current-0.02325f)>0.000001f||
    p->channels[SSX3_PLAYER_CHANNEL_18].current==0.0f||
    p->channels[SSX3_PLAYER_CHANNEL_9].current!=1.0f){e=EIO;goto done;}
 e=ssx3_player_reset(p,&f->reset);if(e)goto done;
 ssx3_player_manager_set_state(manager,5);ssx3_player_set_start_delay(p,1);
 e=start_packet(human,r,31,128);if(e)goto done;
 e=ssx3_player_update_input(p,&f->reset,t);if(e)goto done;
 if(p->physics.animation_state.selection_state||p->physics.submode!=6){e=EIO;goto done;}
 ssx3_player_set_start_delay(p,0);
 f->stage="Player input real pump and launch velocity";
 /* Mutable original tuning exercises a positive pump result above the
  * genuine minimum, rather than supplying a returned speed or completion. */
 t->start_pump_gain=2000.0f;
 e=ssx3_player_update_input(p,&f->reset,t);if(e)goto done;
 t->start_pump_gain=saved_gain;
  if(p->physics.animation_state.selection_state!=1||p->physics.animation_state.high<=555.5555f){e=EIO;goto done;}
  struct ssx3_menu_animation_owner *start_anim=p->load_prefix.animation.animation;
  struct ssx3_menu_animation_node *start_node=start_anim->lists[2].head;
  if(!start_node||start_node->identifier!=0||start_node->channel[0].end_time<=0){e=EIO;goto done;}
  /*Kind8 reads the embedded pump value, not the same numbered offset
   * in the Player. Sample the real loaded clip on each pump operation. */
  p->channels[SSX3_PLAYER_ROLL_2C0].current=0.95f;
  float launch=p->physics.animation_state.high;
  while(p->physics.submode==6&&pump_steps<100){
   e=player_fixture_rider_tick(f,p);if(e)goto done;
   if(start_node->channel[0].time!=ssx3_native_original_mul_f32(start_node->channel[0].end_time,
      p->physics.animation_state.current)||start_node->events_wrapped){e=EIO;goto done;}
   e=ssx3_player_update_input(p,&f->reset,t);if(e)goto done;++pump_steps;
 }
 if(p->physics.mode!=0||p->physics.submode!=0||p->physics.animation_state.current!=1.0f||
    p->load_prefix.animation.animation->current[2]!=6||!pump_steps||
    manager->tick!=saved_tick||manager->state_ticks){e=EIO;goto done;}
 float factor=*f->reset.ground_min_factor;
 for(unsigned i=0;i<4;i++)if(fabsf(p->velocity[i]-p->transform[4+i]*launch*factor)>0.001f){e=EIO;goto done;}
 int32_t cursor=human->replay_input->cursor,remaining=human->replay_input->remaining;
  e=player_fixture_ground_lean(f,p);if(e)goto done;
  e=player_fixture_lean_begin(f,p);if(e)goto done;
  e=player_fixture_lean_steer(f,p);if(e)goto done;
  e=player_fixture_lean_balance(f,p,banks);if(e)goto done;
  e=player_fixture_reverse_stance(f,p);if(e)goto done;
  e=ssx3_player_reset(p,&f->reset);if(e)goto done;
 /* Explicit alternate subowner selector input to39310; subsequent packet,
  * real Rider time and node completion are produced, never supplied. */
 p->physics.animation_state.selection_state=2;
 f->stage="Player alternate start real animation update and completion4 fade";
 e=ssx3_player_physics_change_submode(p,&f->reset,6);if(e)goto done;
 if(p->load_prefix.animation.animation->current[2]!=1){e=EIO;goto done;}
 e=start_packet(human,r,31,256);if(e)goto done;
 e=ssx3_player_update_input(p,&f->reset,t);if(e)goto done;
 if(p->physics.animation_state.selection_state!=3||p->load_prefix.animation.animation->current[2]!=2){e=EIO;goto done;}
 unsigned crossed=0;
 while(p->physics.submode==6&&release_steps<200){
  struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
  e=ssx3_player_animation_update(a,f->reset.animations,f->reset.catalog,f->reset.random,
   p->load_prefix.character_mask,p->animation_filter,1.0f,f->reset.render_world->identity_transform,p);if(e)goto done;
  e=ssx3_player_update_input(p,&f->reset,t);if(e)goto done;
  if(p->physics.mode==0&&p->physics.submode==6)crossed=1;++release_steps;
 }
  if(!crossed||p->physics.submode!=0||p->physics.mode!=0||
     p->physics.animation_state.selection_state||!release_steps){e=EIO;goto done;}
 e=ssx3_player_compose_pose(p,p->load_prefix.animation.animation->scene,f->reset.render_world);if(e)goto done;
 e=ssx3_player_reset(p,&f->reset);if(e)goto done;
 /* Second genuinely constructed, loaded and bound Human. It is not adopted
  * as a second gameplay player/view: its selection0 is an explicit fixture input. */
 f->stage="Second loaded Human start failure, retained Physics and teardown";
 e=ssx3_player_human_create(&other,&f->inputs);if(e)goto done;
 e=player_fixture_load_human(f,other,banks,&f->reset);if(e)goto done;
 e=ssx3_player_human_bind_input(other,actions);if(e)goto done;
  struct ssx3_player *q=&other->player;
  e=player_fixture_launch_replay(f,p,q);if(e)goto done;
  e=player_fixture_air_rotation(f,p);if(e)goto done;
  e=player_fixture_boost_control(f,p,q);if(e)goto done;
  e=player_fixture_wipeout_impact(f,p,q);if(e)goto done;
  e=player_fixture_score_gain(f,p,q);if(e)goto done;
  e=player_fixture_special_effect(f,human,other);if(e)goto done;
 f->stage="Second loaded Human start failure, retained Physics and teardown";
 e=start_packet(other,r,31,128);if(e)goto done;
 struct ssx3_player_reset_services missing=f->reset;missing.surfaces=NULL;
 unsigned attempts=0;
 do{e=ssx3_player_update_input(q,&missing,t);++attempts;}while(!e&&attempts<100);
 if(e!=ENODATA||q->physics.mode!=0||q->physics.submode!=6||q->physics.input_failure!=ENODATA){e=EIO;goto done;}
 cursor=other->replay_input->cursor;remaining=other->replay_input->remaining;
 if(ssx3_player_update_input(q,&f->reset,t)!=ENODATA||other->replay_input->cursor!=cursor||
    other->replay_input->remaining!=remaining){e=EIO;goto done;}
 e=0;
 done:
 if(e)fprintf(stderr,"Player start input: stage=%s error=%d mode=%d submode=%d state=%d pump=%u release=%u\n",
  f->stage,e,p->physics.mode,p->physics.submode,p->physics.animation_state.selection_state,pump_steps,release_steps);
 t->start_pump_gain=saved_gain;r->state=15;ssx3_player_manager_set_state(manager,saved_state);
 ssx3_replay_input_channel_reset(human->replay_input);
 if(other){int close=ssx3_player_human_close(&other);if(close){fprintf(stderr,"Start input retained Human: %d\n",close);abort();}}
 if(!e)printf("PLAYER_START_INPUT_PASS live_Human_virtual RLE_packet_decode signed_axis delay pump_steps=%u release_steps=%u real_animation_progress Physics_ground_exit two_loaded_Humans latched_missing_surface_failure cleanup no_full_Player_frame_or_Replay_timeline_acceptance\n",pump_steps,release_steps);
 return e;
}
static int player_fixture_reset_routes(struct player_speech_fixture *f,struct ssx3_player_human *human)
{
 struct ssx3_player *p=&human->player;
 struct ssx3_game_mode_selection saved=f->load_mode;
 const int32_t ids[3]={0,14,17};int special_course=-1,error=0,special_checked=0;
 const int32_t event_base=f->world_scripts.event_count;
 /* Actual mode inputs exercise 264E0's three authored course-spawn branches.
  * Do not supply a route, contact, Physics state or Script delivery result. */
 for(unsigned i=0;i<3;i++){
  int course=-1;for(int j=0;j<23;j++)if(f->reset.courses->course_id[j]==ids[i]){course=j;break;}
  if(course<0)return ENODATA;if(ids[i]==14)special_course=course;
  f->load_mode.session=1;f->load_mode.category=4;f->load_mode.course=course;
  f->stage="loaded-world course reset/Physics/WScript queue";
  error=ssx3_player_reset(p,&f->reset);if(error)return error;
  if(p->reset.failure||p->physics.mode!=0||p->physics.submode!=0||
     p->surface_material_index!=0||p->physics.ground.entered_tick!=ssx3_player_manager_tick(f->game.players)||
     p->velocity[2]!=0.0f||f->world_scripts.event_count!=event_base+(int32_t)i+1||
     f->world_scripts.events[event_base+i].kind!=SSX3_WSCRIPT_PLAYER_RESET)return EIO;
 }
 f->load_mode.session=0;f->load_mode.category=4;f->load_mode.course=special_course;
 struct ssx3_player_reset_route route;
 error=ssx3_player_select_reset_route(f->reset.characters,f->reset.service_data,&f->load_mode,
  f->reset.courses,(unsigned)p->selection_index,&route);if(error)return error;
 if(route.kind==SSX3_PLAYER_RESET_SPECIAL){
  f->stage="loaded-world special reset/contact Physics/cleared metrics";
  error=ssx3_player_reset(p,&f->reset);if(error)return error;
  if(p->reset.failure||p->physics.mode!=1||p->physics.submode!=4||!p->contact_physics||
     !p->contact_physics->configured||!p->physics.special_motion.active||
     p->metrics->trick.secondary_time!=0.0f||f->world_scripts.event_count!=event_base+3)return EIO;
  special_checked=1;
  f->stage="native mode1 start-input release back to submode4";
  struct ssx3_native_replay *r=f->game.replay;int32_t saved_replay=r->state,saved_manager=f->game.players->state;
  struct ssx3_player_process *t=&f->game.process->player;
  error=ssx3_player_physics_change_submode(p,&f->reset,6);if(error)return error;
  ssx3_player_manager_set_state(f->game.players,5);r->state=1;
  error=start_packet(human,r,31,128);if(error)return error;
  unsigned steps=0;
  while(p->physics.submode==6&&steps<100){error=ssx3_player_update_input(p,&f->reset,t);if(error)return error;++steps;}
  r->state=saved_replay;ssx3_player_manager_set_state(f->game.players,saved_manager);
  ssx3_replay_input_channel_reset(human->replay_input);
  if(p->physics.mode!=1||p->physics.submode!=4||!p->physics.special_motion.active||
     !p->physics.special_motion.phase||p->physics.special_motion.index!=-1||steps<2)return EIO;
 }
 f->load_mode=saved;error=ssx3_player_reset(p,&f->reset);if(error)return error;
 if(p->physics.mode!=3||p->physics.submode!=6)return EIO;
 printf("PLAYER_RESET_ROUTES_PASS real_World_descriptor_collision_subset_patches=%zu original_flag_decline module_material_contact_caches course_ids0_14_17 Physics0 velocity WScript_three_queued_not_delivered special=%s normal_route_reuse no_gameplay_readiness\n",
  f->world.parent.grid.world.groups[2].count,
   special_checked?"contact_Physics1_start_input_release_submode4_cleared_metrics":"profile_declined_not_qualified");
 return 0;
}
/* Exercise original populated Manager construction against the existing
 * real BAM/World, settings, input, renderer, animation and file owners. The
 * enclosing fixture already services real renderer and file work while a
 * Human loads; this probe never assigns load readiness or injects input. */
static int populated_manager_pump(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 int e=active_draw_pump(f);if(e)return e;
 ssx3_native_renderer_frame(f->reset.renderer,banks);
 return ssx3_renderer_has_error(f->reset.renderer)?(f->reset.renderer->native_error?f->reset.renderer->native_error:EIO):0;
}
static int populated_manager_cancel(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 struct ssx3_player_manager *m=f->game.players;double deadline=active_draw_time()+90.0;
 while(m->populated_init.stage){int e=ssx3_player_manager_cancel_populated(m);
  if(!m->populated_init.stage)return e;
  int ready=1,latched=m->populated_init.failure;
  if(!m->populated_init.cancelling||!latched||ssx3_player_manager_step_populated(m,&ready)!=latched||ready)return EIO;
  if(e!=EBUSY)return e?e:EIO;
  if(active_draw_time()>deadline)return ETIMEDOUT;
  e=populated_manager_pump(f,banks);if(e)return e;
 }
 return 0;
}
static int player_populated_manager_probe(struct player_speech_fixture *f,
 struct ssx3_native_game_action_owner *actions,struct ssx3_command_banks *banks)
{
 struct ssx3_player_manager *m=f->game.players;int e=0,native=0,ready=0,owned=0;
 const struct ssx3_game_mode_selection *previous_mode=f->reset.mode;
 struct ssx3_frontend_rules *rules=&f->game.process->frontend->frontend_rules;
 struct ssx3_frontend_rules previous_rules=*rules;
 struct ssx3_game_services_owner *services=f->inputs.services;
 f->reset.mode=&f->game.process->game_mode.selection;
 /* Explicit component settings go through the original frontend rule APIs.
  * They exercise live shared Player fields rather than unused offset copies. */
 ssx3_frontend_rules_clear(rules);
 ssx3_frontend_rules_set(rules,2,750);
 ssx3_frontend_rules_set(rules,3,1);
 ssx3_frontend_rules_set(rules,6,1);
 ssx3_frontend_rules_set(rules,7,1);
 ssx3_frontend_rules_set(rules,8,1);
 for(unsigned pass=0;pass<4;pass++){
  f->stage=pass==0?"populated 139C0 native error cancellation":pass==1?"populated 139C0 partial-load cancellation":"populated 13860 real Human load";
  if(pass==0&&!ssx3_game_services_character_controller(services,0,-1,&native)){e=native?native:EIO;goto done;}
  e=ssx3_player_manager_begin_populated(m,&f->reset,&f->inputs,actions,&f->animation,f->sound->files,f->live_priority);
  if(e)goto done;owned=1;
  int completed=1,available=1;
  if(ssx3_native_gameplay_open_course_input(&f->game)!=EBUSY||
     ssx3_player_manager_players_loaded(m,&available)!=EBUSY||
     ssx3_native_sound_context_start_gameplay(f->sound,m,&completed)!=EBUSY||completed||
     ssx3_sound_gameplay_begin_tail(f->sound,&f->game,&completed)!=EBUSY||completed||
     ssx3_sound_countdown_music_one(f->sound,&completed)!=EBUSY||completed||m->sound_start_borrowers){e=EIO;goto done;}
  double deadline=active_draw_time()+90.0;
  while(!ready){
   e=populated_manager_pump(f,banks);if(e)goto done;
   e=ssx3_player_manager_step_populated(m,&ready);
   if(pass==0){
    struct ssx3_player_human *partial=m->owned_humans[0];
    if(e!=ERANGE||!partial||ready||m->players[0]!=&partial->player||m->player_count||m->human_count){e=EIO;goto done;}
    e=ssx3_player_manager_step_populated(m,&ready);
    if(e!=ERANGE||m->owned_humans[0]!=partial||ready){e=EIO;goto done;}
    e=populated_manager_cancel(f,banks);if(e)goto done;
    if(!ssx3_game_services_character_controller(services,0,0,&native)){e=native?native:EIO;goto done;}
    owned=0;break;
   }
   if(e)goto done;
   if(pass==1&&m->owned_humans[0]){
    struct ssx3_player *p=&m->owned_humans[0]->player;
    if(ready||p->load_state>=7||m->players[0]!=p||m->humans[0]||m->player_count||m->human_count){e=EIO;goto done;}
    if(ssx3_player_human_close(&m->owned_humans[0])!=EBUSY||m->players[0]!=&m->owned_humans[0]->player){e=EIO;goto done;}
    e=populated_manager_cancel(f,banks);if(e)goto done;owned=0;break;
   }
   if(!ready&&active_draw_time()>deadline){e=ETIMEDOUT;goto done;}
  }
  if(pass<2){
   if(m->players[0]||m->owned_humans[0]||m->human_count||m->player_count||m->animation.owner.registry){e=EIO;goto done;}
   continue;
  }
  if(m->human_count!=2||m->player_count!=2||m->tick||!m->owned_humans[0]||!m->owned_humans[1]){e=EIO;goto done;}
  for(unsigned i=0;i<2;i++){
   struct ssx3_player *p=m->players[i];
   if(!p||m->humans[i]!=p||p!=&m->owned_humans[i]->player||p->load_state!=7||p->load_error||
      p->selection_index!=(int)i||p->local_human_index!=(int)i||!p->input||!p->focus_box||!p->metrics||
      p->effect_value_ad0!=2||p->start_delay_ad8!=750||p->effect_value_ad4!=(i?1u:0u)||
      (!i&&p->reset.scalar_acc!=1.0f)){e=EIO;goto done;}
  }
  f->stage="populated 13860 real course input ownership";
  e=ssx3_native_gameplay_open_course_input(&f->game);if(e)goto done;
  if(!ssx3_native_gameplay_course_input_ready(&f->game)){e=EIO;goto done;}
  if(ssx3_player_manager_retire_human(m,0)!=EBUSY){e=EIO;goto done;}
  e=ssx3_native_gameplay_close_course_input(&f->game);if(e)goto done;
  f->stage="populated 13860 retirement";
  for(unsigned i=2;i-->0;){
   for(;;){e=ssx3_player_manager_retire_human(m,i);if(e!=EBUSY)break;
    if(active_draw_time()>deadline){e=ETIMEDOUT;goto done;}
    e=populated_manager_pump(f,banks);if(e)goto done;
   }
   if(e)goto done;
  }
  e=ssx3_player_manager_close_initialization(m,f->sound->files);if(e)goto done;
  owned=0;ready=0;
 }
 fprintf(stderr,"PLAYER_POPULATED_139C0_PASS native_error_cancel partial_async_cancel admission_guards shared_rules two_real_Humans loaded_reset course_input retirement_reentry component_only\n");
 done:
 if(f->game.course_input){int c=ssx3_native_gameplay_close_course_input(&f->game);if(!e)e=c;}
 if(m->populated_init.stage){int c=populated_manager_cancel(f,banks);if(!e)e=c;}
 if(owned&&!m->populated_init.stage){
  double deadline=active_draw_time()+90.0;
  for(unsigned i=2;i-->0;)while(m->owned_humans[i]){
   int c=ssx3_player_manager_retire_human(m,i);
   if(!m->owned_humans[i]){if(!e)e=c;break;}
   if(c!=EBUSY||active_draw_time()>deadline){if(!e)e=c?c:ETIMEDOUT;break;}
   c=populated_manager_pump(f,banks);if(c){if(!e)e=c;break;}
  }
  if(!m->owned_humans[0]&&!m->owned_humans[1]){
   int c=ssx3_player_manager_close_initialization(m,f->sound->files);if(!e)e=c;
  }
 }
 *rules=previous_rules;f->reset.mode=previous_mode;return e;
}
