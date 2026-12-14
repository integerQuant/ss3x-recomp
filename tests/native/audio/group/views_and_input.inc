static int player_fixture_replay_input(struct player_speech_fixture *f)
{
 f->stage="actual Human input virtual, live binding, two Replay channels and retirement";
 struct ssx3_player_human *human=player_fixture_human(f),*other=NULL;
 struct ssx3_native_replay *replay=f->game.replay;
 struct ssx3_replay_input_channel *a=human->replay_input;
 if(!a||a->count||replay->state!=15||replay->input_gate_601||replay->input_gate_602||replay->input_capacity_stop)return EIO;
 int e=ssx3_player_human_create(&other,&f->inputs);if(e)goto done;
 struct ssx3_replay_input_channel *b=other->replay_input;
 if(!b||a==b||other->player.physics.submode!=14){e=EIO;goto done;}
 struct ssx3_replay_input_channel *declined=NULL;
 e=ssx3_replay_input_history_acquire(&replay->input,&declined);if(e||declined){e=EIO;goto done;}
 struct ssx3_replay_input_record expected,packet;
 e=ssx3_player_input_encode(human->player.input,human->player.physics.submode,&expected);if(e)goto done;
 e=ssx3_player_read_input(&human->player,&packet);if(e)goto done;
 if(memcmp(&packet,&expected,sizeof packet)||a->count){e=EIO;goto done;}
 /* Explicit inputs to F0060's input-only switch. No Replay state-entry,
  * frame recording/playback, clock tick or gameplay completion is supplied. */
 replay->state=0;
 for(unsigned i=0;i<16;i++){
  e=ssx3_player_read_input(&human->player,&packet);if(e)goto done;
  if(memcmp(&packet,&expected,sizeof packet)){e=EIO;goto done;}
 }
 for(unsigned i=0;i<3;i++){e=ssx3_player_read_input(&other->player,&packet);if(e)goto done;}
 if(a->count!=1||a->records[0].first!=(expected.first|16)||a->records[0].second!=expected.second||
    b->count!=1||b->records[0].first!=3||b->records[0].second){e=EIO;goto done;}
 replay->input_gate_601=1;e=ssx3_player_read_input(&human->player,&packet);replay->input_gate_601=0;if(e)goto done;
 replay->input_gate_602=1;e=ssx3_player_read_input(&human->player,&packet);replay->input_gate_602=0;if(e)goto done;
 replay->input_capacity_stop=1;e=ssx3_player_read_input(&human->player,&packet);replay->input_capacity_stop=0;if(e)goto done;
 if(a->count!=1||(a->records[0].first&0xfffu)!=16){e=EIO;goto done;}
 for(unsigned i=0;i<3;i++){
  replay->state=i==0?1:i==1?2:4;
  e=ssx3_player_read_input(&human->player,&packet);if(e)goto done;
  if(packet.first!=(expected.first|16)||packet.second!=expected.second||a->remaining!=15-(int)i){e=EIO;goto done;}
  e=ssx3_player_read_input(&other->player,&packet);if(e)goto done;
  if(packet.first!=3||packet.second||b->remaining!=2-(int)i){e=EIO;goto done;}
 }
 e=ssx3_player_read_input(&other->player,&packet);if(e||packet.first||packet.second||b->cursor!=1){e=EIO;goto done;}
 int found;e=ssx3_replay_input_seek(a,15,&found);if(e||!found){e=EIO;goto done;}
 e=ssx3_player_read_input(&human->player,&packet);if(e||a->cursor!=1){e=EIO;goto done;}
 e=ssx3_player_read_input(&human->player,&packet);if(e||packet.first||packet.second){e=EIO;goto done;}
 /* Inactive/default switch arms preserve the live packet and all cursors.
  * F0060's original result is not an error or readiness publication. */
 for(int32_t state=-1;state<=16;state++){
  if(state==0||state==1||state==2||state==4)continue;
  replay->state=state;int result;
  packet=expected;e=ssx3_native_replay_input(replay,a,&packet,&result);if(e)goto done;
  int want=state==10||state==11||state==12||state==14?0:1;
  if(result!=want||memcmp(&packet,&expected,sizeof packet)||a->cursor!=1||a->remaining){e=EIO;goto done;}
 }
 ssx3_replay_input_channel_reset(a);
 e=ssx3_player_human_close(&other);if(e)goto done;
 e=ssx3_player_human_create(&other,&f->inputs);if(e)goto done;
 if(!other->replay_input||other->replay_input->count||other->replay_input->cursor||other->replay_input->remaining){e=EIO;goto done;}
 done:
 replay->state=15;replay->input_gate_601=replay->input_gate_602=replay->input_capacity_stop=0;
 if(other){int close=ssx3_player_human_close(&other);if(close){fprintf(stderr,"Replay input fixture retained Human: %d\n",close);abort();}}
 if(!e)puts("PLAYER_REPLAY_INPUT_PASS actual_Human_virtual live_binding_and_Physics_submode second_real_Human distinct_owned_channels recording_gates input_state_switch seek_exhaustion retirement_slot_reuse no_full_Player_update_139C0_or_Replay_timeline_acceptance");
 return e;
}
static int player_fixture_open_views(struct player_speech_fixture *f,struct ssx3_native_game_action_owner *actions,int failures)
{
 struct ssx3_native_game_process_context *process=f->game.process;
 struct ssx3_player_human *h=player_fixture_human(f);if(!h)return ENODATA;
 unsigned before=actions->player_borrowers;
 struct ssx3_native_ui_controller saved=actions->controllers[0];
 f->stage="GameView constructor partial unsupported factory cleanup";
 if(failures){
  int32_t preferred=process->camera.preferred_camera[0];process->camera.preferred_camera[0]=0x3f;
  int e=ssx3_native_gameplay_open_views(&f->game,&f->script_owner->observers,actions,1);
  process->camera.preferred_camera[0]=preferred;
  if(e!=ENOTSUP||!f->game.views||f->game.views->construction_error!=ENOTSUP||
     !f->world.view_borrowers||!h->player.camera_borrowers)return EIO;
  if(ssx3_native_gameplay_open_views(&f->game,&f->script_owner->observers,actions,1)!=EBUSY)return EIO;
  e=ssx3_native_gameplay_close_views(&f->game);if(e)return e;
  if(f->world.view_borrowers||h->player.camera_borrowers||actions->player_borrowers!=before)return EIO;
  f->stage="GameView far Chase preferred construction and complete reuse";
  process->camera.preferred_camera[0]=0x3e;
  e=ssx3_native_gameplay_open_views(&f->game,&f->script_owner->observers,actions,1);
  process->camera.preferred_camera[0]=preferred;if(e)return e;
  if(ssx3_game_view_algorithm_selection(f->game.views->owned_views[0]->controller->algorithms->first->algorithm)!=0x3e)return EIO;
  e=ssx3_native_gameplay_close_views(&f->game);if(e)return e;
  if(f->world.view_borrowers||h->player.camera_borrowers||actions->player_borrowers!=before)return EIO;
 }
 f->stage="GameModule GameViewMan real three-controller construction";
 f->stage="GameView effect-settings construction";
 if(!f->game.effect_settings){int e=ssx3_native_gameplay_open_effect_settings(&f->game);if(e)return e;}
 f->stage="GameView live view construction";
 int e=ssx3_native_gameplay_open_views(&f->game,&f->script_owner->observers,actions,1);
 if(e){
  struct ssx3_menu_mesh_scene *scene=h->player.scene_lifetime?ssx3_menu_scene_lifetime_scene(h->player.scene_lifetime):h->player.scene_load.scene;
  fprintf(stderr,"GameView construct error=%d mode=%d submode=%d head=%d scene=%d poses=%d pose_count=%zu contact=%d tick=%u view_error=%d\n",
   e,h->player.physics.mode,h->player.physics.submode,h->player.load_prefix.binding.head,scene!=NULL,
   scene&&scene->bone_transforms,scene?scene->pose_count:0,h->player.contact_physics!=NULL,
   ssx3_player_manager_tick(f->game.players),f->game.views?f->game.views->construction_error:0);
  return e;
 }
 struct ssx3_game_view *v=f->game.views->owned_views[0];
 if(!v||f->game.views->controllers[0]!=v->controller||v->controller->outer_view!=v||
    f->game.views->cameras[0]!=&v->camera||f->game.splash.views[0]!=v||
    f->game.splash.camera_positions[0]!=v->camera.position||v->selected_controller!=2||
    v->manual->algorithms->count!=1||v->controller->algorithms->count!=1||v->script->algorithms->count||
    v->camera.target_projection[1]!=30.0f||v->camera.target_projection[2]!=30000.0f||
    v->controller->input!=&actions->controllers[0]||v->manual->input!=&actions->controllers[0]||
    v->script->input!=&actions->controllers[0]||actions->player_borrowers!=before+3||
    memcmp(&saved,&actions->controllers[0],sizeof saved))return EIO;
 for(unsigned i=0;i<2;i++){
  struct ssx3_game_view_script_object *o=v->script->objects[i];
  if(!o||o->module.kind!=1||o->module.count||o->module.active_groups||
     o->module.registry_slot>=20||f->script_owner->observers.modules[o->module.registry_slot]!=&o->module)return EIO;
 }
 f->stage="GameView manual select";
 uint32_t tick=ssx3_player_manager_tick(f->game.players);
 e=ssx3_game_view_manual_select(v,0x50,tick);if(e)return e;
 e=ssx3_game_view_manual_select(v,0x51,tick);if(e)return e;
 if(v->manual->algorithms->count!=1||ssx3_native_game_actions_close(actions)||
    ssx3_player_manager_retire_human(f->game.players,0)!=EBUSY||!h->player.physics.constructed)return EIO;
 if(!process->effect_buckets.opened){e=ssx3_game_effect_buckets_open(&process->effect_buckets,9);if(e)return e;f->opened_effect_buckets=1;}
 f->stage="GameView transition and Splash construction";
 e=ssx3_native_gameplay_open_view_effects(&f->game,&f->script_owner->observers);if(e)return e;
 return 0;
}
static int player_fixture_camera_reset(struct player_speech_fixture *f)
{
 f->stage="Player placement camera reset versus separate TransitionMan reset";
 struct ssx3_transition_shape_pool *pool=&f->game.process->transition_shapes;
 const float color[4]={0,0,0,1};
 struct ssx3_transition_shape *first=ssx3_transition_shape_solid(pool,color),*other=ssx3_transition_shape_linear(pool,color,0,1);
 if(!first||!other)return ENOMEM;
 int e=ssx3_transition_manager_start_plain(f->game.transition[0],1,first,NULL,1,0,1,NULL);if(e)return e;
 e=ssx3_transition_manager_start_plain(f->game.transition[1],2,other,NULL,1,0,1,NULL);if(e)return e;
 e=ssx3_game_view_controller_reset(f->game.views->controllers[0],ssx3_player_manager_tick(f->game.players));if(e)return e;
 if(!f->game.transition[0]->active||f->game.transition[0]->mode!=1||f->game.transition[0]->first!=first)return EIO;
 e=ssx3_player_reset(&player_fixture_human(f)->player,&f->reset);if(e)return e;
 if(f->game.transition[0]->active||f->game.transition[0]->mode||f->game.transition[0]->first||
    !f->game.transition[1]->active||f->game.transition[1]->mode!=2||f->game.transition[1]->first!=other)return EIO;
 struct ssx3_game_view *v=f->game.views->owned_views[0];
 for(unsigned i=0;i<4;i++)if(!isfinite(v->chase.camera.position[i])||!isfinite(v->chase.camera.orientation[i]))return EDOM;
 return 0;
}
static int player_fixture_manual_frames(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 f->stage="Manual/Editor actual pose/view/projection setting queries and GPU consumer";
 struct ssx3_game_view *v=f->game.views->owned_views[0];
 struct ssx3_renderer_process *render=f->game.process->startup->renderer_process;
 struct ssx3_renderer *r=f->world.render->renderer;
 if(!render||!render->renderer||&render->renderer->renderer!=r)return EINVAL;
  int e=ssx3_game_view_select_controller(v,3);if(e)return e;
  if(ssx3_game_view_update(v)!=ENOTSUP||v->frame_ready)return EIO;
 struct ssx3_player *p=&player_fixture_human(f)->player;
  e=ssx3_game_view_select_controller(v,1);if(e)return e;
 if(!ssx3_renderer_view_stack_push(r,&render->view))return EIO;
 for(unsigned algorithm=0;algorithm<2;algorithm++){
  e=ssx3_game_view_manual_select(v,algorithm?0x50:0x51,ssx3_player_manager_tick(f->game.players));if(e)break;
  struct ssx3_game_view_algorithm *a=algorithm?v->manual->editor:v->manual->manual;
  float position[4];memcpy(position,p->motion.position,sizeof position);
  position[0]-=400.0f;position[2]+=100.0f;
  e=ssx3_game_view_algorithm_manual_input(a,position,algorithm?0.1f:0.0f,algorithm?0.2f:0.0f);if(e)break;
  for(unsigned frame=0;frame<3;frame++){
   e=ssx3_game_view_update(v);if(e)break;
   if(!v->frame_ready||v->camera.projection[0]!=f->game.process->camera.initial_field_of_view||
      v->camera.projection[1]!=30.0f||v->camera.projection[2]!=30000.0f){e=EIO;break;}
   for(unsigned i=0;i<4;i++)if(!isfinite(v->camera.position[i])||!isfinite(v->camera.orientation[i]))e=EDOM;
   if(e)break;
   e=ssx3_game_view_apply(v,&render->view);if(e)break;
   unsigned bank=(unsigned)(r->frame_number%2);size_t before=banks->bank[bank].used;
   ssx3_menu_scene_draw(p->scene_lifetime,r,banks,0,1,1);
   if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;break;}
   if(banks->bank[bank].used<=before){e=ENODATA;break;}
   ssx3_native_renderer_frame(r,banks);
   if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;break;}
  }
  if(e)break;
 }
 if(!ssx3_renderer_view_stack_pop(r,&render->view)&&!e)e=EIO;
 int restored=ssx3_game_view_select_controller(v,2);if(!e)e=restored;
  if(!e)puts("PLAYER_MANUAL_CAMERA_PASS actual_Manual_Editor_setters matrix_quaternion_outer_pose native_view_projection nine_camera_setting_queries real_absent_layer_defaults loaded_Player_mesh_Vulkan_queue_six_frames active_Script_camera_still_refuses no_visibility_or_gameplay_acceptance");
  return e;
 }
