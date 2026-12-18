#include "runtime/render/geometry_cache.h"
#include "rendering/frames/frame_packet.h"
#include "scene/patches/geometry.h"
#include "scene/spatial/patch.h"
#include "scene/patches/shader.h"
#include <stdlib.h>
#include <string.h>

/* 1CC140: position, UV and reflection-normal streams use first_vertex;
 * stream 1 uses variant when nonnegative, otherwise first_vertex. The
 * executor's selected backing already preserves its source key cache. */
static int patch_geometry_fill(struct ssx3_native_patch_geometry *out,struct ssx3_native_frame_packet_arena *arena,
 struct ssx3_vk_patch_vertex **scratch,uint32_t *scratch_cap,
 const struct ssx3_patch_command *command,const struct ssx3_patch_strip *strip,
 const struct ssx3_patch_stream_selection *selected)
{
 if(!out || out->vertices || !command || !strip || !selected ||
    !selected->primary || !selected->normal_color || !strip->indices ||
    !strip->index_count || strip->index_count>strip->admitted_index_count)return 0;
 const struct ssx3_patch_tile *primary=selected->primary,*normal=selected->normal_color;
 const int lit=command->vertex_material==SSX3_PATCH_LIT ||
               command->vertex_material==SSX3_PATCH_LIT_DETAIL;
 const int reflected=command->vertex_material==SSX3_PATCH_LIT_DETAIL ||
                     command->vertex_material==SSX3_PATCH_COLOR_REFLECTED;
 uint32_t min_index=0,max_index=0;
 int compact=arena&&strip->render_indices&&strip->index_count==strip->admitted_index_count;
 if(compact){
  min_index=strip->min_index;max_index=strip->max_index;
  if(min_index>max_index)return 0;
 }else{
  for(uint32_t i=0;i<strip->index_count;i++)
   if(strip->indices[i]>max_index)max_index=strip->indices[i];
 }
 size_t first=command->first_vertex;
 size_t normal_first=command->variant>=0?(uint32_t)command->variant:first;
 if(!primary->positions || !primary->texcoords ||
    !normal->normal_colors || first>primary->position_count ||
    max_index>=primary->position_count-first || first>primary->texcoord_count ||
    max_index>=primary->texcoord_count-first || normal_first>normal->normal_color_count ||
    max_index>=normal->normal_color_count-normal_first)return 0;
 if(reflected && (!primary->normal_colors || first>primary->normal_color_count ||
    max_index>=primary->normal_color_count-first))return 0;
 first+=min_index;normal_first+=min_index;
 uint32_t count=max_index-min_index+1u;
 struct ssx3_vk_patch_vertex *v=NULL;
 unsigned borrowed=0;
 if(arena&&primary->generation&&normal->generation&&first<=UINT32_MAX&&normal_first<=UINT32_MAX){
  if(!arena->geometry_initialized){
   arena->geometry=calloc(1,sizeof *arena->geometry);arena->geometry_initialized=1;
  }
  uint64_t identity[4]={primary->generation,normal->generation,
   ((uint64_t)first<<32)|normal_first,((uint64_t)count<<32)|(unsigned)lit|((unsigned)reflected<<1)};
  int hit;
  size_t bytes=(size_t)count*sizeof *v;
  struct ssx3_geometry_entry *entry=ssx3_geometry_store(arena->geometry,identity,sizeof identity,sizeof identity+bytes,16,&hit);
  if(entry){
   struct ssx3_geometry_entry prepared=*entry;
   prepared.offset+=sizeof identity;prepared.bytes=(uint32_t)bytes;
   arena->geometry->prepared=prepared;
   v=(struct ssx3_vk_patch_vertex *)(arena->geometry->data+prepared.offset);borrowed=1;
   if(hit){arena->patch_reused+=bytes;goto ready;}
  }
 }
 if(!v&&scratch && scratch_cap){
  if(count>*scratch_cap){
   uint32_t next=*scratch_cap?*scratch_cap*2u:512u;
   if(next<count)next=count;
   struct ssx3_vk_patch_vertex *grown=realloc(*scratch,(size_t)next*sizeof *grown);
   if(!grown)return 0;
   *scratch=grown;*scratch_cap=next;
  }
  v=*scratch;borrowed=1;
 }else if(!v){
  v=malloc((size_t)count*sizeof *v);
  if(!v)return 0;
 }
 for(uint32_t i=0;i<count;i++) {
  memcpy(v[i].position,primary->positions[first+i].xyz,sizeof v[i].position);
  if(lit){
   memcpy(v[i].normal,normal->normal_colors[normal_first+i].normal,sizeof v[i].normal);
   memset(v[i].color,0,sizeof v[i].color);
  }else{
   memset(v[i].normal,0,sizeof v[i].normal);
   memcpy(v[i].color,normal->normal_colors[normal_first+i].rgba,sizeof v[i].color);
  }
  if(reflected)memcpy(v[i].reflection_normal,primary->normal_colors[first+i].normal,sizeof v[i].reflection_normal);
  else memset(v[i].reflection_normal,0,sizeof v[i].reflection_normal);
  memcpy(v[i].uv,primary->texcoords[first+i].uv,sizeof v[i].uv);
 }
ready:
 out->indices=compact?strip->render_indices:strip->indices;
 out->skipped_vertices=min_index;
 out->vertices=v;out->vertex_count=count;out->borrowed=borrowed;return 1;
}
int ssx3_native_patch_geometry_copy(struct ssx3_native_patch_geometry *out,
 const struct ssx3_patch_command *command,const struct ssx3_patch_strip *strip,
 const struct ssx3_patch_stream_selection *selected)
{
 return patch_geometry_fill(out,NULL,NULL,NULL,command,strip,selected);
}
int ssx3_native_patch_geometry_prepare(struct ssx3_native_patch_geometry *out,struct ssx3_native_frame_packet_arena *arena,
 struct ssx3_vk_patch_vertex **scratch,uint32_t *scratch_cap,
 const struct ssx3_patch_command *command,const struct ssx3_patch_strip *strip,
 const struct ssx3_patch_stream_selection *selected)
{
 return patch_geometry_fill(out,arena,scratch,scratch_cap,command,strip,selected);
}
void ssx3_native_patch_geometry_close(struct ssx3_native_patch_geometry *geometry)
{
 if(!geometry)return;
 if(!geometry->borrowed)free(geometry->vertices);
 *geometry=(struct ssx3_native_patch_geometry){0};
}
