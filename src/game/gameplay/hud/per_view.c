#include "gameplay/hud/notice.h"
#include "gameplay/hud/draw.h"
#include "gameplay/hud/layout.h"
#include "gameplay/hud/rank_layout.h"
#include "gameplay/hud/quad.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "rendering/renderer/internal.h"
#include "frontend/ui/textures.h"
#include "rendering/commands/strip_producer.h"
#include <string.h>
#include "gameplay/session/owner.h"
#include "gameplay/course/course.h"
#include "gameplay/course/course_requests.h"
#include "services/process/game_process_context.h"
#include "gameplay/views/layout.h"
#include "services/game/game_configuration.h"
#include "services/modes/game_mode.h"
#include "player/manager/manager.h"
#include "scripts/world/process.h"
#include "frontend/mountain/map.h"
#include "player/state/owner.h"
#include "gameplay/metrics/metrics.h"
#include "rendering/fonts/font_resource.h"
#include "rendering/fonts/font_draw.h"
#include "rendering/fonts/font_measure.h"
#include <xmmintrin.h>
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>

static float hud_wave(const struct ssx3_player_process *process,float ratio,float amount)
{
 double angle=ssx3_native_pc24_mul_pair_extended(ratio,0x1.921fb6p+11f);
 angle=ssx3_native_pc24_divide_memory(angle,0x1.921fb6p+1f);
 uint32_t index=ssx3_native_pc24_integer_low_word(angle)&511u;
 double square=ssx3_native_pc24_mul_pair_extended(ratio,ratio);
 double envelope=ssx3_native_pc24_subtract_reverse_memory(square,1.0f);
 envelope=ssx3_native_pc24_mul_extended(envelope,process->sine_table[index]);
 envelope=ssx3_native_pc24_mul_extended(envelope,amount);
 return ssx3_native_pc24_add_store(envelope,1.0f);
}

static int hud_effect_icon(struct ssx3_hud_notice *h,unsigned view,unsigned row,unsigned slot,float factor,
 const float *override,struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 const struct ssx3_hud_layout *layout=&scope->layouts[row];const struct ssx3_ui_texture_element *texture=h->texture_slots[slot];
 float position[2]={ssx3_native_original_i32_f32(layout->position[0]),ssx3_native_original_i32_f32(layout->position[1])};
 float size[2];for(unsigned j=0;j<2;j++)size[j]=layout->size[j]>=0?
  ssx3_native_original_i32_f32(layout->size[j]):texture?texture->scale[j]:0.0f;
 float sx=ssx3_native_original_mul_f32(layout->scale[0],factor),sy=ssx3_native_original_mul_f32(layout->scale[1],factor);
 size[0]=ssx3_native_original_mul_f32(size[0],sx);size[1]=ssx3_native_original_mul_f32(size[1],sy);
 const float scale[2]={1.0f,1.0f};
 int horizontal=layout->horizontal;
 if(view&1u){position[0]=ssx3_native_original_sub_f32(640.0f,position[0]);if(!(view&2u))horizontal=-horizontal;}
 for(unsigned j=0;j<2;j++){
  int alignment=j?layout->vertical:horizontal;
  if(alignment>=0){double extent=ssx3_native_pc24_mul_pair_extended(size[j],scale[j]);
   if(!alignment)extent=ssx3_native_pc24_mul_extended(extent,0.5f);
   position[j]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(extent,position[j]));
  }
 }
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)layout->sort<<26);
 return ssx3_hud_quad_draw(r,banks,texture,position,size,scale,override?override:layout->color);
}

static int hud_interpolated_text(struct ssx3_hud_notice *h,unsigned view,unsigned first,unsigned second,float phase,
 const char *text,const float *adjust,const float *override,float *bounds,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 if(!h->hud_font||!h->hud_font->constructed||!text||first>=80||second>=80)return ENODATA;
 struct ssx3_native_font_instance *font=&h->hud_font->style;uint16_t wide[256];size_t n=0;
 font->scale_x=font->base_scale_x;font->scale_y=font->base_scale_y;
 while(text[n]){if(n>=255)return EOVERFLOW;wide[n]=(uint8_t)text[n];++n;}wide[n]=0;
 float measured[4];(void)ssx3_native_font_measure16(font,font->base_scale_x,font->base_scale_y,wide,measured,0);
 const struct ssx3_hud_layout *layouts[2]={&scope->layouts[first],&scope->layouts[second]};
 float position[2][2],scale[2][2];
 for(unsigned k=0;k<2;k++){
  const struct ssx3_hud_layout *layout=layouts[k];
  position[k][0]=ssx3_native_original_i32_f32(layout->position[0]);position[k][1]=ssx3_native_original_i32_f32(layout->position[1]);
  for(unsigned j=0;j<2;j++)scale[k][j]=adjust?ssx3_native_original_mul_f32(layout->scale[j],adjust[j]):layout->scale[j];
  int horizontal=layout->horizontal;
  if(view&1u){position[k][0]=ssx3_native_original_sub_f32(640.0f,position[k][0]);if(!(view&2u))horizontal=-horizontal;}
  for(unsigned j=0;j<2;j++){
   float extent=ssx3_native_original_mul_f32(measured[j+2],scale[k][j]);int alignment=j?layout->vertical:horizontal;
   if(alignment>=0){double x=ssx3_native_pc24_load_extended(extent);if(!alignment)x=ssx3_native_pc24_mul_extended(x,0.5f);
    position[k][j]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(x,position[k][j]));}
  }
 }
 float xy[2],result_scale[2];
 for(unsigned j=0;j<2;j++){
  float d=ssx3_native_original_sub_f32(scale[1][j],scale[0][j]);d=ssx3_native_original_mul_f32(d,phase);
  result_scale[j]=ssx3_native_original_add_f32(scale[0][j],d);
  d=ssx3_native_original_sub_f32(position[1][j],position[0][j]);d=ssx3_native_original_mul_f32(d,phase);
  xy[j]=ssx3_native_original_add_f32(position[0][j],d);
 }
 if(bounds){bounds[0]=xy[0];bounds[1]=xy[1];bounds[2]=ssx3_native_original_mul_f32(result_scale[0],measured[2]);bounds[3]=ssx3_native_original_mul_f32(result_scale[1],measured[3]);}
 float color[4];
 if(override){memcpy(color,override,sizeof color);double alpha=ssx3_native_pc24_sub_extended(1.0f,phase);color[0]=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(alpha,color[0]));}
 else {
  __m128 from=_mm_loadu_ps(layouts[0]->color),to=_mm_loadu_ps(layouts[1]->color);
  _mm_storeu_ps(color,_mm_add_ps(_mm_mul_ps(_mm_sub_ps(to,from),_mm_set1_ps(phase)),from));color[0]=0.0f;
 }
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)scope->layouts[26].sort<<26);
 memcpy(font->color,color,sizeof font->color);
 font->scale_x=ssx3_native_original_mul_f32(result_scale[0],font->base_scale_x);
 font->scale_y=ssx3_native_original_mul_f32(result_scale[1],font->base_scale_y);
 ssx3_native_font_draw8(r,banks,font,xy[0],xy[1],(const uint8_t *)text);
 font->scale_x=font->base_scale_x;font->scale_y=font->base_scale_y;
 return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}

static int hud_centered_stars(struct ssx3_hud_notice *h,unsigned view,int32_t count,const float center[2],float factor,float alpha,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 if(count<=0)return 0;if(count>5)return ENOTSUP;
 const struct ssx3_hud_layout *layout=&scope->layouts[16];const struct ssx3_ui_texture_element *texture=h->texture_slots[3];
 float size[2];for(unsigned j=0;j<2;j++)size[j]=layout->size[j]>=0?ssx3_native_original_i32_f32(layout->size[j]):texture?texture->scale[j]:0.0f;
 float scale[2]={ssx3_native_original_mul_f32(layout->scale[0],factor),ssx3_native_original_mul_f32(layout->scale[1],factor)};
 float n=ssx3_native_original_i32_f32(count),previous=ssx3_native_original_i32_f32(count-1);
 double span=ssx3_native_pc24_mul_pair_extended(n,size[0]);double gaps=ssx3_native_pc24_mul_pair_extended(previous,h->process->source_2fb9cc);
 span=ssx3_native_pc24_add_registers(span,gaps);span=ssx3_native_pc24_mul_extended(span,scale[0]);span=ssx3_native_pc24_mul_extended(span,0.5f);
 float position[2]={ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(span,center[0])),0};
 double height=ssx3_native_pc24_mul_pair_extended(scale[1],size[1]);height=ssx3_native_pc24_mul_extended(height,0.5f);
 position[1]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(height,center[1]));
 double step=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(h->process->source_2fb9cc),ssx3_native_pc24_load_extended(size[0]));
 float advance=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(step,scale[0]));
 float color[4];memcpy(color,h->process->star_colors[count-1],sizeof color);color[0]=ssx3_native_original_mul_f32(color[0],alpha);
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)layout->sort<<26);
 for(int32_t j=0;j<count;j++){int e=ssx3_hud_quad_draw(r,banks,texture,position,size,scale,color);if(e)return e;position[0]=ssx3_native_original_add_f32(position[0],advance);}
 (void)view;return 0;
}

static int hud_combo_summary(struct ssx3_hud_notice *h,unsigned view,const struct ssx3_rider_hud_effect *effect,
 float ratio,int money,struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 struct ssx3_native_font_instance *font=&h->hud_font->style;font->shadow_x=font->shadow_y=0;
 float color[4];memcpy(color,scope->layouts[2].color,sizeof color);float pulse=1.0f;
 if(ssx3_native_original_compare_f32(ratio,h->process->source_2fbb24)==SSX3_NUM_LESS){
  float t=ssx3_native_original_div_f32(ratio,h->process->source_2fbb24);
  pulse=hud_wave(&h->game->process->player,t,h->process->source_2fbb20);memcpy(color,h->process->combo_overlay_color,sizeof color);
 }
 float scale[2]={pulse,pulse};char amount[130];
 if(money){int e=ssx3_hud_currency_format(h,effect->value,amount);if(e)return e;}
 else {int n=snprintf(amount,sizeof amount,"%s",effect->text);if(n<0||(size_t)n>=sizeof amount)return EOVERFLOW;}
 float bounds[4];int e=hud_interpolated_text(h,view,2,17,ratio,amount,scale,color,bounds,r,banks,scope);if(e)return e;
 if(ssx3_native_original_compare_f32(ratio,h->process->source_2fbb3c)==SSX3_NUM_LESS){
  if(ssx3_native_original_compare_f32(ratio,h->process->source_2fbb38)==SSX3_NUM_GREATER){
   double numerator=ssx3_native_pc24_sub_extended(ratio,h->process->source_2fbb38);
   double denominator=ssx3_native_pc24_sub_extended(h->process->source_2fbb3c,h->process->source_2fbb38);
   double fade=ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_divide_registers(numerator,denominator),1.0f);
   color[0]=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(fade,color[0]));
  }
  char combo[32];int n=snprintf(combo,sizeof combo,"%dX Combo",effect->subject);if(n<0||(size_t)n>=sizeof combo)return EOVERFLOW;
  float offset[2]={0.0f,-bounds[3]};e=ssx3_hud_draw_layout_text(h,r,banks,scope,h->hud_font,2,combo,(uint8_t)view,scale,offset,color,NULL,127,127);if(e)return e;
 }
 font->shadow_x=font->shadow_y=2;return 0;
}

