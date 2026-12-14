static int player_fixture_script_camera(struct player_speech_fixture *f,struct ssx3_player_human *human,
 struct ssx3_native_script_object *program,const int32_t roles[3],int course_index,struct ssx3_command_banks *banks)
{
 int native=0,error=0;
 struct ssx3_render_world *w=f->world.render;
 const struct ssx3_script_selection_services selection={f->game.players,f->inputs.characters,f->inputs.service_data,w,f->sound};
 struct ssx3_native_script_composite *composite=&f->script_embedded.composite[0];
 struct ssx3_game_view *script_view=f->game.views->owned_views[0];
 /* One real program context owns scope0 kind1, scope4 kind2, scope5 kind3 and the
  * authored scope1 type8 events. Component time is explicit. First cancel
  * with class2 live; then perform the full switch twice for reuse. */
 if(program->asset.scope_count<=5||program->asset.scopes[0].commands[0].observer_key!=2||
    program->asset.scopes[4].commands[0].observer_key!=0||program->asset.scopes[5].commands[0].observer_key!=0){error=ENODATA;goto done;}
 f->saved_script_course=f->game.process->game_mode.selection.course;
 if(!ssx3_game_services_mode_course(f->sound->process->services,course_index,&native)){error=native?native:EIO;goto done;}
 f->script_course_changed=1;
 struct ssx3_renderer *camera_renderer=w->renderer;
 struct ssx3_renderer_process *camera_render=f->game.process->startup->renderer_process;
 unsigned camera_frames=0;float first_script_view[3][16];
 for(unsigned cycle=0;cycle<3;cycle++){
  f->stage="Script camera descriptor and original scopes 0, 4, 5, 1";
  const int32_t camera_roles[3]={cycle==2?-1:0,roles[1],roles[2]};
  if(!ssx3_native_script_prepare_loaded(&f->scripts,f->game.players,0,camera_roles,&f->transition_context,&native)||
     !ssx3_native_script_start_loaded(&f->scripts,f->transition_context,0,cycle==1?1:0,0,&native)){error=native?native:EIO;goto done;}
  struct ssx3_native_script_task *task=f->transition_context->task;
  float camera_rate=cycle==1?0.5f:cycle==2?2.0f:1.0f;
  if(!ssx3_native_script_context_set_time_scale(&f->scripts,f->transition_context->ordinal,camera_rate,&native)){error=native?native:EIO;goto done;}
  /* F3310 first frame initializes and flushes all six scopes in Source order. */
  uint32_t source_count=f->scripts.index.entries[0].key;
  if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)){error=native?native:EIO;goto done;}
  if(f->scripts.index.entries[0].key!=source_count+1u||f->transition_context->source_state!=4||
     !task->scopes[2].ready||!task->scopes[3].ready){error=EIO;goto done;}
  struct ssx3_native_script_scope *relative=&task->scopes[0].values,*absolute=&task->scopes[4].values,*third=&task->scopes[5].values,*events=&task->scopes[1].values;
  struct ssx3_native_script_handler *relative_handler=relative->observer,*absolute_handler=absolute->observer,*third_handler=third->observer;
  if(!relative_handler||!absolute_handler||!third_handler||relative->count!=9||absolute->count!=10||third->count!=10||
     composite->subordinate[0].kind!=1||composite->subordinate[1].kind!=2||composite->subordinate[2].kind!=3||composite->module.active_groups!=1){error=EIO;goto done;}
  int8_t role_selector;memcpy(&role_selector,relative->command->encoded_metadata+34,1);
  struct ssx3_player *camera_player=NULL;
  error=ssx3_player_script_target(f->game.players,task->context->descriptor->roles,role_selector,&camera_player);
  if(error)goto done;
  if(role_selector!=0||(cycle==2?camera_player!=NULL:camera_player!=f->game.players->humans[0])){error=EIO;goto done;}
  if(!camera_player)camera_player=f->game.players->humans[0];
  if(!camera_player||!camera_player->scene_lifetime){error=ENODATA;goto done;}
  if(!camera_player->camera_borrowers){error=EIO;goto done;}
  unsigned player_borrowers=camera_player->camera_borrowers-1;
  if(!ssx3_renderer_view_stack_push(camera_renderer,&camera_render->view)){error=EIO;goto done;}
  const float frames[8]={0,30,90,120,180,230,260,320};float previous=0;
  unsigned frame_count=cycle?8:2;
  for(unsigned frame=0;frame<frame_count;frame++){
   f->stage="Script camera authored scope curves and channel switch";
   while(previous<frames[frame]){
    if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)){error=native?native:EIO;break;}
    previous+=camera_rate;
   }
   if(error)break;
   previous=frames[frame];
   if(frame==7){
    if(script_view->script->active||script_view->script->algorithms->count||script_view->selected_controller!=2||
       composite->selectors[0]!=-1||composite->selectors[1]!=-1||camera_player->camera_borrowers!=player_borrowers){error=EIO;break;}
    continue;
   }
   unsigned class2=frame<2,third_camera=frame>=5,channel=class2||third_camera?0:1;
   struct ssx3_native_script_value_view event;ssx3_native_script_scope_first_value(events,&event);
   if(event.kind!=2||!event.current.count||!event.extra.events||event.extra.events->slot!=channel||
      event.extra.events->kind!=(class2?1u:third_camera?3u:2u)||!event.extra.events->extra||
      !event.extra.events->extra_bytes||*(const int8_t *)event.extra.events->extra!=8){error=EIO;break;}
   if(camera_player->camera_borrowers!=player_borrowers+(class2?1u:0u)){error=EIO;break;}
   struct ssx3_native_script_handler *handler=class2?relative_handler:third_camera?third_handler:absolute_handler;
   int32_t target_index=composite->selectors[channel];
   if(target_index<0||target_index>=2||composite->selectors[1-channel]!=-1){error=EIO;break;}
   struct ssx3_game_view_script_object *target=composite->channel_targets[target_index];
   if(!target||target->handler!=handler||!target->algorithm||!target->algorithm_linked||target->weight!=1.0f||
      target->module.active_groups!=1||handler->view_borrowers!=1||!script_view->script->active||
      script_view->script->algorithms->count!=1||script_view->selected_controller!=3||
      (!class2&&relative_handler->view_borrowers)){error=EIO;break;}
   if(!frame){
    f->stage="Script camera retained view and scope refusal";
    if(ssx3_game_view_close(script_view)!=EBUSY||!script_view->constructed||
       ssx3_native_script_scope_close_curves(relative,&native)||native!=EBUSY||
       relative->observer!=relative_handler||relative_handler->scope!=relative){error=EIO;break;}
    if(!cycle){
     f->stage="Script camera other-task selector arbitration and scope cleanup";
     struct ssx3_native_script_context **other=&f->descriptor_contexts[0];
     struct ssx3_game_view_script_object *old_target=target;
     struct ssx3_game_view_algorithm *old_algorithm=target->algorithm;
     if(!ssx3_native_script_prepare_loaded(&f->scripts,f->game.players,0,camera_roles,other,&native)||
        !ssx3_native_script_start_loaded(&f->scripts,*other,0,0,0,&native)){error=native?native:EIO;break;}
     if(!ssx3_native_script_task_scope_begin(&f->scripts,(*other)->task,0,0,&native)||
        (*other)->task->scopes[0].values.observer||!(*other)->task->scopes[0].ready||
        composite->enter_declined){error=native?native:EIO;break;}
     for(unsigned n=0;n<10;n++){size_t slot=composite->members[n]->registry_slot;
      if(slot>=30||f->scripts.observers.entries[slot].script_id!=task->script_id){error=EIO;break;}}
     if(error)break;
     if(!ssx3_native_script_stop_loaded(&f->scripts,*other,&native)){error=native?native:EIO;break;}*other=NULL;
     if(relative_handler->view_borrowers!=1||relative_handler->scope!=relative||
        old_target->handler!=relative_handler||old_target->algorithm!=old_algorithm||
        !old_target->algorithm_linked||script_view->script->algorithms->count!=1||
        script_view->selected_controller!=3||camera_player->camera_borrowers!=player_borrowers+1||
        f->transition_context->task!=task||!f->transition_context->started||
        composite->module.active_groups!=1||program->asset.task_uses!=1||f->scripts.index.slots[0].state!=1){error=EIO;break;}
    }
   }
   f->stage="Script camera actual outer pose";
   error=ssx3_game_view_update(script_view);if(error)break;
   if(!script_view->frame_ready){error=EIO;break;}
   if(cycle&&(!frame||frame==2||frame==5)){
    unsigned kind=frame==5?2:frame==2;
    if(cycle==1)memcpy(first_script_view[kind],script_view->camera.view,sizeof first_script_view[kind]);
    else if(memcmp(first_script_view[kind],script_view->camera.view,sizeof first_script_view[kind])){error=EIO;break;}
   }
   f->stage="Script camera Vulkan view and real mesh consumption";
   error=ssx3_game_view_apply(script_view,&camera_render->view);if(error)break;
   unsigned bank=(unsigned)(camera_renderer->frame_number%2);size_t before=banks->bank[bank].used;
   ssx3_menu_scene_draw(human->player.scene_lifetime,camera_renderer,banks,0,1,1);
   if(ssx3_renderer_has_error(camera_renderer)){error=camera_renderer->native_error?camera_renderer->native_error:EIO;break;}
   if(banks->bank[bank].used<=before){error=ENODATA;break;}
   ssx3_native_renderer_frame(camera_renderer,banks);
   if(ssx3_renderer_has_error(camera_renderer)){error=camera_renderer->native_error?camera_renderer->native_error:EIO;break;}
   ++camera_frames;
  }
  if(!ssx3_renderer_view_stack_pop(camera_renderer,&camera_render->view)&&!error)error=EIO;
  if(error)goto done;
  if(cycle==2){
   /* The final F28E0 update has also closed all scopes; the context keeps
    * its actual task, descriptor and index reference until explicit leave. */
   if(f->transition_context->started||task->scheduled_state||
      f->transition_context->source_state!=2||f->transition_context->task!=task||
      !f->transition_context->source_ref||!f->transition_context->descriptor){error=native?native:EIO;goto done;}
  }
  f->stage="Script camera source-ordered whole-context retirement";
  if(cycle==1){
   if(f->transition_context->active||f->transition_context->task||f->transition_context->descriptor||
      f->transition_context->source_ref||f->transition_context->automatic_retirement){error=EIO;goto done;}
  }else if(!ssx3_native_script_stop_loaded(&f->scripts,f->transition_context,&native)){error=native?native:EIO;goto done;}
  f->transition_context=NULL;
  if(script_view->selected_controller!=2||script_view->script->active||script_view->script->algorithms->count||
     script_view->script->algorithms->retiring||relative_handler->view_borrowers||relative_handler->scope||
     absolute_handler->view_borrowers||absolute_handler->scope||third_handler->view_borrowers||third_handler->scope||composite->selectors[0]!=-1||composite->selectors[1]!=-1||
     composite->module.active_groups||composite->pending_target||program->asset.task_uses||f->scripts.index.slots[0].state||
     camera_player->camera_borrowers!=player_borrowers){error=EIO;goto done;}
  for(unsigned n=0;n<10;n++){size_t slot=composite->members[n]->registry_slot;
   if(slot>=30||f->scripts.observers.entries[slot].script_id!=-1){error=EIO;goto done;}}
  for(unsigned i=0;i<2;i++)if(composite->channel_targets[i]->handler||composite->channel_targets[i]->algorithm||
     composite->channel_targets[i]->module.active_groups){error=EIO;goto done;}
 }
 if(!ssx3_game_services_mode_course(f->sound->process->services,f->saved_script_course,&native)){error=(native?native:EIO);goto done;}
 f->script_course_changed=0;
 if(camera_frames!=16){error=(EIO);goto done;}
 puts("PLAYER_SCRIPT_CAMERA_CLASS2_SWITCH_PASS original_scope0_kind1_scope4_kind2_scope5_kind3_scope1_events_course17_real_marker_FA5B0_curve_pose_projection_sixteen_Vulkan_mesh_frames_other_task_declined_scope_owner_preserved_exact_retirement_reuse component_F3310_six_scope_unit_frame_no_outer_scheduler");
