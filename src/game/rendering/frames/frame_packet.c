#include "runtime/render/geometry_cache.h"
#include "rendering/frames/frame_packet.h"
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
 unsigned from_arena,glyph_run;
 struct ssx3_vk_shader_viewport viewport;
 _Alignas(16) unsigned char uniforms[];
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
 if(bytes)memcpy(p->vertices,q->vertices,bytes);
 if(index_bytes)memcpy(p->indices,q->indices,index_bytes);
 p->request=*q;if(p->vertices)p->request.vertices=p->vertices;p->request.indices=p->indices;p->request.defer_submit=q->defer_submit;
 p->request.glyph_uniforms=NULL;p->request.sphere_uniforms=NULL;p->request.grid_uniforms=NULL;
 p->request.mesh_uniforms=NULL;p->request.mesh_secondary_uniforms=NULL;p->request.patch_uniforms=NULL;
 p->request.particle_track_uniforms=NULL;p->request.weather_uniforms=NULL;p->request.particle_color_uniforms=NULL;
 p->request.wrapped_point_uniforms=NULL;p->request.animated_point_uniforms=NULL;p->request.mesh_strip_uniforms=NULL;
 p->request.indexed_strip_uniforms=NULL;p->request.shader_viewport=NULL;
 switch(q->vertex_layout){
 case SSX3_VK_VERTEX_GLYPH:case SSX3_VK_VERTEX_BILLBOARD:memcpy(p->uniforms,q->glyph_uniforms,sizeof *q->glyph_uniforms);p->request.glyph_uniforms=(const void *)p->uniforms;break;
 case SSX3_VK_VERTEX_SPHERE:memcpy(p->uniforms,q->sphere_uniforms,sizeof *q->sphere_uniforms);p->request.sphere_uniforms=(const void *)p->uniforms;break;
 case SSX3_VK_VERTEX_GRID_STANDARD:case SSX3_VK_VERTEX_GRID_REFLECTED:case SSX3_VK_VERTEX_GRID_PROJECTED:memcpy(p->uniforms,q->grid_uniforms,sizeof *q->grid_uniforms);p->request.grid_uniforms=(const void *)p->uniforms;break;
 case SSX3_VK_VERTEX_MESH:memcpy(p->uniforms,q->mesh_uniforms,sizeof *q->mesh_uniforms);p->request.mesh_uniforms=(const void *)p->uniforms;break;
 case SSX3_VK_VERTEX_MESH_SECONDARY:memcpy(p->uniforms,q->mesh_secondary_uniforms,sizeof *q->mesh_secondary_uniforms);p->request.mesh_secondary_uniforms=(const void *)p->uniforms;break;
 case SSX3_VK_VERTEX_PATCH:memcpy(p->uniforms,q->patch_uniforms,sizeof *q->patch_uniforms);p->request.patch_uniforms=(const void *)p->uniforms;break;
 case SSX3_VK_VERTEX_PARTICLE_TRACKS:memcpy(p->uniforms,q->particle_track_uniforms,sizeof *q->particle_track_uniforms);p->request.particle_track_uniforms=(const void *)p->uniforms;break;
 case SSX3_VK_VERTEX_WEATHER:memcpy(p->uniforms,q->weather_uniforms,sizeof *q->weather_uniforms);p->request.weather_uniforms=(const void *)p->uniforms;break;
 case SSX3_VK_VERTEX_PARTICLE_COLORS:memcpy(p->uniforms,q->particle_color_uniforms,sizeof *q->particle_color_uniforms);p->request.particle_color_uniforms=(const void *)p->uniforms;break;
 case SSX3_VK_VERTEX_WRAPPED_POINTS:memcpy(p->uniforms,q->wrapped_point_uniforms,sizeof *q->wrapped_point_uniforms);p->request.wrapped_point_uniforms=(const void *)p->uniforms;break;
 case SSX3_VK_VERTEX_ANIMATED_POINTS:memcpy(p->uniforms,q->animated_point_uniforms,sizeof *q->animated_point_uniforms);p->request.animated_point_uniforms=(const void *)p->uniforms;break;
 case SSX3_VK_VERTEX_MESH_STRIP:memcpy(p->uniforms,q->mesh_strip_uniforms,sizeof *q->mesh_strip_uniforms);p->request.mesh_strip_uniforms=(const void *)p->uniforms;break;
 case SSX3_VK_VERTEX_INDEXED_STRIP:memcpy(p->uniforms,q->indexed_strip_uniforms,sizeof *q->indexed_strip_uniforms);p->request.indexed_strip_uniforms=(const void *)p->uniforms;break;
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

int ssx3_native_frame_packet_append_glyph(struct ssx3_native_frame_packet_arena *arena,
 struct ssx3_native_frame_packet *p,const struct ssx3_vk_runtime_draw_request *q)
{
 enum { LIMIT=16 };
 if(!arena||!p||!p->from_arena||!q||q->vertex_layout!=SSX3_VK_VERTEX_GLYPH||
    q->fragment_kind!=SSX3_VK_FRAGMENT_TEXTURE_MODULATE||q->topology!=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP||
    q->index_count||q->indices||q->vertex_count!=4||!q->vertices||!q->glyph_uniforms||
    q->measure_visibility||q->source_readback||!q->defer_submit||q->shader_viewport||q->patch_disabled_textures)return 0;
 struct ssx3_vk_runtime_draw_request *a=&p->request;
 if(a->vertex_layout!=q->vertex_layout||p->glyph_run==LIMIT||a->shader_viewport||a->patch_disabled_textures||
    (!p->glyph_run&&(a->vertex_count!=4||a->index_count||a->topology!=q->topology))||
    memcmp(a->glyph_uniforms,q->glyph_uniforms,sizeof *q->glyph_uniforms)||
    memcmp(&a->cull_mode,&q->cull_mode,sizeof *a-offsetof(struct ssx3_vk_runtime_draw_request,cull_mode)))return 0;
 size_t bytes=4*sizeof(struct ssx3_vk_glyph_vertex);
 if(!p->glyph_run){
  unsigned char *data=arena_alloc(arena,LIMIT*(bytes+6*sizeof(uint16_t)));
  if(!data)return 0;
  memcpy(data,a->vertices,bytes);
  p->vertices=data;p->indices=(uint16_t *)(data+LIMIT*bytes);
  a->vertices=data;a->indices=p->indices;
  a->topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
  memcpy(p->indices,(uint16_t[]){0,1,2,1,3,2},6*sizeof(uint16_t));
  a->index_count=6;p->glyph_run=1;
  arena->geometry_bytes+=6*sizeof(uint16_t);
 }
 uint16_t n=(uint16_t)a->vertex_count;
 memcpy((unsigned char *)p->vertices+p->glyph_run*bytes,q->vertices,bytes);
 memcpy(p->indices+a->index_count,(uint16_t[]){n,n+1,n+2,n+1,n+3,n+2},6*sizeof(uint16_t));
 a->index_count+=6;a->vertex_count+=4;++p->glyph_run;
 arena->geometry_bytes+=bytes+6*sizeof(uint16_t);
 return 1;
}

int ssx3_native_frame_packet_create(struct ssx3_native_frame_packet **out,const struct ssx3_vk_runtime_draw_request *q){
 return ssx3_native_frame_packet_create_arena(NULL,out,q);
}

int ssx3_native_frame_packet_create_arena(struct ssx3_native_frame_packet_arena *arena,
 struct ssx3_native_frame_packet **out,const struct ssx3_vk_runtime_draw_request *q){
 if(!out||*out)return EINVAL;
 size_t bytes=0,index_bytes=0;
 int err=validate_packet_request(q,&bytes,&index_bytes);
 if(err)return err;
 size_t header_raw=offsetof(struct ssx3_native_frame_packet,uniforms)+packet_uniform_size(q->vertex_layout);
 if(header_raw>SIZE_MAX-15u||bytes>SIZE_MAX-15u||index_bytes>SIZE_MAX-15u)return EOVERFLOW;
 int retained=0;
 if(arena){
  arena->geometry_bytes+=bytes+index_bytes;
  if(q->vertex_layout==SSX3_VK_VERTEX_PATCH){
   retained=ssx3_geometry_admit_patch(arena->geometry,q->vertices,bytes);
   arena->patch_bytes+=bytes;
   if(retained)arena->reused_bytes+=bytes;
  }
 }
 size_t header_aligned=(header_raw+15u)&~(size_t)15u;
 size_t bytes_aligned=retained?0:(bytes+15u)&~(size_t)15u;
 size_t index_aligned=(index_bytes+15u)&~(size_t)15u;
 if(header_aligned>SIZE_MAX-bytes_aligned||header_aligned+bytes_aligned>SIZE_MAX-index_aligned)return EOVERFLOW;
 size_t total=header_aligned+bytes_aligned+index_aligned;
 unsigned char *mem=arena?arena_alloc(arena,total):malloc(total);
 if(!mem)return ENOMEM;
 struct ssx3_native_frame_packet *p=(struct ssx3_native_frame_packet *)mem;
 p->from_arena=arena!=NULL;p->glyph_run=0;
 p->vertices=retained?NULL:mem+header_aligned;
 p->indices=index_bytes?(uint16_t *)(mem+header_aligned+bytes_aligned):NULL;
 populate_packet(p,q,retained?0:bytes,index_bytes);
 *out=p;return 0;
}

void ssx3_native_frame_packet_arena_reset(struct ssx3_native_frame_packet_arena *arena){
 if(!arena)return;
 for(struct ssx3_native_frame_packet_slab *s=arena->head;s;s=s->next)s->used=0;
 arena->current=arena->head;ssx3_geometry_retire(arena->geometry);
}

void ssx3_native_frame_packet_arena_close(struct ssx3_native_frame_packet_arena *arena){
 if(!arena)return;
 struct ssx3_native_frame_packet_slab *s=arena->head;
 while(s){struct ssx3_native_frame_packet_slab *next=s->next;free(s);s=next;}
 free(arena->geometry);*arena=(struct ssx3_native_frame_packet_arena){0};
}

const struct ssx3_vk_runtime_draw_request *ssx3_native_frame_packet_request(const struct ssx3_native_frame_packet *p){return p?&p->request:NULL;}

void ssx3_native_frame_packet_destroy(struct ssx3_native_frame_packet **p){
 if(p&&*p){
  if(!(*p)->from_arena)free(*p);
  *p=NULL;
 }
}
