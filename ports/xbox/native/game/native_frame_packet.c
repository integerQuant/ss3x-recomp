#include "native_frame_packet.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>
#include <errno.h>

#define PACKET_ARENA_SLAB_BYTES (4u*1024u*1024u)

struct ssx3_native_frame_packet_slab {
 struct ssx3_native_frame_packet_slab *next;
 size_t used,capacity;
 _Alignas(16) unsigned char data[];
};

struct ssx3_native_frame_packet {
 struct ssx3_vk_runtime_draw_request request;
 void *vertices;uint16_t *indices;
 unsigned from_arena;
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

static size_t packet_uniform_size(enum ssx3_vk_vertex_layout layout){
 switch(layout){
 case SSX3_VK_VERTEX_GLYPH:case SSX3_VK_VERTEX_BILLBOARD:return sizeof(struct ssx3_vk_glyph_uniforms);
 case SSX3_VK_VERTEX_SPHERE:return sizeof(struct ssx3_vk_sphere_uniforms);
 case SSX3_VK_VERTEX_GRID_STANDARD:case SSX3_VK_VERTEX_GRID_REFLECTED:case SSX3_VK_VERTEX_GRID_PROJECTED:return sizeof(struct ssx3_vk_grid_uniforms);
 case SSX3_VK_VERTEX_MESH:return sizeof(struct ssx3_vk_mesh_uniforms);
 case SSX3_VK_VERTEX_MESH_SECONDARY:return sizeof(struct ssx3_vk_mesh_secondary_uniforms);
 case SSX3_VK_VERTEX_PATCH:return sizeof(struct ssx3_vk_patch_uniforms);
 case SSX3_VK_VERTEX_PARTICLE_TRACKS:return sizeof(struct ssx3_vk_particle_track_uniforms);
 case SSX3_VK_VERTEX_WEATHER:return sizeof(struct ssx3_vk_weather_point_uniforms);
 case SSX3_VK_VERTEX_PARTICLE_COLORS:return sizeof(struct ssx3_vk_particle_color_uniforms);
 case SSX3_VK_VERTEX_WRAPPED_POINTS:return sizeof(struct ssx3_vk_wrapped_uniforms);
 case SSX3_VK_VERTEX_ANIMATED_POINTS:return sizeof(struct ssx3_vk_animated_point_uniforms);
 case SSX3_VK_VERTEX_MESH_STRIP:return sizeof(struct ssx3_vk_mesh_strip_uniforms);
 case SSX3_VK_VERTEX_INDEXED_STRIP:return sizeof(struct ssx3_vk_indexed_strip_uniforms);
 default:return 0;
 }
}

static int validate_packet_request(const struct ssx3_vk_runtime_draw_request *q,size_t *out_bytes,size_t *out_index_bytes){
 if(!q||!q->vertices||!q->vertex_count||q->vertex_count>65536||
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
 *out_bytes=(size_t)q->vertex_count*stride;
 *out_index_bytes=(size_t)q->index_count*sizeof(uint16_t);
 return 0;
}

static void populate_packet(struct ssx3_native_frame_packet *p,const struct ssx3_vk_runtime_draw_request *q,
 size_t bytes,size_t index_bytes){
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
}

static void *arena_alloc(struct ssx3_native_frame_packet_arena *a,size_t size){
 if(size>SIZE_MAX-15u)return NULL;
 size_t aligned=(size+15u)&~(size_t)15u;
 struct ssx3_native_frame_packet_slab *s=a->current;
 while(s){
  if(aligned<=s->capacity&&s->used<=s->capacity-aligned){
   void *ptr=s->data+s->used;
   s->used+=aligned;
   a->current=s;
   return ptr;
  }
  s=s->next;
 }
 size_t cap=aligned>PACKET_ARENA_SLAB_BYTES?aligned:PACKET_ARENA_SLAB_BYTES;
 if(cap>SIZE_MAX-sizeof(struct ssx3_native_frame_packet_slab))return NULL;
 struct ssx3_native_frame_packet_slab *fresh=malloc(sizeof *fresh+cap);
 if(!fresh)return NULL;
 fresh->next=NULL;fresh->used=aligned;fresh->capacity=cap;
 if(!a->head){a->head=fresh;}
 else{
  struct ssx3_native_frame_packet_slab *tail=a->current?a->current:a->head;
  while(tail->next)tail=tail->next;
  tail->next=fresh;
 }
 a->current=fresh;
 return fresh->data;
}

int ssx3_native_frame_packet_create(struct ssx3_native_frame_packet **out,const struct ssx3_vk_runtime_draw_request *q){
 if(!out||*out)return EINVAL;
 size_t bytes=0,index_bytes=0;
 int err=validate_packet_request(q,&bytes,&index_bytes);
 if(err)return err;
 struct ssx3_native_frame_packet *p=calloc(1,sizeof *p);if(!p)return ENOMEM;
 p->vertices=malloc(bytes);if(!p->vertices){free(p);return ENOMEM;}
 if(index_bytes){p->indices=malloc(index_bytes);if(!p->indices){free(p->vertices);free(p);return ENOMEM;}}
 populate_packet(p,q,bytes,index_bytes);
 *out=p;return 0;
}

int ssx3_native_frame_packet_create_arena(struct ssx3_native_frame_packet_arena *arena,
 struct ssx3_native_frame_packet **out,const struct ssx3_vk_runtime_draw_request *q){
 if(!arena)return ssx3_native_frame_packet_create(out,q);
 if(!out||*out)return EINVAL;
 size_t bytes=0,index_bytes=0;
 int err=validate_packet_request(q,&bytes,&index_bytes);
 if(err)return err;
 size_t header_raw=offsetof(struct ssx3_native_frame_packet,uniforms)+packet_uniform_size(q->vertex_layout);
 if(header_raw>SIZE_MAX-15u||bytes>SIZE_MAX-15u||index_bytes>SIZE_MAX-15u)return EOVERFLOW;
 size_t header_aligned=(header_raw+15u)&~(size_t)15u;
 size_t bytes_aligned=(bytes+15u)&~(size_t)15u;
 size_t index_aligned=(index_bytes+15u)&~(size_t)15u;
 if(header_aligned>SIZE_MAX-bytes_aligned||header_aligned+bytes_aligned>SIZE_MAX-index_aligned)return EOVERFLOW;
 size_t total=header_aligned+bytes_aligned+index_aligned;
 unsigned char *mem=arena_alloc(arena,total);
 if(!mem)return ENOMEM;
 struct ssx3_native_frame_packet *p=(struct ssx3_native_frame_packet *)mem;
 memset(p,0,offsetof(struct ssx3_native_frame_packet,uniforms));
 p->from_arena=1;
 p->vertices=mem+header_aligned;
 p->indices=index_bytes?(uint16_t *)(mem+header_aligned+bytes_aligned):NULL;
 populate_packet(p,q,bytes,index_bytes);
 *out=p;return 0;
}

void ssx3_native_frame_packet_arena_reset(struct ssx3_native_frame_packet_arena *arena){
 if(!arena)return;
 for(struct ssx3_native_frame_packet_slab *s=arena->head;s;s=s->next)s->used=0;
 arena->current=arena->head;
}

void ssx3_native_frame_packet_arena_close(struct ssx3_native_frame_packet_arena *arena){
 if(!arena)return;
 struct ssx3_native_frame_packet_slab *s=arena->head;
 while(s){struct ssx3_native_frame_packet_slab *next=s->next;free(s);s=next;}
 arena->head=NULL;arena->current=NULL;
}

const struct ssx3_vk_runtime_draw_request *ssx3_native_frame_packet_request(const struct ssx3_native_frame_packet *p){return p?&p->request:NULL;}

void ssx3_native_frame_packet_destroy(struct ssx3_native_frame_packet **p){
 if(p&&*p){
  if(!(*p)->from_arena){free((*p)->indices);free((*p)->vertices);free(*p);}
  *p=NULL;
 }
}
