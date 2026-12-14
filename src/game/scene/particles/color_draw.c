#include "rendering/renderer/internal.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/effects/effect_geometry.h"
#include "player/presentation/animated_variant_pool.h"
#include "scene/particles/color_draw.h"
#include "services/numeric/renderer_numeric.h"
#include <stdlib.h>
#include <string.h>
/* 1CCB30 snapshots the first 129 rows before any draw callback. */
int ssx3_particle_color_begin(struct ssx3_particle_color_operation *op,
 const struct ssx3_animated_points_variant_command *c)
{
 if(!op||!c||!c->tracks||!c->track_variant)return 0;
 memset(op,0,sizeof *op);op->uniforms.effect.effect=c->effect;
 memcpy(op->uniforms.effect.target_origin,c->target_origin,sizeof c->target_origin);
 memcpy(op->uniforms.effect.motion_origin,c->motion_origin,sizeof c->motion_origin);
 memcpy(op->uniforms.effect.color_origin,c->color_origin,sizeof c->color_origin);
 op->uniforms.effect.color_origin[3]=ssx3_native_original_mul_f32(c->effect.color_scale[3],c->color_alpha_scale);
 memcpy(op->uniforms.linear_track,c->tracks->three_tracks[0],sizeof op->uniforms.linear_track);
 memcpy(op->uniforms.destination_track,c->tracks->three_tracks[1],sizeof op->uniforms.destination_track);
 memcpy(op->uniforms.color_track,c->tracks->three_tracks[2],sizeof op->uniforms.color_track);
 op->first_word=c->first_word;return 1;
}
void ssx3_particle_color_refresh(struct ssx3_particle_color_operation *op,
 const struct ssx3_animated_points_variant_command *c,float alpha)
{
 memcpy(op->uniforms.effect.effect.color_scale,c->effect.color_scale,sizeof c->effect.color_scale);
 memcpy(op->uniforms.effect.effect.time_control,c->effect.time_control,sizeof c->effect.time_control);
 memcpy(op->uniforms.effect.color_origin,c->color_origin,sizeof c->color_origin);
 op->uniforms.effect.color_origin[3]=alpha;
}
int ssx3_renderer_submit_particle_colors(struct ssx3_renderer *r,const struct ssx3_particle_color_operation *op)
{
 if(!r||!op||!r->graphics||!r->effect_geometry||!op->point_count||op->point_count>0x4000u)return 0;
 struct ssx3_vk_animated_point_vertex *vertices=NULL;
 if(!ssx3_effect_geometry_animated_vertices(r->effect_geometry,op->first_word,op->point_count,&vertices))return 0;
 struct ssx3_vk_particle_color_uniforms uniforms=op->uniforms;
 memcpy(uniforms.effect.final_transform,r->special_final_rows,sizeof uniforms.effect.final_transform);
 memcpy(uniforms.effect.point_size_denominator,r->special_first_rows[2],sizeof uniforms.effect.point_size_denominator);
 memcpy(uniforms.effect.viewport_scale,r->uploaded_viewport_scale,sizeof uniforms.effect.viewport_scale);
 memcpy(uniforms.effect.viewport_bias,r->uploaded_viewport_bias,sizeof uniforms.effect.viewport_bias);
 struct ssx3_vk_runtime_draw_request request={0};int ok=ssx3_renderer_draw_request(r,&request);
 if(ok){request.vertices=vertices;request.vertex_count=op->point_count;
  request.vertex_layout=SSX3_VK_VERTEX_PARTICLE_COLORS;request.fragment_kind=SSX3_VK_FRAGMENT_PARTICLE_COLORS;
  request.particle_color_uniforms=&uniforms;request.topology=VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
  const struct ssx3_graphics_material_inputs inputs={.count=1,.stage={3}};
  ok=ssx3_graphics_queue_draw(r->graphics,&request,&inputs);
 }
 free(vertices);return ok;
}