static int player_fixture_chase_frames(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 f->stage="default Chase controller frame, real World collision, shake, outer pose and GPU consumer";
 struct ssx3_game_view *v=f->game.views->owned_views[0];
 struct ssx3_renderer_process *render=f->game.process->startup->renderer_process;
 struct ssx3_renderer *r=f->world.render->renderer;struct ssx3_player *p=&player_fixture_human(f)->player;
 if(v->selected_controller!=2||!f->game.player_world||!render||f->game.replay->state!=15)return EINVAL;
 if(!ssx3_renderer_view_stack_push(r,&render->view))return EIO;
 /* This is a direct real5B3C0 camera operation, not a manufactured gameplay
  * collision/event or a changed Player scalar/velocity/Physics decision. */
 int e=ssx3_game_view_request_shake(v,4,1.0f,0.0f);
 uint32_t draws=f->world.render->random.counter;
 for(unsigned frame=0;!e&&frame<8;frame++){
  e=ssx3_game_view_update(v);if(e)break;
  if(!v->frame_ready||v->controller->update_error||v->camera.projection[1]!=30.0f||
     v->camera.projection[2]!=30000.0f||v->placement_hint.patch){e=EIO;break;}
  if(!frame&&(f->world.render->random.counter-draws!=12u||!v->flag_449||!v->chase.shake.active)){e=EIO;break;}
  if(frame==1&&(v->chase.shake.active||!(v->chase.shake.fade>1.9f&&v->chase.shake.fade<2.0f))){e=EIO;break;}
  for(unsigned i=0;i<4;i++)if(!isfinite(v->camera.position[i])||!isfinite(v->camera.orientation[i]))e=EDOM;
  for(unsigned i=3;i<6;i++)if(v->chase.shake.elapsed[i]!=0.0f)e=EIO;
  if(e)break;
  e=ssx3_game_view_apply(v,&render->view);if(e)break;
  unsigned bank=(unsigned)(r->frame_number%2);size_t before=banks->bank[bank].used;
  ssx3_menu_scene_draw(p->scene_lifetime,r,banks,0,1,1);
  if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;break;}
  if(banks->bank[bank].used<=before){e=ENODATA;break;}
  ssx3_native_renderer_frame(r,banks);
  if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;break;}
 }
 if(!ssx3_renderer_view_stack_pop(r,&render->view)&&!e)e=EIO;
 if(!e)e=ssx3_game_view_controller_reset(v->controller,ssx3_player_manager_tick(f->game.players));
 if(!e&&(v->chase.shake.active||v->chase.shake.fade!=0.0f))e=EIO;
 if(!e)puts("PLAYER_CHASE_FRAME_PASS actual_default3_single_node_update stored_pose_and_target persistent_hint_World_query authored_patch_mask_decline real_shake_request_12_RNG_draws_release_fade original_second_bank_frozen_elapsed preserved outer_pose_projection loaded_Player_mesh_Vulkan_eight_frames reset_cleanup no_positive_contact_or_gameplay_acceptance");
 return e;
}
/* Read actual owned algorithm outputs AFTER the production update. These
 * finite-resource references never supply a pose, weight or query result to it. */
