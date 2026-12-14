#include "rendering/scene/grid_crowd3d.h"
#include "grid/objects/dynamic_object_pool.h"
#include "scripts/world/vm.h"
#include "scene/patches/material.h"
#include "grid/world/sections.h"
#include "grid/world/scheduler.h"
/* Invoke the authenticated 1628E0 script native against the already loaded
 * category-8 object. This component probe does not claim authored delivery. */
static int player_crowd3d_probe(struct player_speech_fixture *f,struct ssx3_grid_object *object,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_game_effect_draw_context *draw)
{
 int e=0;const char *stage="inspect model";struct ssx3_world_map_value out={0};struct ssx3_grid_object *clone=NULL;
 size_t frames=0,motion=0;struct ssx3_patch_model_asset *model=object->model;
 for(size_t i=0;i<model->binding_count;i++){struct ssx3_patch_material *m=(void *)model->bindings[i];if(m&&m->tail&&!frames)frames=m->animation_count;}
 for(int32_t i=0;i<model->model.part_count;i++)if(model->model.parts[i].secondary)++motion;
 fprintf(stderr,"PLAYER_CROWD3D model_key=%08x object_handle=%08x object_key=%08x parts=%d bindings=%zu frames=%zu motions=%zu\n",
  model->source_key,object->draw.lighting_subject.handle,object->key,model->model.part_count,model->binding_count,frames,motion);
 struct ssx3_wscript_vm_argument args[2]={0};for(unsigned i=0;i<2;i++){args[i].slot=i;args[i].value.type=1;}
 args[0].value.value.bits=object->draw.lighting_subject.handle;args[1].value.value.bits=0;
 uint32_t flags=object->draw.lighting_subject.flags;
 stage="native80 streamed add";e=ssx3_wscript_invoke_native(&f->world_scripts,80,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 if(!e){stage="streamed frame";e=ssx3_native_gameplay_frame_crowd3d(&f->game);}
 unsigned bank=(unsigned)r->frame_number%2;size_t before=banks->bank[bank].used;
 struct ssx3_patch_command *snapshot=r->patch_cursor;int16_t frame_texture=-1;
 if(!e){stage="occupied joined GameModule draw";e=ssx3_native_gameplay_draw_effect_components(&f->game,draw);}
 if(!e&&banks->bank[bank].used<before+2)e=EIO;
 if(!e&&frames>1){stage="animated binding snapshot";
  /* Earlier buckets may submit other genuine models before CrowdMan3d. */
  while(snapshot!=r->patch_cursor&&(snapshot->model_owner!=model||snapshot->bindings!=snapshot->override_pointers))++snapshot;
  if(snapshot==r->patch_cursor||snapshot->model_owner!=model||snapshot->binding_count!=model->binding_count||
     snapshot->bindings!=snapshot->override_pointers||snapshot->binding_count<2||snapshot->bindings[1]!=&snapshot->override_values[1])e=EIO;
  else {frame_texture=snapshot->bindings[1]->texture[0];if(frame_texture!=0xa5&&frame_texture!=0xa6)e=EIO;}}

 if(!e)stage="queued last-entry remove";args[1].value.value.bits=1;int x=ssx3_wscript_invoke_native(&f->world_scripts,80,args,2,&out);
 ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});if(!e)e=x;
 if(!e&&!object->model->queued_readers)e=EIO;
 if(!e&&frames>1&&snapshot->bindings[1]->texture[0]!=frame_texture)e=EIO;
 if(banks->bank[bank].used>before){ssx3_command_bank_select(banks,bank);ssx3_command_bank_sort(r,banks);
  int submitted=banks->cursor!=NULL;ssx3_command_bank_execute_before(banks,r,64);
  if(!e&&(!submitted||banks->cursor||!r->graphics->packet_count))e=EIO;
  if(ssx3_renderer_has_error(r)||!ssx3_graphics_flush(r->graphics)||!ssx3_command_bank_reset(banks,bank))e=EIO;}
 if(!e&&object->draw.lighting_subject.flags!=((flags&~4u)|2u))e=EIO;
 if(!e){stage="dynamic clone";e=ssx3_grid_dynamic_object_clone(f->game.dynamic_objects,object,&clone);}
 uint32_t handle=clone?clone->draw.lighting_subject.handle:0;
 if(!e){args[0].value.value.bits=handle;args[1].value.value.bits=0;e=ssx3_wscript_invoke_native(&f->world_scripts,80,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 if(!e&&ssx3_grid_dynamic_object_release(f->game.dynamic_objects,&clone,&f->world.spatial)!=EBUSY)e=EIO;
 if(!e){stage="dynamic frame and draw";e=ssx3_native_gameplay_frame_crowd3d(&f->game);}
 before=banks->bank[bank].used;if(!e)e=ssx3_grid_crowd3d_draw(f->game.crowd3d,r,draw->world);
 if(!e&&banks->bank[bank].used<=before)e=EIO;
 if(banks->bank[bank].used>before){ssx3_command_bank_select(banks,bank);ssx3_command_bank_sort(r,banks);
  int submitted=banks->cursor!=NULL;ssx3_command_bank_execute_before(banks,r,64);
  if(!e&&(!submitted||banks->cursor||!r->graphics->packet_count))e=EIO;
  if(ssx3_renderer_has_error(r)||!ssx3_graphics_flush(r->graphics)||!ssx3_command_bank_reset(banks,bank))e=EIO;}
 if(clone){args[1].value.value.bits=1;x=ssx3_wscript_invoke_native(&f->world_scripts,80,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});if(!e)e=x;
  x=ssx3_grid_dynamic_object_release(f->game.dynamic_objects,&clone,&f->world.spatial);if(x){fprintf(stderr,"CROWD3D retained dynamic object=%d\n",x);_Exit(1);}}
 if(!e){e=ssx3_grid_dynamic_object_clone(f->game.dynamic_objects,object,&clone);if(!e&&clone->draw.lighting_subject.handle!=handle)e=EIO;
  if(clone){x=ssx3_grid_dynamic_object_release(f->game.dynamic_objects,&clone,&f->world.spatial);if(!e)e=x;}}
 if(!e){args[0].value.value.bits=object->draw.lighting_subject.handle;args[1].value.value.bits=0;
  e=ssx3_wscript_invoke_native(&f->world_scripts,80,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 if(!e){stage="category retirement";e=ssx3_grid_crowd3d_remove_category(f->game.crowd3d,(uint8_t)object->draw.lighting_subject.handle);}
 before=banks->bank[bank].used;if(!e)e=ssx3_grid_crowd3d_draw(f->game.crowd3d,r,draw->world);
 if(!e&&banks->bank[bank].used!=before)e=EIO;
 if(e)fprintf(stderr,"PLAYER_CROWD3D stage=%s error=%d\n",stage,e);
 else fprintf(stderr,"PLAYER_CROWD3D_PASS native80_joined_frame_draw_queued_retirement_dynamic_category_reuse animated_overrides=%d frame_texture=%d motion_parts=%zu\n",frames>1,frame_texture,motion);
 return e;
}
/* Find a real admitted material animation in already loaded category 8.
 * Do not manufacture a selector or alter a material to make the path pass. */
static struct ssx3_grid_object *player_crowd3d_find_animated(struct player_speech_fixture *f,struct ssx3_grid_object *baseline)
{
 struct ssx3_native_grid_actor *grid=&f->game.world->parent.grid;struct ssx3_grid_world *w=&grid->world;
 struct ssx3_world_resource_collection *collection=w->category_count>8?w->categories[8]:NULL;
 if(!collection||!collection->slots[3]||!grid->sections.sections||!grid->scheduler.descriptor||!grid->scheduler.groups)return NULL;
 struct ssx3_grid_object *best=NULL;int best_motion=0;
 for(size_t i=0;i<collection->count[3];i++){
  struct ssx3_grid_object *o=collection->slots[3][i].object;if(!o||!o->registered||!o->model||(o->actor&&o!=baseline))continue;
  unsigned section=(o->key>>8)&255u;int16_t group=(int16_t)(o->key>>16);
  if(section!=255&&(section>=grid->scheduler.descriptor->section_count||grid->sections.sections[section].state!=6||group<0||
    (size_t)group>=grid->scheduler.descriptor->group_count||grid->scheduler.groups[group].state!=3))continue;
  struct ssx3_patch_model_asset *m=o->model;if(m->binding_count>8||m->model.part_count<=0||!m->model.parts||!m->model.groups)continue;
  size_t frames=0;int invalid=0,has_mesh=0,has_motion=0;
  for(size_t j=0;j<m->binding_count;j++){struct ssx3_patch_material *a=(void *)m->bindings[j];if(!a){invalid=1;break;}
   if(a->tail){if(!a->animation_valid||!a->animation_count){invalid=1;break;}if(!frames)frames=a->animation_count;}}
  if(invalid||frames<=1)continue;
  for(size_t j=0;j<m->binding_count;j++){struct ssx3_patch_material *a=(void *)m->bindings[j];if(a->tail){if(a->animation_count<frames)invalid=1;
    for(size_t k=0;k<frames&&k<a->animation_count;k++){int16_t id=a->animation_frames[k];
     if(id<0||id>=2048||!ssx3_renderer_texture_image(&f->game.world->render->renderer->textures,(unsigned)id))invalid=1;}}}
  for(int32_t j=0;j<m->model.part_count;j++){if(m->model.parts[j].secondary)has_motion=1;
   if(m->model.groups[j]&&m->model.groups[j]->draw.count>0)has_mesh=1;}
  if(invalid||!has_mesh)continue;if(o==baseline)return o;
  if(!best||has_motion>best_motion){best=o;best_motion=has_motion;}
 }
 return best;
}
