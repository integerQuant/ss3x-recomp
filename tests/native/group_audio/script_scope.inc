/*00000000.big contains the unmodified scr00000000.isb and anm00000000.afl.
 * Scope2/command0 targets Human0; its animation event and six motion curves
 * run through the actual task/observer/Player callbacks, not copied metadata. */
static int player_fixture_authored_scope(struct player_speech_fixture *f,
 struct ssx3_player_human *human,const int *priority,struct ssx3_command_banks *banks,int qualify_speech7)
{
 int native=0;struct ssx3_ui_file file={0};
 if(!ssx3_ui_xsh_file_load(&file,f->sound->files,
    "data/scripts/scdat.big|data/scripts/00000000.big",*priority)){
  int e=file.result.native_error?file.result.native_error:EIO;
  if(!ssx3_ui_file_close(&file,f->sound->files,*priority))abort();return e;
 }
 int error=ssx3_native_owned_archive_open(&f->script_archive,&file.bytes,file.size);
 if(!ssx3_ui_file_close(&file,f->sound->files,*priority))abort();if(error)return error;
 const struct ssx3_native_archive_node *root=ssx3_native_owned_archive_root(f->script_archive),*animation=NULL;
 for(size_t i=0;i<root->count;i++){
  if(!strcmp(root->members[i].name,"scr00000000.isb"))f->script_program=root->members[i].node;
  if(!strcmp(root->members[i].name,"anm00000000.afl"))animation=root->members[i].node;
 }
 if(!animation||!f->script_program)return ENODATA;
 struct ssx3_animation_asset_installation installed={0};
 if(ssx3_animation_assets_install(&f->script_animations,0,animation->bytes,animation->size,&installed)!=SSX3_ANIMATION_DECODE_OK)
  return installed.native_error?installed.native_error:EIO;
 if(!ssx3_script_program_publish(&f->scripts.index,f->script_archive,f->script_program,0,&native))return native?native:EIO;
 struct ssx3_native_script_object *program=f->scripts.index.slots[0].object;
 if(!program||program->asset.scope_count<=2||program->asset.scopes[2].commands[0].observer_key!=5)return EINVAL;
 /* Original scope1/command0 is a real command4 with three kind2 type8
  * events. F8D90 retains the role descriptor; F8E50 selects the view. */
 if(program->asset.scope_count<=1||program->asset.scopes[1].commands[0].observer_key!=4)return EINVAL;
 /* Original scope0/command0 is command2 with authored kind1. Exercise the
  * real F4830/F4770 subordinate, its value callbacks and F4800 retirement
  * before the separately authored primary camera-channel events. */
 if(program->asset.scopes[0].commands[0].observer_key!=2)return EINVAL;
 f->stage="Script original subordinate selected";
 if(!f->game.players||f->game.players->player_count<1||f->game.players->players[0]!=&human->player)return ENODATA;
 const int32_t roles[3]={0,-2,f->game.players->player_count};
 struct ssx3_native_script_descriptor *free_before=f->scripts.free_descriptors;
 if(ssx3_native_script_prepare_loaded(&f->scripts,f->game.players,f->scripts.index.count,roles,&f->transition_context,&native)||
    native!=ENODATA||f->transition_context||f->scripts.free_descriptors!=free_before)return EIO;
 /* Exercise the ten real program/task references, including F3360 contexts
  * that are retired without F3400 starting them. The fixture keeps every
  * partially admitted context reachable for its ordinary failure cleanup. */
 size_t uses_before=program->asset.task_uses;
 unsigned refs_before=f->scripts.index.slots[0].state;
 if(uses_before||refs_before)return EBUSY;
 for(unsigned i=0;i<10;i++){
  if(!ssx3_native_script_prepare_loaded(&f->scripts,f->game.players,0,roles,&f->descriptor_contexts[i],&native))return native?native:EIO;
  struct ssx3_native_script_context *c=f->descriptor_contexts[i];
  if(!c||!c->descriptor||!c->task||c->started||c->task->program_owner!=program||
     c->descriptor->roles[0]!=0||c->descriptor->roles[1]!=-1||c->descriptor->roles[2]!=-1||c->descriptor->view!=-1||
     program->asset.task_uses!=uses_before+i+1||f->scripts.index.slots[0].state!=refs_before+i+1)return EIO;
  for(unsigned j=0;j<i;j++)if(f->descriptor_contexts[j]->descriptor==c->descriptor)return EIO;
 }
 if(f->scripts.free_descriptors||ssx3_script_program_asset_close(&program->asset))return EIO;
 if(ssx3_native_script_prepare_loaded(&f->scripts,f->game.players,0,roles,&f->transition_context,&native)||
    native!=ENOSPC||f->transition_context||program->asset.task_uses!=uses_before+10||
    f->scripts.index.slots[0].state!=refs_before+10)return EIO;
 struct ssx3_native_script_descriptor *last_descriptor=f->descriptor_contexts[9]->descriptor;
 for(unsigned i=0;i<10;i++){
  if(!ssx3_native_script_stop_loaded(&f->scripts,f->descriptor_contexts[i],&native))return native?native:EIO;
  f->descriptor_contexts[i]=NULL;
  if(program->asset.task_uses!=uses_before+9-i||f->scripts.index.slots[0].state!=refs_before+9-i||
     f->scripts.index.slots[0].object!=program)return EIO;
 }
 unsigned free_count=0;
 for(struct ssx3_native_script_descriptor *d=f->scripts.free_descriptors;d;d=d->next){
  if(++free_count>10||d->roles[0]!=-1||d->roles[1]!=-1||d->roles[2]!=-1||d->view!=-1)return EIO;
 }
 if(free_count!=10||f->scripts.free_descriptors!=last_descriptor)return EIO;
 if(!ssx3_native_script_prepare_loaded(&f->scripts,f->game.players,0,roles,&f->transition_context,&native))return native?native:EIO;
 struct ssx3_native_script_descriptor *descriptor=f->transition_context->descriptor;
 if(descriptor!=last_descriptor)return EIO;
 if(!descriptor||descriptor->roles[0]!=0||descriptor->roles[1]!=-1||descriptor->roles[2]!=-1||descriptor->view!=-1||
    f->transition_context->started||!f->transition_context->task)return EIO;
 if(ssx3_native_script_task_scope_begin(&f->scripts,f->transition_context->task,0,0,&native)||native!=EBUSY)return EIO;
 if(!ssx3_native_script_start_loaded(&f->scripts,f->transition_context,0,0,0,&native))return native?native:EIO;
 if(descriptor->view!=0||!f->transition_context->started)return EIO;
 struct ssx3_native_script_context *sub_context=f->transition_context;
 if(!sub_context||!sub_context->task||!ssx3_native_script_task_scope_begin(&f->scripts,sub_context->task,0,0,&native))return native?native:EIO;
 struct ssx3_native_script_scope *sub_scope=&sub_context->task->scopes[0].values;
 struct ssx3_native_script_composite *sub_composite=&f->script_embedded.composite[0];
 struct ssx3_native_script_composite_handler *child=&sub_composite->subordinate[0];
 if(sub_scope->observer!=&child->handler||child->handler.scope!=sub_scope||child->kind!=1||
    sub_composite->module.active_groups!=1)return EIO;
 unsigned char sub_animated=0;uint32_t sub_changed=0;
 if(!ssx3_native_script_scope_flush(sub_scope,&sub_animated,&native)||
    !ssx3_native_script_task_scope_update(sub_context->task,0,30.0f,30.0f,&sub_animated,&sub_changed,&native))return native?native:EIO;
 f->stage="Script original subordinate retirement";
 if(!ssx3_native_script_stop_loaded(&f->scripts,sub_context,&native))return native?native:EIO;
 f->transition_context=NULL;
 if(child->handler.scope||child->kind!=9||sub_composite->module.active_groups||
    sub_context->active||sub_context->descriptor||descriptor->roles[0]!=-1||descriptor->roles[1]!=-1||
    descriptor->roles[2]!=-1||descriptor->view!=-1||f->scripts.free_descriptors!=descriptor||f->scripts.index.slots[0].state)return EIO;
 puts("PLAYER_SCRIPT_SUBORDINATE original_scope0_command2_selected_kind1_curves_retirement=1");
 f->stage="Transition F3360 loaded context";
 if(!ssx3_native_script_prepare_loaded(&f->scripts,f->game.players,0,roles,&f->transition_context,&native))return native?native:EIO;
 if(f->transition_context->descriptor!=descriptor||descriptor->roles[0]!=0||descriptor->roles[1]!=-1||descriptor->roles[2]!=-1||descriptor->view!=-1)return EIO;
 if(!ssx3_native_script_start_loaded(&f->scripts,f->transition_context,0,0,0,&native))return native?native:EIO;
 struct ssx3_native_script_context *context=f->transition_context;
 f->stage="Transition original scope and view channels";
 if(!context||!context->task||!ssx3_native_script_task_scope_begin(&f->scripts,context->task,1,0,&native))return native?native:EIO;
 struct ssx3_native_script_scope *transition_scope=&context->task->scopes[1].values;
 struct ssx3_native_script_composite *composite=&f->script_embedded.composite[0];
 struct ssx3_game_view *script_view=f->game.views?f->game.views->owned_views[0]:NULL;
 if(transition_scope->observer!=&composite->primary||composite->module.active_groups!=1||!f->game.transition[0]||
    !script_view||!script_view->script||!script_view->script->objects||
    composite->channel_targets[0]!=script_view->script->objects[0]||
    composite->channel_targets[1]!=script_view->script->objects[1]||
    composite->channel_targets[0]->composite!=composite||composite->channel_targets[1]->composite!=composite)return EIO;
 f->stage="Transition original type8 events";
 unsigned char transition_animated=0;uint32_t transition_changed=0;
 if(!ssx3_native_script_scope_flush(transition_scope,&transition_animated,&native))return native?native:EIO;
 /* Explicit frame-domain component inputs exercise the original event
  * boundaries; this is not a scheduled Script-timeline qualification. */
 const float transition_frames[3]={90,230,320},transition_elapsed[3]={90,140,90};
 for(unsigned i=0;i<3;i++)if(!ssx3_native_script_task_scope_update(context->task,1,transition_frames[i],transition_elapsed[i],
     &transition_animated,&transition_changed,&native))return native?native:EIO;
 if(f->game.transition[0]->script.active_groups||f->game.transition[0]->active)return EIO;
 f->stage="Transition scope and context retirement";
 if(!ssx3_native_script_stop_loaded(&f->scripts,context,&native))return native?native:EIO;
 f->transition_context=NULL;
 if(context->active||context->descriptor||program->asset.task_uses||f->scripts.free_descriptors!=descriptor||
    descriptor->roles[0]!=-1||descriptor->roles[1]!=-1||descriptor->roles[2]!=-1||descriptor->view!=-1||
    composite->module.active_groups||f->scripts.index.slots[0].state||
    composite->selectors[0]!=-1||composite->selectors[1]!=-1||
    composite->channel_targets[0]!=script_view->script->objects[0]||
    composite->channel_targets[1]!=script_view->script->objects[1])return EIO;
 puts("PLAYER_SCRIPT_DESCRIPTOR_PASS real_program_ten_prepare_capacity_eleventh_refused_unstarted_retirement_Human0_roles_select_start_stop_reuse_refs_released explicit_time_only");
 puts("PLAYER_TRANSITION_SCRIPT original_scope1_real_view_channels_explicit_time_quiet_retirement=1");
 struct ssx3_render_world *w=f->world.render;
 if(f->load_mode.course<0||f->load_mode.course>=23)return ERANGE;
 f->script_course_id=f->reset.courses->course_id[f->load_mode.course];
 /* Explicit FA5B0 component argument from the real catalog: section A is
  * table17/course17, while this fixture's default course0 maps to table0. */
 unsigned marker_table=0;while(marker_table<50&&f->track_ids.identifier[marker_table]!=1)++marker_table;
 if(marker_table>=22)return ENODATA;
 int course_index=-1;for(int i=0;i<23;i++)if(f->reset.courses->course_id[i]==(int32_t)marker_table){course_index=i;break;}
 if(course_index<0)return ENODATA;
 int32_t marker_course=f->reset.courses->course_id[course_index];
 const struct ssx3_player_script_marker_group *group=f->script_owner->markers.groups[marker_table];
 if(ssx3_grid_world_unbind_script_markers(&f->world.parent.grid.world)!=EBUSY||
    ssx3_grid_world_close_category(&f->world.parent.grid.world,1))return EIO;
 int32_t marker_selector=0;int present=1;float position[4],rotation[3];
 if(!group||group->count!=18||group->selectors[0]!=-1)error=ENODATA;
 else error=ssx3_player_script_markers_select(&f->script_owner->markers,50,&marker_course,0,&marker_selector,&present);
 if(!error&&!present)error=ssx3_player_script_relative_frame(20,program->asset.relative_frame_mode,&marker_course,
  f->game.players,NULL,&f->game.process->ai_paths.data,&f->script_owner->markers,
  &f->world.parent.grid.world,f->game.player_world,position,rotation);
 if(error)return error;
 if(present||position[0]!=0||position[1]!=0||position[2]!=0||position[3]!=1||rotation[0]!=0||rotation[1]!=0||rotation[2]!=0)return EIO;
 puts("PLAYER_SCRIPT_MARKER real_BAM_group2_record1212_kind18_selected_course_absent_selector_FA5B0_explicit_component");
 /* These operation records are intentionally temporary. Human must retain its
  * copies through later task/destructor leave, while the real owners stay live. */
 struct ssx3_player_reset_services reset=f->reset;
 struct ssx3_player_script_lifecycle_inputs lifecycle={.paths=&f->game.process->ai_paths.data,.markers=&f->scripts.markers,
  .world=f->game.player_world,.course_id=&f->script_course_id,.animations=f->animation.mapping,
  .catalog=&f->animation.selection->catalog,.random=f->reset.random,.identity=w->identity_transform,
  .refinement=w->normalization_refinement,.half=w->normalization_half,.zero=w->zero_vector,
  .renderer=w->renderer,.effects=&w->player_effects_tuning,.settings=&f->settings,
  .splash=ssx3_gameplay_module_splash_views(&f->game),.sound=f->sound,.reset=&reset};
 struct ssx3_player_script_motion_inputs motion={.animations=f->animation.mapping,
  .catalog=&f->animation.selection->catalog,.random=f->reset.random,.mode=&f->load_mode,.world=w,
  .identity=w->identity_transform,.origin=w->homogeneous_origin,.zero=w->zero_vector,.axis=w->unit_axes[2],
  .refinement=w->normalization_refinement,.half=w->normalization_half,.sound=f->sound};
 error=ssx3_player_human_bind_script(human,&lifecycle,&motion);if(error)return error;
 error=player_fixture_script_camera(f,human,program,roles,course_index,banks);if(error)return error;
 error=player_fixture_script_camera_class1(f,human,priority,course_index,banks);if(error)return error;
 error=player_fixture_script_camera_shake(f,human,priority,course_index,banks,75);if(error)return error;
 error=player_fixture_script_camera_shake(f,human,priority,course_index,banks,76);if(error)return error;
 error=player_fixture_script_alternatives(f,priority,banks);if(error)return error;
 if(qualify_speech7){error=player_fixture_script_speech7(f,human,priority,course_index,banks);if(error)return error;}
 for(unsigned cycle=0;cycle<2;cycle++){
  f->stage="authored task acquisition and scope enter";
  if(!ssx3_native_script_task_acquire_object(&f->scripts,program,&f->script_task,&native))return native?native:EIO;
  if(!ssx3_native_script_task_scope_begin(&f->scripts,f->script_task,2,0,&native))return native?native:EIO;
  struct ssx3_native_script_scope *scope=&f->script_task->scopes[2].values;
  struct ssx3_player *p=&human->player;
  if(scope->observer!=ssx3_player_human_script_handler(human)||!scope->observer||
     p->physics.mode!=3||p->physics.submode!=13||!p->effect_owner_active||
     ssx3_script_program_asset_close(&program->asset))return EIO;
  struct ssx3_animation_asset_removal busy={0};
  if(ssx3_animation_assets_remove(&f->script_animations,0,&busy)||busy.native_error!=EBUSY||busy.completed||
     !f->animation.registry->bank[installed.bank_id])return EIO;
  unsigned char animated=0;
  f->stage="authored initial animation event/pose";
  if(!ssx3_native_script_scope_flush(scope,&animated,&native))return native?native:EIO;
  struct ssx3_menu_animation_node *node=p->load_prefix.animation.animation->lists[2].head;
  if(!node||node->identifier!=0x1b0u||(node->channel[0].clip_selector&255u)!=installed.bank_id)return EIO;
  if(!cycle){
   f->stage="real positive Script23480 stream position query";
   int course_opened=0;
   int8_t kind;memcpy(&kind,&scope->command->rider.flags[1],1);
   if(kind==3&&!f->game.course){error=ssx3_native_gameplay_open_course(&f->game);if(error)return error;course_opened=1;}
   float source_before[4],stream_position[4];memcpy(source_before,p->motion.position,sizeof source_before);
   error=ssx3_player_course_stream_position(p,stream_position);
   if(course_opened){int close=ssx3_native_gameplay_close_course(&f->game);if(!error)error=close;}
   if(error)return error;
   for(unsigned i=0;i<4;i++)if(!isfinite(stream_position[i]))return EIO;
   if(memcmp(source_before,p->motion.position,sizeof source_before))return EIO;
   fprintf(stderr,"PLAYER_SCRIPT_STREAM_POSITION_PASS real_active_program0_scope2_metadata_kind=%d authored_spawn_or_Player World_swept_query_Source_lift no_Player_motion_mutation\n",kind);
  }

  for(unsigned tick=1;tick<=5;tick++){
   f->stage="authored animation/pose/collision update";
   uint32_t changed=0;
   if(!ssx3_native_script_task_scope_update(f->script_task,2,(float)tick,1.0f,&animated,&changed,&native))return native?native:EIO;
  }
  if(!cycle){
   f->stage="authored task leave/reset/release";
   if(!ssx3_native_script_task_release(&f->scripts,f->script_task,&native))return native?native:EIO;
   f->script_task=NULL;
   if(p->effect_owner_active||p->reset.failure||p->physics.submode!=6||program->asset.task_uses)return EIO;
  }
 }
 return 0;
}
static int player_fixture_script_retire(struct player_speech_fixture *f)
{
 int native=0;
 for(unsigned i=0;i<10;i++)if(f->descriptor_contexts[i]){
  if(!ssx3_native_script_stop_loaded(&f->scripts,f->descriptor_contexts[i],&native))return native?native:EIO;
  f->descriptor_contexts[i]=NULL;
 }
 if(f->transition_context){
  if(!ssx3_native_script_stop_loaded(&f->scripts,f->transition_context,&native))return native?native:EIO;
  f->transition_context=NULL;
 }
 if(f->script_task){
  if(f->script_task->scopes[2].values.observer)return EBUSY;
  if(!ssx3_native_script_task_release(&f->scripts,f->script_task,&native))return native?native:EIO;
  f->script_task=NULL;
 }
 struct ssx3_native_script_object *pending=NULL;
 if(f->script_program&&!ssx3_script_program_unpublish(&f->scripts.index,f->script_program,&pending,&native))return native?native:EIO;
 f->script_program=NULL;ssx3_native_owned_archive_release(&f->script_archive);return 0;
}
static int player_fixture_load_human_index(struct player_speech_fixture *f,struct ssx3_player_human *human,
 struct ssx3_command_banks *banks,const struct ssx3_player_reset_services *services,int32_t index)
{
 struct ssx3_player *p=&human->player;
 p->selection_index=index;p->local_human_index=index;
 int error=ssx3_player_prepare_focus(p,f->game.players->focus);if(error)return error;
 error=ssx3_player_prepare_metrics(p);if(error)return error;
 for(unsigned i=0;i<5000;i++){
  int native=0;if(!ssx3_native_file_pump_actor(f->sound->files,&native))return native?native:EIO;
  ssx3_native_renderer_frame(f->reset.renderer,banks);
  if(ssx3_renderer_has_error(f->reset.renderer))return f->reset.renderer->native_error?f->reset.renderer->native_error:EIO;
  int before=p->load_state,ready=0;
  error=ssx3_player_human_load(human,f->sound->files,services,&ready);if(error)return error;
  if(ready)return before==6&&p->load_state==7?0:EIO;
  struct timespec pause={0,1000000};nanosleep(&pause,NULL);
 }
 return ETIMEDOUT;
}
static int player_fixture_load_human(struct player_speech_fixture *f,struct ssx3_player_human *human,
 struct ssx3_command_banks *banks,const struct ssx3_player_reset_services *services)
{return player_fixture_load_human_index(f,human,banks,services,0);}
static int player_fixture_load(struct player_speech_fixture *f,struct ssx3_command_banks *banks,
 const struct ssx3_player_reset_services *services)
{return player_fixture_load_human(f,f->human,banks,services);}