static int player_fixture_weighted_pose(struct player_speech_fixture *f,struct ssx3_game_view *v,int *different)
{
 struct ssx3_game_view_algorithm_list *list=v->controller->algorithms;
 struct ssx3_game_view_algorithm_sample actual,first;
 int e=ssx3_game_view_algorithms_pose(list,f->world.render,&actual);if(e)return e;
 e=ssx3_game_view_algorithm_sample(list->first->algorithm,f->world.render,&first);if(e)return e;
 if(actual.blended!=(list->count>1))return EIO;
 __m128 eye=_mm_loadu_ps(f->world.render->zero_vector),target=eye;
 float total=0.0f,raw_total=0.0f,projection[3]={0};
 for(struct ssx3_game_view_algorithm_node *n=list->first;n;n=n->next){
  struct ssx3_game_view_algorithm_sample sample;
  e=ssx3_game_view_algorithm_sample(n->algorithm,f->world.render,&sample);if(e)return e;
  if(memcmp(sample.position,first.position,sizeof sample.position)||memcmp(sample.target,first.target,sizeof sample.target))*different=1;
  if(n->pose_weight>0.0001f){
   total+=n->pose_weight;float incoming=n->pose_weight/total,retained=1.0f-incoming;
   eye=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(sample.position),_mm_set1_ps(incoming)),_mm_mul_ps(eye,_mm_set1_ps(retained)));
   target=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(sample.target),_mm_set1_ps(incoming)),_mm_mul_ps(target,_mm_set1_ps(retained)));
  }
  if(n->weight!=0.0f){
   raw_total+=n->weight;float incoming=n->weight/raw_total,retained=1.0f-incoming;
   for(unsigned i=0;i<3;i++){
    /* For these positive normal F32 inputs, the original PC24 product
     * spill widths equal explicit F32 products; do not contract an FMA. */
    volatile float a=sample.projection[i]*incoming,b=projection[i]*retained;
    projection[i]=a+b;
   }
  }
 }
 float position[4],look[4],native_projection[3];
 if(list->count==1){memcpy(position,first.position,sizeof position);memcpy(look,first.target,sizeof look);}
 else {_mm_storeu_ps(position,eye);_mm_storeu_ps(look,target);position[3]=look[3]=1.0f;}
 if(memcmp(position,actual.position,sizeof position)||memcmp(look,actual.target,sizeof look)||
    memcmp(look,v->chase.calculation.target_position,sizeof look))return EIO;
 e=ssx3_game_view_algorithms_projection(list,native_projection);if(e)return e;
 return memcmp(projection,native_projection,sizeof projection)?EIO:0;
}
static int player_fixture_weighted_frames(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 f->stage="weighted Chase incoming/outgoing update, interruption, owned retirement and native pose consumer";
 struct ssx3_game_view *v=f->game.views->owned_views[0];
 struct ssx3_game_view_algorithm_list *list=v->controller->algorithms;
 struct ssx3_player *p=&player_fixture_human(f)->player;unsigned borrowers=p->camera_borrowers;
 struct ssx3_renderer *r=f->world.render->renderer;
 struct ssx3_renderer_process *render=f->game.process->startup->renderer_process;
 uint32_t tick=ssx3_player_manager_tick(f->game.players);
 if(list->count!=1||list->retiring)return EIO;
 /* Direct66DB0/5EA60 selection inputs, not manufactured Physics or Script
  * events. The second request genuinely interrupts the first transition. */
 int e=ssx3_game_view_controller_select(v->controller,0x3d,0,0.25f,tick);if(e)return e;
 if(list->count!=2||p->camera_borrowers!=borrowers+1)return EIO;
 if(!ssx3_renderer_view_stack_push(r,&render->view))return EIO;
 int different=0;
 for(unsigned frame=0;frame<9;frame++){
  if(frame==1){e=ssx3_game_view_controller_select(v->controller,0x3d,0,0.125f,tick);if(e)break;}
  f->stage="weighted Chase production frame update";
  e=ssx3_game_view_update(v);if(e)break;
  f->stage="weighted Chase raw/cubic weights and actual Player loans";
  unsigned count=frame==0||(frame>=2&&frame<6)?2u:frame==1?3u:1u;
  if(list->count!=count||list->retiring||p->camera_borrowers!=borrowers+count-1||!v->frame_ready){e=EIO;break;}
  if(frame==0&&(list->first->weight!=0.25f||list->first->pose_weight!=0.15625f||
     list->first->next->weight!=0.75f||list->first->next->pose_weight!=0.84375f)){e=EIO;break;}
  if(frame==1&&(list->first->weight!=0.125f||list->first->pose_weight!=0.04296875f||
     list->first->next->weight!=0.125f||list->first->next->next->weight!=0.625f)){e=EIO;break;}
  f->stage="weighted Chase finite live eye/target and raw projection reference";
  e=player_fixture_weighted_pose(f,v,&different);if(e)break;
  f->stage="weighted Chase Player mesh Vulkan consumer";
  e=ssx3_game_view_apply(v,&render->view);if(e)break;
  unsigned bank=(unsigned)(r->frame_number%2);size_t before=banks->bank[bank].used;
  ssx3_menu_scene_draw(p->scene_lifetime,r,banks,0,1,1);
  if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;break;}
  if(banks->bank[bank].used<=before){e=ENODATA;break;}
  ssx3_native_renderer_frame(r,banks);
  if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;break;}
 }
 if(!ssx3_renderer_view_stack_pop(r,&render->view)&&!e)e=EIO;
 if(!e&&(!different||list->first->weight!=1.0f||list->first->pose_weight!=1.0f||list->first->next))e=EIO;
 if(!e){
  f->stage="weighted Chase active transition retained for real enclosing retirement";
  /* Leave a genuine active transition for the existing enclosing Player
   * reset, Script enter/leave and GameView destruction/retirement checks. */
  e=ssx3_game_view_controller_select(v->controller,0x3d,0,0.25f,tick);
  if(!e)e=ssx3_game_view_update(v);
  if(!e&&(list->count!=2||p->camera_borrowers!=borrowers+1))e=EIO;
 }
 if(!e)puts("PLAYER_WEIGHTED_CAMERA_PASS actual_default3_selection two_then_three_owned_algorithms HEAD_step_decays_all_outgoing raw_and_cubic_weights separate_SSE_eye_target_and_raw_projection_reference nonidentical_live_outputs nine_Player_mesh_Vulkan_queue_frames real_outgoing_retirement active_blend_retained_for_enclosing_teardown no_new_interpolation_or_gameplay_acceptance");
 return e;
}
static int player_fixture_chase_classes(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 f->stage="distinct close/default/far Chase class construction, mixed transitions and retirement";
 struct ssx3_game_view *v=f->game.views->owned_views[0];
 struct ssx3_game_view_algorithm_list *list=v->controller->algorithms;
 struct ssx3_player *p=&player_fixture_human(f)->player;
 struct ssx3_renderer *r=f->world.render->renderer;
 struct ssx3_renderer_process *render=f->game.process->startup->renderer_process;
 uint32_t tick=ssx3_player_manager_tick(f->game.players);
 unsigned borrowers=p->camera_borrowers-list->count;
 /*All are actual66DB0 inputs. Do not manufacture a Physics state to choose
  * a class, nor replace an unsupported algorithm with one of these classes. */
 int e=ssx3_game_view_controller_select(v->controller,0x3d,0,1.0f,tick);if(e)return e;
 struct ssx3_game_view_algorithm_sample normal,close,far;
 e=ssx3_game_view_algorithm_sample(list->first->algorithm,f->world.render,&normal);if(e)return e;
 e=ssx3_game_view_controller_select(v->controller,0x3c,0,1.0f,tick);if(e)return e;
 e=ssx3_game_view_algorithm_sample(list->first->algorithm,f->world.render,&close);if(e)return e;
 if(list->count!=1||ssx3_game_view_algorithm_selection(list->first->algorithm)!=0x3c||
    !memcmp(close.position,normal.position,sizeof close.position)||close.projection[0]==normal.projection[0])return EIO;
 e=ssx3_game_view_controller_select(v->controller,0x3e,0,1.0f,tick);if(e)return e;
 e=ssx3_game_view_algorithm_sample(list->first->algorithm,f->world.render,&far);if(e)return e;
 if(list->count!=1||ssx3_game_view_algorithm_selection(list->first->algorithm)!=0x3e||
    !memcmp(far.position,normal.position,sizeof far.position)||!memcmp(far.position,close.position,sizeof far.position)||
    far.projection[0]==normal.projection[0]||far.projection[0]==close.projection[0])return EIO;
 /* Start from a fully weighted far camera, then interrupt close->far with
  * default. This exercises all three distinct virtual calculation routes. */
 e=ssx3_game_view_update(v);if(e)return e;
 e=ssx3_game_view_controller_select(v->controller,0x3c,0,0.25f,tick);if(e)return e;
 if(!ssx3_renderer_view_stack_push(r,&render->view))return EIO;
 int different=0;
 for(unsigned frame=0;frame<9;frame++){
  if(frame==1){e=ssx3_game_view_controller_select(v->controller,0x3d,0,0.125f,tick);if(e)break;}
  e=ssx3_game_view_update(v);if(e)break;
  unsigned count=frame==0||(frame>=2&&frame<6)?2u:frame==1?3u:1u;
  if(list->count!=count||list->retiring||p->camera_borrowers!=borrowers+count){e=EIO;break;}
  if(frame==1&&(ssx3_game_view_algorithm_selection(list->first->algorithm)!=0x3d||
     ssx3_game_view_algorithm_selection(list->first->next->algorithm)!=0x3c||
     ssx3_game_view_algorithm_selection(list->first->next->next->algorithm)!=0x3e)){e=EIO;break;}
  e=player_fixture_weighted_pose(f,v,&different);if(e)break;
  e=ssx3_game_view_apply(v,&render->view);if(e)break;
  unsigned bank=(unsigned)(r->frame_number%2);size_t before=banks->bank[bank].used;
  ssx3_menu_scene_draw(p->scene_lifetime,r,banks,0,1,1);
  if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;break;}
  if(banks->bank[bank].used<=before){e=ENODATA;break;}
  ssx3_native_renderer_frame(r,banks);
  if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;break;}
 }
 if(!ssx3_renderer_view_stack_pop(r,&render->view)&&!e)e=EIO;
 if(!e&&(!different||list->count!=1||p->camera_borrowers!=borrowers+1))e=EIO;
 if(!e){
  e=ssx3_game_view_controller_select(v->controller,0x3e,0,0.25f,tick);
  if(!e)e=ssx3_game_view_update(v);
  if(!e&&(list->count!=2||p->camera_borrowers!=borrowers+2))e=EIO;
 }
 if(!e)puts("PLAYER_CHASE_CLASSES_PASS actual_609E0_60A90_60D60_classes distinct_reset_pose_and_FOV live_shared_keys_and_class_parameters mixed_two_three_one_weights nine_Player_mesh_Vulkan_frames real_Player_loan_retirement active_far_default_blend_for_enclosing_reset_Script_teardown no_mode5_Script_Replay_or_gameplay_acceptance");
 return e;
}
