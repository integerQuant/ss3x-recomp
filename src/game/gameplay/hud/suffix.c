#include "gameplay/hud/draw.h"
#include "gameplay/hud/layout.h"
#include "gameplay/hud/quad.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "services/modes/game_mode.h"
#include "rendering/fonts/font_resource.h"
#include "rendering/fonts/font_draw.h"
#include "player/state/owner.h"
#include "gameplay/views/layout.h"
#include "frontend/ui/textures.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int layout_quad(struct ssx3_hud_notice *h,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,unsigned index,const struct ssx3_ui_texture_element *texture,
 float factor,int scaled,const float color[4],int go_alpha,const struct ssx3_hud_draw_scope *scope)
{
 const struct ssx3_hud_layout *layout=&scope->layouts[index];
 float position[2]={ssx3_native_original_i32_f32(layout->position[0]),ssx3_native_original_i32_f32(layout->position[1])};
 float size[2];
 for(unsigned i=0;i<2;i++)size[i]=layout->size[i]>=0?ssx3_native_original_i32_f32(layout->size[i]):
  texture?texture->scale[i]:0.0f;
 float scale[2]={layout->scale[0],layout->scale[1]};
 if(scaled){scale[0]=ssx3_native_original_mul_f32(scale[0],factor);scale[1]=ssx3_native_original_mul_f32(scale[1],factor);}
 for(unsigned i=0;i<2;i++){
  int alignment=i?layout->vertical:layout->horizontal;
  if(alignment>=0){double extent=ssx3_native_pc24_mul_pair_extended(scale[i],size[i]);
   if(!alignment)extent=ssx3_native_pc24_mul_extended(extent,0.5f);
   position[i]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(extent,position[i]));
  }
 }
 float drawn_color[4];memcpy(drawn_color,color,sizeof drawn_color);
 if(go_alpha){double a=ssx3_native_pc24_sub_extended(h->source_3c0,h->process->source_2fb9fc);
  a=ssx3_native_pc24_divide_memory(a,h->process->source_2fb9fc);
  drawn_color[0]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(a,1.0f));
 }
 uint32_t sort=(uint32_t)(int32_t)layout->sort;
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|(sort<<26);
 return ssx3_hud_quad_draw(r,banks,texture,position,size,scale,drawn_color);
}

int ssx3_hud_notice_draw_icon(struct ssx3_hud_notice *h,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 if(!scope||!scope->layouts||!h||!h->game||!h->game->views||!h->process||!r||!r->current_draw_state||!banks)return EINVAL;
 const float *color=ssx3_native_original_compare_f32(h->phase,0.5f)==SSX3_NUM_GREATER?
  h->process->color_second:h->process->color_first;
 return layout_quad(h,r,banks,61,h->texture_slots[4],1.0f,0,color,0,scope);
}

int ssx3_hud_notice_draw_countdown(struct ssx3_hud_notice *h,int32_t ticks,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 if(!scope||!scope->layouts||!h||!h->game||!h->game->views||!h->process||!r||!r->current_draw_state||!banks)return EINVAL;
 if(ticks<=0)return 0;
 int32_t seconds=ticks/60,remainder=ticks%60;if(remainder)++seconds;
 if(seconds<0||seconds>=16||seconds+8>=80)return ERANGE;
 const struct ssx3_ui_texture_element *texture=h->number_slots[seconds];
 float fraction=ssx3_native_original_div_f32(ssx3_native_original_i32_f32(remainder),60.0f);
 float alpha=1.0f;
 enum ssx3_numeric_order cmp=ssx3_native_original_compare_f32(fraction,h->process->source_2fba08);
 if(cmp==SSX3_NUM_LESS)alpha=ssx3_native_original_div_f32(fraction,h->process->source_2fba08);
 else if(ssx3_native_original_compare_f32(fraction,h->process->source_2fba0c)==SSX3_NUM_GREATER){
  double v=ssx3_native_pc24_sub_extended(fraction,h->process->source_2fba0c);
  v=ssx3_native_pc24_divide_memory(v,h->process->source_2fba0c);
  alpha=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(v,1.0f));
 }
 double mix=ssx3_native_pc24_sub_extended(1.0f,h->process->source_2fba04);
 mix=ssx3_native_pc24_mul_extended(mix,fraction);
 float factor=ssx3_native_pc24_add_store(mix,h->process->source_2fba04);
 const struct ssx3_hud_layout *layout=&scope->layouts[seconds+8];
 float color[4];memcpy(color,layout->color,sizeof color);color[0]=alpha;
 return layout_quad(h,r,banks,(unsigned)seconds+8,texture,factor,1,color,0,scope);
}