done:
 /* Retire camera borrows before returning to the enclosing live input owner,
  * including a failed fixture assertion or partial native enter. */
 for(unsigned i=0;i<10;i++)if(f->descriptor_contexts[i]){
  int e=0;if(!ssx3_native_script_stop_loaded(&f->scripts,f->descriptor_contexts[i],&e)){if(!error)error=e?e:EIO;}
  else f->descriptor_contexts[i]=NULL;
 }
 if(f->transition_context){
  int e=0;if(!ssx3_native_script_stop_loaded(&f->scripts,f->transition_context,&e)){
   fprintf(stderr,"Script camera retained cleanup: %d\n",e);if(!error)error=e?e:EIO;
  }else f->transition_context=NULL;
 }
 if(f->script_course_changed&&!f->transition_context){
  int e=0;if(!ssx3_game_services_mode_course(f->sound->process->services,f->saved_script_course,&e)){if(!error)error=e?e:EIO;}
  else f->script_course_changed=0;
 }
 return error;
}
/* F1AB0 against the real script65 scope8 camera X curve: keys 0, 70,
 * 220. Exercise one retained value before, at and after the real boundary. */
static int player_fixture_script65_curve_boundary(struct player_speech_fixture *f,
 struct ssx3_native_script_task *task,struct ssx3_native_script_object *program)
{
 int error=0;unsigned char animated=0;
 struct ssx3_script_program_command *command=&program->asset.scopes[8].commands[0];
 if(command->local_count<1||command->locals[0].kind!=0)return ENODATA;
 struct ssx3_script_program_local *local=&command->locals[0];
 if(!ssx3_script_program_local_prepare(local,&error))return error?error:EIO;
 struct ssx3_native_script_curve_asset *asset=&local->value.curve;
 if(asset->count<3||asset->keys[0].time!=0||asset->keys[1].time!=70||
    asset->keys[2].time!=220||asset->keys[0].coefficient[3]!=-1300.0f||
    asset->keys[1].coefficient[3]!=-1200.0f)return ENODATA;
 struct ssx3_native_script_curve_value *value=NULL;
 if(!ssx3_native_script_curve_create(&f->scripts.arena,asset,&task->scopes[8].values,&value,&animated,&error))return error?error:EIO;
 if(!animated||!ssx3_native_script_curve_update(value,69.0f)||
    !(*ssx3_native_script_curve_current(value)>-1203.0f&&*ssx3_native_script_curve_current(value)<-1201.0f)||
    !ssx3_native_script_curve_update(value,70.0f)||*ssx3_native_script_curve_current(value)!=-1200.0f||
    !ssx3_native_script_curve_update(value,71.0f)||
    !(*ssx3_native_script_curve_current(value)>-1197.0f&&*ssx3_native_script_curve_current(value)<-1195.0f))error=EIO;
 if(!ssx3_native_script_curve_destroy(&value)&&!error)error=EBUSY;
 return error;
}
/* Unmodified 65 contains two Player alternatives and two command4
 * alternatives. The caller retains the live Human, camera and Sound owners. */
