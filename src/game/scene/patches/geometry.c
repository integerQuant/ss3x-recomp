#include "scene/patches/geometry.h"
#include "scene/spatial/patch.h"
#include "scene/patches/shader.h"
#include <stdlib.h>
#include <string.h>

/* 1CC140: position, UV and reflection-normal streams use first_vertex;
 * stream 1 uses variant when nonnegative, otherwise first_vertex. The
 * executor's selected backing already preserves its source key cache. */
static int patch_geometry_fill(struct ssx3_native_patch_geometry *out,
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
 uint32_t max_index=0;
 for(uint32_t i=0;i<strip->index_count;i++)
  if(strip->indices[i]>max_index)max_index=strip->indices[i];
 size_t first=command->first_vertex;
 size_t normal_first=command->variant>=0?(uint32_t)command->variant:first;
 if(!primary->positions || !primary->texcoords ||
    !normal->normal_colors || first>primary->position_count ||
    max_index>=primary->position_count-first || first>primary->texcoord_count ||
    max_index>=primary->texcoord_count-first || normal_first>normal->normal_color_count ||
    max_index>=normal->normal_color_count-normal_first)return 0;
 if(reflected && (!primary->normal_colors || first>primary->normal_color_count ||
    max_index>=primary->normal_color_count-first))return 0;
 uint32_t count=max_index+1u;
 struct ssx3_vk_patch_vertex *v=NULL;
 unsigned borrowed=0;
 if(scratch && scratch_cap){
  if(count>*scratch_cap){
   uint32_t next=*scratch_cap?*scratch_cap*2u:512u;
   if(next<count)next=count;
   struct ssx3_vk_patch_vertex *grown=realloc(*scratch,(size_t)next*sizeof *grown);
   if(!grown)return 0;
   *scratch=grown;*scratch_cap=next;
  }
  v=*scratch;borrowed=1;
 }else{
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
 out->vertices=v;out->vertex_count=count;out->borrowed=borrowed;return 1;
}
int ssx3_native_patch_geometry_copy(struct ssx3_native_patch_geometry *out,
 const struct ssx3_patch_command *command,const struct ssx3_patch_strip *strip,
 const struct ssx3_patch_stream_selection *selected)
{
 return patch_geometry_fill(out,NULL,NULL,command,strip,selected);
}
int ssx3_native_patch_geometry_copy_scratch(struct ssx3_native_patch_geometry *out,
 struct ssx3_vk_patch_vertex **scratch,uint32_t *scratch_cap,
 const struct ssx3_patch_command *command,const struct ssx3_patch_strip *strip,
 const struct ssx3_patch_stream_selection *selected)
{
 return patch_geometry_fill(out,scratch,scratch_cap,command,strip,selected);
}
void ssx3_native_patch_geometry_close(struct ssx3_native_patch_geometry *geometry)
{
 if(!geometry)return;
 if(!geometry->borrowed)free(geometry->vertices);
 geometry->vertices=NULL;geometry->vertex_count=0;geometry->borrowed=0;
}
