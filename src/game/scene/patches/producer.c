#include "rendering/scene/grid_crowd3d.h"
#include "grid/effects/texture_attachment.h"
#include "scene/patches/producer.h"
#include "scene/patches/model_submit.h"
#include "scene/patches/model_asset.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include "grid/avalanche/owner.h"
#include "grid/objects/object.h"
#include <errno.h>
#include <string.h>
static uint32_t bits(float value){uint32_t b;memcpy(&b,&value,4);return b;}
static float from_bits(uint32_t b){float value;memcpy(&value,&b,4);return value;}
static void transpose(float out[4][4],const float in[16])
{for(unsigned i=0;i<4;i++)for(unsigned j=0;j<4;j++)out[i][j]=in[j*4+i];}
static uint32_t magnitude(uint32_t value)
{uint32_t sign=0u-(value>>31);return (value^sign)-sign;}
static struct ssx3_patch_command *reserve(struct ssx3_renderer *r)
{
 if(!r->patch_pools[0] || !r->patch_cursor ||
    r->patch_cursor>=r->patch_pools[0]+0xe10u)return 0;
 return r->patch_cursor++;
}
static int warp(float matrix[16],const struct ssx3_patch_source_world *world)
{
 if(!world->warp_enabled)return 1;
 if(!world->warp)return 0;
 int32_t i=ssx3_native_original_radial_matrix_index(matrix[12],matrix[13],world->warp->radial_factor);
 if(i<0 || i>=8)return 0;
 float result[16];ssx3_matrix_multiply(result,matrix,world->warp->matrices[i]);
 memcpy(matrix,result,sizeof result);return 1;
}
int ssx3_renderer_produce_patch(struct ssx3_renderer *r,
 struct ssx3_patch_source_world *world,const struct ssx3_patch_source_request *request)
{
 const struct ssx3_patch_source_object *object=request->object;
 const struct ssx3_patch_source_descriptor *descriptor=request->descriptor;
 if(world->disabled)return 1;
 if(object->model&&object->model->asset_owner){
  const struct ssx3_patch_model_asset *owner=object->model->asset_owner;
  if(!ssx3_patch_model_crowd_binding_ready(owner))goto failed;
  if(&owner->model!=object->model||descriptor!=&owner->model.descriptor||
     request->groups!=owner->model.groups||request->group_index>=owner->model.part_capacity||
     !((request->bindings==owner->bindings&&request->binding_count==owner->binding_count&&!request->binding_owner&&!request->crowd_owner)||
       (!request->crowd_owner&&ssx3_grid_texture_attachment_matches(request->binding_owner,object->model,request->bindings,request->binding_count))||
       (!request->binding_owner&&ssx3_grid_crowd3d_bindings_match(request->crowd_owner,object->model,request->bindings,request->binding_count))))goto failed;
 }

