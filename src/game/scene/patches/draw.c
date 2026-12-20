#include "scene/patches/geometry.h"
#include "scene/patches/model_asset.h"
#include "rendering/textures/texture_table.h"
#include "scene/spatial/patch.h"
#include "scene/patches/shader.h"
#include "rendering/startup/graphics_owner.h"
#include "platform/common/frame_profile.h"
#include <string.h>

static unsigned profile_strip(struct ssx3_renderer *r,const struct ssx3_patch_command *c,
 const struct ssx3_vk_runtime_draw_request *q,int outside)
{
 static _Thread_local unsigned sequence;
 static _Thread_local int enabled=-1;
 if(enabled<0){
  int saved=errno;const char *mode=getenv("SSX3_PROFILE_SCENERY");
  enabled=mode&&!strcmp(mode,"1");errno=saved;
 }
 if(!enabled||r->frame_sequence%61||!c->binding_captured)return 0;
 if(!++sequence)++sequence;
 int slot=c->captured_binding.texture[0];
 if(slot>2048)slot=0;
 const struct ssx3_game_texture *texture=slot>=0&&slot<2048?r->textures.entry[slot]:NULL;
 ssx3_frame_profile_write("NATIVE_SCENERY_SOURCE id=%u cycle=%u object=%08x model=%08x group=%u part=%u first=%u binding=%d material=%08x texture=%d width=%u height=%u sort=%08x outside=%d origin=%.9g,%.9g,%.9g\n",
  sequence,r->frame_sequence,c->object_key,c->model_owner?c->model_owner->source_key:0,
  c->group_index,c->part,c->first_vertex,c->captured_index,c->captured_binding.flags,slot,
  texture?texture->width:0,texture?texture->height:0,c->sort_mode,outside,
  c->world_rows[0][3],c->world_rows[1][3],c->world_rows[2][3]);
 if(q->fragment_kind!=SSX3_VK_FRAGMENT_PATCH_SPECIAL)return sequence;
 for(unsigned i=0;i<4;i++){
  const float *row=q->patch_uniforms->clip_rows[i];
  ssx3_frame_profile_write("NATIVE_SCENERY_CLIP id=%u row=%u values=%.9g,%.9g,%.9g,%.9g scale=%.9g bias=%.9g\n",
   sequence,i,row[0],row[1],row[2],row[3],q->shader_viewport->scale[i],q->shader_viewport->bias[i]);
 }
 const struct ssx3_vk_patch_vertex *vertices=q->vertices;
 for(unsigned i=0;i<q->index_count&&i<1024;i++){
  unsigned j=q->indices[i];if(j>=q->vertex_count)break;
  const struct ssx3_vk_patch_vertex *v=vertices+j;
  ssx3_frame_profile_write("NATIVE_SCENERY_VERTEX id=%u i=%u vertex=%u xyz=%.9g,%.9g,%.9g uv=%.9g,%.9g alpha=%.9g\n",
   sequence,i,j,v->position[0],v->position[1],v->position[2],v->uv[0],v->uv[1],v->color[3]);
 }
 return sequence;
}

/* Source 1CC140 issues a real indexed strip for each selected scene part.
 * Lighting comes from the last actual mesh/terrain upload. An unestablished
 * initial upload remains unsupported. */