static int hud_timed_display(struct ssx3_hud_notice *h,unsigned view,int32_t kind,int32_t value,float ratio,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 float pulse=1.0f;
 if(ssx3_native_original_compare_f32(ratio,h->process->source_2fbb80)==SSX3_NUM_LESS){
  float t=ssx3_native_original_div_f32(ratio,h->process->source_2fbb80);
  pulse=hud_wave(&h->game->process->player,t,h->process->source_2fbb84);
 }
 unsigned row=kind==41?65:64,slot=kind==41?7:6;
 const struct ssx3_hud_layout *layout=&scope->layouts[row];const struct ssx3_ui_texture_element *texture=h->texture_slots[slot];
 float pos[2]={ssx3_native_original_i32_f32(layout->position[0]),ssx3_native_original_i32_f32(layout->position[1])};
 float size[2];for(unsigned j=0;j<2;j++)size[j]=layout->size[j]>=0?ssx3_native_original_i32_f32(layout->size[j]):texture?texture->scale[j]:0.0f;
 float icon_scale[2]={ssx3_native_original_mul_f32(layout->scale[0],pulse),ssx3_native_original_mul_f32(layout->scale[1],pulse)};
 size[0]=ssx3_native_original_mul_f32(size[0],icon_scale[0]);size[1]=ssx3_native_original_mul_f32(size[1],icon_scale[1]);
 int horizontal=layout->horizontal;
 if(view&1u){pos[0]=ssx3_native_original_sub_f32(640.0f,pos[0]);if(!(view&2u))horizontal=-horizontal;}
 for(unsigned j=0;j<2;j++){int alignment=j?layout->vertical:horizontal;if(alignment>=0){
  double extent=ssx3_native_pc24_mul_pair_extended(size[j],1.0f);if(!alignment)extent=ssx3_native_pc24_mul_extended(extent,0.5f);
  pos[j]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(extent,pos[j]));}}
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)layout->sort<<26);
 const float unit[2]={1,1};int e=ssx3_hud_quad_draw(r,banks,texture,pos,size,unit,layout->color);if(e)return e;
 float x=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(size[0],0.5f),pos[0]);
 float y=ssx3_native_original_add_f32(pos[1],size[1]);
 float sx=ssx3_native_original_mul_f32(h->process->source_2fbb88,icon_scale[0]);
 float sy=ssx3_native_original_mul_f32(h->process->source_2fbb88,icon_scale[1]);
 const float *color=kind==41?h->process->timed_color:h->process->opponent_colors[kind==43?(value<0?2:0):(value<0?0:2)];
 struct ssx3_native_font_instance *font=&h->hud_font->style;
 if(kind==43){
  char number[32];int n=snprintf(number,sizeof number,value<0?"%d":"+%d",value);if(n<0||(size_t)n>=sizeof number)return EOVERFLOW;
  font->scale_x=ssx3_native_original_mul_f32(sx,font->base_scale_x);font->scale_y=ssx3_native_original_mul_f32(sy,font->base_scale_y);
  memcpy(font->color,color,sizeof font->color);uint16_t wide[32];for(int j=0;j<=n;j++)wide[j]=(uint8_t)number[j];
  float measured=ssx3_native_font_measure16(font,font->scale_x,font->scale_y,wide,NULL,0);
  double half=ssx3_native_pc24_mul_pair_extended(measured,0.5f);
  float left=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(half,x));
  ssx3_native_font_draw8(r,banks,font,left,y,(const uint8_t *)number);
  font->scale_x=ssx3_native_original_mul_f32(1.0f,font->base_scale_x);font->scale_y=ssx3_native_original_mul_f32(1.0f,font->base_scale_y);
  return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
 }
 float height=ssx3_native_original_mul_f32(ssx3_native_original_i32_f32(h->hud_font->data.line_height),font->base_scale_y);(void)height;
 double gap=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(h->source_16c),ssx3_native_pc24_load_extended(4.0f));
 double gaps=ssx3_native_pc24_sub_extended(3.0f,1.0f);gaps=ssx3_native_pc24_mul_registers(gap,gaps);
 double width=ssx3_native_pc24_mul_pair_extended(3.0f,h->source_170);width=ssx3_native_pc24_add_registers(gaps,width);
 width=ssx3_native_pc24_mul_extended(width,sx);width=ssx3_native_pc24_mul_extended(width,0.5f);
 x=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(width,x));
 font->scale_x=ssx3_native_original_mul_f32(sx,font->base_scale_x);font->scale_y=ssx3_native_original_mul_f32(sy,font->base_scale_y);memcpy(font->color,color,sizeof font->color);
 uint8_t sign[2]={(uint8_t)(value<0?'-':'+'),0};ssx3_native_font_draw8(r,banks,font,x,y,sign);
 if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
 x=ssx3_native_original_add_f32(x,h->source_174);
 uint32_t magnitude=value<0?0u-(uint32_t)value:(uint32_t)value;int32_t signed_value;memcpy(&signed_value,&magnitude,4);
 int32_t values[3]={signed_value/3600,(signed_value%3600)/60,(signed_value%3600)%60};char text[3][4];
 for(unsigned j=0;j<3;j++){int n=snprintf(text[j],sizeof text[j],"%02d",values[j]);if(n<0||n>=4)return EOVERFLOW;}
 float digit_step=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(h->source_170),ssx3_native_pc24_load_extended(2.0f)),sx));
 float separator_step=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(h->source_16c),ssx3_native_pc24_load_extended(2.0f)),sx));
 float one=ssx3_native_original_mul_f32(sx,h->source_178);
 for(unsigned j=0;j<3;j++){
  if(j){if(!h->source_430)return ENODATA;ssx3_native_font_draw8(r,banks,font,x,y,(const uint8_t *)h->source_430);if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;x=ssx3_native_original_add_f32(x,separator_step);}
  float d=0;if(text[j][0]=='1')d=ssx3_native_original_add_f32(d,one);if(text[j][1]=='1')d=ssx3_native_original_add_f32(d,one);
  ssx3_native_font_draw8(r,banks,font,ssx3_native_original_add_f32(x,d),y,(const uint8_t *)text[j]);if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
  x=ssx3_native_original_add_f32(x,digit_step);
 }
 return 0;
}

static int hud_event_marker(struct ssx3_hud_notice *h,struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_hud_draw_scope *scope)
 {
 struct ssx3_hud_notice_process *p=h->process;
 if(!(p->event_marker_initialized&1u)){p->event_marker_initialized|=1u;p->event_marker_scale[0]=p->event_marker_scale[1]=1.0f;}
 if(!(p->event_marker_initialized&2u)){p->event_marker_initialized|=2u;p->event_marker_inset[0]=p->event_marker_inset[1]=6.0f;}
 if(!(p->event_marker_initialized&4u)){p->event_marker_initialized|=4u;p->event_marker_size[0]=p->event_marker_size[1]=34.0f;}
 float half_y=ssx3_native_original_mul_f32(p->event_marker_size[1],0.5f);
 float half_x=ssx3_native_original_mul_f32(p->event_marker_size[0],0.5f);
 float center_offset[2];center_offset[1]=ssx3_native_original_add_f32(p->event_marker_inset[1],half_y);
 center_offset[0]=ssx3_native_original_add_f32(p->event_marker_inset[0],half_x);
 const struct ssx3_hud_layout *layout=&scope->layouts[69];const struct ssx3_ui_texture_element *background=h->texture_slots[14];
 float position[2]={ssx3_native_original_i32_f32(layout->position[0]),ssx3_native_original_i32_f32(layout->position[1])};
 float size[2];for(unsigned j=0;j<2;j++)size[j]=layout->size[j]>=0?ssx3_native_original_i32_f32(layout->size[j]):background?background->scale[j]:0.0f;
 for(unsigned j=0;j<2;j++){int alignment=j?layout->vertical:layout->horizontal;if(alignment>=0){
  double extent=ssx3_native_pc24_mul_pair_extended(size[j],p->event_marker_scale[j]);if(!alignment)extent=ssx3_native_pc24_mul_extended(extent,0.5f);
  position[j]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(extent,position[j]));}}
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)layout->sort<<26);
 int e=ssx3_hud_quad_draw(r,banks,background,position,size,p->event_marker_scale,layout->color);if(e)return e;
 struct ssx3_native_game_process_context *process=h->game->process;if(!process->frontend||!process->frontend->services)return ENODATA;
 int32_t ignored;int marked;e=ssx3_game_services_hud_event_status(process->frontend->services,h->source_18c,&ignored,&marked);if(e)return e;
 float icon[2];icon[1]=ssx3_native_original_add_f32(p->event_marker_inset[1],position[0]);
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)((int32_t)layout->sort+1)<<26);
 icon[0]=ssx3_native_original_add_f32(p->event_marker_inset[0],position[0]);
 e=ssx3_hud_quad_draw(r,banks,h->texture_slots[15],icon,p->event_marker_size,p->event_marker_scale,p->event_marker_colors[marked?0:1]);if(e)return e;
 struct ssx3_native_font_instance *font=&h->hud_font->style;
 double half_height=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(h->hud_font->data.line_height),font->base_scale_y);
 half_height=ssx3_native_pc24_mul_extended(half_height,p->source_2fbbd0);half_height=ssx3_native_pc24_mul_extended(half_height,0.5f);
 float half=ssx3_native_pc24_store_extended(half_height);
 if(!process->game_mode.prepared)return ENODATA;int32_t index=-1;
 for(int32_t j=0;j<88;j++)if(process->game_mode.map_catalog.descriptor_ids[j]==h->source_18c){index=j;break;}
 memcpy(font->color,p->event_marker_colors[2],sizeof font->color);
 font->scale_x=ssx3_native_original_mul_f32(p->source_2fbbd0,font->base_scale_x);font->scale_y=ssx3_native_original_mul_f32(p->source_2fbbd0,font->base_scale_y);
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)((int32_t)layout->sort+3)<<26);
 double height=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(position[1]),ssx3_native_pc24_load_extended(center_offset[1]));
 float y=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(height,half));
 float x=ssx3_native_original_add_f32(center_offset[0],position[0]);
 char text[16];int n=snprintf(text,sizeof text,"%d",index+1);if(n<0||(size_t)n>=sizeof text)return EOVERFLOW;
 uint16_t wide[16];for(int j=0;j<=n;j++)wide[j]=(uint8_t)text[j];
 float text_width=ssx3_native_font_measure16(font,font->scale_x,font->scale_y,wide,NULL,0);
 float left=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_mul_pair_extended(text_width,0.5f),x));
 ssx3_native_font_draw8(r,banks,font,left,y,(const uint8_t *)text);
 font->scale_x=font->base_scale_x;font->scale_y=font->base_scale_y;
 return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}