int ssx3_hud_notice_draw_go(struct ssx3_hud_notice *h,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 if(!scope||!scope->layouts||!h||!h->game||!h->game->views||!h->process||!r||!r->current_draw_state||!banks)return EINVAL;
 const struct ssx3_hud_layout *layout=&scope->layouts[8];
 double mix=ssx3_native_pc24_sub_extended(1.0f,h->process->source_2fba00);
 mix=ssx3_native_pc24_mul_extended(mix,h->source_3c0);
 float factor=ssx3_native_pc24_add_store(mix,h->process->source_2fba00);
 return layout_quad(h,r,banks,8,h->number_slots[0],factor,1,layout->color,1,scope);
}

int ssx3_hud_notice_draw_view_icon(struct ssx3_hud_notice *h,unsigned view,unsigned row,unsigned slot,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 if(!scope||!scope->layouts||!h||!h->game||!h->game->views||!r||!r->current_draw_state||!banks)return EINVAL;
 const struct ssx3_hud_layout *layout=&scope->layouts[row];
 const struct ssx3_ui_texture_element *texture=h->texture_slots[slot];
 float position[2]={ssx3_native_original_i32_f32(layout->position[0]),ssx3_native_original_i32_f32(layout->position[1])};
 float size[2];for(unsigned i=0;i<2;i++)size[i]=layout->size[i]>=0?
  ssx3_native_original_i32_f32(layout->size[i]):texture?texture->scale[i]:0.0f;
 float scale[2]={layout->scale[0],layout->scale[1]};
 int horizontal=layout->horizontal;
 if(view&1u){position[0]=ssx3_native_original_sub_f32(640.0f,position[0]);if(!(view&2u))horizontal=-horizontal;}
 for(unsigned i=0;i<2;i++){
  int alignment=i?layout->vertical:horizontal;
  if(alignment>=0){double extent=ssx3_native_pc24_mul_pair_extended(scale[i],size[i]);
   if(!alignment)extent=ssx3_native_pc24_mul_extended(extent,0.5f);
   position[i]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(extent,position[i]));
  }
 }
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)layout->sort<<26);
 return ssx3_hud_quad_draw(r,banks,texture,position,size,scale,layout->color);
}

int ssx3_hud_notice_draw_stance_icon(struct ssx3_hud_notice *h,unsigned view,const struct ssx3_player *player,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 if(!scope||!scope->layouts||!h||!h->game||!h->game->views||!h->process||!player||!r||!r->current_draw_state||!banks)return EINVAL;
 const struct ssx3_hud_layout *layout=&scope->layouts[79];
 const struct ssx3_ui_texture_element *texture=h->number_slots[15];
 float position[2]={ssx3_native_original_i32_f32(layout->position[0]),ssx3_native_original_i32_f32(layout->position[1])};
 float size[2];for(unsigned i=0;i<2;i++)size[i]=layout->size[i]>=0?
  ssx3_native_original_i32_f32(layout->size[i]):texture?texture->scale[i]:0.0f;
 float scale[2]={layout->scale[0],layout->scale[1]};
 int horizontal=layout->horizontal;
 if(view&1u){position[0]=ssx3_native_original_sub_f32(640.0f,position[0]);if(!(view&2u))horizontal=-horizontal;}
 for(unsigned i=0;i<2;i++){
  int alignment=i?layout->vertical:horizontal;
  if(alignment>=0){double extent=ssx3_native_pc24_mul_pair_extended(scale[i],size[i]);
   if(!alignment)extent=ssx3_native_pc24_mul_extended(extent,0.5f);
   position[i]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(extent,position[i]));
  }
 }
 float color[4];memcpy(color,layout->color,sizeof color);
 if(player->current_stance==player->spawn_stance)color[0]=ssx3_native_original_mul_f32(color[0],h->process->source_2fb954);
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)layout->sort<<26);
 return ssx3_hud_quad_draw(r,banks,texture,position,size,scale,color);
}

