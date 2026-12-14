#include "rendering/renderer/internal.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/effects/effect_geometry.h"
#include "player/presentation/animated_variant_pool.h"
#include "scene/particles/track_draw.h"
#include "services/numeric/renderer_numeric.h"
#include <stdlib.h>
#include <string.h>
/* Initial source upload is retained independently of the mutable command. */
int ssx3_particle_track_begin(struct ssx3_particle_track_operation *operation,
 const struct ssx3_animated_points_variant_command *command)
{
 if(!operation||!command||!command->tracks||command->track_variant!=0)return 0;
 memset(operation,0,sizeof *operation);
 operation->uniforms.effect.effect=command->effect;
 memcpy(operation->uniforms.effect.target_origin,command->target_origin,sizeof command->target_origin);
 memcpy(operation->uniforms.effect.motion_origin,command->motion_origin,sizeof command->motion_origin);
 float alpha=ssx3_native_original_mul_f32(command->effect.color_scale[3],command->color_alpha_scale);
 memcpy(operation->uniforms.effect.color_origin,command->color_origin,sizeof command->color_origin);
 operation->uniforms.effect.color_origin[3]=alpha;
 operation->first_word=command->first_word;
 memcpy(operation->uniforms.linear_track,command->tracks->two_tracks[0],sizeof operation->uniforms.linear_track);
 memcpy(operation->uniforms.destination_track,command->tracks->two_tracks[1],sizeof operation->uniforms.destination_track);
 return 1;
}
void ssx3_particle_track_refresh(struct ssx3_particle_track_operation *operation,
 const struct ssx3_animated_points_variant_command *command,float alpha)
{
 memcpy(operation->uniforms.effect.effect.color_scale,command->effect.color_scale,sizeof command->effect.color_scale);
 memcpy(operation->uniforms.effect.effect.time_control,command->effect.time_control,sizeof command->effect.time_control);
 memcpy(operation->uniforms.effect.color_origin,command->color_origin,sizeof command->color_origin);
 operation->uniforms.effect.color_origin[3]=alpha;
}
/* MAIN copies the actual admitted bytes and uniforms into its own fence-owned
 * draw before returning, so these operation-local snapshots stay live. */
int ssx3_renderer_submit_particle_tracks(struct ssx3_renderer *r,
 const struct ssx3_particle_track_operation *operation)
{
 if(!r||!operation||!r->graphics||!r->effect_geometry||
    !operation->point_count||operation->point_count>0x4000u)return 0;
 struct ssx3_vk_animated_point_vertex *vertices=NULL;
 if(!ssx3_effect_geometry_animated_vertices(r->effect_geometry,operation->first_word,
                                           operation->point_count,&vertices))return 0;
 struct ssx3_vk_particle_track_uniforms uniforms;
 memcpy(&uniforms,&operation->uniforms,sizeof uniforms);
 memcpy(uniforms.effect.final_transform,r->special_final_rows,sizeof uniforms.effect.final_transform);
 memcpy(uniforms.effect.point_size_denominator,r->special_first_rows[2],
        sizeof uniforms.effect.point_size_denominator);
 memcpy(uniforms.effect.viewport_scale,r->uploaded_viewport_scale,sizeof uniforms.effect.viewport_scale);
 memcpy(uniforms.effect.viewport_bias,r->uploaded_viewport_bias,sizeof uniforms.effect.viewport_bias);
 struct ssx3_vk_runtime_draw_request request={0};
 int ok=ssx3_renderer_draw_request(r,&request);
 if(ok) {
  request.vertices=vertices;request.vertex_count=operation->point_count;
  request.vertex_layout=SSX3_VK_VERTEX_PARTICLE_TRACKS;
  request.fragment_kind=SSX3_VK_FRAGMENT_PARTICLE_TRACKS;
  request.particle_track_uniforms=&uniforms;
  request.topology=VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
  const struct ssx3_graphics_material_inputs inputs={.count=1,.stage={3}};
  ok=ssx3_graphics_queue_draw(r->graphics,&request,&inputs);
 }
 free(vertices);return ok;
}