/* F0A60 follows the current pool cell's post-callback link. A real newer
 * handlerless task automatically retires ahead of a live earlier owner;
 * its free-list link skips the earlier active task for that pass. */
static int player_fixture_script_task_retirement_order(struct player_speech_fixture *f,
 struct ssx3_native_script_object *program,const struct ssx3_script_selection_services *selection)
{
 int native=0,error=0;const int32_t roles[3]={0,-1,-1};
 struct ssx3_native_script_runtime *r=&f->scripts;
 struct ssx3_native_script_context **older=&f->descriptor_contexts[0],**reuse=&f->descriptor_contexts[1];
 struct ssx3_native_script_task *older_task=NULL,*head_task=NULL;
 struct ssx3_native_script_context *head_context=NULL;
 struct ssx3_native_script_descriptor *older_descriptor=NULL,*head_descriptor=NULL;
 struct ssx3_native_script_handler *older_handler=NULL;
 if(*older||*reuse||f->transition_context)return EBUSY;
 f->stage="Script 65 original active successor and retiring head";
 if(!ssx3_native_script_prepare_loaded(r,f->game.players,65,roles,older,&native)||
    !ssx3_native_script_start_loaded(r,*older,0,0,0,&native)||
    !ssx3_native_script_context_set_time_scale(r,(*older)->ordinal,0.01f,&native)){
  error=native?native:EIO;goto done;
 }
 older_task=(*older)->task;older_descriptor=(*older)->descriptor;
 if(!ssx3_native_script_runtime_frame(r,selection,&native)){error=native?native:EIO;goto done;}
 older_handler=older_task->scopes[0].values.observer;
 if(!older_handler||!(*older)->source_ref||older_task->scheduled_time!=0.0f){error=EIO;goto done;}
 if(!ssx3_native_script_prepare_loaded(r,f->game.players,65,roles,&f->transition_context,&native)||
    !ssx3_native_script_start_loaded(r,f->transition_context,0,1,0,&native)||
    !ssx3_native_script_context_set_time_scale(r,f->transition_context->ordinal,INFINITY,&native)){
  error=native?native:EIO;goto done;
 }
 head_context=f->transition_context;head_task=head_context->task;head_descriptor=head_context->descriptor;
 if(r->active_tasks!=head_task||head_task->next!=older_task||
    !ssx3_native_script_runtime_frame(r,selection,&native)){error=native?native:EIO;goto done;}
 if(head_task->scheduled_state!=4||older_task->scheduled_time!=0.01f||
    !f->transition_context->source_ref||program->asset.task_uses!=2||r->index.slots[65].state!=2){error=EIO;goto done;}
 for(size_t i=0;i<head_task->scope_count;i++)
  if(!head_task->scopes[i].ready||head_task->scopes[i].values.observer){error=EIO;goto done;}
 float before=older_task->scheduled_time;
 if(!ssx3_native_script_runtime_frame(r,selection,&native)){error=native?native:EIO;goto done;}
 if(!head_context->active)f->transition_context=NULL;
 if(head_context->active||head_context->task||head_context->descriptor||
    head_context->source_ref||r->active_tasks!=older_task||r->free_tasks!=head_task||
    older_task->scheduled_time!=before||(*older)->task!=older_task||(*older)->descriptor!=older_descriptor||
    !(*older)->source_ref||older_task->scopes[0].values.observer!=older_handler||
    program->asset.task_uses!=1||r->index.slots[65].state!=1){error=EIO;goto done;}
 f->transition_context=NULL;
 if(!ssx3_native_script_runtime_frame(r,selection,&native)||older_task->scheduled_time!=0.02f||
    older_task->scopes[0].values.observer!=older_handler){error=native?native:EIO;goto done;}
 /* F0A80 reuses the actual returned pool cell and F7F70 descriptor. */
 if(!ssx3_native_script_prepare_loaded(r,f->game.players,65,roles,reuse,&native)||
    (*reuse)->task!=head_task||(*reuse)->descriptor!=head_descriptor||!(*reuse)->source_ref||
    !ssx3_native_script_stop_loaded(r,*reuse,&native)){error=native?native:EIO;goto done;}
 *reuse=NULL;
 if(!ssx3_native_script_stop_loaded(r,*older,&native)){error=native?native:EIO;goto done;}
 *older=NULL;
 if(program->asset.task_uses||r->index.slots[65].state){error=EIO;goto done;}
 fprintf(stderr,"PLAYER_SCRIPT_TASK_RETIRE_ORDER_PASS original_65_two_real_tasks auto_retired_head_free_list_skips_active_successor next_frame_advances pool_descriptor_and_archive_reuse\n");
done:
 if(f->transition_context){int e=0;if(ssx3_native_script_stop_loaded(r,f->transition_context,&e))f->transition_context=NULL;else if(!error)error=e?e:EIO;}
 if(*reuse){int e=0;if(ssx3_native_script_stop_loaded(r,*reuse,&e))*reuse=NULL;else if(!error)error=e?e:EIO;}
 if(*older){int e=0;if(ssx3_native_script_stop_loaded(r,*older,&e))*older=NULL;else if(!error)error=e?e:EIO;}
 return error;
}
/* F3500 can store an unordered rate, but F2CB0 runs a queued seek at
 * finite rates. These are actual authored scopes and the retained context. */
