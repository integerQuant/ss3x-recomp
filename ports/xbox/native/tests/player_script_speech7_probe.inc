/* Full authored program 29; all scopes and choices come from its ISB. Run
 * after the real current mode has produced its kind-13 medal when required.
 * No clock or Speech completion is supplied. */
static int player_fixture_script_speech7(struct player_speech_fixture *f,struct ssx3_player_human *human,
 const int *priority,int course_index,struct ssx3_command_banks *banks)
{
 int native=0,error=0,published=0,pushed=0,course_changed=0;
 unsigned mapping_seen=0,queued_seen=0,camera_frames=0;
 struct ssx3_ui_file file={0};struct ssx3_native_owned_archive *archive=NULL;
 const struct ssx3_native_archive_node *program_node=NULL,*animation=NULL;
 struct ssx3_native_script_object *pending=NULL;struct ssx3_animation_asset_installation installed={0};
 int32_t saved_course=f->game.process->game_mode.selection.course,saved_course_id=f->script_course_id;
 struct ssx3_renderer *renderer=f->world.render->renderer;
 struct ssx3_renderer_process *render=f->game.process->startup->renderer_process;
 struct ssx3_game_view *view=f->game.views->owned_views[0];
 f->stage="Script 29 full original archive";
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
 if(ssx3_animation_assets_install(&f->script_animations,29,animation->bytes,animation->size,&installed)!=SSX3_ANIMATION_DECODE_OK){error=installed.native_error?installed.native_error:EIO;goto done;}
 if(!ssx3_script_program_publish(&f->scripts.index,archive,program_node,29,&native)){error=native?native:EIO;goto done;}published=1;
 struct ssx3_native_script_object *program=f->scripts.index.slots[29].object;
 if(!program||program->asset.scope_count!=6||program->asset.scopes[0].source_command_count!=4||
    program->asset.scopes[0].commands[0].observer_key!=1){error=ENODATA;goto done;}
 if(!ssx3_game_services_mode_course(f->sound->process->services,course_index,&native)){error=native?native:EIO;goto done;}
 course_changed=1;f->saved_script_course=saved_course;f->script_course_changed=1;
 f->script_course_id=f->reset.courses->course_id[course_index];
 const int32_t roles[3]={0,-1,-1};
 const struct ssx3_script_selection_services selection={f->game.players,f->inputs.characters,f->inputs.service_data,f->world.render,f->sound};
 for(unsigned cycle=0;cycle<2;cycle++){
  f->stage="Script 29 real FA410 alternatives and scope start";
  if(!ssx3_native_script_prepare_loaded(&f->scripts,f->game.players,29,roles,&f->transition_context,&native)||
     !ssx3_native_script_start_loaded(&f->scripts,f->transition_context,0,cycle,0,&native)){error=native?native:EIO;goto done;}
  struct ssx3_native_script_task *task=f->transition_context->task;
  struct ssx3_game_random expected=f->world.render->random;
  size_t choices[64];if(task->scope_count>64){error=EOVERFLOW;goto done;}
  for(size_t i=0;i<task->scope_count;i++){
   struct ssx3_script_program_scope *scope=task->scopes[i].native_definition;
   size_t n=scope->source_command_count;choices[i]=task->scopes[i].command_index;
   if(n>1){if(scope->commands[0].observer_key==5){error=ENOTSUP;goto done;}choices[i]=ssx3_game_random_next(&expected)%n;}
  }
  struct ssx3_speech_pending_event old_pending[16];memcpy(old_pending,f->sound->process->speech_schedule.pending,sizeof old_pending);
  int old_mapping=0,free_mapping=0;
  for(unsigned i=0;i<10;i++){const struct ssx3_sound_speech_mapping *m=&f->sound->speech.timers[i];
   if(!m->active)free_mapping=1;else if(m->voice==0&&m->event==0x20c7)old_mapping=1;}
  if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)){error=native?native:EIO;goto done;}
  if(memcmp(&expected,&f->world.render->random,sizeof expected)){error=EIO;goto done;}
  uint32_t duration=0;
  for(size_t i=0;i<task->scope_count;i++){
   if(task->scopes[i].command_index!=choices[i]||!task->scopes[i].current_command){error=EIO;goto done;}
   if(task->scopes[i].current_command->time>duration)duration=task->scopes[i].current_command->time;
  }
  if(duration!=480||!task->scopes[2].values.observer||!task->scopes[5].values.observer){error=ENODATA;goto done;}
  if(!cycle&&!old_mapping&&free_mapping&&!ssx3_native_float_equal(f->sound->settings.values[3].requested,0.0f)){
   for(unsigned i=0;i<10;i++){const struct ssx3_sound_speech_mapping *m=&f->sound->speech.timers[i];
    if(m->active&&m->voice==0&&m->event==0x20c7&&m->category==11&&m->remaining==180&&!m->entity&&!m->completion&&m->parameter==0)mapping_seen=1;}
   if(!mapping_seen){error=ENODATA;goto done;}
   struct ssx3_game_mode_process *mode=&f->game.process->game_mode;
   unsigned selected=mode->selection.session==2&&mode->ranks[1]<mode->ranks[0]?1:0;
   if(!f->game.players||selected>=(unsigned)f->game.players->player_count||!f->game.players->players[selected]){error=ENODATA;goto done;}
   int32_t character,variant;error=ssx3_player_speech_identity(f->sound->process->services,f->inputs.service_data,f->game.players->players[selected],0,&character);
   if(!error)error=ssx3_player_speech_identity(f->sound->process->services,f->inputs.service_data,f->game.players->players[selected],1,&variant);
   if(error)goto done;
   struct ssx3_game_configuration *config=NULL;
   if(!ssx3_game_services_configuration(f->sound->process->services,&config,&native)||!config){error=native?native:ENODATA;goto done;}
   unsigned language=(config->current.flags>>22)&7u;int32_t rank=mode->ranks[selected];
   struct ssx3_mode_award_words *words=NULL;
   if(mode->selection.session!=2){error=ssx3_game_services_award_words_borrow(f->sound->process->services,&words);
    if(error||!words||!words->initialized){if(!error)error=ENODATA;goto done;}}
   int32_t params[3]={language==1?2:language==2?4:language==3?8:1,
    (int32_t)ssx3_player_speech_other_character_mask(character,variant),
    mode->selection.session!=2&&words->medal==0?8:rank==0?1:rank==1?2:rank==2?4:0};
   for(unsigned i=0;i<16;i++){const struct ssx3_speech_pending_event *e=&f->sound->process->speech_schedule.pending[i];
    if(e->active&&e->request.event_id==UINT32_C(0x010020c7)&&memcmp(e,&old_pending[i],sizeof *e)){
     if(e->request.parameter_count!=3||memcmp(e->request.parameters,params,sizeof params)){error=EIO;goto done;}queued_seen=1;
    }}
  }
  if(!ssx3_renderer_view_stack_push(renderer,&render->view)){error=EIO;goto done;}pushed=1;
  for(uint32_t time=0;time<duration;time++){
   if((time==0||time==duration/2||time+1==duration)&&view->script->active){
    f->stage="Script 29 actual camera and Vulkan mesh";
    error=ssx3_game_view_update(view);if(error)goto done;
    error=ssx3_game_view_apply(view,&render->view);if(error)goto done;
    unsigned bank=(unsigned)renderer->frame_number%2;size_t before=banks->bank[bank].used;
    ssx3_menu_scene_draw(human->player.scene_lifetime,renderer,banks,0,1,1);
    if(ssx3_renderer_has_error(renderer)||banks->bank[bank].used<=before){error=renderer->native_error?renderer->native_error:EIO;goto done;}
    ssx3_native_renderer_frame(renderer,banks);if(ssx3_renderer_has_error(renderer)){error=renderer->native_error?renderer->native_error:EIO;goto done;}++camera_frames;
   }
   if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)){error=native?native:EIO;goto done;}
  }
  if(!ssx3_renderer_view_stack_pop(renderer,&render->view)){error=EIO;goto done;}pushed=0;
  if(f->transition_context->started||view->script->active||view->script->algorithms->count){error=EIO;goto done;}
  if(cycle==0){if(f->transition_context->source_state!=2||f->transition_context->task!=task||!f->transition_context->source_ref){error=EIO;goto done;}
   if(!ssx3_native_script_stop_loaded(&f->scripts,f->transition_context,&native)){error=native?native:EIO;goto done;}}
  else if(f->transition_context->active||f->transition_context->task||f->transition_context->descriptor||f->transition_context->source_ref){error=EIO;goto done;}
  f->transition_context=NULL;
  if(program->asset.task_uses||f->scripts.index.slots[29].state){error=EIO;goto done;}
 }
 if(!mapping_seen||camera_frames<2){error=ENODATA;goto done;}
 fprintf(stderr,"PLAYER_SCRIPT_29_FULL_PASS original_all_scopes_FA410 real_20c7_mapping queue_observed=%u natural_retirement_real_view_mesh no_outer_scheduler\n",queued_seen);
done:
 if(pushed&&!ssx3_renderer_view_stack_pop(renderer,&render->view)&&!error)error=EIO;
 if(f->transition_context){int e=0;if(ssx3_native_script_stop_loaded(&f->scripts,f->transition_context,&e))f->transition_context=NULL;else if(!error)error=e?e:EIO;}
 if(course_changed&&!f->transition_context){int e=0;
  if(!ssx3_game_services_mode_course(f->sound->process->services,saved_course,&e)){if(!error)error=e?e:EIO;}
  else {f->script_course_changed=0;f->script_course_id=saved_course_id;}}
 if(published&&program_node&&!ssx3_script_program_unpublish(&f->scripts.index,program_node,&pending,&native)&&!error)error=native?native:EIO;
 if(installed.committed){struct ssx3_animation_asset_removal removal={0};if(!ssx3_animation_assets_remove(&f->script_animations,29,&removal)&&!error)error=removal.native_error?removal.native_error:EIO;}
 if((file.file||file.bytes)&&!ssx3_ui_file_close(&file,f->sound->files,*priority)&&!error)error=EIO;
 ssx3_native_owned_archive_release(&archive);return error;
}