static void hud_rank_anchor(const struct ssx3_hud_layout *layout,unsigned view,const float size[2],float out[2])
{
 out[0]=ssx3_native_original_i32_f32(layout->position[0]);out[1]=ssx3_native_original_i32_f32(layout->position[1]);
 int horizontal=layout->horizontal;if(view&1u){out[0]=ssx3_native_original_sub_f32(640.0f,out[0]);if(!(view&2u))horizontal=-horizontal;}
 for(unsigned j=0;j<2;j++){int alignment=j?layout->vertical:horizontal;if(alignment>=0){
  double extent=ssx3_native_pc24_mul_pair_extended(size[j],1.0f);if(!alignment)extent=ssx3_native_pc24_mul_extended(extent,0.5f);
  out[j]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(extent,out[j]));}}
}
static void hud_rank_size(const struct ssx3_hud_layout *layout,const struct ssx3_ui_texture_element *texture,float out[2])
{
 for(unsigned j=0;j<2;j++)out[j]=layout->size[j]>=0?ssx3_native_original_i32_f32(layout->size[j]):texture?texture->scale[j]:0.0f;
}
static int hud_rank_display(struct ssx3_hud_notice *h,unsigned view,const struct ssx3_player *player,
 const struct ssx3_hud_view_activation *v,struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 int32_t rank=player->course_rank_164;if(rank<0||rank>=6)return ENODATA;
 const struct ssx3_hud_layout *outer=&scope->layouts[24],*rank_layout=&ssx3_hud_rank_layout[rank];
 float color[4];memcpy(color,rank_layout->color,sizeof color);float factor=1.0f;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(v->source_48,0.0f);
 if(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER){
  if(rank==0)factor=hud_wave(&h->game->process->player,v->source_48,h->process->source_2fb878);
  else {double f=ssx3_native_pc24_sub_extended(1.0f,h->process->source_2fb87c);
   f=ssx3_native_pc24_mul_extended(f,v->source_48);f=ssx3_native_pc24_add_memory_extended(f,h->process->source_2fb87c);
   color[0]=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(f,color[0]));}
 }
 float fixed[2],number[2],slash[2],last[2];
 hud_rank_size(&ssx3_hud_rank_layout[6],NULL,fixed);
 fixed[0]=ssx3_native_original_mul_f32(fixed[0],outer->scale[0]);fixed[1]=ssx3_native_original_mul_f32(fixed[1],outer->scale[1]);
 const struct ssx3_ui_texture_element *number_texture=h->number_slots[4+rank];hud_rank_size(rank_layout,number_texture,number);
 number[0]=ssx3_native_original_mul_f32(number[0],outer->scale[0]);number[1]=ssx3_native_original_mul_f32(number[1],outer->scale[1]);
 float combined[2]={ssx3_native_original_add_f32(number[0],fixed[0]),number[1]},anchor[2];hud_rank_anchor(outer,view,combined,anchor);
 float first[2]={ssx3_native_original_add_f32(anchor[0],number[0]),ssx3_native_original_add_f32(anchor[1],fixed[1])};
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)outer->sort<<26);
 hud_rank_size(&ssx3_hud_rank_layout[7],NULL,slash);slash[0]=ssx3_native_original_mul_f32(slash[0],outer->scale[0]);slash[1]=ssx3_native_original_mul_f32(slash[1],outer->scale[1]);
 const float unit[2]={1,1};int e=ssx3_hud_quad_draw(r,banks,h->number_slots[14],first,slash,unit,ssx3_hud_rank_layout[7].color);if(e)return e;
 first[0]=ssx3_native_original_add_f32(first[0],slash[0]);hud_rank_size(&ssx3_hud_rank_layout[8],NULL,last);
 struct ssx3_native_game_process_context *process=h->game->process;if(!process->frontend||!process->frontend->services)return ENODATA;
 int present=0;e=ssx3_game_services_kind_access(process->frontend->services,0,&present);if(e)return e;
 int32_t total=process->game_mode.selection.total;if(total< -3||total>12)return ENODATA;
 e=ssx3_hud_quad_draw(r,banks,h->number_slots[3+total],first,last,unit,ssx3_hud_rank_layout[8].color);if(e)return e;
 if(memcmp(&factor,&unit[0],sizeof factor)!=0){for(unsigned j=0;j<2;j++){
  number[j]=ssx3_native_original_mul_f32(number[j],factor);fixed[j]=ssx3_native_original_mul_f32(fixed[j],factor);combined[j]=ssx3_native_original_mul_f32(combined[j],factor);}}
 hud_rank_anchor(outer,view,combined,anchor);
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)outer->sort<<26);
 e=ssx3_hud_quad_draw(r,banks,number_texture,anchor,number,unit,color);if(e)return e;
 float suffix[2]={ssx3_native_original_add_f32(anchor[0],number[0]),anchor[1]};
 e=ssx3_hud_quad_draw(r,banks,h->number_slots[10+(rank>3?3:rank)],suffix,fixed,unit,color);if(e)return e;
 order=ssx3_native_original_compare_f32(v->source_4c,0.0f);
 if(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER){
  r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)((int32_t)outer->sort-1)<<26);
  e=ssx3_hud_meter_glow(h,r,banks,color,anchor[0],anchor[1],number[0],number[1],v->source_4c,h->process->source_2fb88c,h->process->source_2fb88c,h->process->source_2fb890,h->process->source_2fb894);if(e)return e;
  e=ssx3_hud_meter_glow(h,r,banks,color,suffix[0],suffix[1],fixed[0],fixed[1],v->source_4c,h->process->source_2fb88c,h->process->source_2fb88c,h->process->source_2fb890,h->process->source_2fb894);if(e)return e;
 }
 return 0;
}

static int hud_score_list_rect(struct ssx3_hud_notice *h,struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const float position[2],const float size[2])
{
 const float *color=h->process->score_list_highlight;
 int32_t alpha=(int32_t)ssx3_native_original_ui_color_128(color[0]);
 int32_t red=(int32_t)ssx3_native_original_ui_color_128(color[1]);
 int32_t green=(int32_t)ssx3_native_original_ui_color_128(color[2]);
 int32_t blue=(int32_t)ssx3_native_original_ui_color_128(color[3]);
 float right=ssx3_native_original_mul_add_f32(1.0f,size[0],position[0]),bottom=ssx3_native_original_mul_add_f32(1.0f,size[1],position[1]);
 struct ssx3_native_strip_vertex vertices[4]={
  {0,0,red,green,blue,alpha,{position[0],position[1],0}},{0,0,red,green,blue,alpha,{right,position[1],0}},
  {0,0,red,green,blue,alpha,{position[0],bottom,0}},{0,0,red,green,blue,alpha,{right,bottom,0}}};
 uint16_t none=UINT16_MAX;memcpy(&r->current_draw_state->texture_id[0],&none,sizeof none);
 ssx3_native_produce_strip(r,banks,4,vertices);return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}
static int hud_score_list(struct ssx3_hud_notice *h,struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 const struct ssx3_hud_layout *layout=&scope->layouts[23];struct ssx3_hud_notice_process *p=h->process;
 struct ssx3_native_font_instance *font=&h->hud_font->style;
 float x=ssx3_native_original_i32_f32(layout->position[0]),y=ssx3_native_original_i32_f32(layout->position[1]);
 double line=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(h->hud_font->data.line_height),font->base_scale_y);
 float line_height=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(line,layout->scale[1]));
 x=ssx3_native_original_add_f32(x,p->source_339884);y=ssx3_native_original_add_f32(y,p->source_339884);
 memcpy(font->color,layout->color,sizeof font->color);
 font->scale_x=ssx3_native_original_mul_f32(layout->scale[0],font->base_scale_x);font->scale_y=ssx3_native_original_mul_f32(layout->scale[1],font->base_scale_y);
 float score_x=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(layout->scale[0],p->source_2fba38),x),score_y=y;
 for(unsigned j=0;j<3;j++){
  r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)layout->sort<<26);
  float draw_x=ssx3_native_original_add_f32(score_x,h->score_lines[j].right_offset);
  ssx3_native_font_draw8(r,banks,font,draw_x,score_y,(const uint8_t *)h->score_lines[j].text);
  if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
  double step=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(p->source_339884),ssx3_native_pc24_load_extended(p->source_339884));
  step=ssx3_native_pc24_add_memory_extended(step,score_y);score_y=ssx3_native_pc24_add_store(step,line_height);
 }
 const char *suffix[3]={"ST","ND","RD"};float small[2]={ssx3_native_original_mul_f32(layout->scale[0],p->source_2fba2c),ssx3_native_original_mul_f32(layout->scale[1],p->source_2fba2c)};
 float label_y=y;
 for(unsigned j=0;j<3;j++){
  r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)layout->sort<<26);
  font->scale_x=ssx3_native_original_mul_f32(layout->scale[0],font->base_scale_x);font->scale_y=ssx3_native_original_mul_f32(layout->scale[1],font->base_scale_y);
  if(h->score_lines[j].player<0){
   char ordinal[2]={(char)('1'+j),0};ssx3_native_font_draw8(r,banks,font,x,label_y,(const uint8_t *)ordinal);
   if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
   uint16_t wide[2]={(uint8_t)ordinal[0],0};float measured=ssx3_native_font_measure16(font,font->scale_x,font->scale_y,wide,NULL,0);
   double dx=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(measured),x);float sx=ssx3_native_pc24_add_store(dx,p->source_2fba30);
   font->scale_x=ssx3_native_original_mul_f32(small[0],font->base_scale_x);font->scale_y=ssx3_native_original_mul_f32(small[1],font->base_scale_y);
   float sy=ssx3_native_original_add_f32(label_y,p->source_2fba34);
   ssx3_native_font_draw8(r,banks,font,sx,sy,(const uint8_t *)suffix[j]);if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
  }else{
   struct ssx3_native_game_process_context *process=h->game->process;if(!process->frontend||!process->frontend->services)return ENODATA;
   char name[4];int e=ssx3_game_services_hud_player_name(process->frontend->services,(unsigned)h->score_lines[j].player,name);if(e)return e;
   ssx3_native_font_draw8(r,banks,font,x,label_y,(const uint8_t *)name);if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
   float pos[2]={ssx3_native_original_sub_f32(x,p->source_339884),ssx3_native_original_sub_f32(label_y,p->source_339884)};
   float twice=ssx3_native_original_add_f32(p->source_339884,p->source_339884);
   double w=ssx3_native_pc24_sub_extended(score_x,x);w=ssx3_native_pc24_add_memory_extended(w,h->score_max_width);
   float size[2]={ssx3_native_pc24_add_store(w,twice),ssx3_native_original_add_f32(twice,line_height)};
   r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)((int32_t)layout->sort-1)<<26);
   e=hud_score_list_rect(h,r,banks,pos,size);if(e)return e;
  }
  double step=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(p->source_339884),ssx3_native_pc24_load_extended(p->source_339884));
  step=ssx3_native_pc24_add_memory_extended(step,line_height);label_y=ssx3_native_pc24_add_store(step,label_y);
 }
 return 0;
}