static int player_fixture_script_nonfinite_seek(struct player_speech_fixture *f,
 struct ssx3_native_script_object *program,const struct ssx3_script_selection_services *selection)
{
 int native=0,error=0;const int32_t roles[3]={0,-1,-1};
 struct ssx3_native_script_runtime *r=&f->scripts;
 if(f->transition_context)return EBUSY;
 for(unsigned cycle=0;cycle<2;cycle++){
  uint32_t wanted=cycle?UINT32_C(0x7f800000):UINT32_C(0x7fc12345),actual=0;
  float rate;memcpy(&rate,&wanted,sizeof rate);
  f->stage=cycle?"Script 65 looping infinity queued seek":"Script 65 NaN queued seek";
  if(!ssx3_native_script_prepare_loaded(r,f->game.players,65,roles,&f->transition_context,&native)||
     !ssx3_native_script_start_loaded(r,f->transition_context,0,0,(uint8_t)cycle,&native)||
     !ssx3_native_script_context_set_time_scale(r,f->transition_context->ordinal,rate,&native)){
   error=native?native:EIO;goto done;
  }
  struct ssx3_native_script_context *c=f->transition_context;
  struct ssx3_native_script_task *task=c->task;
  struct ssx3_native_script_descriptor *descriptor=c->descriptor;
  /* A queued step would run after the seek at the restored unsupported
   * rate: reject before advancing, retain both real queued controls. */
  if(!ssx3_native_script_task_queue_seek(task,0,&native)||
     !ssx3_native_script_task_queue_step(task,&native)||
     ssx3_native_script_runtime_frame(r,selection,&native)||native!=ENOTSUP||
     task->control_b!=0||task->pending_steps!=1||task->scheduled_state){error=EIO;goto done;}
  if(!ssx3_native_script_task_queue_seek(task,0,&native)||task->pending_steps){error=native?native:EIO;goto done;}
  feclearexcept(FE_INVALID);
  if(!ssx3_native_script_runtime_frame(r,selection,&native)){error=native?native:EIO;goto done;}
  if(!cycle&&!fetestexcept(FE_INVALID)){error=EIO;goto done;}
  memcpy(&actual,&task->time_scale,sizeof actual);
  struct ssx3_native_script_handler *handler=task->scopes[0].values.observer;
  if(actual!=wanted||task->scheduled_time!=0.0f||task->scheduled_state!=3||!handler||
     c->descriptor!=descriptor||!c->source_ref||!c->started){error=EIO;goto done;}
  if(!ssx3_native_script_task_queue_seek(task,3,&native)||
     !ssx3_native_script_runtime_frame(r,selection,&native)){error=native?native:EIO;goto done;}
  memcpy(&actual,&task->time_scale,sizeof actual);
  if(actual!=wanted||task->scheduled_time!=3.0f||task->scopes[0].values.observer!=handler||
     f->game.views->owned_views[0]->selected_controller!=3){error=EIO;goto done;}
  /* Backward F2CB0 closes and reopens the same real selected owners. */
  if(!ssx3_native_script_task_queue_seek(task,0,&native)||
     !ssx3_native_script_runtime_frame(r,selection,&native)){error=native?native:EIO;goto done;}
  memcpy(&actual,&task->time_scale,sizeof actual);
  if(actual!=wanted||task->scheduled_time!=0.0f||!task->scopes[0].values.observer||
     c->descriptor!=descriptor||!c->source_ref||!c->started){error=EIO;goto done;}
  if(!ssx3_native_script_task_queue_step(task,&native)||
     ssx3_native_script_runtime_frame(r,selection,&native)||native!=ENOTSUP||
     task->pending_steps!=1||task->scheduled_time!=0.0f){error=EIO;goto done;}
  if(!ssx3_native_script_context_set_time_scale(r,c->ordinal,2.0f,&native)||
     !ssx3_native_script_runtime_frame(r,selection,&native)||task->scheduled_time!=2.0f||
     task->pause_count!=1||task->pending_steps){error=native?native:EIO;goto done;}
  if(!ssx3_native_script_stop_loaded(r,c,&native)){error=native?native:EIO;goto done;}
  f->transition_context=NULL;
  if(task->time_scale!=1.0f||program->asset.task_uses||r->index.slots[65].state){error=EIO;goto done;}
 }
 fprintf(stderr,"PLAYER_SCRIPT_NONFINITE_SEEK_PASS original_65_nan_payload_loop_infinity finite_forward_backward_callbacks queued_step_guard owner_retirement_reuse component\n");
done:
 if(f->transition_context){int e=0;if(ssx3_native_script_stop_loaded(r,f->transition_context,&e))f->transition_context=NULL;else if(!error)error=e?e:EIO;}
 return error;
}
/* Exercise F2410 against the real pending Source state1 and nested pause. */
static int player_fixture_script_pending_auto_seek(struct player_speech_fixture *f,
 struct ssx3_native_script_object *program,const struct ssx3_script_selection_services *selection)
{
 int native=0,error=0;const int32_t roles[3]={0,-1,-1};
 struct ssx3_native_script_runtime *r=&f->scripts;
 if(f->transition_context)return EBUSY;
 f->stage="Script 65 pending paused auto-release seek and cell reuse";
 if(!ssx3_native_script_prepare_loaded(r,f->game.players,65,roles,&f->transition_context,&native)||
    !ssx3_native_script_start_loaded(r,f->transition_context,0,1,0,&native)){
  error=native?native:EIO;goto done;
 }
 struct ssx3_native_script_context *c=f->transition_context;
 struct ssx3_native_script_task *task=c->task;
 uint32_t count=r->index.entries[65].key;
 if(!ssx3_native_script_context_set_time_scale(r,c->ordinal,0.3f,&native)||
    !ssx3_native_script_context_pause(r,c->ordinal,&native)||
    !ssx3_native_script_context_pause(r,c->ordinal,&native)||
    !ssx3_native_script_task_queue_seek(task,0,&native)||
    !ssx3_native_script_runtime_frame(r,selection,&native)||
    task->scheduled_state!=3||task->scheduled_time!=0.0f||task->pause_count!=2||
    task->control_b!=-1||task->control_a!=337||task->time_scale!=0.3f||
    !task->scopes[0].values.observer||r->index.entries[65].key!=count+1u||
    !c->started||!c->source_ref){error=native?native:EIO;goto done;}
 /* Equal again performs no extra update; forward seek temporarily unpauses. */
 if(!ssx3_native_script_task_queue_seek(task,0,&native)||
    !ssx3_native_script_runtime_frame(r,selection,&native)||
    task->scheduled_time!=0.0f||task->pause_count!=2||
    !ssx3_native_script_task_queue_seek(task,3,&native)||
    !ssx3_native_script_runtime_frame(r,selection,&native)||
    task->scheduled_time!=3.0f||task->pause_count!=2||task->time_scale!=0.3f||
    !ssx3_native_script_runtime_frame(r,selection,&native)||task->scheduled_time!=3.0f||
    !ssx3_native_script_task_queue_seek(task,400,&native)||
    !ssx3_native_script_runtime_frame(r,selection,&native)||
    c->active||c->task||c->descriptor||c->source_ref||task->context||
    task->scheduled_state||task->time_scale!=0.3f||r->free_tasks!=task||
    program->asset.task_uses||r->index.slots[65].state){error=native?native:EIO;goto done;}
 f->transition_context=NULL;
 if(!ssx3_native_script_prepare_loaded(r,f->game.players,65,roles,&f->transition_context,&native)||
    f->transition_context->task!=task||
    !ssx3_native_script_start_loaded(r,f->transition_context,0,0,0,&native)||
    !ssx3_native_script_runtime_frame(r,selection,&native)||
    !task->scopes[0].values.observer||!f->transition_context->source_ref||
    !ssx3_native_script_stop_loaded(r,f->transition_context,&native)){
  error=native?native:EIO;goto done;
 }
 f->transition_context=NULL;
 if(program->asset.task_uses||r->index.slots[65].state){error=EIO;goto done;}
 /* The first dispatch can also seek directly beyond the authored end. */
 if(!ssx3_native_script_prepare_loaded(r,f->game.players,65,roles,&f->transition_context,&native)||
    !ssx3_native_script_start_loaded(r,f->transition_context,0,1,0,&native)){
  error=native?native:EIO;goto done;
 }
 c=f->transition_context;task=c->task;
 if(!ssx3_native_script_context_set_time_scale(r,c->ordinal,400.0f,&native)||
    !ssx3_native_script_task_queue_seek(task,400,&native)||
    !ssx3_native_script_runtime_frame(r,selection,&native)||
    c->active||c->task||c->source_ref||task->context||r->free_tasks!=task||
    task->time_scale!=400.0f||program->asset.task_uses||r->index.slots[65].state){
  error=native?native:EIO;goto done;
 }
 f->transition_context=NULL;
 fprintf(stderr,"PLAYER_SCRIPT_PENDING_AUTO_SEEK_PASS original_65 pending_equal_nested_pause forward_retire cell_reuse component\n");
done:
 if(f->transition_context){int e=0;if(ssx3_native_script_stop_loaded(r,f->transition_context,&e))f->transition_context=NULL;else if(!error)error=e?e:EIO;}
 return error;
}
static int player_fixture_script_alternatives(struct player_speech_fixture *f,const int *priority,struct ssx3_command_banks *banks)
{
 int native=0,error=0;struct ssx3_ui_file file={0};struct ssx3_native_owned_archive *archive=NULL;
 const struct ssx3_native_archive_node *program_node=NULL,*animation=NULL;
 struct ssx3_native_script_object *pending=NULL;struct ssx3_animation_asset_installation installed={0};
 unsigned published=0,queued_observed=0,mapping_observed=0,camera_frames=0;
 struct ssx3_renderer *renderer=f->world.render->renderer;
 struct ssx3_renderer_process *render=f->game.process->startup->renderer_process;
 struct ssx3_game_view *view=f->game.views->owned_views[0];int view_pushed=0;
 f->stage="Script 65 original archive and animations";
 if(!ssx3_ui_xsh_file_load(&file,f->sound->files,"data/scripts/scdat.big|data/scripts/00000065.big",*priority)){
  error=file.result.native_error?file.result.native_error:EIO;goto done;
 }
 error=ssx3_native_owned_archive_open(&archive,&file.bytes,file.size);if(error)goto done;
 if(!ssx3_ui_file_close(&file,f->sound->files,*priority)){error=EIO;goto done;}
 const struct ssx3_native_archive_node *root=ssx3_native_owned_archive_root(archive);
 for(size_t i=0;i<root->count;i++){
  if(!strcmp(root->members[i].name,"scr00000065.isb"))program_node=root->members[i].node;
  if(!strcmp(root->members[i].name,"anm00000065.afl"))animation=root->members[i].node;
 }
 if(!program_node||!animation){error=ENODATA;goto done;}
 if(ssx3_animation_assets_install(&f->script_animations,65,animation->bytes,animation->size,&installed)!=SSX3_ANIMATION_DECODE_OK){error=installed.native_error?installed.native_error:EIO;goto done;}
 if(!ssx3_script_program_publish(&f->scripts.index,archive,program_node,65,&native)){error=native?native:EIO;goto done;}
 published=1;
 struct ssx3_native_script_object *program=f->scripts.index.slots[65].object;
 if(!program||program->asset.scope_count!=9||program->asset.scopes[0].source_command_count!=2||
    program->asset.scopes[1].source_command_count!=2){error=ENODATA;goto done;}
 /* 1194B0 mounted this actual selected language provider. Verify both
  * Source's explicit provider lookup and its empty-selector search against
  * the original 20C2 voice file before the authored request starts. */
 f->stage="Script 65 real language archive provider";
 const char *dj_member="data\\speech\\char\\PA_Rider_Race_Intro_eng.dat";
 const char *dj_named="data/audio/english.big|data\\speech\\char\\PA_Rider_Race_Intro_eng.dat";
 char dj_unqualified[128];snprintf(dj_unqualified,sizeof dj_unqualified,"|%s",dj_member);
 uint32_t named_size=0,search_size=0,direct_size=0;struct ssx3_native_file_result named={0},search={0},direct={0};
 if(!ssx3_native_file_path_info(f->sound->files,NULL,dj_named,&named_size,&named)||
    !ssx3_native_file_path_info(f->sound->files,NULL,dj_unqualified,&search_size,&search)||
    !ssx3_native_file_path_info(f->sound->files,NULL,dj_member,&direct_size,&direct)||
    !named_size||named_size!=search_size||named_size!=direct_size){
  error=named.native_error?named.native_error:search.native_error?search.native_error:direct.native_error?direct.native_error:ENODATA;goto done;
 }
 const int32_t roles[3]={0,-1,-1};
 if(!f->game.players||f->game.players->human_count<1||!f->game.players->humans[0]){error=ENODATA;goto done;}
 int32_t character=0;
 error=ssx3_player_manager_character(f->inputs.characters,f->inputs.service_data,
   (unsigned)f->game.players->humans[0]->selection_index,&character);
 if(error||character<0||character>=10){if(!error)error=ERANGE;goto done;}
 for(size_t i=0;i<2;i++){
  const struct ssx3_script_program_command *c=&program->asset.scopes[0].commands[i];
  if(c->observer_key!=5||c->rider.target!=4||
     (c->rider.player_mask&&!((uint32_t)(int32_t)c->rider.player_mask&(UINT32_C(1)<<(unsigned)character)))){error=ENODATA;goto done;}
  if(program->asset.scopes[1].commands[i].observer_key!=4){error=ENODATA;goto done;}
 }
 const struct ssx3_script_selection_services selection={f->game.players,f->inputs.characters,f->inputs.service_data,f->world.render,f->sound};
 struct ssx3_native_script_task *seek_retired_cell=NULL;
 for(unsigned cycle=0;cycle<11;cycle++){
  f->stage="Script 65 real alternatives and RNG";
  if(!ssx3_native_script_prepare_loaded(&f->scripts,f->game.players,65,roles,&f->transition_context,&native)||
     !ssx3_native_script_start_loaded(&f->scripts,f->transition_context,0,cycle==3||cycle==9,cycle==4||cycle==5,&native)){error=native?native:EIO;goto done;}
  struct ssx3_native_script_task *task=f->transition_context->task;
  if(cycle==10&&task!=seek_retired_cell){error=EIO;goto done;}
  /* F3500 accepts these explicit Source rates before the first F3310 pass. */
  float rate=cycle==0?0.01f:cycle==2?0.5f:cycle==5?2.1f:cycle==7?INFINITY:2.0f;
  if(!ssx3_native_script_context_set_time_scale(&f->scripts,f->transition_context->ordinal,rate,&native)){error=native?native:EIO;goto done;}
  if(cycle==1){
   uint32_t nan_bits=UINT32_C(0x7fc12345);float nan_rate;memcpy(&nan_rate,&nan_bits,sizeof nan_rate);
   feclearexcept(FE_INVALID);
   if(!ssx3_native_script_context_set_time_scale(&f->scripts,f->transition_context->ordinal,nan_rate,&native)||
      !fetestexcept(FE_INVALID)||!isnan(task->time_scale)){error=EIO;goto done;}
   if(ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||native!=ENOTSUP||task->scheduled_state){error=EIO;goto done;}
   if(!ssx3_native_script_context_set_time_scale(&f->scripts,f->transition_context->ordinal,rate,&native)){error=native?native:EIO;goto done;}
  }
  struct ssx3_game_random expected=f->world.render->random;
  size_t first=ssx3_game_random_next(&expected)%2u,second=ssx3_game_random_next(&expected)%2u;
  uint32_t count=f->scripts.index.entries[65].key;
  struct ssx3_speech_pending_event pending_before[16];
  memcpy(pending_before,f->sound->process->speech_schedule.pending,sizeof pending_before);
  int mapping_before=0,free_before=0;
  for(unsigned i=0;i<10;i++){
   const struct ssx3_sound_speech_mapping *m=&f->sound->speech.timers[i];
   if(!m->active)free_before=1;else if(m->voice==0&&m->event==0x20c2)mapping_before=1;
  }
  int should_accept=!ssx3_native_float_equal(f->sound->settings.values[3].requested,0.0f)&&!mapping_before&&free_before;
  if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)){
   error=native?native:EIO;
   fprintf(stderr,"Script65 frame failure cycle=%u error=%d task_state=%u task_error=%d context_state=%u started=%u retiring=%u\n",
    cycle,error,task->scheduled_state,task->scheduled_error,f->transition_context->source_state,
    f->transition_context->started,task->retiring);
   for(size_t i=0;i<task->scope_count;i++){
    const struct ssx3_native_script_task_scope *scope=&task->scopes[i];
    fprintf(stderr,"Script65 scope=%zu command=%zu key=%d ready=%u active=%u observer=%u native_error=%d locals=%zu/%zu\n",
     i,scope->command_index,scope->current_command?(int)scope->current_command->observer_key:-1,
     scope->ready,scope->values.active,scope->values.observer!=NULL,scope->values.native_error,
     scope->values.constructed,scope->values.count);
   }
   goto done;
  }
  if(task->scopes[0].command_index!=first||task->scopes[1].command_index!=second||
     task->scopes[0].values.command!=&program->asset.scopes[0].commands[first]||
     task->scopes[1].values.command!=&program->asset.scopes[1].commands[second]||
     !task->scopes[0].values.observer||!task->scopes[7].values.observer||
     memcmp(&f->world.render->random,&expected,sizeof expected)||f->scripts.index.entries[65].key!=count+1u){error=EIO;goto done;}
  if(cycle==0){f->stage="Script 65 original camera curve boundary";error=player_fixture_script65_curve_boundary(f,task,program);if(error)goto done;}
  if(should_accept){
   f->stage="Script 65 actual DJ mapping and queued event";
   int matched=0;
   for(unsigned i=0;i<10;i++){
    const struct ssx3_sound_speech_mapping *m=&f->sound->speech.timers[i];
    if(m->active&&m->voice==0&&m->event==0x20c2&&m->category==11&&m->remaining==180&&
       !m->entity&&!m->completion&&m->parameter==0)matched=1;
   }
   if(!matched){error=EIO;goto done;}mapping_observed=1;
   struct ssx3_game_configuration *config=NULL;
   if(!ssx3_game_services_configuration(f->sound->process->services,&config,&native)||!config){error=native?native:ENODATA;goto done;}
   int32_t variant=0;
   error=ssx3_player_speech_identity(f->sound->process->services,f->inputs.service_data,
      f->game.players->players[0],1,&variant);if(error)goto done;
   unsigned language=(config->current.flags>>22)&7u;
   int32_t language_mask=language==1?2:language==2?4:language==3?8:1;
   int32_t character_mask=(int32_t)ssx3_player_speech_other_character_mask(character,variant);
   for(unsigned i=0;i<16;i++){
    const struct ssx3_speech_pending_event *e=&f->sound->process->speech_schedule.pending[i];
    if(e->active&&e->request.event_id==UINT32_C(0x010020c2)&&e->request.parameter_count==2&&e->request.parameters[0]==language_mask&&
       e->request.parameters[1]==character_mask&&memcmp(e,&pending_before[i],sizeof *e))queued_observed=1;
   }
  }
  if(cycle>=2&&cycle<4){
   /* Run the real nine scopes to their authored terminal boundary; component
    * Script time advances here, without changing the production counter. */
   uint32_t duration=0;for(size_t i=0;i<task->scope_count;i++)if(task->scopes[i].current_command->time>duration)duration=task->scopes[i].current_command->time;
   if(duration!=337||!renderer||!render||!view||!f->game.players->humans[0]->scene_lifetime){error=ENODATA;goto done;}
   if(!ssx3_renderer_view_stack_push(renderer,&render->view)){error=EIO;goto done;}view_pushed=1;
   const uint32_t samples[6]={0,60,120,180,240,336};float time=0;
   for(unsigned frame=0;frame<6;frame++){
    f->stage="Script 65 nine-scope authored traversal";
    while(time<samples[frame]){
     if(!f->transition_context->started||!f->transition_context->task){error=EIO;break;}
     if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)){error=native?native:EIO;break;}time+=rate;
    }
    if(error)break;
    if(task->scheduled_time!=(float)samples[frame]||view->selected_controller!=3||!view->script->active){error=EIO;break;}
    f->stage="Script 65 actual camera pose and Vulkan mesh";
    error=ssx3_game_view_update(view);if(error)break;
    if(!view->frame_ready){error=EIO;break;}
    error=ssx3_game_view_apply(view,&render->view);if(error)break;
    unsigned bank=(unsigned)renderer->frame_number%2;size_t before=banks->bank[bank].used;
    ssx3_menu_scene_draw(f->game.players->humans[0]->scene_lifetime,renderer,banks,0,1,1);
    if(ssx3_renderer_has_error(renderer)||banks->bank[bank].used<=before){error=renderer->native_error?renderer->native_error:EIO;break;}
    ssx3_native_renderer_frame(renderer,banks);
    if(ssx3_renderer_has_error(renderer)){error=renderer->native_error?renderer->native_error:EIO;break;}++camera_frames;
   }
   if(!ssx3_renderer_view_stack_pop(renderer,&render->view)){error=EIO;goto done;}view_pushed=0;
   if(error)goto done;
   f->stage="Script 65 natural terminal frame and context release";
   if(cycle==2){
    if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)){error=native?native:EIO;goto done;}
    if(task->scheduled_time!=336.5f||!f->transition_context->started){error=EIO;goto done;}
   }
   if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)){error=native?native:EIO;goto done;}
   if(view->selected_controller!=2||view->script->active||view->script->algorithms->count||
      f->transition_context->started){error=EIO;goto done;}
   if(cycle==3){
    if(f->transition_context->active||f->transition_context->task||f->transition_context->descriptor||f->transition_context->source_ref||
       f->transition_context->automatic_retirement){error=EIO;goto done;}
   }else if(f->transition_context->source_state!=2||f->transition_context->task!=task||!f->transition_context->descriptor||
      !f->transition_context->source_ref||task->scheduled_state){error=EIO;goto done;}
  }
  if(cycle==4){
   /* Real Source loop option, two complete authored traversals. At rate 2,
    * F2A67 computes (338 - 336) and discards the apparent overshoot; the
    * F2180 callbacks retain every selected scope and its actual handler. */
   struct ssx3_native_script_descriptor *descriptor=f->transition_context->descriptor;
   struct ssx3_native_script_handler *handlers[9];size_t commands[9];
   for(size_t i=0;i<9;i++){handlers[i]=task->scopes[i].values.observer;commands[i]=task->scopes[i].command_index;}
   if(!ssx3_renderer_view_stack_push(renderer,&render->view)){error=EIO;goto done;}view_pushed=1;
   for(unsigned repeat=0;repeat<3;repeat++){
    f->stage="Script 65 actual loop traversal and in-place reset";
    if(repeat==2&&!ssx3_native_script_context_set_time_scale(&f->scripts,f->transition_context->ordinal,0.3f,&native)){error=native?native:EIO;break;}
    unsigned frames=repeat==2?1124:169;
    for(unsigned frame=0;frame<frames;frame++){
     if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)){error=native?native:EIO;break;}
     if(repeat<2&&frame==167&&task->scheduled_time!=336.0f){error=EIO;break;}
    }
    if(error)break;
    if(task->scheduled_time!=(repeat==2?0x1.9ap-17f:0.0f)||task->scheduled_state!=3||!f->transition_context->started||
       f->transition_context->task!=task||f->transition_context->descriptor!=descriptor||
       !f->transition_context->source_ref||f->scripts.index.entries[65].key!=count+1u){error=EIO;break;}
    for(size_t i=0;i<9;i++)if(!task->scopes[i].ready||!task->scopes[i].values.active||
       task->scopes[i].values.observer!=handlers[i]||task->scopes[i].command_index!=commands[i]){error=EIO;break;}
    if(error)break;
    if(view->selected_controller!=3||!view->script->active){error=EIO;break;}
    error=ssx3_game_view_update(view);if(error)break;
    if(!view->frame_ready){error=EIO;break;}
    error=ssx3_game_view_apply(view,&render->view);if(error)break;
    unsigned bank=(unsigned)renderer->frame_number%2;size_t before=banks->bank[bank].used;
    ssx3_menu_scene_draw(f->game.players->humans[0]->scene_lifetime,renderer,banks,0,1,1);
    if(ssx3_renderer_has_error(renderer)||banks->bank[bank].used<=before){error=renderer->native_error?renderer->native_error:EIO;break;}
    ssx3_native_renderer_frame(renderer,banks);
    if(ssx3_renderer_has_error(renderer)){error=renderer->native_error?renderer->native_error:EIO;break;}
    ++camera_frames;
   }
   if(!ssx3_renderer_view_stack_pop(renderer,&render->view)){error=EIO;goto done;}view_pushed=0;
   if(error)goto done;
  }
  if(cycle==5){
   /* A real finite rate produces a negative cancellation remainder after
    * F2180; exercise the real retained Player and animation callbacks. */
   f->stage="Script 65 negative loop remainder callbacks";
   for(unsigned frame=0;frame<160;frame++)
    if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)){error=native?native:EIO;break;}
   if(error)goto done;
   if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||
      task->scheduled_error||task->retiring||!(task->scheduled_time<0.0f)||
      !f->transition_context->started||!f->transition_context->source_ref||
      !task->scopes[0].ready||!task->scopes[0].values.active||!task->scopes[0].values.observer){error=EIO;goto done;}
   /* Consume the actual Player pose and selected view after the negative
    * callback, through the same live scene and Vulkan mesh as traversal. */
   struct ssx3_player *player=f->game.players->humans[0];
   struct ssx3_menu_animation_owner *animation=player->load_prefix.animation.animation;
   if(!animation||!animation->scene||!animation->scene->pose_count||
      !animation->scene->bone_transforms||!player->scene_lifetime||
      view->selected_controller!=3||!view->script->active){error=ENODATA;goto done;}
   if(!ssx3_renderer_view_stack_push(renderer,&render->view)){error=EIO;goto done;}view_pushed=1;
   error=ssx3_game_view_update(view);if(error)goto done;
   if(!view->frame_ready){error=EIO;goto done;}
   error=ssx3_game_view_apply(view,&render->view);if(error)goto done;
   unsigned bank=(unsigned)renderer->frame_number%2;size_t before=banks->bank[bank].used;
   ssx3_menu_scene_draw(player->scene_lifetime,renderer,banks,0,1,1);
   if(ssx3_renderer_has_error(renderer)||banks->bank[bank].used<=before){error=renderer->native_error?renderer->native_error:EIO;goto done;}
   ssx3_native_renderer_frame(renderer,banks);
   if(ssx3_renderer_has_error(renderer)){error=renderer->native_error?renderer->native_error:EIO;goto done;}
   ++camera_frames;
   if(!ssx3_renderer_view_stack_pop(renderer,&render->view)){error=EIO;goto done;}view_pushed=0;
  }
  if(cycle==8){
   /* F3460 ends the real task but retains its loaded context and program;
    * F3400 starts that same owner again through normal observers. */
   f->stage="Script 65 task stop and loaded-context restart";
   if(!ssx3_native_script_context_stop_task(&f->scripts,f->transition_context->ordinal,&native)||
      f->transition_context->started||f->transition_context->source_state!=2||
      f->transition_context->task!=task||!f->transition_context->source_ref||
      task->scheduled_state||task->scopes[0].values.arena||view->script->active||
      !ssx3_native_script_start_loaded(&f->scripts,f->transition_context,0,0,0,&native)||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||
      !task->scopes[0].ready||!task->scopes[0].values.observer||
      f->scripts.index.entries[65].key!=count+2u||!view->script->active){error=native?native:EIO;goto done;}
  }
  if(cycle==7){
   /* F2B87 anticipates +infinity and selects state4; F2A4C then visits
    * all actual authored boundaries at finite elapsed values and closes. */
   f->stage="Script 65 nonlooping positive infinity terminal callbacks";
   if(task->scheduled_state!=4||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||
      f->transition_context->started||task->scheduled_state||
      view->selected_controller!=2||view->script->active){error=native?native:EIO;goto done;}
  }
  if(cycle==6){
   /* F3500 changes the actual running task after a finite frame. F2A42
    * stores +infinity, F2A6D computes infinite delta, and F2A7D performs
    * infinity-infinity before F2710/F2250 delivers finite boundary steps. */
   f->stage="Script 65 running positive infinity boundary callbacks";
   if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||
      task->scheduled_time!=2.0f||task->scheduled_state!=3||
      !ssx3_native_script_context_set_time_scale(&f->scripts,f->transition_context->ordinal,INFINITY,&native)){
    error=native?native:EIO;goto done;
   }
   struct ssx3_native_script_context *live=f->transition_context;
   struct ssx3_native_script_descriptor *descriptor=live->descriptor;
   struct ssx3_native_script_handler *rider_handler=task->scopes[0].values.observer;
   struct ssx3_native_script_value_view rider_values[9],camera_values[1];
   uint32_t rate_bits=0;memcpy(&rate_bits,&task->time_scale,sizeof rate_bits);
   if(rate_bits!=UINT32_C(0x7f800000)||!rider_handler||view->selected_controller!=3){error=EIO;goto done;}
   feclearexcept(FE_INVALID);
   if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)){error=native?native:EIO;goto done;}
   int invalid=fetestexcept(FE_INVALID);memcpy(&rate_bits,&task->time_scale,sizeof rate_bits);
   error=ssx3_native_script_scope_read_values(&task->scopes[0].values,rider_values,9);if(error)goto done;
   error=ssx3_native_script_scope_read_values(&task->scopes[1].values,camera_values,1);if(error)goto done;
   if(!invalid||rate_bits!=UINT32_C(0x7f800000)||task->scheduled_time!=337.0f||
      task->scheduled_state!=4||task->scheduled_error||!live->started||live->task!=task||
      live->descriptor!=descriptor||!live->source_ref||
      task->scopes[0].values.observer!=rider_handler||rider_values[0].kind!=1||
      rider_values[0].current.count||camera_values[0].kind!=2||camera_values[0].current.count||
      view->selected_controller!=2||view->script->active){error=EIO;goto done;}
   /* The Rider finish callback has consumed the real animation scene; draw
    * the resulting live Player through the selected view and Vulkan. */
   struct ssx3_player *player=f->game.players->humans[0];
   struct ssx3_menu_animation_owner *animation=player->load_prefix.animation.animation;
   if(!animation||!animation->scene||!animation->scene->pose_count||
      !animation->scene->bone_transforms||!player->scene_lifetime){error=ENODATA;goto done;}
   if(!ssx3_renderer_view_stack_push(renderer,&render->view)){error=EIO;goto done;}view_pushed=1;
   error=ssx3_game_view_update(view);if(error)goto done;
   if(!view->frame_ready){error=EIO;goto done;}
   error=ssx3_game_view_apply(view,&render->view);if(error)goto done;
   unsigned bank=(unsigned)renderer->frame_number%2;size_t before=banks->bank[bank].used;
   ssx3_menu_scene_draw(player->scene_lifetime,renderer,banks,0,1,1);
   if(ssx3_renderer_has_error(renderer)||banks->bank[bank].used<=before){error=renderer->native_error?renderer->native_error:EIO;goto done;}
   ssx3_native_renderer_frame(renderer,banks);
   if(ssx3_renderer_has_error(renderer)){error=renderer->native_error?renderer->native_error:EIO;goto done;}
   ++camera_frames;
   if(!ssx3_renderer_view_stack_pop(renderer,&render->view)){error=EIO;goto done;}view_pushed=0;
   /* The next Source pass retires the scopes and returns this context to
    * loaded state; the existing common stop and following cycle test reuse. */
   if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||live->started||
      live->source_state!=2||live->task!=task||live->descriptor!=descriptor||
      !live->source_ref||task->scheduled_state||task->scopes[0].values.arena){error=native?native:EIO;goto done;}
  }
  if(cycle==1){
   /* F3660/F3690 nest on this real initialized task; a paused F3310 still
    * runs its context pass but must not advance values or observer effects. */
   f->stage="Script 65 nested pause and resume";
   struct ssx3_native_script_handler *handler=task->scopes[0].values.observer;
   if(!ssx3_native_script_context_pause(&f->scripts,f->transition_context->ordinal,&native)||
      !ssx3_native_script_context_pause(&f->scripts,f->transition_context->ordinal,&native)||
      task->pause_count!=2||f->transition_context->source_state!=5||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||task->scheduled_time!=0.0f||
      !ssx3_native_script_task_queue_step(task,&native)||
      !ssx3_native_script_task_queue_step(task,&native)||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||
      task->scheduled_time!=4.0f||task->pending_steps||task->pause_count!=2||
      !ssx3_native_script_context_resume(&f->scripts,f->transition_context->ordinal,&native)||
      task->pause_count!=1||f->transition_context->source_state!=5||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||task->scheduled_time!=4.0f||
      !ssx3_native_script_context_resume(&f->scripts,f->transition_context->ordinal,&native)||
      task->pause_count||f->transition_context->source_state!=4||
      task->scopes[0].values.observer!=handler){error=native?native:EIO;goto done;}
   /* Change a running task through F3500, then cancel its real scopes. */
   if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||task->scheduled_time!=6.0f||
      !ssx3_native_script_context_set_time_scale(&f->scripts,f->transition_context->ordinal,0.5f,&native)||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||task->scheduled_time!=6.5f||
      !ssx3_native_script_context_set_time_scale(&f->scripts,f->transition_context->ordinal,0.3f,&native)||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||task->scheduled_time!=0x1.b33334p+2f||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||task->scheduled_time!=0x1.c66668p+2f||
      !task->scopes[0].ready||!task->scopes[0].values.observer){error=native?native:EIO;goto done;}
   /* F2410/F2CB0 forward seek completes the fractional next frame before
    * unit frames; backward seek really retires and rebuilds the scopes. */
   f->stage="Script 65 forward and backward task seek";
   if(!ssx3_native_script_task_queue_seek(task,12,&native)||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||
      task->scheduled_time!=12.0f||task->time_scale!=0.3f||task->control_a!=337||
      !ssx3_native_script_task_queue_seek(task,3,&native)||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||
      task->scheduled_time!=3.0f||task->time_scale!=0.3f||task->control_a!=337||
      !task->scopes[0].ready||!task->scopes[0].values.observer||
      !f->transition_context->source_ref||f->scripts.index.entries[65].key!=count+2u||
      view->selected_controller!=3||!view->script->active){error=native?native:EIO;goto done;}
  }
  if(cycle==0){
   /* The minimum admitted value advances an actual program and can stop
    * without fabricating ten thousand frames. */
   if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||task->scheduled_time!=0.01f){error=native?native:EIO;goto done;}
  }
  if(cycle==9){
   /* F2CB0 fraction/unit seek reaches the real end, whose F37C0 callback
    * automatically releases the context and returns this persistent cell. */
   f->stage="Script 65 auto-release forward seek and pool-cell continuation";
   if(!ssx3_native_script_context_set_time_scale(&f->scripts,f->transition_context->ordinal,0.3f,&native)||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||task->scheduled_time!=0.3f||
      !ssx3_native_script_task_queue_seek(task,0,&native)||
      ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||native!=ENOTSUP||
      task->scheduled_time!=0.3f||task->control_b!=0||
      !ssx3_native_script_task_queue_seek(task,400,&native)||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||
      f->transition_context->active||f->transition_context->task||f->transition_context->descriptor||
      f->transition_context->source_ref||task->context||task->scheduled_state||
      task->time_scale!=0.3f||f->scripts.free_tasks!=task||program->asset.task_uses||
      f->scripts.index.slots[65].state||view->script->active){error=native?native:EIO;goto done;}
   seek_retired_cell=task;
  }
  f->stage=cycle<2?"Script 65 early cancellation and reference reuse":"Script 65 natural reference retirement and reuse";
  if(cycle!=3&&cycle!=9&&!ssx3_native_script_stop_loaded(&f->scripts,f->transition_context,&native)){error=native?native:EIO;goto done;}
  if(task->time_scale!=(cycle==9?0.3f:1.0f)){error=EIO;goto done;}
  f->transition_context=NULL;
  if(program->asset.task_uses||f->scripts.index.slots[65].state){error=EIO;goto done;}
 }
 if(!mapping_observed||!queued_observed||camera_frames!=17){error=ENODATA;goto done;}
 error=player_fixture_script_task_retirement_order(f,program,&selection);if(error)goto done;
 error=player_fixture_script_nonfinite_seek(f,program,&selection);if(error)goto done;
 error=player_fixture_script_pending_auto_seek(f,program,&selection);if(error)goto done;
