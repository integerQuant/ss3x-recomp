#include "frontend/ui/geometry.h"
#include "services/numeric/renderer_numeric.h"
#include <limits.h>
#include <string.h>
static int32_t half_color(float v)
{ uint32_t bits=ssx3_native_original_ui_half_color(v);int32_t result;memcpy(&result,&bits,4);return result; }
int ssx3_ui_geometry_admit(const struct ssx3_ui_geometry *g)
{
 if(!g||g->triangle_count>INT32_MAX||g->triangle_count>SIZE_MAX/3 ||
    (g->triangle_count&&(!g->triangle_indices||!g->position||!g->color)))return 0;
 for(size_t i=0;i<g->triangle_count*3;i++)if(g->triangle_indices[i]>=g->vertex_count)return 0;
 return 1;
}
void ssx3_ui_geometry_draw(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_ui_geometry *g,const float offset[3])
{
 const uint8_t *index=g->triangle_indices;
 for(size_t triangle=0;triangle<g->triangle_count;triangle++){
  struct ssx3_native_strip_vertex vertices[3];
  for(unsigned j=0;j<3;j++){
   unsigned k=index[j];struct ssx3_native_strip_vertex *v=&vertices[j];
   /* The textured branch reverses the x operands; the untextured
    * branch loads position first. Both store before color conversion. */
   v->position[2]=ssx3_native_original_add_f32(g->position[k][2],offset[2]);
   v->position[1]=ssx3_native_original_add_f32(g->position[k][1],offset[1]);
   v->position[0]=g->uv ? ssx3_native_original_add_f32(offset[0],g->position[k][0])
                         : ssx3_native_original_add_f32(g->position[k][0],offset[0]);
   v->alpha=half_color(g->color[k][0]);
   v->red=half_color(g->color[k][1]);
   v->green=half_color(g->color[k][2]);
   v->blue=half_color(g->color[k][3]);
   if(g->uv){v->u=g->uv[k][0];v->v=g->uv[k][1];}
   else {v->u=0.0f;v->v=0.0f;}
  }
  index+=3;
  ssx3_native_produce_strip(r,banks,3,vertices);
 }
}