static int hud_scattered_text(struct ssx3_hud_notice *h,unsigned view,int32_t kind,const char *text,float ratio,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 struct ssx3_native_font_instance *font=&h->hud_font->style;font->shadow_x=font->shadow_y=0;
 unsigned row=kind==39?13:kind==40?14:19;const struct ssx3_hud_layout *first=&scope->layouts[row],*second=&scope->layouts[20];
 float squared=ssx3_native_original_mul_f32(ratio,ratio);
 uint16_t wide[129];size_t length=0;while(length<128&&text[length]){wide[length]=(uint8_t)text[length];++length;}
 if(length==128)return ENODATA;wide[length]=0;
 float measured=ssx3_native_font_measure16(font,font->scale_x,font->scale_y,wide,NULL,0);
 float anchor[2][2];const struct ssx3_hud_layout *layouts[2]={first,second};
 for(unsigned k=0;k<2;k++){
  const struct ssx3_hud_layout *layout=layouts[k];anchor[k][0]=ssx3_native_original_i32_f32(layout->position[0]);anchor[k][1]=ssx3_native_original_i32_f32(layout->position[1]);
  int horizontal=layout->horizontal;if(view&1u){anchor[k][0]=ssx3_native_original_sub_f32(640.0f,anchor[k][0]);if(!(view&2u))horizontal=-horizontal;}
  for(unsigned j=0;j<2;j++){int alignment=j?layout->vertical:horizontal;if(alignment>=0){
   double extent=ssx3_native_pc24_mul_pair_extended(j?0.0f:measured,1.0f);if(!alignment)extent=ssx3_native_pc24_mul_extended(extent,0.5f);
   anchor[k][j]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(extent,anchor[k][j]));}}
 }
 float xy[2],scale[2];
 float dy=ssx3_native_original_sub_f32(anchor[1][1],anchor[0][1]);
 float dx=ssx3_native_original_sub_f32(anchor[1][0],anchor[0][0]);
 dy=ssx3_native_original_mul_f32(squared,dy);dx=ssx3_native_original_mul_f32(squared,dx);
 xy[1]=ssx3_native_original_add_f32(anchor[0][1],dy);xy[0]=ssx3_native_original_add_f32(anchor[0][0],dx);
 __m128 from=_mm_loadu_ps(first->color),to=_mm_loadu_ps(second->color);
 _mm_storeu_ps(font->color,_mm_add_ps(_mm_mul_ps(_mm_sub_ps(to,from),_mm_set1_ps(ratio)),from));
 dy=ssx3_native_original_sub_f32(second->scale[1],first->scale[1]);
 dx=ssx3_native_original_sub_f32(second->scale[0],first->scale[0]);
 dy=ssx3_native_original_mul_f32(ratio,dy);dx=ssx3_native_original_mul_f32(ratio,dx);
 scale[1]=ssx3_native_original_add_f32(first->scale[1],dy);scale[0]=ssx3_native_original_add_f32(first->scale[0],dx);
 font->scale_x=ssx3_native_original_mul_f32(scale[0],font->base_scale_x);font->scale_y=ssx3_native_original_mul_f32(scale[1],font->base_scale_y);
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)first->sort<<26);
 float advance_scale=ssx3_native_original_div_f32(font->scale_x,font->base_scale_x);
 int middle=(int)length/2,relative=-middle,remaining=middle;float pen=xy[0];
 for(size_t j=0;j<length;j++,relative++,remaining--){
  int8_t signed_byte;memcpy(&signed_byte,&text[j],1);int character=signed_byte;
  int multiplier=relative==0?1:relative<0?remaining:relative;
  int xoffset=((character&15)*multiplier&31)<<2;
  int yoffset=((((character>>1)&63)*multiplier*5&63)<<1);
  float glyph_dx=ssx3_native_original_i32_f32(xoffset),glyph_dy=ssx3_native_original_i32_f32(yoffset);
  glyph_dy=ssx3_native_original_negate_f32(glyph_dy);if(relative<0)glyph_dx=ssx3_native_original_negate_f32(glyph_dx);
  uint8_t glyph_text[2]={(uint8_t)text[j],0};
  float gy=ssx3_native_original_mul_add_f32(glyph_dy,ratio,xy[1]);float gx=ssx3_native_original_mul_add_f32(glyph_dx,ratio,pen);
  ssx3_native_font_draw8(r,banks,font,gx,gy,glyph_text);if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
  if(signed_byte<0){if((int32_t)signed_byte<font->asset->lookup.first)return ENODATA;return ENOTSUP;}
  const struct ssx3_native_glyph *glyph=ssx3_native_font_find_glyph(&font->asset->lookup,(uint16_t)signed_byte);
  if(!glyph)return ENODATA;
  float extent=ssx3_native_original_i32_f32((int32_t)glyph->offset_x+(int32_t)glyph->width);
  pen=ssx3_native_original_mul_add_f32(extent,advance_scale,pen);
 }
 font->shadow_x=font->shadow_y=2;return 0;
}

static int hud_combo_icon(struct ssx3_hud_notice *h,unsigned view,int32_t type,const float bounds[4],int small,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 const struct ssx3_hud_layout *layout=&scope->layouts[13];
 float size=small?ssx3_native_original_mul_f32(bounds[3],0x1.333334p+1f):bounds[3];
 float position[2]={ssx3_native_original_i32_f32(layout->position[0]),ssx3_native_original_i32_f32(layout->position[1])};
 double offset;
 if(small){double half=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(bounds[2]),2.0f);
  offset=ssx3_native_pc24_subtract_reverse_memory(half,h->process->source_2fbc2c);offset=ssx3_native_pc24_add_memory_extended(offset,0.0f);}
 else {offset=ssx3_native_pc24_sub_extended(h->process->source_2fbc30,bounds[2]);offset=ssx3_native_pc24_add_memory_extended(offset,h->process->source_339870);}
 float dx=ssx3_native_pc24_store_extended(offset);
 if(view)position[0]=ssx3_native_original_sub_f32(640.0f,position[0]);
 position[0]=ssx3_native_original_add_f32(position[0],dx);position[1]=ssx3_native_original_add_f32(position[1],0.0f);
 position[0]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_mul_pair_extended(size,1.0f),position[0]));
 double height=ssx3_native_pc24_mul_pair_extended(size,1.0f);height=ssx3_native_pc24_mul_extended(height,0.5f);
 position[1]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(height,position[1]));
 float dimensions[2]={size,size};const float scale[2]={1,1};
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)layout->sort<<26);
 int e=ssx3_hud_quad_draw(r,banks,h->texture_slots[9],position,dimensions,scale,layout->color);if(e)return e;
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)((int32_t)layout->sort+1)<<26);
 if((uint32_t)type<4u)return ssx3_hud_quad_draw(r,banks,h->texture_slots[13-(unsigned)type],position,dimensions,scale,layout->color);
 return 0;
}
static int hud_effect_three(struct ssx3_hud_notice *h,unsigned view,const struct ssx3_rider_hud_effect *effect,float ratio,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 float pulse=1.0f;const float *color=NULL;
 if(ssx3_native_original_compare_f32(ratio,1.0f)==SSX3_NUM_LESS){pulse=hud_wave(&h->game->process->player,ratio,h->process->source_2fbaf8);color=h->process->effect_three_color;}
 float scale[2]={pulse,pulse};
 float label_scale[2];label_scale[1]=ssx3_native_original_mul_f32(pulse,h->process->source_2fbc3c);
 label_scale[0]=ssx3_native_original_mul_f32(pulse,h->process->source_2fbc38);
 if(effect->subject>1){
  char count[32];int n=snprintf(count,sizeof count,"%dX",effect->subject);if(n<0||(size_t)n>=sizeof count)return EOVERFLOW;
  float offset[2]={h->process->source_339870,h->process->source_2fbc34},bounds[4];
  int e=ssx3_hud_draw_layout_text(h,r,banks,scope,h->hud_font,13,count,(uint8_t)(view|2u),label_scale,offset,color,bounds,1,0);if(e)return e;
  e=hud_combo_icon(h,view,effect->index,bounds,0,r,banks,scope);if(e)return e;
 }
 char text[130];int n=snprintf(text,sizeof text,"+%s",effect->text);if(n<0||(size_t)n>=sizeof text)return EOVERFLOW;
 int alignment=effect->subject>1?-1:0;float bounds[4];
 int e=ssx3_hud_draw_layout_text(h,r,banks,scope,h->hud_font,13,text,(uint8_t)(view|2u),scale,NULL,color,bounds,alignment,-1);if(e)return e;
 float offset[2]={0.0f,ssx3_native_original_negate_f32(bounds[3])};
 e=ssx3_hud_draw_layout_text(h,r,banks,scope,h->hud_font,13,"Combo",(uint8_t)(view|2u),scale,offset,color,bounds,alignment,-1);if(e)return e;
 if(effect->subject==1)return hud_combo_icon(h,view,effect->index,bounds,1,r,banks,scope);
 return 0;
}

static int hud_bailout_strip(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_ui_texture_element *texture,float x,float y,float right,float bottom,int32_t alpha,int reverse)
{
 if(!texture)return ENODATA;
 uint16_t selector=(uint16_t)(uint32_t)texture->texture_selector;
 memcpy(&r->current_draw_state->texture_id[0],&selector,sizeof selector);
 float u0=texture->coordinate[reverse?2:1],u1=texture->coordinate[reverse?1:2];
 float v0=texture->coordinate[0],v1=texture->coordinate[3];
 struct ssx3_native_strip_vertex vertices[4]={
  {u0,v0,128,128,128,alpha,{x,y,0}},{u1,v0,128,128,128,alpha,{right,y,0}},
  {u0,v1,128,128,128,alpha,{x,bottom,0}},{u1,v1,128,128,128,alpha,{right,bottom,0}}};
 ssx3_native_produce_strip(r,banks,4,vertices);
 return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}