int ssx3_renderer_submit_patch(struct ssx3_renderer *r,
 const struct ssx3_patch_command *command,const struct ssx3_patch_strip *strip,
 const struct ssx3_quadratic_lighting *head_lighting,const float blend[4],
 const struct ssx3_patch_stream_selection *selected,int prepass)
{
 if(!r || !r->graphics || !command || !blend)return 0;
 /* The common material uses the actual stage bindings, including the
  * disabled base and any active detail stage during the prepass. */
 struct ssx3_vk_runtime_draw_request q={0};
 struct ssx3_vk_patch_uniforms u={0};
 struct ssx3_vk_shader_viewport viewport;
 struct ssx3_native_patch_geometry geometry={0};
 struct ssx3_graphics_material_inputs inputs={0};
 switch(command->vertex_material) {
 case SSX3_PATCH_LIT:q.patch_variant=SSX3_VK_PATCH_LIT;break;
 case SSX3_PATCH_LIT_DETAIL:q.patch_variant=SSX3_VK_PATCH_LIT_REFLECTED;break;
 case SSX3_PATCH_COLOR:q.patch_variant=SSX3_VK_PATCH_COLOR;break;
 case SSX3_PATCH_COLOR_REFLECTED:q.patch_variant=SSX3_VK_PATCH_COLOR_REFLECTED;break;
 case SSX3_PATCH_SHADOW:q.patch_variant=SSX3_VK_PATCH_SHADOW;break;
 default:return 0;
 }
 if((q.patch_variant==SSX3_VK_PATCH_LIT || q.patch_variant==SSX3_VK_PATCH_LIT_REFLECTED)
    && !r->uploaded_lighting_valid)return 0;
 switch(command->fragment_material) {
 case SSX3_PATCH_SURFACE:
  q.fragment_kind=SSX3_VK_FRAGMENT_PATCH_SURFACE;inputs.count=1;break;
 case SSX3_PATCH_SURFACE_BLEND:
  q.fragment_kind=SSX3_VK_FRAGMENT_PATCH_SURFACE_BLEND;inputs.count=1;break;
 case SSX3_PATCH_DETAIL:q.fragment_kind=SSX3_VK_FRAGMENT_PATCH_DETAIL;inputs.count=2;break;
 case SSX3_PATCH_REFLECTION:q.fragment_kind=SSX3_VK_FRAGMENT_PATCH_REFLECTION;inputs.count=2;break;
 case SSX3_PATCH_DETAIL_BLEND:q.fragment_kind=SSX3_VK_FRAGMENT_PATCH_DETAIL_BLEND;inputs.count=2;break;
 case SSX3_PATCH_REFLECTION_BLEND:q.fragment_kind=SSX3_VK_FRAGMENT_PATCH_REFLECTION_BLEND;inputs.count=2;break;
 case SSX3_PATCH_SPECIAL:q.fragment_kind=SSX3_VK_FRAGMENT_PATCH_SPECIAL;inputs.count=1;break;
 default:return 0;
 }
 inputs.stage[0]=0;inputs.stage[1]=1;
 memcpy(u.world_rows,command->world_rows,sizeof u.world_rows);
 memcpy(u.clip_rows,command->clip_rows,sizeof u.clip_rows);
 (void)head_lighting;
 if(r->uploaded_lighting_valid) {
  const struct ssx3_quadratic_lighting *light=&r->uploaded_lighting;
  memcpy(u.lighting_constant,light->constant,sizeof u.lighting_constant);
  memcpy(u.lighting_squared,light->squared,sizeof u.lighting_squared);
  memcpy(u.lighting_cross_xy_zx_yz,light->cross_xy_zx_yz,sizeof u.lighting_cross_xy_zx_yz);
  memcpy(u.lighting_linear,light->linear,sizeof u.lighting_linear);
 }
 u.uv_scale_offset[0]=r->material_environment[1][0];
 u.uv_scale_offset[1]=command->uv_offset[0];u.uv_scale_offset[2]=command->uv_offset[1];
 u.uv_scale_offset[3]=r->material_environment[1][1];
 u.color_scale_bias[0]=r->material_environment[0][2];
 u.color_scale_bias[1]=r->material_environment[0][1];
 u.color_scale_bias[2]=r->material_environment[0][1];
 u.color_scale_bias[3]=r->material_environment[0][2];
 memcpy(u.blend,blend,sizeof u.blend);
 u.blend[0]=r->material_environment[1][3];
 memcpy(viewport.scale,r->uploaded_viewport_scale,sizeof viewport.scale);
 memcpy(viewport.bias,r->uploaded_viewport_bias,sizeof viewport.bias);
 if(!ssx3_native_patch_geometry_prepare(&geometry,&r->graphics->packet_arena,&r->patch_scratch,&r->patch_scratch_cap,command,strip,selected))return 0;
 if(!ssx3_renderer_draw_request(r,&q))goto failed;
 q.vertices=geometry.vertices;q.vertex_count=geometry.vertex_count;
 q.indices=geometry.indices;q.index_count=strip->index_count;
 q.vertex_layout=SSX3_VK_VERTEX_PATCH;q.patch_uniforms=&u;q.shader_viewport=&viewport;
 q.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
 q.profile_sky=command->is_sky;
 r->graphics->patch_beam_ineligible_reason=0;
 if(command->fragment_material==SSX3_PATCH_SPECIAL){
  int beam_geom=0;
  if(command->model_owner&&command->group&&command->part<command->group->admitted_count&&
     command->group->strips[command->part]==strip){
   uint32_t normal_first=command->variant>=0?(uint32_t)command->variant:command->first_vertex;
   beam_geom=ssx3_patch_strip_classify_beam(command->group->strips[command->part],
    command->model_owner->model_generation,selected->primary,selected->normal_color,
    command->first_vertex,normal_first);
  }
  int main_target=!r->graphics->frame_candidate&&
   r->graphics->color_target==r->default_color_target&&
   r->graphics->depth_target==r->default_depth_target&&
   r->graphics->target_samples==1u;
  if(prepass||command->warped)r->graphics->patch_beam_ineligible_reason=1u;
  else if(!main_target)r->graphics->patch_beam_ineligible_reason=2u;
  else if(!beam_geom)r->graphics->patch_beam_ineligible_reason=3u;
  else q.beam_classified=1u;
 }
 int outside=!r->graphics->frame_candidate&&r->graphics->color_target==r->default_color_target&&
  ssx3_patch_outside_view(geometry.bounds,&q);
 if(ssx3_frame_profile_enabled())q.scenery_id=profile_strip(r,command,&q,outside);
 if(outside&&!q.scenery_id){
  r->graphics->patch_beam_ineligible_reason=0;
  ssx3_native_patch_geometry_close(&geometry);
  return 1;
 }
 if(!ssx3_graphics_queue_draw(r->graphics,&q,&inputs))goto failed;
 if(ssx3_frame_profile_enabled()){
  if(prepass)++r->graphics->frame_geometry.patch_prepasses;
  else if(command->vertex_material==SSX3_PATCH_SHADOW)++r->graphics->frame_geometry.patch_shadows;
  r->graphics->frame_geometry.patch_vertices+=geometry.vertex_count;
  r->graphics->frame_geometry.patch_skipped+=geometry.skipped_vertices;
 }
 ssx3_native_patch_geometry_close(&geometry);
 return 1;
failed:
 r->graphics->patch_beam_ineligible_reason=0;
 ssx3_native_patch_geometry_close(&geometry);return 0;
}