done:
 if(view_pushed&&!ssx3_renderer_view_stack_pop(renderer,&render->view)&&!error)error=EIO;
 if(f->transition_context){int e=0;if(ssx3_native_script_stop_loaded(&f->scripts,f->transition_context,&e))f->transition_context=NULL;else if(!error)error=e?e:EIO;}
 if(published&&program_node&&!ssx3_script_program_unpublish(&f->scripts.index,program_node,&pending,&native)&&!error)error=native?native:EIO;
 if(installed.committed){struct ssx3_animation_asset_removal removal={0};if(!ssx3_animation_assets_remove(&f->script_animations,65,&removal)&&!error)error=removal.native_error?removal.native_error:EIO;}
 if((file.file||file.bytes)&&!ssx3_ui_file_close(&file,f->sound->files,*priority)&&!error)error=EIO;
 ssx3_native_owned_archive_release(&archive);
 if(!error)fprintf(stderr,"PLAYER_SCRIPT_65_PASS actual_nine_scope_rates_half_two_traversal_337 minimum_rate_stop authored_mask_eligibility two_render_rng_draws_per_lifetime DJ_20c2_mapping_real_queue early_cancel_and_two_natural_lifetimes option0_retained_option1_auto_release seventeen_Vulkan_mesh_frames three_real_loop_resets nested_pause_single_steps forward_backward_seek cached_duration stop_restart nonloop_infinity task_descriptor_index_reuse no_outer_scheduler\n");
 return error;
}