static int hud_bailout_prefix(struct ssx3_hud_notice *h,unsigned view,int32_t player_id,
 int draw_prompt,float factor,float alpha,float amount,struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 struct ssx3_native_game_process_context *p=h->game->process;
 if(!p->frontend||!p->frontend->services)return ENODATA;
 int32_t selection;int e=ssx3_game_services_hud_selection_value(p->frontend->services,(unsigned)player_id,&selection);if(e)return e;
 if(draw_prompt){
  const struct ssx3_hud_layout *layout=&scope->layouts[55];
  float position[2]={ssx3_native_original_i32_f32(layout->position[0]),ssx3_native_original_i32_f32(layout->position[1])};
  float scale[2]={layout->scale[0],layout->scale[1]};
  unsigned sort=r->current_draw_state->sort_mode>>26;
  e=ssx3_hud_text_draw(&h->text_objects[selection!=0?2:1],r,banks,position,scale,layout->color,
   layout->horizontal,layout->vertical,sort);if(e)return e;
 }
 const struct ssx3_hud_layout *layout=&scope->layouts[54];
 float position[2]={ssx3_native_original_i32_f32(layout->position[0]),ssx3_native_original_i32_f32(layout->position[1])};
 float size[2]={layout->size[0]>=0?ssx3_native_original_i32_f32(layout->size[0]):0.0f,
  layout->size[1]>=0?ssx3_native_original_i32_f32(layout->size[1]):0.0f};
 float scale[2]={ssx3_native_original_mul_f32(layout->scale[0],factor),
  ssx3_native_original_mul_f32(layout->scale[1],factor)};
 for(unsigned j=0;j<2;j++)size[j]=ssx3_native_original_mul_f32(size[j],scale[j]);
 int horizontal=layout->horizontal;
 if(view&1u){position[0]=ssx3_native_original_sub_f32(640.0f,position[0]);if(!(view&2u))horizontal=-horizontal;}
 for(unsigned j=0;j<2;j++){
  int align=j?layout->vertical:horizontal;
  if(align>=0){double extent=ssx3_native_pc24_mul_pair_extended(1.0f,size[j]);
   if(!align)extent=ssx3_native_pc24_mul_extended(extent,0.5f);
   position[j]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(extent,position[j]));
  }
 }
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)layout->sort<<26);
 int32_t a=(int32_t)ssx3_native_original_ui_color_128(alpha);
 float height=ssx3_native_original_mul_f32(scale[1],20.0f);
 const struct ssx3_ui_texture_element *texture=h->texture_slots[selection?19:18];
 if(!texture)return ENODATA;
 float width=ssx3_native_original_mul_f32(scale[0],20.0f);
 uint16_t selector=(uint16_t)(uint32_t)texture->texture_selector;
 memcpy(&r->current_draw_state->texture_id[0],&selector,sizeof selector);
 double top=ssx3_native_pc24_sub_extended(size[1],height);
 top=ssx3_native_pc24_mul_extended(top,0.5f);
 float y=ssx3_native_pc24_add_store(top,position[1]);
 float right=ssx3_native_original_add_f32(position[0],width),bottom=ssx3_native_original_add_f32(y,height);
 float u0=texture->coordinate[1],u1=texture->coordinate[2],v0=texture->coordinate[0],v1=texture->coordinate[3];
 struct ssx3_native_strip_vertex vertices[4]={
  {u0,v0,128,128,128,a,{position[0],y,0}},
  {u1,v0,128,128,128,a,{right,y,0}},
  {u0,v1,128,128,128,a,{position[0],bottom,0}},
  {u1,v1,128,128,128,a,{right,bottom,0}}};
 ssx3_native_produce_strip(r,banks,4,vertices);
 if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
 float offset=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(scale[0],3.0f),width);
 float start=ssx3_native_original_add_f32(offset,position[0]);
 float available=ssx3_native_original_sub_f32(size[0],offset);
 float gauge=scope->active_views==1?h->source_54c:h->source_554;
 int32_t segments=scope->active_views==1?h->source_550:h->source_558;
 double cap_width=ssx3_native_pc24_mul_pair_extended(scale[0],gauge);
 cap_width=ssx3_native_pc24_mul_extended(cap_width,9.0f);
 float cap=ssx3_native_pc24_store_extended(cap_width);
 float edge=ssx3_native_original_add_f32(start,cap);
 float bar_bottom=ssx3_native_original_add_f32(position[1],size[1]);
 e=hud_bailout_strip(r,banks,h->texture_slots[16],start,position[1],edge,bar_bottom,a,0);if(e)return e;
 if(segments>0){
  double two=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(cap),ssx3_native_pc24_load_extended(cap));
  float middle=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(two,available));
  float next=ssx3_native_original_add_f32(edge,middle);
  e=hud_bailout_strip(r,banks,h->texture_slots[17],edge,position[1],next,bar_bottom,a,0);if(e)return e;
  edge=next;
 }
 right=ssx3_native_original_add_f32(edge,cap);
 e=hud_bailout_strip(r,banks,h->texture_slots[16],edge,position[1],right,bar_bottom,a,1);if(e)return e;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(amount,0.0f);
 if(order==SSX3_NUM_GREATER||order==SSX3_NUM_UNORDERED){
  if(!h->process->bailout_inset_initialized){h->process->bailout_inset_initialized=1;h->process->bailout_inset[0]=h->process->bailout_inset[1]=3.0f;}
  float inset_y=ssx3_native_original_mul_f32(scale[1],h->process->bailout_inset[1]);
  float inset_x=ssx3_native_original_mul_f32(scale[0],h->process->bailout_inset[0]);
  double twice_y=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(inset_y),ssx3_native_pc24_load_extended(inset_y));
  float fill_height=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(twice_y,size[1]));
  double twice_x=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(inset_x),ssx3_native_pc24_load_extended(inset_x));
  double fill_width=ssx3_native_pc24_subtract_reverse_memory(twice_x,available);
  float fill=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(fill_width,amount));
  float x=ssx3_native_original_add_f32(start,inset_x),fy=ssx3_native_original_add_f32(position[1],inset_y);
  float color[4];memcpy(color,h->process->bailout_color,sizeof color);color[0]=ssx3_native_original_mul_f32(color[0],alpha);
  r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)((int32_t)layout->sort+1)<<26);
  uint16_t none=UINT16_MAX;memcpy(&r->current_draw_state->texture_id[0],&none,sizeof none);
  int32_t fa=(int32_t)ssx3_native_original_ui_color_128(color[0]);
  int32_t fr=(int32_t)ssx3_native_original_ui_color_128(color[1]);
  int32_t fg=(int32_t)ssx3_native_original_ui_color_128(color[2]);
  int32_t fb=(int32_t)ssx3_native_original_ui_color_128(color[3]);
  float fill_right=ssx3_native_original_add_f32(x,fill),fill_bottom=ssx3_native_original_add_f32(fy,fill_height);
  struct ssx3_native_strip_vertex fill_vertices[4]={
   {0,0,fr,fg,fb,fa,{x,fy,0}},{0,0,fr,fg,fb,fa,{fill_right,fy,0}},
   {0,0,fr,fg,fb,fa,{x,fill_bottom,0}},{0,0,fr,fg,fb,fa,{fill_right,fill_bottom,0}}};
  ssx3_native_produce_strip(r,banks,4,fill_vertices);
  if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
 }
 return 0;
}

static int hud_effect_letter(struct ssx3_hud_notice *h,unsigned view,unsigned index,const float glyph_scale[2],const float overlay_scale[2],
 unsigned mode,unsigned glow,const struct ssx3_hud_view_activation *v,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 if(index>=9||!h->process->uber_glyphs||!h->hud_font||!h->hud_font->constructed)return ENODATA;
 static const unsigned split_rows[9]={36,34,32,30,46,44,42,40,38};
 unsigned row=view?split_rows[index]:30+index*2;const struct ssx3_hud_layout *layout=&scope->layouts[row];
 struct ssx3_native_font_instance *font=&h->hud_font->style;
 float position[2]={ssx3_native_original_i32_f32(layout->position[0]),ssx3_native_original_i32_f32(layout->position[1])};
 float size[2]={layout->size[0]>=0?ssx3_native_original_i32_f32(layout->size[0]):0.0f,
  layout->size[1]>=0?ssx3_native_original_i32_f32(layout->size[1]):0.0f};
 int horizontal=layout->horizontal;
 if(view&1u){position[0]=ssx3_native_original_sub_f32(640.0f,position[0]);if(!(view&2u))horizontal=-horizontal;}
 for(unsigned j=0;j<2;j++){int alignment=j?layout->vertical:horizontal;if(alignment>=0){
  double extent=ssx3_native_pc24_mul_pair_extended(size[j],glyph_scale[j]);if(!alignment)extent=ssx3_native_pc24_mul_extended(extent,0.5f);
  position[j]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(extent,position[j]));}}
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)((int32_t)layout->sort+(int32_t)glow)<<26);
 if(mode==2)memcpy(font->color,layout->color,sizeof font->color);
 else {font->color[0]=0x1.99999ap-2f;font->color[1]=font->color[2]=font->color[3]=1.0f;}
 double dx=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(size[0]),18.0f);
 float sx=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(dx,glyph_scale[0]));
 double dy=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(size[1]),18.0f);
 float sy=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(dy,glyph_scale[1]));
 font->scale_x=ssx3_native_original_mul_f32(sx,font->base_scale_x);font->scale_y=ssx3_native_original_mul_f32(sy,font->base_scale_y);
 uint8_t text[2]={(uint8_t)h->process->uber_glyphs[index],0};ssx3_native_font_draw8(r,banks,font,position[0],position[1],text);
 font->scale_x=font->base_scale_x;font->scale_y=font->base_scale_y;
 if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
 if(!mode)return 0;
 layout=&scope->layouts[row+1];const struct ssx3_ui_texture_element *texture=h->texture_slots[0];
 float xy[2]={ssx3_native_original_i32_f32(layout->position[0]),ssx3_native_original_i32_f32(layout->position[1])};
 float wh[2];for(unsigned j=0;j<2;j++)wh[j]=layout->size[j]>=0?ssx3_native_original_i32_f32(layout->size[j]):texture?texture->scale[j]:0.0f;
 wh[0]=ssx3_native_original_mul_f32(wh[0],overlay_scale[0]);wh[1]=ssx3_native_original_mul_f32(wh[1],overlay_scale[1]);
 const float scale[2]={1.0f,1.0f};horizontal=layout->horizontal;
 if(view&1u){xy[0]=ssx3_native_original_sub_f32(640.0f,xy[0]);if(!(view&2u))horizontal=-horizontal;}
 for(unsigned j=0;j<2;j++){int alignment=j?layout->vertical:horizontal;if(alignment>=0){
  double extent=ssx3_native_pc24_mul_pair_extended(wh[j],scale[j]);if(!alignment)extent=ssx3_native_pc24_mul_extended(extent,0.5f);
  xy[j]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(extent,xy[j]));}}
 memcpy(font->color,layout->color,sizeof font->color);
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)((int32_t)layout->sort+(int32_t)glow)<<26);
 int e=ssx3_hud_quad_draw(r,banks,texture,xy,wh,scale,layout->color);if(e)return e;
 if(glow==2){enum ssx3_numeric_order order=ssx3_native_original_compare_f32(v->source_64,0.0f);
  if(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER){
  r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)((int32_t)layout->sort+(int32_t)glow-1)<<26);
  return ssx3_hud_meter_glow(h,r,banks,v->source_54,xy[0],xy[1],wh[0],wh[1],v->source_64,h->process->source_2fb8b0,h->process->source_2fb8b0,
   h->process->source_2fb8b8,h->process->source_2fb8bc);
  }
 }
 return 0;
}

static int hud_meter_letters(struct ssx3_hud_notice *h,unsigned view,int32_t first,struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 if(first>=9)return 0;if(first<0)return ENODATA;
 if(!h->process->uber_glyphs||!h->hud_font||!h->hud_font->constructed)return ENODATA;
 static const unsigned split_rows[9]={36,34,32,30,46,44,42,40,38};
 struct ssx3_native_font_instance *font=&h->hud_font->style;
 font->shadow_x=font->shadow_y=0.0f;
 for(unsigned index=(unsigned)first;index<9;index++){
  unsigned row=view?split_rows[index]:30+index*2;
  const struct ssx3_hud_layout *layout=&scope->layouts[row];
  float position[2]={ssx3_native_original_i32_f32(layout->position[0]),ssx3_native_original_i32_f32(layout->position[1])};
  float size[2]={layout->size[0]>=0?ssx3_native_original_i32_f32(layout->size[0]):0.0f,
   layout->size[1]>=0?ssx3_native_original_i32_f32(layout->size[1]):0.0f};
  int horizontal=layout->horizontal;
  if(view&1u){position[0]=ssx3_native_original_sub_f32(640.0f,position[0]);if(!(view&2u))horizontal=-horizontal;}
  for(unsigned j=0;j<2;j++){
   int alignment=j?layout->vertical:horizontal;
   if(alignment>=0){double extent=ssx3_native_pc24_mul_pair_extended(size[j],1.0f);
    if(!alignment)extent=ssx3_native_pc24_mul_extended(extent,0.5f);
    position[j]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(extent,position[j]));
   }
  }
  double xscale=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(size[0]),18.0f);
  r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)layout->sort<<26);
  font->color[0]=0x1.99999ap-2f;font->color[1]=font->color[2]=font->color[3]=1.0f;
  float sx=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(xscale,1.0f));
  double yscale=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(size[1]),18.0f);
  float sy=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(yscale,1.0f));
  font->scale_x=ssx3_native_original_mul_f32(sx,font->base_scale_x);
  font->scale_y=ssx3_native_original_mul_f32(sy,font->base_scale_y);
  uint8_t text[2]={(uint8_t)h->process->uber_glyphs[index],0};
  ssx3_native_font_draw8(r,banks,font,position[0],position[1],text);
  font->scale_x=font->base_scale_x;font->scale_y=font->base_scale_y;
  if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
 }
 font->shadow_x=font->shadow_y=2.0f;
 return 0;
}

