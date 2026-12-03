#include "native_patch_geometry.h"
#include "native_patch.h"
#include "native_patch_shader.h"
#include <stdlib.h>
#include <string.h>

/* 1CC140: position, UV and reflection-normal streams use first_vertex;
 * stream 1 uses variant when nonnegative, otherwise first_vertex. The
 * executor's selected backing already preserves its source key cache. */
int ssx3_native_patch_geometry_copy(struct ssx3_native_patch_geometry *out,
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
 struct ssx3_vk_patch_vertex *v=calloc(count,sizeof *v);
 if(!v)return 0;
 for(uint32_t i=0;i<count;i++) {
  memcpy(v[i].position,primary->positions[first+i].xyz,sizeof v[i].position);
  if(lit)memcpy(v[i].normal,normal->normal_colors[normal_first+i].normal,sizeof v[i].normal);
  else memcpy(v[i].color,normal->normal_colors[normal_first+i].rgba,sizeof v[i].color);
  if(reflected)memcpy(v[i].reflection_normal,primary->normal_colors[first+i].normal,sizeof v[i].reflection_normal);
  memcpy(v[i].uv,primary->texcoords[first+i].uv,sizeof v[i].uv);
 }
 out->vertices=v;out->vertex_count=count;return 1;
}
void ssx3_native_patch_geometry_close(struct ssx3_native_patch_geometry *geometry)
{
 if(!geometry)return;
 free(geometry->vertices);geometry->vertices=NULL;geometry->vertex_count=0;
}
