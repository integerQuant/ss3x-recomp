#include "grid/motion/controller_draw.h"
#include "grid/class4/controller.h"
#include "grid/motion/path.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/commands/line_producer.h"
#include <errno.h>
#include <string.h>
/* 1ECC70: no synthetic camera or temporary Source state scope. */
int ssx3_grid_controller_draw_path(struct ssx3_grid_class4_controller *c,struct ssx3_renderer *r)
{
 if(!c||!r||!r->owner||!r->owner->world||!r->camera_matrix||!r->current_draw_state)return EINVAL;
 if(!c->path.path||!c->path.path->ready)return ENODATA;
 r->current_draw_state->texture_id[0]=-1;
 r->current_draw_state->raster=(r->current_draw_state->raster&~0x78u)|4u;
 float matrix[16];memcpy(matrix,r->first_transform,sizeof matrix);ssx3_native_matrix_multiply(matrix,r->camera_matrix);
 for(size_t n=0;n<c->path.path->count;n++){
  const struct ssx3_grid_path_node *node=&c->path.path->nodes[n];
  if(ssx3_native_box_visibility(node->box.minimum,node->box.maximum,matrix)==1)continue;
  struct ssx3_native_line_vertex vertices[10];int32_t rgba[4];
  static const unsigned source_order[4]={1,2,3,0};
  for(unsigned i=0;i<4;i++){unsigned lane=source_order[i];uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(c->offset[lane],128.0f));memcpy(&rgba[lane],&bits,4);}
  float step=ssx3_native_original_div_f32(1.0f,9.0f),t=0.0f;
  for(unsigned i=0;i<10;i++){
   float square=ssx3_native_original_mul_f32(t,t),cube=ssx3_native_original_mul_f32(square,t),in[4]={cube,square,t,1.0f},out[4];
   ssx3_native_project_vector(out,in,node->coefficients);
   vertices[i].red=rgba[1];vertices[i].green=rgba[2];vertices[i].blue=rgba[3];vertices[i].alpha=rgba[0];memcpy(vertices[i].position,out,12);
   t=ssx3_native_original_add_f32(t,step);
  }
  if(!r->globals->line_disabled&&(!r->line_cursor||!r->line_pools[(unsigned)r->frame_number%2]||!r->mapped_quad_vertices))return ENODATA;
  ssx3_native_produce_line(r,&r->owner->commands,10,vertices);
  if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
 }
 return 0;
}
