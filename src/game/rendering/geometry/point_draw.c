#include "rendering/renderer/internal.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/effects/effect_geometry.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/geometry/point_draw.h"
#include <stdlib.h>
#include <string.h>
int ssx3_wrapped_point_begin(struct ssx3_wrapped_point_operation *op,const struct ssx3_wrapped_points_command *c)
{
 if(!op||!c)return 0;
 memset(op,0,sizeof *op);
 memcpy(op->uniforms.offset,c->offset,sizeof c->offset);
 memcpy(op->uniforms.color,c->color,sizeof c->color);
 memcpy(op->uniforms.lower_bound_size,c->lower_bound_size,sizeof c->lower_bound_size);
 memcpy(op->uniforms.upper_bound,c->upper_bound,sizeof c->upper_bound);
 memcpy(op->uniforms.local_transform,c->local_transform,sizeof c->local_transform);
 op->first_word=c->first_word;return 1;
}
int ssx3_renderer_submit_wrapped_points(struct ssx3_renderer *r,const struct ssx3_wrapped_point_operation *op,
 const struct ssx3_wrapped_points_command *c)
{
 if(!r||!r->graphics||!r->effect_geometry||!op||!c)return 0;
 /* 1CCEC6 reloads this field after the transform-restore call. */
 uint32_t count=c->point_count;if(!count)return 0;
 const void *vertices;const uint16_t *sequence;
 if(!ssx3_effect_geometry_admit(r->effect_geometry,op->first_word,count,12,&vertices,&sequence))return 0;
 /* The renderer-created sequence owner contains exactly 0,1,...; the actual
  * admitted index stream therefore selects these vertices in this order. */
 (void)sequence;
 struct ssx3_vk_wrapped_uniforms uniforms=op->uniforms;
 memcpy(uniforms.final_transform,r->special_final_rows,sizeof uniforms.final_transform);
 memcpy(uniforms.point_size_denominator,r->special_first_rows[2],sizeof uniforms.point_size_denominator);
 memcpy(uniforms.viewport_scale,r->uploaded_viewport_scale,sizeof uniforms.viewport_scale);
 memcpy(uniforms.viewport_bias,r->uploaded_viewport_bias,sizeof uniforms.viewport_bias);
 struct ssx3_vk_runtime_draw_request request={0};if(!ssx3_renderer_draw_request(r,&request))return 0;
 request.vertices=vertices;request.vertex_count=count;
 request.vertex_layout=SSX3_VK_VERTEX_WRAPPED_POINTS;request.fragment_kind=SSX3_VK_FRAGMENT_PARTICLE_COLORS;
 request.wrapped_point_uniforms=&uniforms;request.topology=VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
 const struct ssx3_graphics_material_inputs inputs={.count=1,.stage={3}};
 return ssx3_graphics_queue_draw(r->graphics,&request,&inputs);
}
void ssx3_animated_point_begin(struct ssx3_animated_point_operation *op,const struct ssx3_animated_points_command *c)
{
 memset(op,0,sizeof *op);op->uniforms.effect=c->effect;
 memcpy(op->uniforms.motion_origin,c->motion_origin,sizeof c->motion_origin);
 memcpy(op->uniforms.target_origin,c->target_origin,sizeof c->target_origin);
 op->uniforms.point_draw[0]=0.5f;op->uniforms.point_draw[1]=0x1.0c6f7ap-20f;
 op->uniforms.point_draw[3]=1.0f;op->first_word=c->first_word;
}
int ssx3_renderer_submit_animated_points(struct ssx3_renderer *r,struct ssx3_animated_point_operation *op,
 const struct ssx3_animated_points_command *c)
{
 if(!r||!r->graphics||!r->effect_geometry||!op||!c)return 0;
 /* Original loop calculates/stores alpha, uploads the color and first two
  * effect vectors, then reloads point_count immediately before drawing. */
 float alpha=ssx3_native_original_mul_f32(c->effect.color_scale[3],c->color_alpha_scale);
 memcpy(op->uniforms.color_origin,c->color_origin,sizeof c->color_origin);
 op->uniforms.color_origin[3]=alpha;
 memcpy(op->uniforms.effect.color_scale,c->effect.color_scale,sizeof c->effect.color_scale);
 memcpy(op->uniforms.effect.time_control,c->effect.time_control,sizeof c->effect.time_control);
 uint32_t count=c->point_count;if(!count)return 0;
 struct ssx3_vk_animated_point_vertex *vertices=NULL;
 if(!ssx3_effect_geometry_animated_vertices(r->effect_geometry,op->first_word,count,&vertices))return 0;
 struct ssx3_vk_animated_point_uniforms uniforms=op->uniforms;
 memcpy(uniforms.final_transform,r->special_final_rows,sizeof uniforms.final_transform);
 memcpy(uniforms.point_size_denominator,r->special_first_rows[2],sizeof uniforms.point_size_denominator);
 memcpy(uniforms.viewport_scale,r->uploaded_viewport_scale,sizeof uniforms.viewport_scale);
 memcpy(uniforms.viewport_bias,r->uploaded_viewport_bias,sizeof uniforms.viewport_bias);
 struct ssx3_vk_runtime_draw_request request={0};int ok=ssx3_renderer_draw_request(r,&request);
 if(ok){request.vertices=vertices;request.vertex_count=count;
  request.vertex_layout=SSX3_VK_VERTEX_ANIMATED_POINTS;request.fragment_kind=SSX3_VK_FRAGMENT_PARTICLE_COLORS;
  request.animated_point_uniforms=&uniforms;request.topology=VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
  const struct ssx3_graphics_material_inputs inputs={.count=1,.stage={3}};
  ok=ssx3_graphics_queue_draw(r->graphics,&request,&inputs);
 }
 free(vertices);return ok;
}
