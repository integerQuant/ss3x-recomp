#include "scene/mesh_part_palette.h"
#include "scene/mesh_owner.h"
#include "rendering/renderer_internal.h"
#include <string.h>
int ssx3_renderer_capture_part_palette(struct ssx3_renderer *r,uint32_t page,
 const struct ssx3_mesh_part *part,struct ssx3_mesh_part_palette *out)
{
 if(!r||!part||!out||page>=r->mesh_palette_count||!r->mesh_palettes||
    part->palette_count<0||part->palette_count>32||!part->palette_and_strip_indices||
    (size_t)part->palette_count>part->palette_and_strip_count)return 0;
 const struct ssx3_mesh_palette *palette=&r->mesh_palettes[page];
 if(!palette->matrix)return 0;
 for(size_t i=0;i<(size_t)part->palette_count;i++)
  if(part->palette_and_strip_indices[i]>=palette->count)return 0;
 out->count=(size_t)part->palette_count;
 for(size_t i=0;i<out->count;i++)
  memcpy(out->matrices[i],palette->matrix[part->palette_and_strip_indices[i]],sizeof out->matrices[i]);
 return 1;
}
