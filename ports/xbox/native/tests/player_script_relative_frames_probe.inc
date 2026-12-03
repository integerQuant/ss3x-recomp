/* Explicit authored camera scopes: programs 73/126/147/149/150/166, real BAM sections and
 * objects, not the enclosing Script timeline or their Rider/Sound scopes. */
extern int ssx3_player_script_ground(struct ssx3_player_world_owner *,const float[4],float *,int *);
static int relative_probe_program(struct player_speech_fixture *f,struct ssx3_player_human *human,
 const int *priority,struct ssx3_command_banks *banks,unsigned id,int frame,int course_index,int64_t expected_selector,
 unsigned camera_index,unsigned event_index,unsigned camera_class)
{
 int native=0,error=0,published=0,pushed=0,course_changed=0,remove_animation=0;
 int32_t saved_course=f->game.process->game_mode.selection.course;
 struct ssx3_ui_file file={0};struct ssx3_native_owned_archive *archive=NULL;
 const struct ssx3_native_archive_node *program_node=NULL,*animation=NULL;
 struct ssx3_native_script_object *pending=NULL,*borrowed=NULL;struct ssx3_animation_asset_installation installed={0};
 struct ssx3_game_view *view=f->game.views->owned_views[0];
 struct ssx3_native_script_runtime *runtime=f->script_owner;
 struct ssx3_animation_assets *assets=f->inputs.animation_assets;
 if(!runtime||!runtime->observers.embedded||!assets)return ENODATA;
 struct ssx3_native_script_composite *composite=&runtime->observers.embedded->composite[0];
 struct ssx3_renderer *renderer=f->world.render->renderer;
 struct ssx3_renderer_process *render=f->game.process->startup->renderer_process;
 char path[96],program_name[32],animation_name[32];
 snprintf(path,sizeof path,"data/scripts/scdat.big|data/scripts/%08u.big",id);
 snprintf(program_name,sizeof program_name,"scr%08u.isb",id);
 snprintf(animation_name,sizeof animation_name,"anm%08u.afl",id);
 f->stage="relative frame archive load";
 if(!ssx3_ui_xsh_file_load(&file,f->sound->files,path,*priority)){error=file.result.native_error?file.result.native_error:EIO;goto done;}
 f->stage="relative frame archive decode";
 error=ssx3_native_owned_archive_open(&archive,&file.bytes,file.size);if(error)goto done;
 f->stage="relative frame archive close";
 if(!ssx3_ui_file_close(&file,f->sound->files,*priority)){error=EIO;goto done;}
 const struct ssx3_native_archive_node *root=ssx3_native_owned_archive_root(archive);
 for(size_t i=0;i<root->count;i++){
  if(!strcmp(root->members[i].name,program_name))program_node=root->members[i].node;
  if(!strcmp(root->members[i].name,animation_name))animation=root->members[i].node;
 }
 if(!program_node||(id==150&&!animation)||id>=runtime->index.count){
  fprintf(stderr,"PLAYER_SCRIPT_ADMISSION id=%u node=%d animation=%d index_count=%zu occupied=%d\n",id,program_node!=NULL,animation!=NULL,runtime->index.count,id<runtime->index.count&&runtime->index.slots[id].object!=NULL);
  error=ENODATA;goto done;}
 f->stage="relative frame animation admission";
 if(animation){
  error=ssx3_animation_registry_enter(assets->registry);if(error)goto done;
  int existing=0;for(size_t i=0;i<assets->count;i++)
   if(assets->entries[i].bank&&assets->entries[i].source_key==(int32_t)id){existing=1;break;}
  enum ssx3_animation_decode_result decoded=ssx3_animation_assets_install(assets,id,animation->bytes,animation->size,&installed);
  remove_animation=installed.committed&&!existing;
  int unlock=ssx3_animation_registry_leave(assets->registry);
  if(decoded!=SSX3_ANIMATION_DECODE_OK||unlock){
   fprintf(stderr,"PLAYER_SCRIPT_ANIMATION id=%u decode=%d native=%d unlock=%d bytes=%zu\n",id,(int)decoded,installed.native_error,unlock,animation->size);
   error=installed.native_error?installed.native_error:unlock?unlock:EIO;goto done;
  }
 }
 if(runtime->index.slots[id].object){
  /* F9DE0's main archive may already own this real program. Exercise the
   * live binding and retire only this probe's loan, preserving its publisher. */
  borrowed=runtime->index.slots[id].object;
  if(!ssx3_native_script_object_retain(borrowed)){borrowed=NULL;error=EOVERFLOW;goto done;}
 }else{
  f->stage="relative frame program publish";
  if(!ssx3_script_program_publish(&runtime->index,archive,program_node,id,&native)){error=native?native:EIO;goto done;}published=1;
 }
 struct ssx3_native_script_object *program=runtime->index.slots[id].object;
 if(!program||camera_index>=program->asset.scope_count||event_index>=program->asset.scope_count||
    program->asset.relative_frame_mode!=((frame==29||frame==30)?1:0)||
    program->asset.scopes[camera_index].commands[0].observer_key!=camera_class||
    program->asset.scopes[event_index].commands[0].observer_key!=4||
    program->asset.scopes[camera_index].commands[0].metadata_bytes<36||
    (int8_t)program->asset.scopes[camera_index].commands[0].encoded_metadata[32]!=frame){
  fprintf(stderr,"PLAYER_SCRIPT_PROGRAM_METADATA id=%u frame=%d mode=%u scope_count=%zu camera=%u event=%u\n",id,frame,program?program->asset.relative_frame_mode:255,program?program->asset.scope_count:0,camera_index,event_index);
  error=ENODATA;goto done;}
 const unsigned char *metadata=program->asset.scopes[camera_index].commands[0].encoded_metadata;
 /* These specific commands have zero authored translation. Rotation may be
  * nonzero (program 147); preserve the encoded value and Source order. */
 for(unsigned i=8;i<20;i++)if(metadata[i]){error=ENODATA;goto done;}
 if(!ssx3_game_services_mode_course(f->sound->process->services,course_index,&native)){error=native?native:EIO;goto done;}course_changed=1;
 int32_t course=f->game.process->game_mode.map_catalog.course_id[course_index],selector=-1;int present=0;
 unsigned element=frame==19?7u:frame==23?0u:frame==24?8u:frame==37?15u:(unsigned)frame-24;
 error=ssx3_player_script_markers_select(&runtime->markers,(frame==29||frame==30)?43:50,&course,element,&selector,&present);if(error)goto done;
 if((expected_selector<0&&present)||(expected_selector>=0&&(!present||(uint32_t)selector!=(uint32_t)expected_selector))){
  fprintf(stderr,"PLAYER_SCRIPT_MARKER id=%u course=%d element=%u table17=%p present=%d selector=0x%x expected=0x%x\n",id,course,element,(void *)runtime->markers.groups[17],present,(unsigned)selector,(unsigned)expected_selector);
  error=ENODATA;goto done;}
 float expected[4]={0,0,0,1},angles[3]={0,0,0};
 if(present){struct ssx3_grid_object *object=NULL;
  error=ssx3_player_script_grid_object(&f->world.parent.grid.world,(uint32_t)selector,&object);if(error||!object){
   fprintf(stderr,"PLAYER_SCRIPT_OBJECT id=%u selector=0x%x error=%d object=%p\n",id,(unsigned)selector,error,(void *)object);
   if(!error)error=ENODATA;goto done;}
  error=ssx3_player_script_object_frame(object,NULL,expected,angles);if(error)goto done;
 }
 if(frame==19||frame==23||(frame>=25&&frame<=28)){
  if(frame==25)expected[2]=ssx3_native_original_sub_f32(expected[2],1000.0f);
  float height=0;int hit=0;error=ssx3_player_script_ground(f->game.player_world,expected,&height,&hit);if(error)goto done;
  if(hit)expected[2]=height;
  fprintf(stderr,"PLAYER_SCRIPT_FRAME%d source_selector=%d ground_hit=%d ground_height=%g\n",frame,selector,hit,(double)expected[2]);
 }
 float authored_degrees[3];memcpy(authored_degrees,metadata+20,sizeof authored_degrees);
 for(unsigned i=0;i<3;i++)angles[i]=ssx3_native_original_add_f32(angles[i],
  ssx3_native_original_mul_f32(authored_degrees[2-i],0x1.1df46ap-6f));
 const int32_t roles[3]={0,-1,-1};
 if(camera_class==2&&(f->game.players->humans[0]!=&human->player||f->game.players->players[0]!=&human->player||metadata[34]!=(id==27?0:3))){error=ENODATA;goto done;}
 unsigned target_borrowers=human->player.camera_borrowers;
 for(unsigned cycle=0;cycle<2;cycle++){
  f->stage="relative frame real camera scopes";
  if(!ssx3_native_script_prepare_loaded(runtime,f->game.players,id,roles,&f->transition_context,&native)||
     !ssx3_native_script_start_loaded(runtime,f->transition_context,0,0,0,&native)){error=native?native:EIO;goto done;}
  struct ssx3_native_script_task *task=f->transition_context->task;
  if(!ssx3_native_script_task_scope_begin(runtime,task,camera_index,0,&native)||
     !ssx3_native_script_task_scope_begin(runtime,task,event_index,0,&native)){error=native?native:EIO;goto done;}
  struct ssx3_native_script_scope *camera=&task->scopes[camera_index].values,*events=&task->scopes[event_index].values;
  struct ssx3_native_script_handler *handler=camera->observer;unsigned char animated=0;
  if(!handler||!ssx3_native_script_scope_flush(camera,&animated,&native)||
     !ssx3_native_script_scope_flush(events,&animated,&native)){error=native?native:EIO;goto done;}
  unsigned channel=id==154?1u:0u;int32_t index=composite->selectors[channel];
  if(index<0||index>=2||composite->selectors[1u-channel]!=-1){error=EIO;goto done;}
  struct ssx3_game_view_script_object *target=composite->channel_targets[index];
  if(!target||target->handler!=handler||handler->view_borrowers!=1||!target->algorithm||!target->algorithm_linked||
     ssx3_game_view_close(view)!=EBUSY||(camera_class==2&&human->player.camera_borrowers!=target_borrowers+1)){error=EIO;goto done;}
  for(unsigned i=0;i<3;i++)if(target->relative_matrix[12+i]!=expected[i]||target->rotation[i]!=angles[i]){error=EIO;goto done;}
  struct ssx3_game_view_algorithm_sample sample;
  error=ssx3_game_view_algorithm_sample(target->algorithm,f->world.render,&sample);if(error)goto done;
  if(!ssx3_renderer_view_stack_push(renderer,&render->view)){error=EIO;goto done;}pushed=1;
  error=ssx3_game_view_update(view);if(error)goto done;
  error=ssx3_game_view_apply(view,&render->view);if(error)goto done;
  if(f->game.sky){
   struct ssx3_patch_source_world sky_world={.light_cache=&f->world.light_cache,.light_regions=&f->world.light_regions,
    .setting_world=f->world.light_settings,.setting_query=&f->world.light_query,.frame=renderer->frame_number};
   struct ssx3_patch_command *before_sky=renderer->patch_cursor;
   error=ssx3_native_gameplay_draw_sky(&f->game,&sky_world);if(error)goto done;
   if(renderer->patch_cursor==before_sky){error=ENODATA;goto done;}
  }
  unsigned bank=(unsigned)(renderer->frame_number%2);size_t before=banks->bank[bank].used;
  ssx3_menu_scene_draw(human->player.scene_lifetime,renderer,banks,0,1,1);
  if(ssx3_renderer_has_error(renderer)){error=renderer->native_error?renderer->native_error:EIO;goto done;}
  if(banks->bank[bank].used<=before){error=ENODATA;goto done;}
  ssx3_native_renderer_frame(renderer,banks);
  if(ssx3_renderer_has_error(renderer)){error=renderer->native_error?renderer->native_error:EIO;goto done;}
  if(!ssx3_renderer_view_stack_pop(renderer,&render->view)){error=EIO;goto done;}pushed=0;
  if(!ssx3_native_script_stop_loaded(runtime,f->transition_context,&native)){error=native?native:EIO;goto done;}f->transition_context=NULL;
  if(handler->view_borrowers||handler->scope||view->script->active||view->script->algorithms->count||
     composite->selectors[0]!=-1||composite->selectors[1]!=-1||program->asset.task_uses||runtime->index.slots[id].state||
     human->player.camera_borrowers!=target_borrowers){error=EIO;goto done;}
 }
done:
 if(error)fprintf(stderr,"PLAYER_SCRIPT_RELATIVE_PROGRAM id=%u frame=%d error=%d stage=%s\n",id,frame,error,f->stage?f->stage:"unknown");
 if(pushed&&!ssx3_renderer_view_stack_pop(renderer,&render->view)&&!error)error=EIO;
 if(f->transition_context){int e=0;if(ssx3_native_script_stop_loaded(runtime,f->transition_context,&e))f->transition_context=NULL;else if(!error)error=e?e:EIO;}
 if(course_changed){int e=0;if(!ssx3_game_services_mode_course(f->sound->process->services,saved_course,&e)&&!error)error=e?e:EIO;}
 if(published&&program_node&&!f->transition_context){
  if(!runtime->index.slots[id].object||runtime->index.slots[id].state||runtime->index.slots[id].object->asset.task_uses){if(!error)error=EBUSY;}
  else if(!ssx3_script_program_unpublish(&runtime->index,program_node,&pending,&native)&&!error)error=native?native:EIO;
 }
 if(remove_animation){struct ssx3_animation_asset_removal removal={0};if(!ssx3_animation_assets_remove(assets,id,&removal)&&!error)error=removal.native_error?removal.native_error:EIO;}
 if((file.file||file.bytes)&&!ssx3_ui_file_close(&file,f->sound->files,*priority)&&!error)error=EIO;
 ssx3_native_script_object_release(&borrowed);
 ssx3_native_owned_archive_release(&archive);return error;
}
/* Read the real BAM group through the live file owner. Publish only the two
 * marker objects and their source model/material dependencies into the already
 * existing group2 uses. World retirement owns every successful publication. */
