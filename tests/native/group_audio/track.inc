/* Select an unmodified authored record for the Player component, not a World
 * loader substitute. All I/O still goes through the live native file service.
 * Decode the actual group offset and both CBXS and final CEND payloads. */
static int player_fixture_track(struct ssx3_native_file_channel *files,struct ssx3_ai_paths *track,
 const struct ssx3_player_process *process,unsigned char **original,size_t *original_size,
 struct ssx3_gameplay_world *world,struct ssx3_native_file_provider **retained_provider,
 struct ssx3_game_services_owner *services,const struct ssx3_frontend_map_catalog *catalog,
 struct ssx3_player_track_identifiers *ids,struct ssx3_native_script_runtime *scripts)
{
 struct ssx3_native_file_provider *provider=NULL;struct ssx3_native_file *file=NULL;
 struct ssx3_ui_file descriptor_file={0};struct ssx3_grid_descriptor descriptor={0};
  unsigned char *encoded=NULL,*expanded=NULL;size_t used=0;int error=0;
 struct ssx3_grid_world_load load={0};
 struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
   .input.mount={"data/worlds/bam.big",""}};
 error=group_file_job(files,&q);provider=q.result.provider;if(error)goto done;
  if(!ssx3_ui_raw_file_load(&descriptor_file,files,"data/worlds/bam.xdb",100)){
  error=descriptor_file.result.native_error?descriptor_file.result.native_error:EIO;goto done;}
 if(!ssx3_grid_descriptor_decode(&descriptor,descriptor_file.bytes,descriptor_file.size)||descriptor.group_count<4){error=EINVAL;goto done;}
 int32_t start=descriptor.groups[2].offset,end=descriptor.groups[3].offset;
 if(start<0||end<=start){error=EINVAL;goto done;}size_t bytes=(size_t)(end-start);
 encoded=malloc(bytes);
 if(!encoded){error=ENOMEM;goto done;}
 q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_OPEN,.priority=100,
   .input.open={"data/worlds/bam.xsb"}};
 error=group_file_job(files,&q);file=q.result.file;if(error)goto done;
 q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_READ,.priority=100,
  .input.read={file,start,encoded,bytes}};
 error=group_file_job(files,&q);if(error)goto done;if(q.result.transferred!=bytes){error=EIO;goto done;}
 size_t at=0;int ended=0;
 while(at<bytes){
  if(bytes-at<8){error=EINVAL;goto done;}uint32_t size;memcpy(&size,encoded+at+4,4);
  if(size<8||size>bytes-at||(memcmp(encoded+at,"CBXS",4)&&memcmp(encoded+at,"CEND",4))){error=EINVAL;goto done;}
  size_t allocation=0,written=0;
  if(ssx3_scene_refpack_allocation(encoded+at+8,size-8,&allocation)!=SSX3_SCENE_EXPAND_OK||
     allocation>0x14000||allocation>SIZE_MAX-used){error=EINVAL;goto done;}
  unsigned char *next=realloc(expanded,used+allocation);if(!next){error=ENOMEM;goto done;}expanded=next;
  if(ssx3_scene_refpack_decode(encoded+at+8,size-8,expanded+used,allocation,&written)!=SSX3_SCENE_EXPAND_OK||written!=allocation){error=EINVAL;goto done;}
  used+=written;ended=!memcmp(encoded+at,"CEND",4);at+=size;if(ended)break;
 }
 if(!ended){error=EINVAL;goto done;}
 /* Publish only this explicit collision-component input, not a complete BAM
  * group. Every original patch flag and coefficient is preserved. */
 error=ssx3_gameplay_world_load(world,NULL,0,"data/worlds/bam",1000);if(error)goto done;
 struct ssx3_grid_world *grid=&world->parent.grid.world;
 const char *names[50];for(unsigned i=0;i<50;i++)names[i]=catalog->track_section[i];
 error=ssx3_player_track_identifiers_construct(ids,services,&descriptor,names);if(error)goto done;
 if(!ssx3_grid_world_bind_script_markers(grid,&scripts->markers,ids)){error=EBUSY;goto done;}
 if(!ssx3_grid_world_open_category(grid,1,descriptor.sections[1].resource_counts)||
    !ssx3_grid_world_open_group(grid,2,descriptor.groups[2].records)){error=ENOMEM;goto done;}
 at=0;error=ENODATA;int paths_loaded=0,marker_loaded=0;
 int need_setting=getenv("SSX3_NATIVE_TEST_SOUND28_SUMMARY")!=NULL,setting_loaded=0;
 for(unsigned i=0;i<descriptor.groups[2].records;i++){
  if(at>used||used-at<8){error=EINVAL;break;}uint32_t header,selector;
  memcpy(&header,expanded+at,4);memcpy(&selector,expanded+at+4,4);size_t size=header>>8;
  if(size>used-at-8){error=EINVAL;break;}
  if(!paths_loaded&&(uint8_t)header==1&&!ssx3_grid_world_load(grid,&load,2,1,selector,expanded+at+8,size,0)){error=EIO;break;}
  if((uint8_t)header==14&&selector==1&&!paths_loaded){
   unsigned char *copy=malloc(size),*saved=malloc(size);if(!copy||!saved){free(copy);free(saved);error=ENOMEM;break;}
   memcpy(copy,expanded+at+8,size);memcpy(saved,copy,size);
   error=ssx3_ai_paths_replace(track,NULL,process,&copy,size);free(copy);
   if(error){free(saved);break;}*original=saved;*original_size=size;paths_loaded=1;error=ENODATA;
  }
  if(need_setting&&i==1204){
   if((uint8_t)header!=15||selector!=1||size!=4356){error=EINVAL;break;}
   if(!ssx3_grid_world_load(grid,&load,2,15,selector,expanded+at+8,size,0)){error=EIO;break;}
   setting_loaded=1;
  }
  if(i==1212){
   if((uint8_t)header!=18||selector!=1||size!=72){error=EINVAL;break;}
   if(!ssx3_grid_world_load(grid,&load,2,18,selector,expanded+at+8,size,0)){
    error=load.marker.native_error?load.marker.native_error:EIO;break;
   }
   marker_loaded=1;
  }
  if(paths_loaded&&marker_loaded&&(!need_setting||setting_loaded)){error=0;break;}
  at+=8+size;
 }


 if(!error&&need_setting){
  if(descriptor.section_count<=12||descriptor.group_count<=48||
     !ssx3_grid_world_open_category(grid,12,descriptor.sections[12].resource_counts)||
     !ssx3_grid_world_open_group(grid,47,descriptor.groups[47].records)){error=EIO;goto done;}
  start=descriptor.groups[47].offset;end=descriptor.groups[48].offset;
  if(start<0||end<=start){error=EINVAL;goto done;}
  bytes=(size_t)(end-start);
  unsigned char *next_encoded=realloc(encoded,bytes);if(!next_encoded){error=ENOMEM;goto done;}
  encoded=next_encoded;
  q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_READ,.priority=100,
   .input.read={file,start,encoded,bytes}};
  error=group_file_job(files,&q);if(error)goto done;if(q.result.transferred!=bytes){error=EIO;goto done;}
  free(expanded);expanded=NULL;used=0;at=0;ended=0;
  while(at<bytes){
   if(bytes-at<8){error=EINVAL;goto done;}uint32_t size;memcpy(&size,encoded+at+4,4);
   if(size<8||size>bytes-at||(memcmp(encoded+at,"CBXS",4)&&memcmp(encoded+at,"CEND",4))){error=EINVAL;goto done;}
   size_t allocation=0,written=0;
   if(ssx3_scene_refpack_allocation(encoded+at+8,size-8,&allocation)!=SSX3_SCENE_EXPAND_OK||
      allocation>0x14000||allocation>SIZE_MAX-used){error=EINVAL;goto done;}
   unsigned char *next=realloc(expanded,used+allocation);if(!next){error=ENOMEM;goto done;}expanded=next;
   if(ssx3_scene_refpack_decode(encoded+at+8,size-8,expanded+used,allocation,&written)!=SSX3_SCENE_EXPAND_OK||written!=allocation){error=EINVAL;goto done;}
   used+=written;ended=!memcmp(encoded+at,"CEND",4);at+=size;if(ended)break;
  }
  if(!ended){error=EINVAL;goto done;}
  at=0;error=ENODATA;
  for(unsigned i=0;i<descriptor.groups[47].records;i++){
   if(at>used||used-at<8){error=EINVAL;break;}uint32_t header,selector;
   memcpy(&header,expanded+at,4);memcpy(&selector,expanded+at+4,4);size_t size=header>>8;
   if(size>used-at-8){error=EINVAL;break;}
   if(i==1028){
    if((uint8_t)header!=15||selector!=12||size!=8576){error=EINVAL;break;}
    if(!ssx3_grid_world_load(grid,&load,47,15,selector,expanded+at+8,size,0)){error=EIO;break;}
    error=0;break;
   }
   at+=8+size;
  }
 }

 done:
 if(world->parent.grid.world.world&&!ssx3_grid_world_load_close(&world->parent.grid.world,&load))abort();
 free(encoded);free(expanded);ssx3_grid_descriptor_close(&descriptor);
 if(file){q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_CLOSE,.priority=100,.input.close={file}};
  if(group_file_job(files,&q)){fputs("Player track retained file\n",stderr);abort();}}
 if(!ssx3_ui_file_close(&descriptor_file,files,100)){fputs("Player track retained descriptor\n",stderr);abort();}
 if(!error||world->parent.grid.world.world){*retained_provider=provider;provider=NULL;}
  if(provider){q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={provider}};
  if(group_file_job(files,&q)){fputs("Player track retained provider\n",stderr);abort();}}
 return error;
}
