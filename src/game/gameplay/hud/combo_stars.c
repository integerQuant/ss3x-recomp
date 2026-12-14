#include "gameplay/hud/draw.h"
#include "gameplay/hud/layout.h"
#include "gameplay/hud/quad.h"
#include "gameplay/session/owner.h"
#include "gameplay/views/layout.h"
#include "frontend/ui/textures.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>

int ssx3_hud_notice_draw_combo_stars(struct ssx3_hud_notice *h,unsigned view,int32_t count,
 float factor,struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 if(!scope||!scope->layouts||!h||!h->game||!h->game->views||!h->process||!r||!r->current_draw_state||!banks)return EINVAL;
 if(count<=0)return 0;if(count>5)return ENOTSUP;
 float palette[5][4];memcpy(palette,h->process->star_colors,sizeof palette);
 const struct ssx3_hud_layout *layout=&scope->layouts[16];
 const struct ssx3_ui_texture_element *texture=h->texture_slots[3];
 float position[2]={ssx3_native_original_i32_f32(layout->position[0]),ssx3_native_original_i32_f32(layout->position[1])};
 float size[2];for(unsigned i=0;i<2;i++)size[i]=layout->size[i]>=0?
  ssx3_native_original_i32_f32(layout->size[i]):texture?texture->scale[i]:0.0f;
 float scale[2]={ssx3_native_original_mul_f32(layout->scale[0],factor),ssx3_native_original_mul_f32(layout->scale[1],factor)};
 int horizontal=layout->horizontal;
 if(view&1u){position[0]=ssx3_native_original_sub_f32(640.0f,position[0]);if(!(view&2u))horizontal=-horizontal;}
 for(unsigned i=0;i<2;i++){
  int align=i?layout->vertical:horizontal;
  if(align>=0){double extent=ssx3_native_pc24_mul_pair_extended(scale[i],size[i]);
   if(!align)extent=ssx3_native_pc24_mul_extended(extent,0.5f);
   position[i]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(extent,position[i]));
  }
 }
 double step=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(h->process->source_2fb9cc),ssx3_native_pc24_load_extended(size[0]));
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)layout->sort<<26);
 float advance=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(step,scale[0]));
 float color[4];memcpy(color,palette[count-1],sizeof color);
 color[0]=ssx3_native_original_mul_f32(color[0],1.0f);
 for(int32_t i=0;i<count;i++){
  int e=ssx3_hud_quad_draw(r,banks,texture,position,size,scale,color);if(e)return e;
  position[0]=ssx3_native_original_add_f32(position[0],advance);
 }
 return 0;
}