static int relative_probe_category1_objects(struct player_speech_fixture *f)
{
 struct ssx3_native_grid_actor *grid=&f->world.parent.grid;
 struct ssx3_grid_world *world=&grid->world;struct ssx3_grid_world_load load={0};
 struct ssx3_native_file *file=NULL;unsigned char *encoded=NULL,*expanded=NULL;
 size_t used=0;int e=0,ended=0;uint32_t objects[4]={105473,44801,15361,71681},models[4]={0};
 uint32_t materials[256];size_t material_count=0;unsigned scan_phase=0,scan_found=0;
 struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_OPEN,.priority=100,.input.open={"data/worlds/bam.xsb"}};
 int32_t start=grid->descriptor.groups[2].offset,end=grid->descriptor.groups[3].offset;
 if(start<0||end<=start||!world->groups[2].entries)return EINVAL;
 size_t bytes=(size_t)(end-start);encoded=malloc(bytes);if(!encoded)return ENOMEM;
 e=group_file_job(f->sound->files,&q);file=q.result.file;if(e)goto done;
 q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_READ,.priority=100,.input.read={file,start,encoded,bytes}};
 e=group_file_job(f->sound->files,&q);if(e)goto done;if(q.result.transferred!=bytes){e=EIO;goto done;}
 for(size_t at=0;at<bytes;){
  uint32_t size;if(bytes-at<8){e=EINVAL;goto done;}memcpy(&size,encoded+at+4,4);
  if(size<8||size>bytes-at||(memcmp(encoded+at,"CBXS",4)&&memcmp(encoded+at,"CEND",4))){e=EINVAL;goto done;}
  size_t allocation=0,written=0;
  if(ssx3_scene_refpack_allocation(encoded+at+8,size-8,&allocation)!=SSX3_SCENE_EXPAND_OK||allocation>0x14000||allocation>SIZE_MAX-used){e=EINVAL;goto done;}
  unsigned char *next=realloc(expanded,used+allocation);if(!next){e=ENOMEM;goto done;}expanded=next;
  if(ssx3_scene_refpack_decode(encoded+at+8,size-8,expanded+used,allocation,&written)!=SSX3_SCENE_EXPAND_OK||written!=allocation){e=EINVAL;goto done;}
  used+=written;ended=!memcmp(encoded+at,"CEND",4);at+=size;if(ended)break;
 }
 if(!ended){e=EINVAL;goto done;}
 /* Every scan validates the record boundary. Phase 0 discovers object models,
  * phase 1 discovers model materials, then 2/3/4 publish material/model/object. */
 for(unsigned phase=0;phase<5;phase++){
  unsigned found=0;size_t at=0;scan_phase=phase;
  for(unsigned r=0;r<grid->descriptor.groups[2].records;r++){
   uint32_t header,selector;if(at>used||used-at<8){e=EINVAL;goto done;}
   memcpy(&header,expanded+at,4);memcpy(&selector,expanded+at+4,4);
   size_t size=header>>8;unsigned kind=(uint8_t)header;const unsigned char *data=expanded+at+8;
   if(size>used-at-8){e=EINVAL;goto done;}
   int wanted=0;
   if((phase==0||phase==4)&&kind==3)for(unsigned i=0;i<4;i++)if(selector==objects[i]){
    wanted=1;if(phase==0){if(size<160){e=EINVAL;goto done;}memcpy(&models[i],data+0x80,4);}break;}
   if((phase==1||phase==3)&&kind==2)for(unsigned i=0;i<4;i++)if(selector==models[i]){wanted=1;break;}
   if(phase==2&&kind==0)for(size_t i=0;i<material_count;i++)if(selector==materials[i]){wanted=1;break;}
   if(wanted){++found;
    if(phase==1){uint32_t table,count;if(size<20){e=EINVAL;goto done;}memcpy(&table,data+16,4);
     if(table>size||size-table<4){e=EINVAL;goto done;}memcpy(&count,data+table,4);if((int32_t)count<=0)count=0;
     if(count>(size-table-4)/4||count>256-material_count){e=EINVAL;goto done;}
     for(unsigned i=0;i<count;i++){uint32_t v;memcpy(&v,data+table+4+4*i,4);int exists=0;
      for(size_t j=0;j<material_count;j++)if(materials[j]==v)exists=1;
      if(!exists)materials[material_count++]=v;}
    }else if(phase>=2&&!ssx3_grid_world_load(world,&load,2,kind,selector,data,size,0)){e=EIO;goto done;}
   }
   at+=8+size;
  }
  scan_found=found;
  if((phase==0||phase==4)&&found!=4){e=ENODATA;goto done;}
  if((phase==1||phase==3)&&!found){e=ENODATA;goto done;}
 }