static int hud_sphere_prefix(struct ssx3_hud_notice *h,unsigned view,const struct ssx3_hud_view_activation *v,
 float meter_factor,uint32_t flags,int32_t glyph_index,struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 const struct ssx3_hud_layout *layout=&scope->layouts[3];
 const struct ssx3_ui_texture_element *texture=h->sphere;
 float position[2]={ssx3_native_original_i32_f32(layout->position[0]),ssx3_native_original_i32_f32(layout->position[1])};
 float size[2];for(unsigned j=0;j<2;j++)size[j]=layout->size[j]>=0?
  ssx3_native_original_i32_f32(layout->size[j]):texture?texture->scale[j]:0.0f;
 float color[4];enum ssx3_numeric_order order=ssx3_native_original_compare_f32(v->source_64,0.0f);
 if(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER){
  memcpy(color,v->source_54,sizeof color);
  enum ssx3_numeric_order one=ssx3_native_original_compare_f32(v->source_64,1.0f);
  if(one==SSX3_NUM_LESS)size[0]=ssx3_native_original_mul_f32(size[0],v->source_64);
  else {double factor=ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_load_extended(v->source_64),2.0f);
   size[0]=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(factor,size[0]));}
 }else memcpy(color,layout->color,sizeof color);
 int horizontal=layout->horizontal;
 if(view&1u){position[0]=ssx3_native_original_sub_f32(640.0f,position[0]);if(!(view&2u))horizontal=-horizontal;}
 for(unsigned j=0;j<2;j++){
  int alignment=j?layout->vertical:horizontal;
  if(alignment>=0){double extent=ssx3_native_pc24_mul_pair_extended(1.0f,size[j]);
   if(!alignment)extent=ssx3_native_pc24_mul_extended(extent,0.5f);
   position[j]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(extent,position[j]));
  }
 }
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)layout->sort<<26);
 const float scale[2]={1.0f,1.0f};
 int e=ssx3_hud_quad_draw(r,banks,texture,position,size,scale,color);if(e)return e;
 float border=h->process->source_2fb8b4;
 position[0]=ssx3_native_original_sub_f32(position[0],border);
 position[1]=ssx3_native_original_sub_f32(position[1],border);
 float twice=ssx3_native_original_add_f32(border,border);
 size[0]=ssx3_native_original_add_f32(size[0],twice);
 size[1]=ssx3_native_original_add_f32(size[1],twice);
 order=ssx3_native_original_compare_f32(v->source_64,0.0f);
 if(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER){
  r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)((int32_t)layout->sort-1)<<26);
  e=ssx3_hud_meter_glow(h,r,banks,v->source_54,position[0],position[1],size[0],size[1],v->source_64,
   1.0f,1.0f,h->process->source_2fb8b8,h->process->source_2fb8bc);if(e)return e;
 }
 const struct ssx3_hud_layout *meter_layout=&scope->layouts[4];
 const float *meter_color=(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER)?v->source_54:meter_layout->color;
 float meter_bounds[4];
 e=ssx3_hud_meter_full(h,view,4,0,meter_factor,meter_color,r,banks,meter_bounds,scope);if(e)return e;
 order=ssx3_native_original_compare_f32(v->source_64,0.0f);
 if(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER){
  r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)((int32_t)layout->sort-1)<<26);
  e=ssx3_hud_meter_glow(h,r,banks,v->source_54,meter_bounds[0],meter_bounds[1],meter_bounds[2],meter_bounds[3],
   v->source_64,h->process->source_2fb8a0,h->process->source_2fb8a4,h->process->source_2fb8b8,h->process->source_2fb8bc);if(e)return e;
 }
 const struct ssx3_hud_layout *second_layout=&scope->layouts[5];
 int active=order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER;
 meter_color=active?v->source_54:second_layout->color;
 e=ssx3_hud_meter_full(h,view,5,active?3:1,meter_factor,meter_color,r,banks,meter_bounds,scope);if(e)return e;
 order=ssx3_native_original_compare_f32(v->source_64,0.0f);
 if(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER){
  r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)((int32_t)layout->sort-1)<<26);
  e=ssx3_hud_meter_glow(h,r,banks,v->source_54,meter_bounds[0],meter_bounds[1],meter_bounds[2],meter_bounds[3],
   v->source_64,h->process->source_2fb8a8,h->process->source_2fb8ac,h->process->source_2fb8b8,h->process->source_2fb8bc);if(e)return e;
 }
 e=hud_meter_letters(h,view,glyph_index,r,banks,scope);if(e)return e;
 if((flags&UINT32_C(0x3000000))==UINT32_C(0x3000000)){
  const struct ssx3_hud_layout *text_layout=&scope->layouts[73];
  float text_position[2]={ssx3_native_original_i32_f32(text_layout->position[0]),ssx3_native_original_i32_f32(text_layout->position[1])};
  float text_scale[2]={text_layout->scale[0],text_layout->scale[1]};
  unsigned sort=r->current_draw_state->sort_mode>>26;
  e=ssx3_hud_text_draw(&h->text_objects[0],r,banks,text_position,text_scale,text_layout->color,
   text_layout->horizontal,text_layout->vertical,sort);if(e)return e;
 }
 return 0;
}

