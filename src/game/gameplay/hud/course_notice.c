#include "gameplay/hud/draw.h"
#include "gameplay/hud/layout.h"
#include "gameplay/hud/quad.h"
#include "gameplay/session/owner.h"
#include "gameplay/course/course.h"
#include "gameplay/course/course_requests.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "player/state/owner.h"
#include "rendering/fonts/font_resource.h"
#include "rendering/fonts/font_draw.h"
#include "frontend/ui/textures.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int ssx3_hud_notice_draw_course_notice(struct ssx3_hud_notice *h,unsigned view,const struct ssx3_player *player,
 float ratio,struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 if(!scope||!scope->layouts||!h||!h->game||!h->game->process||!h->game->course||!h->process||!player||!r||!r->current_draw_state||!banks)return EINVAL;
 struct ssx3_native_game_process_context *p=h->game->process;
 struct ssx3_gameplay_course_owner *course=h->game->course;
 int32_t selection=course->mapping.selection;if(selection<0||selection>=23)return ERANGE;
 int ready=0,e=ssx3_course_requests_ready(&course->requests,(unsigned)selection,&ready);if(e)return e;
 if(!ready||!course->requests.active_mode)return 0;
 if(!p->frontend||!p->frontend->services)return ENODATA;
 int present=0;e=ssx3_game_services_kind_access(p->frontend->services,10,&present);if(e)return e;
 float factor=1.0f;
 if(ssx3_native_original_compare_f32(ratio,h->process->source_2fba40)==SSX3_NUM_LESS){
  float phase=ssx3_native_original_div_f32(ratio,h->process->source_2fba40);
  double angle=ssx3_native_pc24_mul_pair_extended(phase,0x1.921fb6p+11f);
  angle=ssx3_native_pc24_divide_memory(angle,0x1.921fb6p+1f);
  uint32_t index=ssx3_native_pc24_integer_low_word(angle)&511u;
  double square=ssx3_native_pc24_mul_pair_extended(phase,phase);
  double envelope=ssx3_native_pc24_subtract_reverse_memory(square,1.0f);
  envelope=ssx3_native_pc24_mul_extended(envelope,h->process->source_2fba3c);
  envelope=ssx3_native_pc24_mul_extended(envelope,p->player.sine_table[index]);
  factor=ssx3_native_pc24_add_store(envelope,1.0f);
 }
 const struct ssx3_hud_layout *layout=&scope->layouts[57];
 const struct ssx3_ui_texture_element *texture=h->texture_slots[5];
 float position[2]={ssx3_native_original_i32_f32(layout->position[0]),ssx3_native_original_i32_f32(layout->position[1])};
 float size[2];for(unsigned j=0;j<2;j++)size[j]=layout->size[j]>=0?
  ssx3_native_original_i32_f32(layout->size[j]):texture?texture->scale[j]:0.0f;
 float scale[2]={ssx3_native_original_mul_f32(layout->scale[0],factor),ssx3_native_original_mul_f32(layout->scale[1],factor)};
 size[0]=ssx3_native_original_mul_f32(size[0],scale[0]);size[1]=ssx3_native_original_mul_f32(size[1],scale[1]);
 int horizontal=layout->horizontal;
 if(view&1u){position[0]=ssx3_native_original_sub_f32(640.0f,position[0]);if(!(view&2u))horizontal=-horizontal;}
 for(unsigned j=0;j<2;j++){
  int alignment=j?layout->vertical:horizontal;
  if(alignment>=0){double extent=ssx3_native_pc24_mul_pair_extended(size[j],1.0f);
   if(!alignment)extent=ssx3_native_pc24_mul_extended(extent,0.5f);
   position[j]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(extent,position[j]));
  }
 }
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)layout->sort<<26);
 const float white[4]={1,1,1,1},one[2]={1,1};
 e=ssx3_hud_quad_draw(r,banks,texture,position,size,one,white);if(e)return e;
 if(!h->hud_font||!h->hud_font->constructed)return ENODATA;
 struct ssx3_native_font_instance *font=&h->hud_font->style;
 float x=ssx3_native_original_add_f32(position[0],size[0]);
 double text_height=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(font->asset->line_height),scale[1]);
 text_height=ssx3_native_pc24_mul_extended(text_height,font->base_scale_y);
 text_height=ssx3_native_pc24_subtract_reverse_memory(text_height,size[1]);
 text_height=ssx3_native_pc24_mul_extended(text_height,0.5f);
 float y=ssx3_native_pc24_add_store(text_height,position[1]);
 const float *color=ssx3_native_original_compare_f32(ratio,h->process->source_2fba40)==SSX3_NUM_GREATER?
  layout->color:h->process->course_notice_color;
 font->scale_x=ssx3_native_original_mul_f32(scale[0],font->base_scale_x);
 font->scale_y=ssx3_native_original_mul_f32(scale[1],font->base_scale_y);
 memcpy(font->color,color,sizeof font->color);
 if(!p->game_mode.prepared)return ENODATA;
 int32_t total=p->game_mode.map_catalog.course_collectibles[selection];
 if(player->selection_index<0)return ERANGE;
 int32_t count;e=ssx3_game_services_hud_collectible_count(p->frontend->services,(unsigned)player->selection_index,(unsigned)selection,&count);if(e)return e;
 char text[32];int n=snprintf(text,sizeof text,"%d/%d",count,total);if(n<0||(size_t)n>=sizeof text)return EOVERFLOW;
 ssx3_native_font_draw8(r,banks,font,x,y,(const uint8_t *)text);
 font->scale_x=font->base_scale_x;font->scale_y=font->base_scale_y;
 return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}
