/* Programs 75/76: authored class0/class1 curves start with translation
 * shake 1.0; scope1 selects the real camera. No synthetic values or ticks. */
static int player_fixture_script_camera_shake(struct player_speech_fixture *f,
 struct ssx3_player_human *human,const int *priority,int course_index,struct ssx3_command_banks *banks,unsigned id)
{
 int native=0,error=0,published=0,course_changed=0,pushed=0;
 unsigned observed_cycle=0,observed_frame=0;
 if(id!=75&&id!=76)return EINVAL;
 unsigned camera_scope=id==75?3u:2u,channel=id==75?0u:1u;
 char path[96],name[32];
 snprintf(path,sizeof path,"data/scripts/scdat.big|data/scripts/%08u.big",id);
 snprintf(name,sizeof name,"scr%08u.isb",id);
 int32_t saved_course=f->game.process->game_mode.selection.course;
 struct ssx3_ui_file file={0};struct ssx3_native_owned_archive *archive=NULL;
 const struct ssx3_native_archive_node *program_node=NULL;
 struct ssx3_native_script_object *pending=NULL;
 struct ssx3_game_view *view=f->game.views->owned_views[0];
 struct ssx3_native_script_composite *composite=&f->script_embedded.composite[0];
 struct ssx3_renderer *renderer=f->world.render->renderer;
 struct ssx3_renderer_process *render=f->game.process->startup->renderer_process;
 f->stage="Script camera shake original archive";
 if(!ssx3_ui_xsh_file_load(&file,f->sound->files,path,*priority)){
  error=file.result.native_error?file.result.native_error:EIO;goto done;
 }
 error=ssx3_native_owned_archive_open(&archive,&file.bytes,file.size);if(error)goto done;
 if(!ssx3_ui_file_close(&file,f->sound->files,*priority)){error=EIO;goto done;}
 const struct ssx3_native_archive_node *root=ssx3_native_owned_archive_root(archive);
 for(size_t i=0;i<root->count;i++){
  if(!strcmp(root->members[i].name,name))program_node=root->members[i].node;
 }
 if(!program_node){error=ENODATA;goto done;}
 if(!ssx3_script_program_publish(&f->scripts.index,archive,program_node,id,&native)){error=native?native:EIO;goto done;}
 published=1;
 struct ssx3_native_script_object *program=f->scripts.index.slots[id].object;
 if(!program||program->asset.scope_count<=camera_scope||
    program->asset.scopes[camera_scope].commands[0].observer_key!=(id==75?0:1)||program->asset.scopes[1].commands[0].observer_key!=4){error=ENODATA;goto done;}
 if(!ssx3_game_services_mode_course(f->sound->process->services,course_index,&native)){error=native?native:EIO;goto done;}
 course_changed=1;
 const int32_t roles[3]={0,-1,-1};
 for(unsigned cycle=0;cycle<2;cycle++){
  observed_cycle=cycle;observed_frame=0;
  f->stage="Script camera shake real scope and event admission";
  if(!ssx3_native_script_prepare_loaded(&f->scripts,f->game.players,id,roles,&f->transition_context,&native)||
     !ssx3_native_script_start_loaded(&f->scripts,f->transition_context,0,0,0,&native)){error=native?native:EIO;goto done;}
  struct ssx3_native_script_task *task=f->transition_context->task;
  if(!ssx3_native_script_task_scope_begin(&f->scripts,task,camera_scope,0,&native)||
     !ssx3_native_script_task_scope_begin(&f->scripts,task,1,0,&native)){error=native?native:EIO;goto done;}
  struct ssx3_native_script_scope *camera=&task->scopes[camera_scope].values,*events=&task->scopes[1].values;
  struct ssx3_native_script_handler *handler=camera->observer;
  unsigned char animated=0;
  if(!handler||!ssx3_native_script_scope_flush(camera,&animated,&native)){error=native?native:EIO;goto done;}
  struct ssx3_native_script_value_view values[10];
  error=ssx3_native_script_scope_read_values(camera,values,10);if(error)goto done;
  if(values[8].current.scalar!=1.0f||values[9].current.scalar!=0.0f){error=ENODATA;goto done;}
  struct ssx3_game_random expected=f->world.render->random;
  (void)ssx3_game_random_next(&expected);(void)ssx3_game_random_next(&expected);
  if(!ssx3_native_script_scope_flush(events,&animated,&native)){error=native?native:EIO;goto done;}
  if(memcmp(&expected,&f->world.render->random,sizeof expected)){error=EIO;goto done;}
  int32_t index=composite->selectors[channel];
  if(index<0||index>=2||composite->selectors[1u-channel]!=-1){error=EIO;goto done;}
  struct ssx3_game_view_script_object *target=composite->channel_targets[index];
  if(!target||target->handler!=handler||handler->view_borrowers!=1||!target->algorithm||!target->algorithm_linked||
     view->script->algorithms->count!=1||view->selected_controller!=3||
     ssx3_game_view_algorithm_selection(target->algorithm)!=(id==75?0x56:0x57)||ssx3_game_view_close(view)!=EBUSY){error=EIO;goto done;}
  struct ssx3_game_view_algorithm_sample initial,sample;
  error=ssx3_game_view_algorithm_sample(target->algorithm,f->world.render,&initial);if(error)goto done;
  if(!ssx3_renderer_view_stack_push(renderer,&render->view)){error=EIO;goto done;}pushed=1;
  f->stage="Script camera shake real view, rollover and mesh consumption";
  struct ssx3_game_view_algorithm_sample rollover;
  for(unsigned frame=1;frame<=5;frame++){
   observed_frame=frame;
   /* 5C910 starts at elapsed 0 after reset. Strict elapsed > 0.05
    * draws the next pair on update 4, after three real view updates. */
   if(frame==4){(void)ssx3_game_random_next(&expected);(void)ssx3_game_random_next(&expected);}
   error=ssx3_game_view_update(view);if(error)goto done;
   if(memcmp(&expected,&f->world.render->random,sizeof expected)){error=EIO;goto done;}
   error=ssx3_game_view_algorithm_sample(target->algorithm,f->world.render,&sample);if(error)goto done;
   if(memcmp(sample.position,view->camera.position,sizeof sample.position)||
      memcmp(sample.orientation,view->camera.orientation,sizeof sample.orientation)){error=EIO;goto done;}
   if(frame==1&&!memcmp(initial.position,sample.position,sizeof sample.position)){error=EIO;goto done;}
   if(frame==4)rollover=sample;
   if(frame==5&&!memcmp(rollover.position,sample.position,sizeof sample.position)){error=EIO;goto done;}
   error=ssx3_game_view_apply(view,&render->view);if(error)goto done;
   unsigned bank=(unsigned)(renderer->frame_number%2);size_t before=banks->bank[bank].used;
   ssx3_menu_scene_draw(human->player.scene_lifetime,renderer,banks,0,1,1);
   if(ssx3_renderer_has_error(renderer)){error=renderer->native_error?renderer->native_error:EIO;goto done;}
   if(banks->bank[bank].used<=before){error=ENODATA;goto done;}
   ssx3_native_renderer_frame(renderer,banks);
   if(ssx3_renderer_has_error(renderer)){error=renderer->native_error?renderer->native_error:EIO;goto done;}
  }
  if(!ssx3_renderer_view_stack_pop(renderer,&render->view)){error=EIO;goto done;}pushed=0;
  f->stage="Script camera shake real context leave and reuse";
  if(!ssx3_native_script_stop_loaded(&f->scripts,f->transition_context,&native)){error=native?native:EIO;goto done;}
  f->transition_context=NULL;
  if(handler->view_borrowers||handler->scope||view->script->active||view->script->algorithms->count||
     composite->selectors[0]!=-1||composite->selectors[1]!=-1||program->asset.task_uses||f->scripts.index.slots[id].state){error=EIO;goto done;}
 }
 puts("PLAYER_SCRIPT_CAMERA_SHAKE authored75_76_class0_1_real_rng_rollover_view_mesh_retirement_reuse component_only");
done:
 if(error)fprintf(stderr,"PLAYER_SCRIPT_CAMERA_SHAKE_FAIL program=%u cycle=%u frame=%u error=%d native=%d stage=%s\n",
  id,observed_cycle,observed_frame,error,native,f->stage);
 if(pushed&&!ssx3_renderer_view_stack_pop(renderer,&render->view)&&!error)error=EIO;
 if(f->transition_context){int e=0;if(ssx3_native_script_stop_loaded(&f->scripts,f->transition_context,&e))f->transition_context=NULL;else if(!error)error=e?e:EIO;}
 if(course_changed){int e=0;if(!ssx3_game_services_mode_course(f->sound->process->services,saved_course,&e)&&!error)error=e?e:EIO;}
 if(published&&program_node&&!ssx3_script_program_unpublish(&f->scripts.index,program_node,&pending,&native)&&!error)error=native?native:EIO;
 if((file.file||file.bytes)&&!ssx3_ui_file_close(&file,f->sound->files,*priority)&&!error)error=EIO;
 ssx3_native_owned_archive_release(&archive);return error;
}
