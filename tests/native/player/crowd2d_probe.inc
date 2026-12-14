#include "rendering/scene/grid_crowd2d.h"
#include "grid/objects/object_quad.h"
#include "grid/objects/dynamic_object_pool.h"
#include "scripts/world/vm.h"
#include "grid/effects/texture_attachment.h"
/* Component qualification supplies explicit Source-counter values; it does not
 * write the process counter or claim that the outer loop has run. */
static int player_crowd2d_probe(struct player_speech_fixture *f,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,const struct ssx3_game_effect_draw_context *draw)
{
 struct ssx3_world_resource_collection *collection=f->world.parent.grid.world.categories[8];
 struct ssx3_grid_object *object=NULL,*clone=NULL;struct ssx3_grid_object_quad quad;
 if(!collection||!collection->slots[3])return ENODATA;
 for(size_t i=0;i<collection->count[3];i++){
  struct ssx3_grid_object *o=collection->slots[3][i].object;
  if(o&&o->registered&&o->model&&!ssx3_grid_object_read_quad(o,0,&quad)){object=o;break;}
 }
 if(!object)return ENODATA;
 struct ssx3_wscript_vm_argument args[2]={0};struct ssx3_world_map_value out={0};
 for(unsigned i=0;i<2;i++){args[i].slot=i;args[i].value.type=1;}
 args[0].value.value.bits=object->draw.lighting_subject.handle;args[1].value.value.bits=1;
 int e=ssx3_wscript_invoke_native(&f->world_scripts,88,args,2,&out);
 ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});if(e)return e;
 args[1].value.value.bits=2;e=ssx3_wscript_invoke_native(&f->world_scripts,88,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 int32_t tick=f->game.crowd2d->animation.previous_tick;int emitted=0;
 for(unsigned i=0;!e&&i<151;i++){
  tick=(int32_t)((uint32_t)tick+1u);e=ssx3_grid_crowd2d_frame_at(f->game.crowd2d,tick);
  for(unsigned j=0;j<40;j++)if(f->game.crowd2d->particles[j].life>0)emitted=1;
  if(emitted)break;
 }
 if(!e&&!emitted)e=ENODATA;
 unsigned bank=(unsigned)r->frame_number%2;size_t before=banks->bank[bank].used;
 int32_t first_texture=-1,second_texture=-1;struct ssx3_glyph_command *glyph=r->glyph_cursor;
 if(!e)e=ssx3_crowd2d_animation_texture(&f->game.crowd2d->animation,&first_texture);
 if(!e)e=ssx3_native_gameplay_draw_effect_components(&f->game,draw);
 if(!e&&(banks->bank[bank].used<=before||r->glyph_cursor==glyph))e=EIO;
 for(unsigned i=0;!e&&i<600;i++){
  tick=(int32_t)((uint32_t)tick+1u);e=ssx3_grid_crowd2d_frame_at(f->game.crowd2d,tick);
  int active=0;for(unsigned j=0;j<40;j++)if(f->game.crowd2d->particles[j].life>0)active=1;
  if(active){ssx3_crowd2d_animation_texture(&f->game.crowd2d->animation,&second_texture);
   if(second_texture!=first_texture){glyph=r->glyph_cursor;e=ssx3_native_gameplay_draw_effect_components(&f->game,draw);
    if(!e&&r->glyph_cursor==glyph)e=EIO;break;}}
 }
 if(!e&&(second_texture<0||second_texture==first_texture))e=EIO;
 args[1].value.value.bits=3;
 if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,88,args,2,&out);
 ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 if(!e){int close_result=ssx3_grid_crowd2d_close(f->game.crowd2d,*f->live_priority);
  if(close_result!=EBUSY){fprintf(stderr,"PLAYER_CROWD2D_STOP pending particle close=%d bank=%u used=%zu before=%zu textures=%d_%d\n",close_result,bank,banks->bank[bank].used,before,first_texture,second_texture);e=EIO;}}
 if(banks->bank[bank].used>before){ssx3_command_bank_select(banks,bank);ssx3_command_bank_sort(r,banks);
  int submitted=banks->cursor!=NULL;ssx3_command_bank_execute_before(banks,r,64);
  if(!e&&(!submitted||banks->cursor||!r->graphics->packet_count))e=EIO;
  if(ssx3_renderer_has_error(r)||!ssx3_graphics_flush(r->graphics)||!ssx3_command_bank_reset(banks,bank))e=EIO;}
 /* The separate rotated producer uses the same glyph consumer but reserves
  * its own command. Its real crowd image must also survive until execution. */
 if(!e){const float center[4]={0,0,1,1},extent[2]={1,1},uv0[2]={0,0},uv1[2]={1,1},color[4]={1,1,1,1};
  struct ssx3_rotated_quad_input q={.center=center,.extent=extent,.uv0=uv0,.uv1=uv1,.color=color,.angle=0.5f,.count=1};
  struct ssx3_render_state saved=*r->current_draw_state;size_t used=banks->bank[bank].used;
  r->current_draw_state->texture_id[0]=(int16_t)second_texture;
  ssx3_native_produce_rotated_quads(r,banks,&q);*r->current_draw_state=saved;
  if(ssx3_renderer_has_error(r)||banks->bank[bank].used<=used)e=EIO;
  if(!e){int result=ssx3_grid_crowd2d_close(f->game.crowd2d,*f->live_priority);
   if(result!=EBUSY){fprintf(stderr,"PLAYER_CROWD2D_STOP pending rotated close=%d texture=%d\n",result,second_texture);e=EIO;}}
  if(banks->bank[bank].used>used){ssx3_command_bank_select(banks,bank);ssx3_command_bank_sort(r,banks);
   int submitted=banks->cursor!=NULL;ssx3_command_bank_execute_before(banks,r,64);
   if(!submitted||banks->cursor||ssx3_renderer_has_error(r)||!ssx3_graphics_flush(r->graphics)||!ssx3_command_bank_reset(banks,bank))e=EIO;}
 }
 for(unsigned i=0;!e&&i<3;i++){tick=(int32_t)((uint32_t)tick+1u);e=ssx3_grid_crowd2d_frame_at(f->game.crowd2d,tick);}
 for(unsigned i=0;!e&&i<40;i++)if(f->game.crowd2d->particles[i].life>0)e=EIO;
 if(!e)e=ssx3_grid_dynamic_object_clone(f->game.dynamic_objects,object,&clone);
 uint32_t handle=clone?clone->draw.lighting_subject.handle:0;
 if(!e){args[0].value.value.bits=handle;args[1].value.value.bits=2;e=ssx3_wscript_invoke_native(&f->world_scripts,88,args,2,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 if(!e&&ssx3_grid_dynamic_object_release(f->game.dynamic_objects,&clone,&f->world.spatial)!=EBUSY)e=EIO;
 if(clone){int x=ssx3_grid_crowd2d_remove_category(f->game.crowd2d,(uint8_t)handle);if(!e)e=x;
  x=ssx3_grid_dynamic_object_release(f->game.dynamic_objects,&clone,&f->world.spatial);if(!e)e=x;}
 if(!e){e=ssx3_grid_dynamic_object_clone(f->game.dynamic_objects,object,&clone);if(!e&&clone->draw.lighting_subject.handle!=handle)e=EIO;
  if(clone){int x=ssx3_grid_dynamic_object_release(f->game.dynamic_objects,&clone,&f->world.spatial);if(!e)e=x;}}
 if(!e)fprintf(stderr,"PLAYER_CROWD2D_PASS native88_real_quad_xsh_animated_two_frames_rng_ring_queued_gpu_dynamic_reuse\n");
 return e;
}

/* One command consumes one actual strip. Inspect that command's owned material,
 * rather than a live model slot that Source can replace after submission. */
static struct ssx3_patch_command *player_crowd2d_patch(struct ssx3_patch_command *first,
 struct ssx3_patch_command *end,struct ssx3_patch_model_asset *model,
 const struct ssx3_patch_source_group *group,unsigned strip)
{
 for(;first!=end;++first)if(first->model_owner==model&&first->group==&group->draw&&first->part==strip)return first;
 return NULL;
}
static int player_crowd2d_material_probe(struct player_speech_fixture *f,
 struct ssx3_grid_object *object,struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_game_effect_draw_context *draw)
{
 const char *stage="actual model and strip";int e=0,crowd_added=0;
 struct ssx3_grid_object *clone=NULL;struct ssx3_grid_texture_attachment *attachment=NULL;
 struct ssx3_patch_model_asset *model=object?object->model:NULL;
 if(!model||model->model.part_count<=0||!model->model.groups)return ENODATA;
 int32_t part=-1,strip=0;const struct ssx3_patch_source_group *group=NULL;
 for(int32_t i=0;i<model->model.part_count;i++)if(model->model.groups[i]&&model->model.groups[i]->draw.count>0){part=i;group=model->model.groups[i];break;}
 if(!group||!group->draw.strips||!group->draw.strips[strip])return ENODATA;
 int32_t index=group->draw.strips[strip]->binding;
 if(index<0||(size_t)index>=model->binding_count||!model->bindings[index])return ENODATA;
 struct ssx3_patch_binding *original=model->bindings[index],before_value=*original;
 struct ssx3_patch_binding *material=&r->owner->crowd2d_material.binding;
 if(original==material)return EIO;
 unsigned bank=(unsigned)r->frame_number%2;size_t used=banks->bank[bank].used;
 struct ssx3_patch_command *start=r->patch_cursor,*old=NULL,*frame_a=NULL,*frame_b=NULL;
 struct ssx3_wscript_vm_argument args[4]={0};struct ssx3_world_map_value out={0};
 for(unsigned i=0;i<4;i++){args[i].slot=i;args[i].value.type=1;}
 args[1].value.value.bits=0;args[2].value.value.bits=(uint32_t)part;args[3].value.value.bits=(uint32_t)strip;
 stage="ordinary draw before shared mutation";
 if(!ssx3_grid_object_draw(object,r,draw->world,NULL,0,NULL,0,NULL))e=EIO;
 if(!e){old=player_crowd2d_patch(start,r->patch_cursor,model,group,(unsigned)strip);
  if(!old||!old->binding_captured||old->captured_index!=index||memcmp(&old->captured_binding,&before_value,sizeof before_value))e=EIO;}
 if(!e){stage="real dynamic alias";e=ssx3_grid_dynamic_object_clone(f->game.dynamic_objects,object,&clone);}
 if(!e&&(!clone||clone==object||clone->model!=model))e=EIO;
 uint32_t handle=clone?clone->draw.lighting_subject.handle:0;args[0].value.value.bits=handle;
 if(!e){stage="Source upper-bound no-ops";
  args[2].value.value.bits=(uint32_t)model->model.part_count;
  e=ssx3_wscript_invoke_native(&f->world_scripts,88,args,4,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&model->bindings[index]!=original)e=EIO;
  args[2].value.value.bits=(uint32_t)part;args[3].value.value.bits=(uint32_t)group->draw.count;
  if(!e)e=ssx3_wscript_invoke_native(&f->world_scripts,88,args,4,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e&&model->bindings[index]!=original)e=EIO;args[3].value.value.bits=(uint32_t)strip;
 }
 if(!e){stage="native88 operation0 shared model slot";
  e=ssx3_wscript_invoke_native(&f->world_scripts,88,args,4,&out);ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 int16_t texture_a=material->texture[0],texture_b=-1;
 if(!e&&(object->model->bindings[index]!=material||clone->model->bindings[index]!=material||material->texture[1]!=-1||
    material->flags!=0x20000u||r->owner->crowd2d_material.word4!=UINT32_MAX||r->owner->crowd2d_material.tail||
    memcmp(&old->captured_binding,&before_value,sizeof before_value)))e=EIO;
 if(!e){stage="ordinary shared-material frame A";start=r->patch_cursor;
  /* 1D6790 allocates the clone before any controller spatial publication.
   * The registered World object consumes their shared model here; the
   * attachment and CrowdMan3d callers below admit the actual clone directly. */
  if(!ssx3_grid_object_draw(object,r,draw->world,NULL,0,NULL,0,NULL))e=EIO;
  frame_a=player_crowd2d_patch(start,r->patch_cursor,model,group,(unsigned)strip);
  if(!e&&(!frame_a||!frame_a->binding_captured||frame_a->captured_binding.texture[0]!=texture_a))e=EIO;
 }
 int32_t tick=f->game.crowd2d->animation.previous_tick;
 for(unsigned i=0;!e&&i<3;i++){tick=(int32_t)((uint32_t)tick+1u);e=ssx3_grid_crowd2d_frame_at(f->game.crowd2d,tick);}
 texture_b=material->texture[0];
 if(!e&&(texture_a==texture_b||texture_a<0||texture_b<0||frame_a->captured_binding.texture[0]!=texture_a||
    memcmp(&old->captured_binding,&before_value,sizeof before_value)))e=EIO;
 if(!e){stage="ordinary shared-material frame B";start=r->patch_cursor;
  if(!ssx3_grid_object_draw(object,r,draw->world,NULL,0,NULL,0,NULL))e=EIO;
  frame_b=player_crowd2d_patch(start,r->patch_cursor,model,group,(unsigned)strip);
  if(!e&&(!frame_b||!frame_b->binding_captured||frame_b->captured_binding.texture[0]!=texture_b))e=EIO;
 }
 if(!e){stage="real texture attachment borrows full shared material";
  const struct ssx3_grid_texture_parameters parameters={.mode=0,.rate=0};
  e=ssx3_grid_texture_attachment_open(&attachment,clone,f->game.process,f->world.render,&parameters);
  size_t count=0;struct ssx3_patch_binding **bindings=e?NULL:ssx3_grid_texture_attachment_bindings(attachment,&count);
  if(!e&&(!bindings||count!=model->binding_count||bindings[index]!=material))e=EIO;
  if(!e){struct ssx3_patch_model_request request={.object=&clone->draw,.bindings=bindings,.binding_count=count,
    .binding_owner=attachment,.transform=clone->draw.lighting_subject.transform,.blend=1.0f};
   if(!ssx3_renderer_submit_patch_model(r,draw->world,&request))e=EIO;}
 }
 ssx3_grid_texture_attachment_close(&attachment);
 if(!e){stage="CrowdMan3d consumes full shared material";e=ssx3_grid_crowd3d_change(f->game.crowd3d,clone,0);if(!e)crowd_added=1;}
 if(!e)e=ssx3_native_gameplay_frame_crowd3d(&f->game);
 if(!e)e=ssx3_grid_crowd3d_draw(f->game.crowd3d,r,draw->world);
 if(crowd_added){int x=ssx3_grid_crowd3d_change(f->game.crowd3d,clone,1);if(!e)e=x;}
 if(!e){stage="queued shared material keeps image and model loans";
  if(!model->queued_readers||ssx3_renderer_texture_remove(r,(unsigned)texture_a)||
     ssx3_renderer_texture_remove(r,(unsigned)texture_b)||
     ssx3_grid_crowd2d_close(f->game.crowd2d,*f->live_priority)!=EBUSY)e=EIO;
 }
 /* The actual clone can retire before deferred commands consume its copied
  * pose/material. Those commands hold the model and sampled images themselves. */
 if(clone){int x=ssx3_grid_dynamic_object_release(f->game.dynamic_objects,&clone,&f->world.spatial);if(!e)e=x;}
 if(banks->bank[bank].used>used){ssx3_command_bank_select(banks,bank);ssx3_command_bank_sort(r,banks);
  if(!e)stage="queued shared-material GPU execution";
  int submitted=banks->cursor!=NULL;ssx3_command_bank_execute_before(banks,r,64);
  if(!e&&(!submitted||banks->cursor||!r->graphics->packet_count))e=EIO;
  if(ssx3_renderer_has_error(r)||!ssx3_graphics_flush(r->graphics)||!ssx3_command_bank_reset(banks,bank))e=EIO;
 }
 if(!e){stage="dynamic alias slot reuse";e=ssx3_grid_dynamic_object_clone(f->game.dynamic_objects,object,&clone);
  if(!e&&(clone->draw.lighting_subject.handle!=handle||clone->model->bindings[index]!=material))e=EIO;
  if(clone){int x=ssx3_grid_dynamic_object_release(f->game.dynamic_objects,&clone,&f->world.spatial);if(!e)e=x;}}
 if(e)fprintf(stderr,"PLAYER_CROWD2D_MATERIAL_STOP stage=%s error=%d\n",stage,e);
 else fprintf(stderr,"PLAYER_CROWD2D_MATERIAL_PASS native88_shared_model_alias ordinary_and_attachment_and_crowd3d_snapshots real_two_frame_GPU image_model_loans_dynamic_retire_reuse textures=%d_%d\n",texture_a,texture_b);
 return e;
}
