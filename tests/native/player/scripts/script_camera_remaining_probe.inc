/* Program 29: real ISB/AFL, scope 0 alternative 0 and scope 1's authored
 * initial camera event. This is an explicitly selected component scope, not
 * FA410 alternative selection or full program scheduling: its separate key7
 * Sound pulse 7 is not yet backed. No command, time, or event is synthesized. */
static int player_fixture_script_camera_class1(struct player_speech_fixture *f,
 struct ssx3_player_human *human,const int *priority,int course_index,struct ssx3_command_banks *banks)
{
 int native=0,error=0,published=0,course_changed=0,pushed=0;
 int32_t saved_course=f->game.process->game_mode.selection.course;
 struct ssx3_ui_file file={0};struct ssx3_native_owned_archive *archive=NULL;
 const struct ssx3_native_archive_node *program_node=NULL,*animation=NULL;
 struct ssx3_native_script_object *pending=NULL;
 struct ssx3_animation_asset_installation installed={0};
 struct ssx3_game_view *view=f->game.views->owned_views[0];
 struct ssx3_native_script_composite *composite=&f->script_embedded.composite[0];
 struct ssx3_renderer *renderer=f->world.render->renderer;
 struct ssx3_renderer_process *render=f->game.process->startup->renderer_process;
 f->stage="Script camera 29 original archive and animations";
 if(!ssx3_ui_xsh_file_load(&file,f->sound->files,"data/scripts/scdat.big|data/scripts/00000029.big",*priority)){
  error=file.result.native_error?file.result.native_error:EIO;goto done;
 }
 error=ssx3_native_owned_archive_open(&archive,&file.bytes,file.size);if(error)goto done;
 if(!ssx3_ui_file_close(&file,f->sound->files,*priority)){error=EIO;goto done;}
 const struct ssx3_native_archive_node *root=ssx3_native_owned_archive_root(archive);
 for(size_t i=0;i<root->count;i++){
  if(!strcmp(root->members[i].name,"scr00000029.isb"))program_node=root->members[i].node;
  if(!strcmp(root->members[i].name,"anm00000029.afl"))animation=root->members[i].node;
 }
 if(!program_node||!animation){error=ENODATA;goto done;}
 if(ssx3_animation_assets_install(&f->script_animations,29,animation->bytes,animation->size,&installed)!=SSX3_ANIMATION_DECODE_OK){
  error=installed.native_error?installed.native_error:EIO;goto done;
 }
 if(!ssx3_script_program_publish(&f->scripts.index,archive,program_node,29,&native)){error=native?native:EIO;goto done;}
 published=1;
 struct ssx3_native_script_object *program=f->scripts.index.slots[29].object;
 if(!program||program->asset.scope_count<2||program->asset.scopes[0].source_command_count!=4||
    program->asset.scopes[0].commands[0].observer_key!=1||program->asset.scopes[1].commands[0].observer_key!=4){error=ENODATA;goto done;}
 if(!ssx3_game_services_mode_course(f->sound->process->services,course_index,&native)){error=native?native:EIO;goto done;}
 course_changed=1;
 const int32_t roles[3]={0,-1,-1};
 for(unsigned cycle=0;cycle<2;cycle++){
  f->stage="Script camera 29 real scope and event admission";
  if(!ssx3_native_script_prepare_loaded(&f->scripts,f->game.players,29,roles,&f->transition_context,&native)||
     !ssx3_native_script_start_loaded(&f->scripts,f->transition_context,0,0,0,&native)){error=native?native:EIO;goto done;}
  struct ssx3_native_script_task *task=f->transition_context->task;
  if(!ssx3_native_script_task_scope_begin(&f->scripts,task,0,0,&native)||
     !ssx3_native_script_task_scope_begin(&f->scripts,task,1,0,&native)){error=native?native:EIO;goto done;}
  struct ssx3_native_script_scope *camera=&task->scopes[0].values,*events=&task->scopes[1].values;
  struct ssx3_native_script_handler *handler=camera->observer;
  unsigned char animated=0;
  if(!handler||!ssx3_native_script_scope_flush(camera,&animated,&native)||
     !ssx3_native_script_scope_flush(events,&animated,&native)){error=native?native:EIO;goto done;}
  int32_t index=composite->selectors[0];
  if(index<0||index>=2||composite->selectors[1]!=-1){error=EIO;goto done;}
  struct ssx3_game_view_script_object *target=composite->channel_targets[index];
  if(!target||target->handler!=handler||handler->view_borrowers!=1||!target->algorithm||!target->algorithm_linked||
     view->script->algorithms->count!=1||view->selected_controller!=3||
     ssx3_game_view_algorithm_selection(target->algorithm)!=0x57||ssx3_game_view_close(view)!=EBUSY){error=EIO;goto done;}
  /* First authored curve values: target (0,0,150), distance 800,
   * elevation 15 degrees, yaw -40 degrees, roll 0, FOV 40 degrees.
   * The real course17 marker selector is absent, giving FA5B0 identity. */
  struct ssx3_game_view_algorithm_sample sample;
  error=ssx3_game_view_algorithm_sample(target->algorithm,f->world.render,&sample);if(error)goto done;
  if(fabsf(sample.target[0])>0.01f||fabsf(sample.target[1])>0.01f||fabsf(sample.target[2]-150.0f)>0.01f||
     fabsf(sample.position[0]+591.91f)>0.2f||fabsf(sample.position[1]-496.73f)>0.2f||
     fabsf(sample.position[2]+57.06f)>0.2f||fabsf(sample.projection[0]-0.6981317f)>0.0001f||
     sample.projection[1]!=5.0f||sample.projection[2]!=50000.0f){error=EIO;goto done;}
  if(!ssx3_renderer_view_stack_push(renderer,&render->view)){error=EIO;goto done;}pushed=1;
  f->stage="Script camera 29 real view and mesh consumption";
  error=ssx3_game_view_update(view);if(error)goto done;
  error=ssx3_game_view_apply(view,&render->view);if(error)goto done;
  unsigned bank=(unsigned)(renderer->frame_number%2);size_t before=banks->bank[bank].used;
  ssx3_menu_scene_draw(human->player.scene_lifetime,renderer,banks,0,1,1);
  if(ssx3_renderer_has_error(renderer)){error=renderer->native_error?renderer->native_error:EIO;goto done;}
  if(banks->bank[bank].used<=before){error=ENODATA;goto done;}
  ssx3_native_renderer_frame(renderer,banks);
  if(ssx3_renderer_has_error(renderer)){error=renderer->native_error?renderer->native_error:EIO;goto done;}
  if(!ssx3_renderer_view_stack_pop(renderer,&render->view)){error=EIO;goto done;}pushed=0;
  f->stage="Script camera 29 real context leave and reuse";
  if(!ssx3_native_script_stop_loaded(&f->scripts,f->transition_context,&native)){error=native?native:EIO;goto done;}
  f->transition_context=NULL;
  if(handler->view_borrowers||handler->scope||view->script->active||view->script->algorithms->count||
     composite->selectors[0]!=-1||composite->selectors[1]!=-1||program->asset.task_uses||f->scripts.index.slots[29].state){error=EIO;goto done;}
 }
 puts("PLAYER_SCRIPT_CAMERA_CLASS1 component_authored29_scope0_alternative0_scope1_event_real_course17_marker_real_view_mesh_retirement_reuse no_FA410_or_full_program");
done:
 if(pushed&&!ssx3_renderer_view_stack_pop(renderer,&render->view)&&!error)error=EIO;
 if(f->transition_context){int e=0;if(ssx3_native_script_stop_loaded(&f->scripts,f->transition_context,&e))f->transition_context=NULL;else if(!error)error=e?e:EIO;}
 if(course_changed){int e=0;if(!ssx3_game_services_mode_course(f->sound->process->services,saved_course,&e)&&!error)error=e?e:EIO;}
 if(published&&program_node&&!ssx3_script_program_unpublish(&f->scripts.index,program_node,&pending,&native)&&!error)error=native?native:EIO;
 if(installed.committed){struct ssx3_animation_asset_removal removal={0};if(!ssx3_animation_assets_remove(&f->script_animations,29,&removal)&&!error)error=removal.native_error?removal.native_error:EIO;}
 if((file.file||file.bytes)&&!ssx3_ui_file_close(&file,f->sound->files,*priority)&&!error)error=EIO;
 ssx3_native_owned_archive_release(&archive);return error;
}