done:
 if(e)fprintf(stderr,"PLAYER_SCRIPT_CATEGORY1_LOAD error=%d phase=%u found=%u models=%x/%x materials=%zu\n",e,scan_phase,scan_found,models[0],models[1],material_count);
 if(!ssx3_grid_world_load_close(world,&load)&&!e)e=EBUSY;
 if(file){q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_CLOSE,.priority=100,.input.close={file}};int x=group_file_job(f->sound->files,&q);if(!e)e=x;}
 free(encoded);free(expanded);return e;
}
/* Section 0 is requested and retired through its actual scheduler. */
static int relative_probe_section(struct player_speech_fixture *f,
 struct ssx3_player_human *human,const int *priority,struct ssx3_command_banks *banks)
{
 struct ssx3_native_grid_actor *grid=&f->world.parent.grid;const unsigned section=0;
 if(!dynamic_audio||!dynamic_audio->scheduler||!human||!f->script_owner||!grid->sections.sections||
    grid->sections.sections[8].state!=6||(grid->sections.sections[section].state&&grid->sections.sections[section].state!=5&&grid->sections.sections[section].state!=6))return EINVAL;
 int course_index=-1,absent_course=-1;size_t row=0;while(row<22&&f->track_ids.identifier[row]!=8)row++;
 for(int i=0;i<23&&row<22;i++)if(f->game.process->game_mode.map_catalog.course_id[i]==(int32_t)row){course_index=i;break;}
 for(int i=0;i<23;i++)if(f->game.process->game_mode.map_catalog.course_id[i]==17){absent_course=i;break;}
 if(course_index<0||absent_course<0||f->track_ids.identifier[17]!=1||f->track_ids.identifier[43]!=0)return ENODATA;
 int32_t sound_category[2]={f->sound->world_resource_bank[0].category,f->sound->world_resource_bank[1].category};
 uint8_t sound_loaded[2]={f->sound->world_resource_bank[0].loaded,f->sound->world_resource_bank[1].loaded};
 int requested=grid->sections.sections[section].state==0;
 int e=requested?ssx3_grid_sections_request(&grid->sections,section,1.0f):0;
 struct timespec now;clock_gettime(CLOCK_MONOTONIC,&now);double deadline=(double)now.tv_sec+(double)now.tv_nsec*1e-9+180.0;
 while(!e&&grid->sections.sections[section].state!=5&&grid->sections.sections[section].state!=6){
  uint32_t raw=ssx3_native_game_scheduler_elapsed_ticks(dynamic_audio->scheduler);int32_t tick;memcpy(&tick,&raw,4);
  e=ssx3_gameplay_world_tick(&f->world,tick,0);
  if(!e){int n=0;if(!ssx3_native_file_pump_actor(f->sound->files,&n))e=n?n:EIO;}
  if(!e){ssx3_process_callbacks_dispatch(f->sound->process->callbacks,0);e=atomic_load(&f->sound->process->callbacks->error);}
  clock_gettime(CLOCK_MONOTONIC,&now);if(!e&&(double)now.tv_sec+(double)now.tv_nsec*1e-9>deadline)e=ETIMEDOUT;
  if(!e){struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);}
 }
 if(!e&&(!grid->world.groups[section==0?0:2].entries||!grid->world.groups[33].entries))e=ENODATA;
 if(!e&&section==0){
  struct ssx3_world_resource_collection *c=grid->world.categories[0];
  if(!c||!c->slots[20]||c->count[20]<2)e=ENODATA;
  for(unsigned i=0;!e&&i<2;i++){
   const struct ssx3_grid_sound_resource *o=c->slots[20][i].object;
   if(!o||!o->ready||o->archive||o->selector!=(i<<8)||o->index!=i||
      f->sound->world_resource_bank[i].category!=sound_category[i]||
      f->sound->world_resource_bank[i].loaded!=sound_loaded[i])e=EIO;
  }
 }
 if(!e)e=relative_probe_program(f,human,priority,banks,27,23,course_index,417800,0,1,2);
 if(!e)e=relative_probe_program(f,human,priority,banks,152,24,course_index,45320,0,1,2);
 if(!e)e=relative_probe_program(f,human,priority,banks,73,25,absent_course,-1,0,1,1);
 if(!e)e=relative_probe_program(f,human,priority,banks,73,25,course_index,UINT32_C(0x8ba08),0,1,1);
 if(!e)e=relative_probe_program(f,human,priority,banks,149,29,course_index,UINT32_C(0),0,1,1);
 if(!e)e=relative_probe_program(f,human,priority,banks,150,30,course_index,UINT32_C(0x100),0,1,1);
 if(!e&&getenv("SSX3_NATIVE_TEST_CAMERA32"))e=camera32_late_program(f,human,banks,27,course_index);
 if(e)fprintf(stderr,"PLAYER_SCRIPT_SECTION failure=%d requested=%u state0=%u state1=%u stream_group=%zu record_kind=%u record_selector=0x%08x remaining=%u stream_error=%d\n",
  e,section,(unsigned)grid->sections.sections[0].state,(unsigned)grid->sections.sections[1].state,
  grid->world.stream_group,(unsigned)grid->world.record_kind,grid->world.record_selector,
  grid->world.records_remaining,grid->world.stream_error);
 /* Source section state2 must finish loading before it can be released. Keep
  * the original error while still giving the actual owner its cleanup path. */
 int cleanup=0;
 clock_gettime(CLOCK_MONOTONIC,&now);deadline=(double)now.tv_sec+(double)now.tv_nsec*1e-9+180.0;
 uint32_t sound_tick=atomic_load(&f->sound->process->callbacks->elapsed_ticks);
 while(requested&&grid->sections.sections[section].state==2&&!cleanup){
  uint32_t raw=ssx3_native_game_scheduler_elapsed_ticks(dynamic_audio->scheduler);int32_t tick;memcpy(&tick,&raw,4);
  cleanup=ssx3_gameplay_world_tick(&f->world,tick,0);
  if(!cleanup){int n=0;if(!ssx3_native_file_pump_actor(f->sound->files,&n))cleanup=n?n:EIO;}
  if(!cleanup){ssx3_process_callbacks_dispatch(f->sound->process->callbacks,0);cleanup=atomic_load(&f->sound->process->callbacks->error);}
  clock_gettime(CLOCK_MONOTONIC,&now);if(!cleanup&&(double)now.tv_sec+(double)now.tv_nsec*1e-9>deadline)cleanup=ETIMEDOUT;
 }
 if(requested&&!cleanup){int accepted=0;cleanup=ssx3_grid_sections_release(&grid->sections,section,&accepted);if(!cleanup&&!accepted)cleanup=EBUSY;}
 while(requested&&!cleanup&&grid->sections.sections[section].state){
  uint32_t raw=ssx3_native_game_scheduler_elapsed_ticks(dynamic_audio->scheduler);int32_t tick;memcpy(&tick,&raw,4);
  uint32_t next=atomic_load(&f->sound->process->callbacks->elapsed_ticks);
  if(next!=sound_tick){sound_tick=next;cleanup=ssx3_native_sound_context_update_initial(f->sound);}
  if(!cleanup)ssx3_native_renderer_frame(f->world.render->renderer,banks);
  int x=cleanup?cleanup:ssx3_gameplay_world_tick(&f->world,tick,0);if(x!=EBUSY)cleanup=x;
  if(!cleanup){int n=0;if(!ssx3_native_file_pump_actor(f->sound->files,&n))cleanup=n?n:EIO;}
  if(!cleanup){ssx3_process_callbacks_dispatch(f->sound->process->callbacks,0);cleanup=atomic_load(&f->sound->process->callbacks->error);}
  clock_gettime(CLOCK_MONOTONIC,&now);if(!cleanup&&(double)now.tv_sec+(double)now.tv_nsec*1e-9>deadline)cleanup=ETIMEDOUT;
  if(!cleanup){struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);}
 }
 if(!e)e=cleanup;
 return e;
}
static int player_fixture_script_relative_frames(struct player_speech_fixture *f,
 struct ssx3_player_human *human,const int *priority,struct ssx3_command_banks *banks)
{
 int e=relative_probe_section(f,human,priority,banks);
 struct ssx3_native_grid_actor *grid=&f->world.parent.grid;
 int course=-1;
 for(int i=0;i<23;i++)if(f->game.process->game_mode.map_catalog.course_id[i]==17){course=i;break;}
 /* GameStart already owns group2/category1; it is retired by the normal World
  * teardown. Do not request the separate section1 scheduler or invent a pin. */
 if(!e&&(course<0||f->track_ids.identifier[17]!=1||!grid->world.groups[2].entries||
          !grid->world.categories[1]))e=ENODATA;
 if(!e)e=relative_probe_category1_objects(f);
 if(!e)e=relative_probe_program(f,human,priority,banks,148,19,course,71681,3,0,0);
 if(!e)e=relative_probe_program(f,human,priority,banks,153,37,course,-1,2,0,0);
 if(!e)e=relative_probe_program(f,human,priority,banks,154,37,course,-1,3,0,1);
 if(!e)e=relative_probe_program(f,human,priority,banks,147,26,course,105473,4,0,0);
 if(!e)e=relative_probe_program(f,human,priority,banks,126,27,course,44801,0,1,0);
 if(!e)e=relative_probe_program(f,human,priority,banks,166,28,course,15361,3,0,0);
 if(!e&&getenv("SSX3_NATIVE_TEST_CAMERA32"))e=camera32_late_program(f,human,banks,148,course);
 if(!e&&getenv("SSX3_NATIVE_TEST_CAMERA32"))e=camera32_late_program(f,human,banks,166,course);
 if(!e&&f->game.sky)puts("PLAYER_SKY_DRAW_PASS actual_course_ASKY_object_camera_position_state_model_GPU_repeated_scope_retirement");
 if(!e)puts("PLAYER_SCRIPT_RELATIVE_FRAMES authored27_73_126_147_148_149_150_152_153_154_166_explicit_camera_scopes_section0_category1_section8_real_objects_ground_view_mesh_retirement_reuse no_full_program");
 return e;
}