int ssx3_hud_notice_draw_aaa_score(struct ssx3_hud_notice *h,unsigned view,const struct ssx3_player *player,
 const struct ssx3_hud_view_activation *activation,struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 if(!scope||!scope->layouts||!h||!h->game||!h->game->process||!h->game->views||!h->process||!player||!activation||!r||!r->current_draw_state||!banks)return EINVAL;
 const struct ssx3_hud_layout *layout=&scope->layouts[66];
 const struct ssx3_ui_texture_element *texture=h->texture_slots[8];
 float position[2]={ssx3_native_original_i32_f32(layout->position[0]),ssx3_native_original_i32_f32(layout->position[1])};
 float size[2];for(unsigned j=0;j<2;j++)size[j]=layout->size[j]>=0?
  ssx3_native_original_i32_f32(layout->size[j]):texture?texture->scale[j]:0.0f;
 float scale[2]={layout->scale[0],layout->scale[1]};int horizontal=layout->horizontal;
 if(view&1u){position[0]=ssx3_native_original_sub_f32(640.0f,position[0]);if(!(view&2u))horizontal=-horizontal;}
 for(unsigned j=0;j<2;j++){
  int alignment=j?layout->vertical:horizontal;
  if(alignment>=0){double extent=ssx3_native_pc24_mul_pair_extended(scale[j],size[j]);
   if(!alignment)extent=ssx3_native_pc24_mul_extended(extent,0.5f);
   position[j]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(extent,position[j]));
  }
 }
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)layout->sort<<26);
 int e=ssx3_hud_quad_draw(r,banks,texture,position,size,scale,layout->color);if(e)return e;
 struct ssx3_native_game_process_context *p=h->game->process;
 if(!p->frontend||!p->frontend->services)return ENODATA;
 int present=0;e=ssx3_game_services_kind_access(p->frontend->services,0,&present);if(e)return e;
 if(player->selection_index<0||player->selection_index>=10)return ERANGE;
 int32_t result=p->game_mode.results[player->selection_index];int category=p->game_mode.selection.category;
 char text[64];int n;
 if(category==0||category==5){
  float ticks=ssx3_native_original_i32_f32(result);
  uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(ticks,0x1.111112p-6f));
  int32_t seconds;memcpy(&seconds,&bits,sizeof seconds);
  n=snprintf(text,sizeof text,"%02d:%02d:%02d",seconds/3600,(seconds%3600)/60,seconds%60);
 }else{
  uint32_t sum=(uint32_t)result+(uint32_t)activation->source_7c;int32_t total;memcpy(&total,&sum,sizeof total);
  n=snprintf(text,sizeof text,"%d",total);
 }
 if(n<0||(size_t)n>=sizeof text)return EOVERFLOW;
 if(!h->hud_font||!h->hud_font->constructed)return ENODATA;
 struct ssx3_native_font_instance *font=&h->hud_font->style;
 position[0]=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(size[0],0.5f),position[0]);
 position[1]=ssx3_native_original_add_f32(position[1],size[1]);
 scale[0]=ssx3_native_original_mul_f32(scale[0],h->process->source_2fbb9c);
 scale[1]=ssx3_native_original_mul_f32(scale[1],h->process->source_2fbb9c);
 font->scale_x=ssx3_native_original_mul_f32(scale[0],font->base_scale_x);
 font->scale_y=ssx3_native_original_mul_f32(scale[1],font->base_scale_y);
 memcpy(font->color,h->process->aaa_text_color,sizeof font->color);
 ssx3_native_font_draw8(r,banks,font,position[0],position[1],(const uint8_t *)text);
 font->scale_x=font->base_scale_x;font->scale_y=font->base_scale_y;
 return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}
