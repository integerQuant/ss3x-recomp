/* Join immediately after the active-section class15 draw and close, while the
 * real view, section 8/group 25, actor registry and resource owners are live.
 * Native71 arguments are explicit component inputs, not authored delivery. */
static int player_fade_positive_probe(struct player_speech_fixture *f,struct ssx3_grid_object *object,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 struct ssx3_gameplay_world *gw=&f->world;
 struct ssx3_native_grid_actor *grid=&gw->parent.grid;
 struct ssx3_grid_actor_process *actors=&f->game.actor_registry->actors;
 const char *stage="real owners and view";int e=0;
 unsigned section=(object->key>>8)&255u;int16_t group=(int16_t)(object->key>>16);
 float projection[16];memcpy(projection,r->first_transform,sizeof projection);
 ssx3_native_matrix_multiply(projection,r->camera_matrix);
 if(!object->registered||object->actor||!object->model||section!=8||group!=25||
    grid->sections.sections[section].state!=6||grid->scheduler.groups[group].state!=3||
    ssx3_native_box_visibility(object->box.minimum,object->box.maximum,projection)==1)return ENODATA;
 uint32_t count=actors->class_count[22];
 struct ssx3_patch_source_world patch={.light_cache=&gw->light_cache,.light_regions=&gw->light_regions,
  .setting_world=gw->light_settings,.setting_query=&gw->light_query,.frame=r->frame_number};
 struct ssx3_wscript_vm_argument args[3]={0};struct ssx3_world_map_value out={0};
 args[0].slot=0;args[0].value.type=1;args[0].value.value.bits=object->draw.lighting_subject.handle;
 args[1].slot=1;args[1].value.type=1;args[1].value.value.bits=1; /* natural mode 1 */
 args[2].slot=2;args[2].value.type=2;float duration=0.2f;memcpy(&args[2].value.value.bits,&duration,4);
 for(unsigned cycle=0;cycle<2&&!e;cycle++){
  stage="native71 and bucket admission";
  e=ssx3_wscript_invoke_native(&f->world_scripts,71,args,3,&out);
  ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&(!object->actor||object->actor->source_class!=22||actors->class_count[22]!=count+1))e=EIO;
  if(!e)e=ssx3_grid_actor_process_flush(actors,1);
  if(!e){stage="real positive frame";e=ssx3_grid_actor_process_update(actors,1,&grid->world,&gw->spatial,NULL,gw->render,0.0f);}
  struct ssx3_grid_disabled_actor *fade=object->actor&&object->actor->source_class==22?object->actor->disabled:NULL;
  if(!e&&(!fade||!isfinite(fade->fade_alpha)||fade->fade_alpha<=0.0f||fade->fade_alpha>=1.0f))e=EIO;
  unsigned bank=(unsigned)r->frame_number%2;size_t before=banks->bank[bank].used;
  struct ssx3_patch_command *first=r->patch_cursor;
  if(!e){stage="real actor bucket draw";e=ssx3_grid_actor_process_draw(actors,1,r,&patch);}
  if(!e&&(r->patch_cursor==first||banks->bank[bank].used<=before||first->model_owner!=object->model||first->blend!=fade->fade_alpha||!object->model->queued_readers))e=EIO;
  if(banks->bank[bank].used>before){stage="actual GPU command retirement";
   ssx3_command_bank_select(banks,bank);ssx3_command_bank_sort(r,banks);
   int submitted=banks->cursor!=NULL;ssx3_command_bank_execute_before(banks,r,64);
   if(!e&&(!submitted||banks->cursor||!r->graphics->packet_count))e=EIO;
   if(ssx3_renderer_has_error(r)||!ssx3_graphics_flush(r->graphics)||!ssx3_command_bank_reset(banks,bank)){
    fprintf(stderr,"PLAYER_FADE_POSITIVE retained GPU owner\n");_Exit(1);
   }
  }
  if(!e&&object->model->queued_readers)e=EIO;
  stage="natural terminal";
  for(unsigned frame=0;!e&&object->actor&&frame<128;frame++)
   e=ssx3_grid_actor_process_update(actors,1,&grid->world,&gw->spatial,NULL,gw->render,0.0f);
  if(!e&&(object->actor||actors->class_count[22]!=count))e=EIO;
 }
 if(object->actor&&object->actor->source_class==22){
  struct ssx3_grid_disabled_actor *fade=object->actor->disabled;int x=ssx3_grid_disabled_actor_close(&fade);
  if(x){fprintf(stderr,"PLAYER_FADE_POSITIVE retained actor=%d\n",x);_Exit(1);}if(!e)e=EIO;
 }
 if(e)fprintf(stderr,"PLAYER_FADE_POSITIVE stage=%s error=%d\n",stage,e);
 else fprintf(stderr,"PLAYER_FADE_POSITIVE real_section8_group25_view_native71_frame_gpu_terminal_reuse=1\n");
 return e;
}
