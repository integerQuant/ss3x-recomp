#include "gameplay/hud/draw.h"
#include "gameplay/hud/layout.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "services/game/game_configuration.h"
#include "gameplay/views/layout.h"
#include "player/state/owner.h"
#include "rendering/fonts/font_resource.h"
#include "rendering/fonts/font_draw.h"
#include "rendering/fonts/font_measure.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <xmmintrin.h>

int ssx3_hud_notice_draw_speed(struct ssx3_hud_notice *h,unsigned view,const struct ssx3_player *player,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 if(!scope||!scope->layouts||!h||!h->game||!h->game->process||!h->game->views||!h->configuration||!h->process||!player||!r||!r->current_draw_state||!banks)return EINVAL;
 struct ssx3_native_game_process_context *p=h->game->process;
 if(!p->frontend||!p->frontend->services)return ENODATA;
 int present=0,e=ssx3_game_services_kind_access(p->frontend->services,4,&present);if(e)return e;
 uint32_t flags=h->configuration->current.flags;
 __m128 velocity=_mm_loadu_ps(player->velocity),squared=_mm_mul_ps(velocity,velocity);
 __m128 pair=_mm_add_ps(squared,_mm_shuffle_ps(squared,squared,0xb1));
 __m128 total=_mm_add_ps(pair,_mm_shuffle_ps(pair,pair,0x4e));
 float speed=ssx3_native_original_mul_f32(_mm_cvtss_f32(_mm_sqrt_ps(total)),0x1.26e978p-5f);
 const char *unit="KM/H";const uint16_t metric[]={ 'K','M','/','H',0 },imperial[]={ 'M','P','H',0 };
 const uint16_t *unit_wide=metric;
 if(!(flags&UINT32_C(0x80000))){unit="MPH";unit_wide=imperial;speed=ssx3_native_original_mul_f32(speed,0x1.3df3b6p-1f);}
 if(!h->hud_font||!h->hud_font->constructed)return ENODATA;
 struct ssx3_native_font_instance *font=&h->hud_font->style;
 const struct ssx3_hud_layout *layout=&scope->layouts[25];
 float position[2]={ssx3_native_original_i32_f32(layout->position[0]),ssx3_native_original_i32_f32(layout->position[1])};
 float scale[2]={layout->scale[0],layout->scale[1]};
 memcpy(font->color,layout->color,sizeof font->color);
 font->scale_x=ssx3_native_original_mul_f32(scale[0],font->base_scale_x);
 font->scale_y=ssx3_native_original_mul_f32(scale[1],font->base_scale_y);
 float bounds[4];(void)ssx3_native_font_measure16(font,font->scale_x,font->scale_y,unit_wide,bounds,0);
 int horizontal=layout->horizontal;
 if(view&1u){position[0]=ssx3_native_original_sub_f32(640.0f,position[0]);if(!(view&2u))horizontal=-horizontal;}
 for(unsigned j=0;j<2;j++){
  int alignment=j?layout->vertical:horizontal;
  if(alignment>=0){double extent=ssx3_native_pc24_mul_pair_extended(bounds[j+2],1.0f);
   if(!alignment)extent=ssx3_native_pc24_mul_extended(extent,0.5f);
   position[j]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(extent,position[j]));
  }
 }
 ssx3_native_font_draw8(r,banks,font,position[0],position[1],(const uint8_t *)unit);
 if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
 uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(speed),0.5f));
 int32_t value;memcpy(&value,&bits,sizeof value);char text[32];int n=snprintf(text,sizeof text,"%d",value);
 if(n<0||n>=8)return EOVERFLOW;
 float factor=(size_t)n>2?h->process->source_2fba14:h->process->source_2fba10;
 scale[0]=ssx3_native_original_mul_f32(scale[0],factor);scale[1]=ssx3_native_original_mul_f32(scale[1],factor);
 font->scale_x=ssx3_native_original_mul_f32(scale[0],font->base_scale_x);
 font->scale_y=ssx3_native_original_mul_f32(scale[1],font->base_scale_y);
 float x=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(bounds[2],0.5f),position[0]);
 double yoffset=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(font->asset->line_height),scale[1]);
 yoffset=ssx3_native_pc24_mul_extended(yoffset,font->base_scale_y);
 yoffset=ssx3_native_pc24_mul_extended(yoffset,0.5f);
 yoffset=ssx3_native_pc24_add_memory_extended(yoffset,h->process->source_2fba18);
 float y=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(yoffset,position[1]));
 uint16_t wide[32];for(int i=0;i<n;i++)wide[i]=(uint8_t)text[i];wide[n]=0;
 float width=ssx3_native_font_measure16(font,font->scale_x,font->scale_y,wide,NULL,0);
 x=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_mul_pair_extended(width,0.5f),x));
 ssx3_native_font_draw8(r,banks,font,x,y,(const uint8_t *)text);
 font->scale_x=font->base_scale_x;font->scale_y=font->base_scale_y;
 return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}