int ssx3_hud_notice_draw_views(struct ssx3_hud_notice *h,struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 if(!h||!h->game||!h->game->process||!h->configuration||!h->game->players||!h->game->views||!scope||!scope->layouts)return EINVAL;
 struct ssx3_player_manager *players=h->game->players;
 struct ssx3_native_game_process_context *process=h->game->process;
 if(!h->fe_font||!h->hud_font||!h->fe_font->constructed||!h->hud_font->constructed)return ENODATA;
 struct ssx3_native_font_instance *fe=&h->fe_font->style,*hud=&h->hud_font->style;
 fe->shadow_color[0]=1;fe->shadow_color[1]=fe->shadow_color[2]=fe->shadow_color[3]=0;
 fe->shadow_x=fe->shadow_y=2;
 hud->shadow_color[0]=1;hud->shadow_color[1]=hud->shadow_color[2]=hud->shadow_color[3]=0;
 hud->shadow_x=hud->shadow_y=2;hud->scale_x=hud->base_scale_x;hud->scale_y=hud->base_scale_y;
 uint32_t config_values=h->configuration->current.values;
 unsigned restricted=(config_values&3u)==2u;
 uint32_t count=scope->active_views;
 for(unsigned i=0;i<2;i++){
  int32_t id=h->player_view_id[i];if(id<0)break;
  if(id>=players->player_count||id>=6||!players->players[id])return ENODATA;
  struct ssx3_player *player=players->players[id];
  if(player->local_human_index>=(int32_t)count)continue;
  struct ssx3_hud_view_activation *v=&h->view_activation[i];
  uint32_t flags=(~v->source_80&h->hud_flags)|v->source_84;
  if(flags&UINT32_C(0x100000)){
   if(v->source_88==2){int e=ssx3_hud_notice_draw_view_icon(h,i,27,2,r,banks,scope);if(e)return e;}
   else if(v->source_88==1){int e=ssx3_hud_notice_draw_aaa_score(h,i,player,v,r,banks,scope);if(e)return e;}
  }
  struct ssx3_rider_metrics *m=player->metrics;
  if(!m||!m->hud||m->hud_count<=24)return ENODATA;
  float special_ratio=-1.0f,special_wave=1.0f,special_wave2=1.0f;
  struct ssx3_rider_hud_effect *special=&m->hud[24];
  if(special->kind!=52){
   if(!special->timing_initialized)return ENOTSUP;
   special_ratio=ssx3_native_original_div_f32(special->elapsed,special->duration);
   special_wave=hud_wave(&process->player,special_ratio,h->process->source_2fb9d8);
   special_wave2=hud_wave(&process->player,special_ratio,h->process->source_2fb9dc);
  }
  if(restricted)continue;
  float local_phase=-1.0f,local_ratio=0.0f,local_effect_ratio=1.0f;
  const char *long_label=NULL;uint8_t recovered=0;int32_t glyph_index=0;
  for(size_t j=0;j<m->hud_count;j++){
   struct ssx3_rider_hud_effect *effect=&m->hud[j];
   if(!effect->timing_initialized)return ENOTSUP;
   float ratio=ssx3_native_original_div_f32(effect->elapsed,effect->duration);
   (void)ratio;
   struct ssx3_glyph_command *effect_glyph_start=h->effect_observer?r->glyph_cursor:NULL;
   switch(effect->kind){
   case 0:if(flags&UINT32_C(0x4000)){
    int e=ssx3_hud_notice_draw_effect_text(h,i,effect->text,r,banks,scope);if(e)return e;
   }break;
   case 1:if(flags&UINT32_C(0x4000000)){
    float star_scale=1.0f;
    enum ssx3_numeric_order o=ssx3_native_original_compare_f32(v->source_70,0.0f);
    if(o==SSX3_NUM_EQUAL||o==SSX3_NUM_GREATER)
     star_scale=hud_wave(&process->player,v->source_70,h->process->source_2fb9d4);
    int e=ssx3_hud_draw_layout_text(h,r,banks,scope,h->hud_font,18,effect->text,(uint8_t)i,NULL,NULL,NULL,NULL,127,127);
    if(e)return e;
    e=ssx3_hud_notice_draw_combo_stars(h,i,effect->subject,star_scale,r,banks,scope);if(e)return e;
   }break;
   case 2:if(flags&UINT32_C(0x4000000)){
    char text[130];int n=snprintf(text,sizeof text,"+%s",effect->text);if(n<0||(size_t)n>=sizeof text)return EOVERFLOW;
    float pulse=1.0f;const float *color=NULL;
    if(ssx3_native_original_compare_f32(ratio,1.0f)==SSX3_NUM_LESS){pulse=hud_wave(&process->player,ratio,h->process->source_2fbb0c);color=h->process->effect_two_color;}
    float scale[2]={pulse,pulse};
    int e=ssx3_hud_draw_layout_text(h,r,banks,scope,h->hud_font,14,text,(uint8_t)i,scale,NULL,color,NULL,127,127);if(e)return e;
    e=hud_effect_icon(h,i,15,23,pulse,color,r,banks,scope);if(e)return e;
   }break;
   case 3:if(flags&UINT32_C(0x4000000)){
    int e=hud_effect_three(h,i,effect,ratio,r,banks,scope);if(e)return e;
   }break;
   case 4:if(flags&UINT32_C(0x4000000)){
    char text[130];int n=snprintf(text,sizeof text,"X%s",effect->text);
    if(n<0||(size_t)n>=sizeof text)return EOVERFLOW;
    float scale[2];const float *color=NULL,*adjust=NULL;
    if(ssx3_native_original_compare_f32(ratio,1.0f)==SSX3_NUM_LESS){
     scale[0]=scale[1]=hud_wave(&process->player,ratio,h->process->source_2fb9e4);
     color=h->process->combo_color;adjust=scale;
    }
    int e=ssx3_hud_draw_layout_text(h,r,banks,scope,h->hud_font,28,text,(uint8_t)i,adjust,NULL,color,NULL,127,127);
    if(e)return e;
   }break;
   case 5:case 6:if(flags&UINT32_C(0x200000)){
    float color[4];enum ssx3_numeric_order active=ssx3_native_original_compare_f32(v->source_64,0.0f);
    if(active==SSX3_NUM_EQUAL||active==SSX3_NUM_GREATER)memcpy(color,h->process->meter_effect_colors[0],sizeof color);
    else if(effect->kind==5)memcpy(color,scope->layouts[7].color,sizeof color);
    else {
     float half=ssx3_native_original_mul_f32(h->process->source_2fb950,0.5f);
     float threshold[2]={h->process->source_2fb948,h->process->source_2fb94c};unsigned band=0;int blended=0;
     for(;band<2;band++){
      float lower=ssx3_native_original_sub_f32(threshold[band],half);
      enum ssx3_numeric_order low_order=ssx3_native_original_compare_f32(lower,ratio);
      if(low_order==SSX3_NUM_EQUAL||low_order==SSX3_NUM_GREATER)break;
      float upper=ssx3_native_original_add_f32(half,threshold[band]);
      if(ssx3_native_original_compare_f32(ratio,upper)==SSX3_NUM_LESS){
       double blend=ssx3_native_pc24_sub_extended(ratio,threshold[band]);
       blend=ssx3_native_pc24_add_memory_extended(blend,half);
       float t=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(blend,h->process->source_2fb950));
       for(unsigned k=0;k<4;k++){
        double delta=ssx3_native_pc24_sub_extended(h->process->meter_effect_colors[band+2][k],h->process->meter_effect_colors[band+1][k]);
        delta=ssx3_native_pc24_mul_extended(delta,t);
        color[k]=ssx3_native_pc24_add_store(delta,h->process->meter_effect_colors[band+1][k]);
       }
       blended=1;break;
      }
     }
     if(!blended)memcpy(color,h->process->meter_effect_colors[band+1],sizeof color);
    }
    int e=ssx3_hud_meter_fraction(h,i,effect->kind==5?7:6,effect->kind==5?4:2,1.0f,ratio,color,r,banks,NULL,scope);if(e)return e;
   }break;
   case 7:if(flags&UINT32_C(0x402)){
    int32_t value;
    if(flags&UINT32_C(0x400)){
     if(!h->game->wscript_queue||!h->game->wscript_queue->frame_constructed)return ENODATA;
     value=h->game->wscript_queue->frame_flag_arguments[0][0];
    }else{
     uint32_t bits=(uint32_t)effect->value+(uint32_t)v->source_7c;memcpy(&value,&bits,sizeof value);
    }
    char text[32];int n=snprintf(text,sizeof text,"%d",value);if(n<0||(size_t)n>=sizeof text)return EOVERFLOW;
    enum ssx3_numeric_order o=ssx3_native_original_compare_f32(special_ratio,0.0f);
    float scale[2]={special_wave,special_wave};const float *adjust=NULL,*color=NULL;
    if(o!=SSX3_NUM_LESS){adjust=scale;color=h->process->score_color;}
    int e=ssx3_hud_draw_layout_text(h,r,banks,scope,h->hud_font,17,text,(uint8_t)i,adjust,NULL,color,NULL,127,127);if(e)return e;
    if(flags&UINT32_C(0x10)){int list_error=hud_score_list(h,r,banks,scope);if(list_error)return list_error;}
    if(flags&UINT32_C(0x20)){
     int32_t current,goal,elapsed;uint8_t flag_a,flag_b;
     e=ssx3_game_mode_hud_state(&process->game_mode,&current,&goal,&flag_b,&elapsed,&flag_a);if(e)return e;
     char goal_text[32];int n=snprintf(goal_text,sizeof goal_text,"GOAL: %d",goal);if(n<0||(size_t)n>=sizeof goal_text)return EOVERFLOW;
     float goal_scale[2];const float *goal_adjust=NULL;
     if(ssx3_native_original_compare_f32(v->source_78,0.0f)==SSX3_NUM_GREATER){
      goal_scale[0]=goal_scale[1]=hud_wave(&process->player,v->source_78,h->process->source_2fbae4);goal_adjust=goal_scale;
     }
     e=ssx3_hud_draw_layout_text(h,r,banks,scope,h->hud_font,23,goal_text,(uint8_t)i,goal_adjust,NULL,v->source_74?h->process->goal_color:NULL,NULL,127,127);if(e)return e;
    }
    if((flags&UINT32_C(0x8000001))==UINT32_C(0x8000001)){
     struct ssx3_player *opponent;
     if(players->human_count<2)opponent=players->computers[0];
     else {if(v->source_44<0||v->source_44>1)return ENODATA;opponent=players->humans[1-v->source_44];}
     if(!opponent||!opponent->metrics||!player->metrics)return ENODATA;
     uint32_t bits=(uint32_t)opponent->metrics->statistics.total_score-(uint32_t)player->metrics->statistics.total_score;
     int32_t difference;memcpy(&difference,&bits,sizeof difference);
     const float *opponent_color=h->process->opponent_colors[difference < -5000?0:difference<=0?1:2];
     e=ssx3_hud_draw_layout_text(h,r,banks,scope,h->hud_font,74,"OPPONENT",(uint8_t)i,NULL,NULL,opponent_color,NULL,127,127);if(e)return e;
     char score_text[32];int n=snprintf(score_text,sizeof score_text,difference<0?"%d":"+%d",difference);
     if(n<0||(size_t)n>=sizeof score_text)return EOVERFLOW;
     e=ssx3_hud_draw_layout_text(h,r,banks,scope,h->hud_font,75,score_text,(uint8_t)i,NULL,NULL,opponent_color,NULL,127,127);if(e)return e;
    }
   }break;
   case 8:if((flags&UINT32_C(0x200000))&&effect->subject){
    hud->shadow_x=hud->shadow_y=0;float edge=0.0f;
    for(int32_t n=0;n<effect->subject;n++){
     float previous=edge;edge=ssx3_native_original_add_f32(edge,0x1.c71c72p-4f);
     if(ssx3_native_original_compare_f32(ratio,previous)==SSX3_NUM_LESS)break;
     float overlay[2]={1.0f,1.0f};unsigned glow=0;
     if(ssx3_native_original_compare_f32(ratio,edge)==SSX3_NUM_LESS){
      enum ssx3_numeric_order lower=ssx3_native_original_compare_f32(previous,ratio);
      if(lower==SSX3_NUM_LESS||lower==SSX3_NUM_EQUAL){
       double delta=ssx3_native_pc24_sub_extended(h->process->source_2fb8c0,1.0f);
       double progress=ssx3_native_pc24_sub_extended(edge,ratio);
       delta=ssx3_native_pc24_mul_registers(delta,progress);
       delta=ssx3_native_pc24_divide_memory(delta,0x1.c71c72p-4f);
       overlay[0]=overlay[1]=ssx3_native_pc24_add_store(delta,1.0f);glow=2;
      }
     }
     glyph_index=n+1;int e=hud_effect_letter(h,i,(unsigned)n,overlay,overlay,2,glow,v,r,banks,scope);if(e)return e;
    }
    hud->shadow_x=hud->shadow_y=2;
   }break;
   case 10:if(flags&UINT32_C(0x200000)){
    enum ssx3_numeric_order o=ssx3_native_original_compare_f32(v->source_68,0);
    if(o!=SSX3_NUM_LESS){
     uint32_t end_bits=(uint32_t)glyph_index+(uint32_t)effect->subject;int32_t end;memcpy(&end,&end_bits,4);
     hud->shadow_x=hud->shadow_y=0;
     double delta=ssx3_native_pc24_sub_extended(v->source_68,0.5f);
     delta=ssx3_native_pc24_mul_extended(delta,1.0f);
     float overlay[2]={ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(delta,delta)),1.0f};
     const float glyph_scale[2]={1.0f,1.0f};
     for(int32_t n=(int8_t)glyph_index;n<end;n++){
      if(n<0)return ENODATA;int e=hud_effect_letter(h,i,(unsigned)n,glyph_scale,overlay,1,0,v,r,banks,scope);if(e)return e;
      if(n==INT32_MAX)return EOVERFLOW;
     }
     glyph_index=end;hud->shadow_x=hud->shadow_y=2;
    }
   }break;
   case 14:if(count==1&&(flags&UINT32_C(0x4000000))){
    int e=ssx3_hud_draw_layout_text(h,r,banks,scope,h->fe_font,70,effect->text,(uint8_t)i,NULL,NULL,NULL,NULL,127,127);
    if(e)return e;
   }break;
   case 25:if(flags&UINT32_C(0x100)){
    enum ssx3_numeric_order o=ssx3_native_original_compare_f32(special_ratio,0.0f);
    float scale[2]={special_wave,special_wave};const float *adjust=NULL,*color=NULL;
    if(o!=SSX3_NUM_LESS){adjust=scale;color=h->process->score_color;}
    char text[32];int e=ssx3_hud_currency_format(h,effect->value,text);if(e)return e;
    e=ssx3_hud_draw_layout_text(h,r,banks,scope,h->hud_font,56,text,(uint8_t)i,adjust,NULL,color,NULL,127,127);
    if(e)return e;
   }break;
   case 35:case 36:if((flags&UINT32_C(0x4000000))&&!(flags&UINT32_C(0x200))){
    enum ssx3_numeric_order order=ssx3_native_original_compare_f32(ratio,h->process->source_2fb9e0);
    hud->shadow_x=hud->shadow_y=0;float pulse=1.0f;const float *adjust=NULL,*color=NULL;float pulse_scale[2];
    if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED){
     float normalized=ssx3_native_original_div_f32(ratio,h->process->source_2fb9e0);
     pulse=hud_wave(&process->player,normalized,h->process->source_2fb9d8);
     pulse_scale[0]=pulse_scale[1]=pulse;adjust=pulse_scale;color=effect->kind==36?h->process->combo_alt_color:h->process->score_color;
    }
    float bounds[4];int e=hud_interpolated_text(h,i,effect->kind==36?22:21,17,ratio,effect->text,adjust,color,bounds,r,banks,scope);if(e)return e;
    float fade=1.0f;order=ssx3_native_original_compare_f32(ratio,1.0f);
    if(order==SSX3_NUM_GREATER)fade=0.0f;
    else if(ssx3_native_original_compare_f32(ratio,h->process->source_339880)==SSX3_NUM_GREATER){
     double numerator=ssx3_native_pc24_sub_extended(ratio,h->process->source_339880);
     double denominator=ssx3_native_pc24_sub_extended(1.0f,h->process->source_339880);
     fade=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_divide_registers(numerator,denominator),1.0f));
    }
    float center[2];for(unsigned k=0;k<2;k++)center[k]=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(bounds[k+2],0.5f),bounds[k]);
    e=hud_centered_stars(h,i,effect->subject,center,pulse,fade,r,banks,scope);if(e)return e;
    hud->shadow_x=hud->shadow_y=2;
   }break;
   case 38:if((flags&UINT32_C(0x4000000))&&!(flags&UINT32_C(0x200))){
    int e=hud_combo_summary(h,i,effect,ratio,0,r,banks,scope);if(e)return e;
   }break;
   case 37:case 39:case 40:if(flags&UINT32_C(0x4000000)){
    int e=hud_scattered_text(h,i,effect->kind,effect->text,ratio,r,banks,scope);if(e)return e;
   }break;
   case 41:case 42:if((flags&4u)&&h->source_3c4==80){
    int e=hud_timed_display(h,i,effect->kind,effect->value,ratio,r,banks,scope);if(e)return e;
   }break;
   case 43:if((flags&2u)&&h->source_3c4==80){
    int e=hud_timed_display(h,i,effect->kind,effect->value,ratio,r,banks,scope);if(e)return e;
   }break;
   case 44:if((flags&UINT32_C(0x100000))&&v->source_88==6){
    int e=ssx3_hud_notice_draw_view_icon(h,i,12,1,r,banks,scope);if(e)return e;
   }break;
   case 46:case 47:if((flags&UINT32_C(0x4000000))&&(flags&UINT32_C(0x200))){
    enum ssx3_numeric_order pulse_order=ssx3_native_original_compare_f32(ratio,h->process->source_2fb9e0);
    hud->shadow_x=hud->shadow_y=0;char amount[32];
    float pulse[2];const float *adjust=NULL,*color=NULL;
    if(pulse_order==SSX3_NUM_LESS||pulse_order==SSX3_NUM_UNORDERED){
     float normalized=ssx3_native_original_div_f32(ratio,h->process->source_2fb9e0);
     pulse[0]=pulse[1]=hud_wave(&process->player,normalized,h->process->source_2fb9d8);adjust=pulse;color=h->process->score_color;
    }
    int e=ssx3_hud_currency_format(h,effect->value,amount);if(e)return e;
    e=hud_interpolated_text(h,i,18,56,ratio,amount,adjust,color,NULL,r,banks,scope);if(e)return e;
    hud->shadow_x=hud->shadow_y=2;
   }break;
   case 48:if((flags&UINT32_C(0x4000000))&&(flags&UINT32_C(0x200))){
    int e=hud_combo_summary(h,i,effect,ratio,1,r,banks,scope);if(e)return e;
   }break;
   case 50:if((flags&UINT32_C(0x100000))&&v->source_88==5){
    int e=ssx3_hud_notice_draw_view_icon(h,i,76,24,r,banks,scope);if(e)return e;
   }break;
   case 51:if((flags&UINT32_C(0x100000))&&v->source_88==4){
    int e=ssx3_hud_notice_draw_view_icon(h,i,78,25,r,banks,scope);if(e)return e;
   }break;
   case 11:
    if(ssx3_native_original_compare_f32(local_phase,0)==SSX3_NUM_LESS){local_ratio=ratio;local_phase=0;}
    break;
   case 28:long_label="BIG AIR";break;
   case 29:long_label="LONG RAIL";break;
   case 30:long_label="LONG PRESS";break;
   case 31:long_label="LONG PLANT";break;
   case 32:long_label="LONG GRAB";break;
   case 33:{recovered=1;
    int e=ssx3_hud_draw_layout_text(h,r,banks,scope,h->fe_font,53,"RECOVERED!",(uint8_t)i,NULL,NULL,NULL,NULL,127,127);
    if(e)return e;local_ratio=1.0f;local_phase=ratio;
   }break;
   case 49:{local_effect_ratio=ratio;
    if((flags&UINT32_C(0x100000))&&v->source_88==3){
     char currency[32],text[64];int e=ssx3_hud_currency_format(h,effect->value,currency);if(e)return e;
     int n=snprintf(text,sizeof text,"Collect +%s",currency);if(n<0||(size_t)n>=sizeof text)return EOVERFLOW;
     e=ssx3_hud_draw_layout_text(h,r,banks,scope,h->hud_font,1,text,(uint8_t)i,NULL,NULL,NULL,NULL,127,127);if(e)return e;
    }
   }break;
   default:break;
   }
   if(h->effect_observer)h->effect_observer(h->effect_observer_data,i,effect->kind,r,effect_glyph_start,r->glyph_cursor);
  }
  if(long_label&&count==1&&(flags&UINT32_C(0x4000000))){
   int e=ssx3_hud_draw_layout_text(h,r,banks,scope,h->fe_font,0,long_label,(uint8_t)i,NULL,NULL,NULL,NULL,127,127);
   if(e)return e;
  }
  (void)local_effect_ratio;
  enum ssx3_numeric_order phase_order=ssx3_native_original_compare_f32(local_phase,0.0f);
  if(phase_order==SSX3_NUM_EQUAL||phase_order==SSX3_NUM_GREATER){
   float scale=1.0f,alpha=1.0f;
   if(ssx3_native_original_compare_f32(local_phase,h->process->source_2fba58)==SSX3_NUM_LESS){
    float ratio=ssx3_native_original_div_f32(local_phase,h->process->source_2fba58);
    scale=hud_wave(&process->player,ratio,h->process->source_2fba54);
   }
   enum ssx3_numeric_order upper=ssx3_native_original_compare_f32(local_phase,h->process->source_2fba60);
   if(upper==SSX3_NUM_GREATER)alpha=0.0f;
   else if(ssx3_native_original_compare_f32(local_phase,h->process->source_2fba5c)==SSX3_NUM_GREATER){
    double numerator=ssx3_native_pc24_sub_extended(local_phase,h->process->source_2fba5c);
    double denominator=ssx3_native_pc24_sub_extended(h->process->source_2fba60,h->process->source_2fba5c);
    alpha=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(
     ssx3_native_pc24_divide_registers(numerator,denominator),1.0f));
   }
   int e=hud_bailout_prefix(h,i,id,!recovered&&(flags&UINT32_C(0x1000000)),scale,alpha,local_ratio,r,banks,scope);if(e)return e;
  }
  if(flags&UINT32_C(0x200000)){int e=hud_sphere_prefix(h,i,v,special_wave2,flags,glyph_index,r,banks,scope);if(e)return e;}
  if((flags&1u)&&v->source_44>=0){int e=hud_rank_display(h,i,player,v,r,banks,scope);if(e)return e;}
  if(flags&UINT32_C(0x8000)){int e=ssx3_hud_notice_draw_speed(h,i,player,r,banks,scope);if(e)return e;}
  if(flags&UINT32_C(0x10000000)){int e=ssx3_hud_notice_draw_stance_icon(h,i,player,r,banks,scope);if(e)return e;}
  int course_error=ssx3_hud_notice_draw_course(h,i,flags,player,r,banks,scope);if(course_error)return course_error;
  if(flags&UINT32_C(0x80)){int e=ssx3_hud_notice_draw_course_notice(h,i,player,local_effect_ratio,r,banks,scope);if(e)return e;}
  if(flags&UINT32_C(0x403c00)){
   if(flags&UINT32_C(0x400000)){int e=hud_event_marker(h,r,banks,scope);if(e)return e;}
   unsigned row=48;struct ssx3_wscript_process *scripts=h->game->wscript_queue;
   if(flags&UINT32_C(0x400)){
    if(!scripts||!scripts->frame_constructed)return ENODATA;
    int32_t goal=scripts->frame_flag_arguments[0][1];
    if(goal>=0){char text[32];int n=snprintf(text,sizeof text,"Goal: %d",goal);
     if(n<0||(size_t)n>=sizeof text)return EOVERFLOW;
     int e=ssx3_hud_draw_layout_text(h,r,banks,scope,h->hud_font,row,text,0,NULL,NULL,NULL,NULL,127,127);if(e)return e;
     ++row;
    }
   }
   if(flags&UINT32_C(0x800)){
    if(!scripts||!scripts->frame_constructed)return ENODATA;
    char text[64];int n=snprintf(text,sizeof text,"Count: %d / %d",scripts->frame_flag_arguments[1][0],scripts->frame_flag_arguments[1][1]);
    if(n<0||(size_t)n>=sizeof text)return EOVERFLOW;
    int e=ssx3_hud_draw_layout_text(h,r,banks,scope,h->hud_font,row,text,0,NULL,NULL,NULL,NULL,127,127);if(e)return e;
    ++row;
   }
   if(flags&UINT32_C(0x1000)){
    if(!scripts||!scripts->frame_constructed)return ENODATA;
    float height;int height_error=ssx3_wscript_hud_height(scripts,h->game,&height);if(height_error)return height_error;
    float meters=ssx3_native_original_div_f32(height,100.0f);
    uint32_t whole_bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(meters));
    int32_t whole;memcpy(&whole,&whole_bits,sizeof whole);
    double fraction=ssx3_native_pc24_sub_extended(meters,ssx3_native_original_i32_f32(whole));
    fraction=ssx3_native_pc24_mul_extended(fraction,100.0f);
    fraction=ssx3_native_pc24_add_memory_extended(fraction,0.5f);
    uint32_t fractional_bits=ssx3_native_pc24_integer_low_word(fraction);int32_t fractional;memcpy(&fractional,&fractional_bits,sizeof fractional);
    char text[64];int n=snprintf(text,sizeof text,"Height: %d.%02dm",whole,fractional);
    if(n<0||(size_t)n>=sizeof text)return EOVERFLOW;
    int e=ssx3_hud_draw_layout_text(h,r,banks,scope,h->hud_font,row,text,0,NULL,NULL,NULL,NULL,127,127);if(e)return e;
   }
   if(flags&UINT32_C(0x2000)){
    if(!scripts||!scripts->frame_constructed)return ENODATA;
    if(!process->game_mode.prepared)return ENODATA;
    uint32_t first,second;memcpy(&first,&scripts->frame_flag_arguments[4][0],4);memcpy(&second,&scripts->frame_flag_arguments[4][1],4);
    char text[128];int e=ssx3_frontend_map_format_trick(&process->game_mode.map_catalog,first,second,text,sizeof text);if(e)return e;
    e=ssx3_hud_draw_wrapped_ascii(h,0,text,h->hud_font,51,r,banks,scope);if(e)return e;
   }
  }
  (void)local_ratio;(void)recovered;
 }
 if(h->source_3c4==80){int e=ssx3_hud_notice_draw_countdown(h,players->source_1c,r,banks,scope);if(e)return e;}
 else if(h->source_3c4==8){int e=ssx3_hud_notice_draw_go(h,r,banks,scope);if(e)return e;}
 else if(h->source_3c4==58){int e=ssx3_hud_notice_draw_mission_banner(h,r,banks,scope);if(e)return e;}
 if(restricted)return 0;
 if(h->hud_flags&4u){int e=ssx3_hud_notice_draw_clock(h,r,banks,scope);if(e)return e;}
 if(h->hud_flags&UINT32_C(0x80000))return ssx3_hud_notice_draw_icon(h,r,banks,scope);
 return 0;
}
