#include "native_frame_packet.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>
struct ssx3_native_frame_packet {
 struct ssx3_vk_runtime_draw_request request;
 void *vertices;uint16_t *indices;
 struct ssx3_vk_shader_viewport viewport;
 union {
  struct ssx3_vk_glyph_uniforms glyph;
  struct ssx3_vk_sphere_uniforms sphere;
  struct ssx3_vk_grid_uniforms grid;
  struct ssx3_vk_mesh_uniforms mesh;
  struct ssx3_vk_mesh_secondary_uniforms secondary;
  struct ssx3_vk_patch_uniforms patch;
  struct ssx3_vk_particle_track_uniforms track;
  struct ssx3_vk_weather_point_uniforms weather;
  struct ssx3_vk_particle_color_uniforms particle;
  struct ssx3_vk_wrapped_uniforms wrapped;
  struct ssx3_vk_animated_point_uniforms animated;
  struct ssx3_vk_mesh_strip_uniforms mesh_strip;
  struct ssx3_vk_indexed_strip_uniforms indexed_strip;
 } uniforms;
};
int ssx3_native_frame_packet_create(struct ssx3_native_frame_packet **out,const struct ssx3_vk_runtime_draw_request *q){
 if(!out||*out||!q||!q->vertices||!q->vertex_count||q->vertex_count>65536||
    q->vertex_layout<SSX3_VK_VERTEX_PRETRANSFORMED||q->vertex_layout>SSX3_VK_VERTEX_ANIMATED_POINTS||
    ((q->indices!=NULL)!=(q->index_count!=0)))return EINVAL;
 switch(q->vertex_layout){
 case SSX3_VK_VERTEX_GLYPH:case SSX3_VK_VERTEX_BILLBOARD:if(!q->glyph_uniforms)return EINVAL;break;
 case SSX3_VK_VERTEX_SPHERE:if(!q->sphere_uniforms)return EINVAL;break;
 case SSX3_VK_VERTEX_GRID_STANDARD:case SSX3_VK_VERTEX_GRID_REFLECTED:case SSX3_VK_VERTEX_GRID_PROJECTED:if(!q->grid_uniforms)return EINVAL;break;
 case SSX3_VK_VERTEX_MESH:if(!q->mesh_uniforms)return EINVAL;break;
 case SSX3_VK_VERTEX_MESH_SECONDARY:if(!q->mesh_secondary_uniforms)return EINVAL;break;
 case SSX3_VK_VERTEX_PATCH:if(!q->patch_uniforms||!q->shader_viewport)return EINVAL;break;
 case SSX3_VK_VERTEX_PARTICLE_TRACKS:if(!q->particle_track_uniforms)return EINVAL;break;
 case SSX3_VK_VERTEX_WEATHER:if(!q->weather_uniforms)return EINVAL;break;
 case SSX3_VK_VERTEX_PARTICLE_COLORS:if(!q->particle_color_uniforms)return EINVAL;break;
 case SSX3_VK_VERTEX_WRAPPED_POINTS:if(!q->wrapped_point_uniforms)return EINVAL;break;
 case SSX3_VK_VERTEX_ANIMATED_POINTS:if(!q->animated_point_uniforms)return EINVAL;break;
 case SSX3_VK_VERTEX_MESH_STRIP:if(!q->mesh_strip_uniforms||!q->shader_viewport)return EINVAL;break;
 case SSX3_VK_VERTEX_INDEXED_STRIP:if(!q->indexed_strip_uniforms||!q->shader_viewport)return EINVAL;break;
 default:break;
 }
 size_t stride=ssx3_vk_runtime_vertex_stride(q);
 if(!stride||q->vertex_count>SIZE_MAX/stride)return EOVERFLOW;
 size_t bytes=(size_t)q->vertex_count*stride,index_bytes=(size_t)q->index_count*sizeof(uint16_t);
 struct ssx3_native_frame_packet *p=calloc(1,sizeof *p);if(!p)return ENOMEM;
 p->vertices=malloc(bytes);if(!p->vertices){free(p);return ENOMEM;}
 if(index_bytes){p->indices=malloc(index_bytes);if(!p->indices){free(p->vertices);free(p);return ENOMEM;}}
 memcpy(p->vertices,q->vertices,bytes);if(index_bytes)memcpy(p->indices,q->indices,index_bytes);
 p->request=*q;p->request.vertices=p->vertices;p->request.indices=p->indices;p->request.defer_submit=q->defer_submit;
 p->request.glyph_uniforms=NULL;p->request.sphere_uniforms=NULL;p->request.grid_uniforms=NULL;
 p->request.mesh_uniforms=NULL;p->request.mesh_secondary_uniforms=NULL;p->request.patch_uniforms=NULL;
 p->request.particle_track_uniforms=NULL;p->request.weather_uniforms=NULL;p->request.particle_color_uniforms=NULL;
 p->request.wrapped_point_uniforms=NULL;p->request.animated_point_uniforms=NULL;p->request.mesh_strip_uniforms=NULL;
 p->request.indexed_strip_uniforms=NULL;p->request.shader_viewport=NULL;
 switch(q->vertex_layout){
 case SSX3_VK_VERTEX_GLYPH:case SSX3_VK_VERTEX_BILLBOARD:p->uniforms.glyph=*q->glyph_uniforms;p->request.glyph_uniforms=&p->uniforms.glyph;break;
 case SSX3_VK_VERTEX_SPHERE:p->uniforms.sphere=*q->sphere_uniforms;p->request.sphere_uniforms=&p->uniforms.sphere;break;
 case SSX3_VK_VERTEX_GRID_STANDARD:case SSX3_VK_VERTEX_GRID_REFLECTED:case SSX3_VK_VERTEX_GRID_PROJECTED:p->uniforms.grid=*q->grid_uniforms;p->request.grid_uniforms=&p->uniforms.grid;break;
 case SSX3_VK_VERTEX_MESH:p->uniforms.mesh=*q->mesh_uniforms;p->request.mesh_uniforms=&p->uniforms.mesh;break;
 case SSX3_VK_VERTEX_MESH_SECONDARY:p->uniforms.secondary=*q->mesh_secondary_uniforms;p->request.mesh_secondary_uniforms=&p->uniforms.secondary;break;
 case SSX3_VK_VERTEX_PATCH:p->uniforms.patch=*q->patch_uniforms;p->request.patch_uniforms=&p->uniforms.patch;break;
 case SSX3_VK_VERTEX_PARTICLE_TRACKS:p->uniforms.track=*q->particle_track_uniforms;p->request.particle_track_uniforms=&p->uniforms.track;break;
 case SSX3_VK_VERTEX_WEATHER:p->uniforms.weather=*q->weather_uniforms;p->request.weather_uniforms=&p->uniforms.weather;break;
 case SSX3_VK_VERTEX_PARTICLE_COLORS:p->uniforms.particle=*q->particle_color_uniforms;p->request.particle_color_uniforms=&p->uniforms.particle;break;
 case SSX3_VK_VERTEX_WRAPPED_POINTS:p->uniforms.wrapped=*q->wrapped_point_uniforms;p->request.wrapped_point_uniforms=&p->uniforms.wrapped;break;
 case SSX3_VK_VERTEX_ANIMATED_POINTS:p->uniforms.animated=*q->animated_point_uniforms;p->request.animated_point_uniforms=&p->uniforms.animated;break;
 case SSX3_VK_VERTEX_MESH_STRIP:p->uniforms.mesh_strip=*q->mesh_strip_uniforms;p->request.mesh_strip_uniforms=&p->uniforms.mesh_strip;break;
 case SSX3_VK_VERTEX_INDEXED_STRIP:p->uniforms.indexed_strip=*q->indexed_strip_uniforms;p->request.indexed_strip_uniforms=&p->uniforms.indexed_strip;break;
 default:break;
 }
 if(q->vertex_layout==SSX3_VK_VERTEX_PATCH||q->vertex_layout==SSX3_VK_VERTEX_MESH_STRIP||q->vertex_layout==SSX3_VK_VERTEX_INDEXED_STRIP){p->viewport=*q->shader_viewport;p->request.shader_viewport=&p->viewport;}
 *out=p;return 0;
}
const struct ssx3_vk_runtime_draw_request *ssx3_native_frame_packet_request(const struct ssx3_native_frame_packet *p){return p?&p->request:NULL;}
void ssx3_native_frame_packet_destroy(struct ssx3_native_frame_packet **p){if(p&&*p){free((*p)->indices);free((*p)->vertices);free(*p);*p=NULL;}}