 const struct ssx3_patch_source_group *source=request->groups[request->group_index];
 if(!source)return 1;
 if(source==world->special_group) {
  int32_t *divisor=world->special_divisor_owner?world->special_divisor_owner:&world->special_divisor;
  if(!*divisor){ssx3_renderer_native_fail(r);return 0;}
  *divisor=1 / (*divisor);
 }
 float model[16];memcpy(model,request->matrix,sizeof model);
 if((object->transform_flags&1u) && !warp(model,world))goto failed;
 int initially_scoped=(descriptor->flags&8u)!=0;
 if(initially_scoped) {
  if(!ssx3_renderer_state_scope_available(r))goto failed;
  struct ssx3_render_state *state=r->current_draw_state;
  state[1]=state[0];r->current_draw_state=state+1;
 }
 float transformed[16];
 if(request->extra_matrices)ssx3_matrix_multiply(transformed,model,request->extra_matrices[request->group_index]);
 else memcpy(transformed,model,sizeof transformed);
 float scale[16];memcpy(scale,r->owner->world->identity_matrix,sizeof scale);
 scale[0]=ssx3_native_original_mul_f32(object->scale,descriptor->scale[0]);
 scale[5]=ssx3_native_original_mul_f32(object->scale,descriptor->scale[1]);
 scale[10]=ssx3_native_original_mul_f32(object->scale,descriptor->scale[2]);
 ssx3_native_matrix_multiply(transformed,scale);
 float view[16],clip[16];
 ssx3_matrix_multiply(view,r->second_transform,transformed);
 ssx3_matrix_multiply(clip,r->first_transform,view);
 float abs_z=from_bits(bits(view[14])&0x7fffffffu);
 (void)ssx3_float_to_game_int(abs_z);
 float shifted=ssx3_native_original_add_f32(view[14],5000.0f);
 uint32_t sort=(uint32_t)ssx3_float_to_game_int(from_bits(bits(shifted)&0x7fffffffu));
 int lit=(request->flags&1u)!=0 || (object->lighting_subject.flags&0x4000u)!=0;
 int32_t part=0;
 while(part<source->draw.count) {
  struct ssx3_patch_command *command=reserve(r);
  if(!command)goto failed; /* Source leaves an existing scoped state pushed. */
  const struct ssx3_patch_strip *strip=source->draw.strips[part];
  struct ssx3_patch_binding *binding=request->bindings[strip->binding];
  uint32_t material=binding->flags;
  if(world->disable_reflection)material&=~0x600000u;
  uint32_t reflection=material&0x600000u;
  command->vertex_material=lit?(reflection?SSX3_PATCH_LIT_DETAIL:SSX3_PATCH_LIT):
                               (reflection?SSX3_PATCH_COLOR_REFLECTED:SSX3_PATCH_COLOR);
  if(lit) {
   const struct ssx3_quadratic_lighting *light=ssx3_scene_light_pipeline_update(
    world->light_cache,world->light_regions,world->setting_world,world->setting_query,
    &object->lighting_subject,object->model,object->scale,world->frame);
   if(!light)goto failed;
   command->lighting=*light;
   if(object->transform_flags&2u) {
    struct ssx3_patch_tint_source source;const struct ssx3_patch_tint_source *selected=object->tint;
    if(!selected){int error=(!world->avalanche||!object->grid_owner)?ENODATA:ssx3_avalanche_object_tint(world->avalanche,object->grid_owner,&source);
     if(error){if(!r->native_error)r->native_error=error;goto failed;}selected=&source;}
    float tint[4];ssx3_native_patch_tint(selected,world->tint_fallback_argb,world->tint_scale,tint);
    ssx3_native_patch_lighting_tint(&command->lighting,tint);
   }
  }
  struct ssx3_render_state *state=r->current_draw_state;
  uint32_t material_mode=(material>>19)&3u;
  uint32_t mode=((material_mode&1u)<<1)|((material_mode&2u)>>1);
  state->flags=(state->flags&~3u)|mode;
  uint32_t priority;
  if(descriptor->flags&8u) {
   sort=0x7ffffu;state->raster|=0x20000u;
   command->fragment_material=SSX3_PATCH_SPECIAL;
   state->raster=(state->raster&0xffffff9fu)|0x1cu;
   state->raster&=0xffff807fu;priority=2;
  } else {
   /* Source reloads live material flags after the actual lighting operation. */
   material=request->bindings[strip->binding]->flags;
   int blended=(material&0x60000u)!=0;
   if(!blended) {
    enum ssx3_numeric_order blend_order=ssx3_native_original_compare_f32(request->blend,1.0f);
    blended=blend_order==SSX3_NUM_LESS || (((const struct ssx3_patch_strip_source *)strip)->flags&8u)!=0;
   }
   if(!blended) {
    priority=0;
    command->fragment_material=reflection==0x200000u?SSX3_PATCH_DETAIL:
      reflection?SSX3_PATCH_REFLECTION:SSX3_PATCH_SURFACE;
    state->raster=(state->raster&~0x7cu)|4u;
    state->raster&=0xfffe7fffu;
   } else {
    /* The source evaluates the blend comparison again only when bit 0x40000
     * does not short-circuit it. */
    if(material&0x40000u)priority=2;
    else priority=ssx3_native_original_compare_f32(request->blend,1.0f)==SSX3_NUM_LESS?2u:1u;
    sort=magnitude(0x7ffffu-sort);
    command->fragment_material=reflection==0x200000u?SSX3_PATCH_DETAIL_BLEND:
      reflection?SSX3_PATCH_REFLECTION_BLEND:SSX3_PATCH_SURFACE;
    state->raster=(state->raster&0xffffff97u)|0x14u;
    if(priority&2u)state->raster&=0xffff807fu;
    else state->raster=(state->raster&0xffffc07fu)|0x4000u;
    state->raster|=0x18000u;
   }
  }
  if(request->flags&0x4000u) {
   command->vertex_material=SSX3_PATCH_SHADOW;
   command->fragment_material=SSX3_PATCH_SURFACE;
   state->raster&=0xffff807fu;
  }
  command->model_owner=object->model?object->model->asset_owner:NULL;
  command->tile=descriptor->primary_tile;command->secondary_tile=object->secondary_tile;
  command->first_vertex=descriptor->first_vertex;command->part=(uint32_t)part;
  command->group=(struct ssx3_patch_group *)&source->draw;
  command->bindings=request->bindings;command->binding_count=request->binding_count;
  if(request->binding_owner||request->crowd_owner){if(request->binding_count>8)goto failed;
   for(size_t i=0;i<request->binding_count;i++){if(!request->bindings[i])goto failed;
    command->override_values[i]=*request->bindings[i];command->override_pointers[i]=&command->override_values[i];}
   command->bindings=command->override_pointers;}
  /* Each command executes only its selected strip. Capture its material at
   * submission, including ordinary model arrays that may subsequently mutate. */
  command->captured_binding=*request->bindings[strip->binding];
  command->captured_index=strip->binding;command->binding_captured=1;
  command->blend=request->blend;command->variant=lit?-1:object->variant;
  transpose(command->world_rows,transformed);transpose(command->clip_rows,clip);
  if(request->uv_offset) {
   command->uv_offset[0]=request->uv_offset[0];command->uv_offset[1]=request->uv_offset[1];
   command->uv_offset[2]=0;command->uv_offset[3]=0;
  } else memcpy(command->uv_offset,r->owner->world->zero_vector,sizeof command->uv_offset);
  state->texture_id[0]=request->bindings[strip->binding]->texture[0];
  state->sort_mode=(state->sort_mode&0xfcffffffu)|((priority&3u)<<24);
  state->sort_mode=(state->sort_mode&0xff00001fu)|((sort<<5)&0xffffe0u);
  command->object_key=object->grid_owner?object->grid_owner->key:0;
  command->group_index=(uint32_t)request->group_index;
  command->sort_mode=state->sort_mode;
  command->is_sky=r->profile_sky!=0;
  command->warped=(object->transform_flags&1u)!=0&&world->warp_enabled!=0;
  if(!ssx3_renderer_queue_patch(r,&r->owner->commands,command))goto failed;
  state=r->current_draw_state;
  state->sort_mode=(state->sort_mode&0xfcffffffu)|((priority&3u)<<24);
  state->sort_mode&=0xff00001fu;
  /* Original reloads the live group strip after the snapshot/queue call. */
  const struct ssx3_patch_strip_source *live_strip=
   (const struct ssx3_patch_strip_source *)source->draw.strips[part];
  r->glyph_draw_count+=(uint32_t)(int32_t)live_strip->metric_count;
  ++part;
 }
 if(descriptor->flags&8u)--r->current_draw_state;
 return 1;
failed:
 ssx3_renderer_native_fail(r);return 0;
}
