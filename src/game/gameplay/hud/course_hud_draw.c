#include "gameplay/hud/course_progress_hud.h"
#include "grid/world/course_progress.h"
#include "services/modes/game_mode.h"
#include "frontend/menus/rules.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/ui/textures.h"
#include "rendering/fonts/font_resource.h"
#include "rendering/fonts/font_measure.h"
#include "rendering/fonts/font_draw.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
int ssx3_course_hud_update_display(struct ssx3_course_hud *hud,struct ssx3_course_progress *o,
 int32_t selected,size_t count)
{
 if(!hud||!o||selected<0||(size_t)selected>=count||count>6)return EINVAL;
 if(!hud->previous_player_known)for(size_t i=0;i<6;i++)if(o->rows[i].display_active)return ENOTSUP;
 float reference=o->rows[selected].lateral;
 for(size_t i=0;i<6;i++){
  struct ssx3_course_progress_row *row=&o->rows[i];
  if(hud->previous_player_known&&hud->previous_player!=selected)row->display_active=0;
  if(i>=count)continue;
  float diff=ssx3_native_original_sub_f32(row->lateral,reference);
  float limit=ssx3_native_original_mul_f32(o->lateral_range,100.0f),low=ssx3_native_original_negate_f32(limit);
  if(ssx3_native_original_compare_f32(diff,low)==SSX3_NUM_LESS)diff=low;
  else if(ssx3_native_original_compare_f32(diff,limit)==SSX3_NUM_GREATER)diff=limit;
  if(row->display_active){
   float change=ssx3_native_original_sub_f32(diff,row->display);
   float step=ssx3_native_original_mul_div_f32(o->lateral_rate,27.77777862548828125f,60.0f);
   if(ssx3_native_original_compare_f32(change,step)==SSX3_NUM_GREATER)diff=ssx3_native_original_add_f32(step,row->display);
   else if(ssx3_native_original_compare_f32(ssx3_native_original_negate_f32(step),change)==SSX3_NUM_GREATER)diff=ssx3_native_original_sub_f32(row->display,step);
  }
  row->display=diff;row->display_active=1;
 }
 
 return 0;
}

#include "rendering/commands/strip_producer.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "scene/spatial/view_matrix_stack.h"
#include "player/state/owner.h"
int ssx3_course_hud_draw_percentage(struct ssx3_course_hud *hud,struct ssx3_course_hud_shared *s,
 const struct ssx3_course_progress *o,int32_t selected,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{
 if(!hud||!s||!s->initialized||!s->font||!s->font->constructed||!o||!o->geometry||
    selected<0||selected>=6||!renderer||!banks)return EINVAL;
 float ratio=ssx3_native_original_div_f32(o->rows[selected].distance,o->geometry->total_distance);
 double scaled=ssx3_native_pc24_mul_pair_extended(ratio,100.0f);
 scaled=ssx3_native_pc24_add_registers(scaled,ssx3_native_pc24_load_extended(0.5f));
 uint32_t bits=ssx3_native_pc24_integer_low_word(scaled);int32_t percent;memcpy(&percent,&bits,4);
 char text[32];int n=snprintf(text,sizeof text,"%d%%",percent);if(n<0||(size_t)n>=sizeof text)return EOVERFLOW;
 
 uint16_t wide[32];for(int i=0;i<=n;i++)wide[i]=(unsigned char)text[i];
 struct ssx3_native_font_instance *font=&s->font->style;
 for(unsigned i=0;i<4;i++)font->color[i]=1.0f;
 font->scale_x=ssx3_native_original_mul_f32(font->base_scale_x,0x1.5559b4p-1f);
 font->scale_y=ssx3_native_original_mul_f32(font->base_scale_y,0x1.5559b4p-1f);
 font->shadow_color[0]=1.0f;font->shadow_color[1]=font->shadow_color[2]=font->shadow_color[3]=0.0f;
 font->shadow_x=font->shadow_y=2.0f;
 renderer->current_draw_state->sort_mode=(renderer->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|UINT32_C(0x2c000000);
 float width=ssx3_native_font_measure16(font,font->scale_x,font->scale_y,wide,NULL,0);
 double half=ssx3_native_pc24_mul_pair_extended(width,0.5f);
 float x=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(half,hud->text_x));
 ssx3_native_font_draw8(renderer,banks,font,x,hud->text_y,(const uint8_t *)text);
 font->scale_x=font->base_scale_x;font->scale_y=font->base_scale_y;
 return ssx3_renderer_has_error(renderer)?(renderer->native_error?renderer->native_error:EIO):0;
}

int ssx3_course_hud_draw_arrows(struct ssx3_course_hud *hud,const struct ssx3_course_hud_shared *s,
 const struct ssx3_course_progress *o,int32_t selected,size_t count,
 struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{
 if(!hud||!s||!s->initialized||!o||!o->geometry||selected<0||selected>=6||count>6||!renderer||!banks)return EINVAL;
 const struct ssx3_course_hud_asset *a=&s->assets[4];
 double centered=ssx3_native_pc24_mul_pair_extended(o->center_fraction,10000.0f);
 float base=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(centered,o->rows[selected].distance));
 float upper=ssx3_native_original_add_f32(base,10000.0f);
 for(size_t i=0;i<count;i++){
  const struct ssx3_course_progress_row *row=&o->rows[i];
  enum ssx3_numeric_order lo=ssx3_native_original_compare_f32(row->distance,base);
  enum ssx3_numeric_order hi=ssx3_native_original_compare_f32(row->distance,upper);
  if(lo!=SSX3_NUM_LESS&&lo!=SSX3_NUM_UNORDERED&&hi!=SSX3_NUM_GREATER)continue;
  const struct ssx3_ui_texture_element *e=a->element;if(!e)return ENODATA;
  double offset=ssx3_native_pc24_mul_pair_extended(o->horizontal_scale,row->display);
  double divisor=ssx3_native_pc24_mul_pair_extended(o->lateral_range,100.0f);
  offset=ssx3_native_pc24_divide_registers(offset,divisor);
  offset=-offset;
  float x=ssx3_native_pc24_add_store(offset,hud->center_x);
  float half=ssx3_native_original_mul_f32(a->width,0.5f);
  float x0=ssx3_native_original_sub_f32(x,half),x1=ssx3_native_original_add_f32(x,half);
  int above=hi==SSX3_NUM_GREATER;
  float y0=above?hud->top:hud->bottom,y1=ssx3_native_original_add_f32(y0,a->height);
  float u0=e->coordinate[1],u1=e->coordinate[2];
  float v0=above?e->coordinate[0]:e->coordinate[3],v1=above?e->coordinate[3]:e->coordinate[0];
  struct ssx3_native_strip_vertex vertices[4]={
   {u0,v0,128,128,128,128,{x0,y0,0.0f}},{u1,v0,128,128,128,128,{x1,y0,0.0f}},
   {u0,v1,128,128,128,128,{x0,y1,0.0f}},{u1,v1,128,128,128,128,{x1,y1,0.0f}}};
  uint16_t low=(uint16_t)(uint32_t)e->texture_selector;
  memcpy(&renderer->current_draw_state->texture_id[0],&low,sizeof low);
  renderer->current_draw_state->sort_mode=(renderer->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|UINT32_C(0x2c000000);
  ssx3_native_produce_strip(renderer,banks,4,vertices);if(ssx3_renderer_has_error(renderer))return renderer->native_error?renderer->native_error:EIO;
 }
 return 0;
}

int ssx3_course_hud_draw_line(struct ssx3_course_hud *hud,const struct ssx3_course_hud_shared *s,
 const struct ssx3_course_progress *o,int32_t selected,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{
 if(!hud||!s||!s->initialized||!o||!o->geometry||selected<0||selected>=6||!renderer||!banks)return EINVAL;
 const struct ssx3_ui_texture_element *e=s->assets[0].element;if(!e)return ENODATA;
 double centered=ssx3_native_pc24_mul_pair_extended(o->center_fraction,10000.0f);
 float base=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(centered,o->rows[selected].distance));
 float upper=ssx3_native_original_add_f32(base,10000.0f);
 float y0=hud->inner_top,y1=hud->inner_bottom;
 if(ssx3_native_original_compare_f32(upper,o->geometry->total_distance)==SSX3_NUM_GREATER){
  double d=ssx3_native_pc24_sub_extended(upper,o->geometry->total_distance);
  d=ssx3_native_pc24_mul_extended(d,hud->distance_scale);
  y0=ssx3_native_pc24_add_store(d,y0);
 }
 if(ssx3_native_original_compare_f32(base,0.0f)==SSX3_NUM_LESS){
  double d=ssx3_native_pc24_mul_pair_extended(base,hud->distance_scale);
  y1=ssx3_native_pc24_add_store(d,y1);
 }
 float x0=ssx3_native_original_sub_f32(hud->center_x,o->line_half_width);
 float x1=ssx3_native_original_add_f32(hud->center_x,o->line_half_width);
 float u0=e->coordinate[1],u1=e->coordinate[2],v0=e->coordinate[0],v1=e->coordinate[3];
 struct ssx3_native_strip_vertex vertices[4]={
  {u0,v0,128,128,128,128,{x0,y1,0.0f}},{u1,v0,128,128,128,128,{x1,y1,0.0f}},
  {u0,v1,128,128,128,128,{x0,y0,0.0f}},{u1,v1,128,128,128,128,{x1,y0,0.0f}}};
 uint16_t low=(uint16_t)(uint32_t)e->texture_selector;
 memcpy(&renderer->current_draw_state->texture_id[0],&low,sizeof low);
 renderer->current_draw_state->sort_mode=(renderer->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|UINT32_C(0x28000000);
 ssx3_native_produce_strip(renderer,banks,4,vertices);if(ssx3_renderer_has_error(renderer))return renderer->native_error?renderer->native_error:EIO;
 
 float ratio=ssx3_native_original_div_f32(o->rows[selected].distance,o->geometry->total_distance);
 double length=ssx3_native_pc24_sub_extended(y0,y1);
 length=ssx3_native_pc24_mul_extended(length,ratio);
 float progress=ssx3_native_pc24_add_store(length,y1);
 float half=ssx3_native_original_mul_f32(o->line_half_width,0.5f);
 x0=ssx3_native_original_sub_f32(hud->center_x,half);
 x1=ssx3_native_original_add_f32(hud->center_x,half);
 struct ssx3_native_strip_vertex fill[4]={
  {u0,v0,128,0,0,128,{x0,y1,0.0f}},{u1,v0,128,0,0,128,{x1,y1,0.0f}},
  {u0,v1,128,0,0,128,{x0,progress,0.0f}},{u1,v1,128,0,0,128,{x1,progress,0.0f}}};
 low=UINT16_MAX;memcpy(&renderer->current_draw_state->texture_id[0],&low,sizeof low);
 renderer->current_draw_state->sort_mode=(renderer->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|UINT32_C(0x2c000000);
 ssx3_native_produce_strip(renderer,banks,4,fill);return ssx3_renderer_has_error(renderer)?(renderer->native_error?renderer->native_error:EIO):0;
}

static float clip_uv(float a,float b,float span_a,float span_b,float height,float base)
{
 double d=ssx3_native_pc24_sub_extended(a,b);
 d=ssx3_native_pc24_mul_registers(d,ssx3_native_pc24_sub_extended(span_a,span_b));
 d=ssx3_native_pc24_divide_memory(d,height);
 return ssx3_native_pc24_add_store(d,base);
}
static float clip_player_uv(float a,float b,float span_a,float span_b,float half,float base)
{
 double d=ssx3_native_pc24_sub_extended(a,b);
 d=ssx3_native_pc24_mul_registers(d,ssx3_native_pc24_sub_extended(span_a,span_b));
 double divisor=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(half),ssx3_native_pc24_load_extended(half));
 d=ssx3_native_pc24_divide_registers(d,divisor);
 return ssx3_native_pc24_add_store(d,base);
}



int ssx3_course_hud_draw_players(struct ssx3_course_hud *hud,const struct ssx3_course_hud_shared *s,
 const struct ssx3_course_progress *o,int32_t selected,struct ssx3_player *const *players,size_t count,
 struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{
 if(!hud||!s||!s->initialized||!o||!o->geometry||selected<0||selected>=6||count>6||(!players&&count)||!renderer||!banks)return EINVAL;
 double centered=ssx3_native_pc24_mul_pair_extended(o->center_fraction,10000.0f);
 float base=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(centered,o->rows[selected].distance));
 float upper=ssx3_native_original_add_f32(base,10000.0f);
 float margin=ssx3_native_original_div_f32(o->visible_distance,hud->distance_scale);
 float lower=ssx3_native_original_sub_f32(base,margin);upper=ssx3_native_original_add_f32(upper,margin);
 for(size_t i=0;i<count;i++){
  const struct ssx3_course_progress_row *row=&o->rows[i];
  enum ssx3_numeric_order lo=ssx3_native_original_compare_f32(row->distance,lower);
  enum ssx3_numeric_order hi=ssx3_native_original_compare_f32(row->distance,upper);
  if(lo==SSX3_NUM_LESS||hi==SSX3_NUM_GREATER)continue;
  unsigned asset_index=1,priority=13;float x=hud->center_x;
  if((int32_t)i!=selected){
   if(!players[i])return EINVAL;
   double offset=ssx3_native_pc24_mul_pair_extended(o->horizontal_scale,row->display);
   double divisor=ssx3_native_pc24_mul_pair_extended(o->lateral_range,100.0f);
   offset=ssx3_native_pc24_divide_registers(offset,divisor);
   x=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(offset,x));
   if(ssx3_player_view_icon_class(players[i])){asset_index=3;priority=14;}
   else {asset_index=2;priority=15;}
  }
  const struct ssx3_course_hud_asset *asset=&s->assets[asset_index];
  const struct ssx3_ui_texture_element *e=asset->element;if(!e)return ENODATA;
  double d=ssx3_native_pc24_sub_extended(row->distance,base);
  d=ssx3_native_pc24_mul_extended(d,hud->distance_scale);
  float y=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(d,hud->inner_bottom));
  float hh=ssx3_native_original_mul_f32(asset->height,0.5f);
  float y0=ssx3_native_original_sub_f32(y,hh),y1=ssx3_native_original_add_f32(y,hh);
  enum ssx3_numeric_order edge0=ssx3_native_original_compare_f32(y0,hud->inner_bottom);
  enum ssx3_numeric_order edge1=ssx3_native_original_compare_f32(y1,hud->inner_top);
  if((edge0!=SSX3_NUM_LESS&&edge0!=SSX3_NUM_UNORDERED)||
     (edge1!=SSX3_NUM_GREATER&&edge1!=SSX3_NUM_UNORDERED))continue;
  float top=e->coordinate[0],bottom=e->coordinate[3];
  if(ssx3_native_original_compare_f32(y0,hud->inner_top)==SSX3_NUM_LESS){
   top=clip_player_uv(top,bottom,y1,hud->inner_top,hh,bottom);y0=hud->inner_top;
  }else if(ssx3_native_original_compare_f32(y1,hud->inner_bottom)==SSX3_NUM_GREATER){
   bottom=clip_player_uv(bottom,top,hud->inner_bottom,y0,hh,top);y1=hud->inner_bottom;
  }
  float hw=ssx3_native_original_mul_f32(asset->width,0.5f);
  float x0=ssx3_native_original_sub_f32(x,hw),x1=ssx3_native_original_add_f32(x,hw);
  float u0=e->coordinate[1],u1=e->coordinate[2];
  struct ssx3_native_strip_vertex vertices[4]={
   {u0,top,128,128,128,128,{x0,y0,0.0f}},{u1,top,128,128,128,128,{x1,y0,0.0f}},
   {u0,bottom,128,128,128,128,{x0,y1,0.0f}},{u1,bottom,128,128,128,128,{x1,y1,0.0f}}};
  uint16_t low=(uint16_t)(uint32_t)e->texture_selector;
  memcpy(&renderer->current_draw_state->texture_id[0],&low,sizeof low);
  renderer->current_draw_state->sort_mode=(renderer->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|(priority<<26);
  ssx3_native_produce_strip(renderer,banks,4,vertices);if(ssx3_renderer_has_error(renderer))return renderer->native_error?renderer->native_error:EIO;
 }
 return 0;
}
int ssx3_course_hud_draw_markers(struct ssx3_course_hud *hud,const struct ssx3_course_hud_shared *s,
 const struct ssx3_course_progress *o,int32_t selected,const struct ssx3_game_mode_process *mode,
 const struct ssx3_frontend_rules *rules,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{
 if(!hud||!s||!s->initialized||!o||!o->geometry||selected<0||selected>=6||!renderer||!banks)return EINVAL;
 int suppress_kind1=0;
 if(o->geometry->marker_count){
  if(!rules)return ENODATA;
  if(rules->flags&UINT32_C(0x200)){int32_t current,round,elapsed;uint8_t flag_b,flag_a;
   int e=ssx3_game_mode_hud_state(mode,&current,&round,&flag_b,&elapsed,&flag_a);if(e)return e;
   suppress_kind1=flag_a!=0;
  }
 }
 double centered=ssx3_native_pc24_mul_pair_extended(o->center_fraction,10000.0f);
 float base=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(centered,o->rows[selected].distance));
 float upper=ssx3_native_original_add_f32(base,10000.0f);
 float margin=ssx3_native_original_div_f32(o->visible_distance,hud->distance_scale);
 float lower=ssx3_native_original_sub_f32(base,margin);upper=ssx3_native_original_add_f32(upper,margin);
 for(size_t i=0;i<o->geometry->marker_count;i++){
  const struct ssx3_course_marker *mark=&o->geometry->markers[i];
  enum ssx3_numeric_order lower_cmp=ssx3_native_original_compare_f32(mark->distance,lower);
  enum ssx3_numeric_order upper_cmp=ssx3_native_original_compare_f32(mark->distance,upper);
  if(lower_cmp==SSX3_NUM_LESS||upper_cmp==SSX3_NUM_GREATER)continue;
  if(mark->kind==1&&suppress_kind1)continue;
  const struct ssx3_course_hud_asset *asset=&s->assets[5+(unsigned)mark->kind];
  const struct ssx3_ui_texture_element *e=asset->element;if(!e)return ENODATA;
  float hw=ssx3_native_original_mul_f32(asset->width,0.5f),hh=ssx3_native_original_mul_f32(asset->height,0.5f);
  double d=ssx3_native_pc24_sub_extended(mark->distance,base);
  d=ssx3_native_pc24_mul_extended(d,hud->distance_scale);
  float y=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(d,hud->inner_bottom));
  float y0=ssx3_native_original_sub_f32(y,hh),y1=ssx3_native_original_add_f32(y,hh);
  enum ssx3_numeric_order edge0=ssx3_native_original_compare_f32(y0,hud->inner_bottom);
  enum ssx3_numeric_order edge1=ssx3_native_original_compare_f32(y1,hud->inner_top);
  if((edge0!=SSX3_NUM_LESS&&edge0!=SSX3_NUM_UNORDERED)||
     (edge1!=SSX3_NUM_GREATER&&edge1!=SSX3_NUM_UNORDERED))continue;
  float top=e->coordinate[0],bottom=e->coordinate[3];
  if(ssx3_native_original_compare_f32(y0,hud->inner_top)==SSX3_NUM_LESS){
   top=clip_uv(top,bottom,y1,hud->inner_top,asset->height,bottom);y0=hud->inner_top;
  }else if(ssx3_native_original_compare_f32(y1,hud->inner_bottom)==SSX3_NUM_GREATER){
   bottom=clip_uv(bottom,top,hud->inner_bottom,y0,asset->height,top);y1=hud->inner_bottom;
  }
  float x0=ssx3_native_original_sub_f32(hud->center_x,hw),x1=ssx3_native_original_add_f32(hud->center_x,hw);
  float u0=e->coordinate[1],u1=e->coordinate[2];
  struct ssx3_native_strip_vertex vertices[4]={
   {u0,top,128,128,128,128,{x0,y0,0.0f}},{u1,top,128,128,128,128,{x1,y0,0.0f}},
   {u0,bottom,128,128,128,128,{x0,y1,0.0f}},{u1,bottom,128,128,128,128,{x1,y1,0.0f}}};
  uint16_t low=(uint16_t)(uint32_t)e->texture_selector;
  memcpy(&renderer->current_draw_state->texture_id[0],&low,sizeof low);
  renderer->current_draw_state->sort_mode=(renderer->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|UINT32_C(0x30000000);
  ssx3_native_produce_strip(renderer,banks,4,vertices);if(ssx3_renderer_has_error(renderer))return renderer->native_error?renderer->native_error:EIO;
 }
 return 0;
}


int ssx3_course_hud_draw(struct ssx3_course_hud *hud,struct ssx3_course_hud_shared *s,
 struct ssx3_course_progress *o,struct ssx3_player *selected,struct ssx3_player *const *players,size_t count,
 const struct ssx3_game_mode_process *mode,const struct ssx3_frontend_rules *rules,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 struct ssx3_native_view_matrix_stack *view)
{
 if(!hud||!s||!o||!r||!banks||!view)return EINVAL;
 if(o->reset_pending||!o->enabled||!selected||!o->geometry)return 0;
 if(!s->initialized)return ENODATA;
 int32_t index=selected->selection_index;
 if(index<0||(size_t)index>=count||count>6||!players)return EINVAL;
 int error=ssx3_course_hud_update_display(hud,o,index,count);if(error)return error;
 if(!ssx3_renderer_state_scope_available(r))return EBUSY;
 if(!ssx3_renderer_view_stack_push(r,view))return EBUSY;
 struct ssx3_render_state *prior=r->current_draw_state;
 prior[1]=prior[0];r->current_draw_state=prior+1;
 *r->current_draw_state=r->globals->default_state;
 struct ssx3_render_state *state=r->current_draw_state;
 state->raster=(state->raster&UINT32_C(0xfff3ffff))|UINT32_C(0x00100000);
 state->raster&=UINT32_C(0xfffe7fff);
 state->raster=(state->raster&UINT32_C(0xffff8a7f))|UINT32_C(0x00000a00);
 state->raster=(state->raster&UINT32_C(0xffffff97))|UINT32_C(0x14);
 ssx3_renderer_view_stack_identity(r,view);
 error=ssx3_course_hud_draw_percentage(hud,s,o,index,r,banks);
 if(!error)error=ssx3_course_hud_draw_arrows(hud,s,o,index,count,r,banks);
 if(!error)error=ssx3_course_hud_draw_line(hud,s,o,index,r,banks);
 if(!error)error=ssx3_course_hud_draw_players(hud,s,o,index,players,count,r,banks);
 if(!error)error=ssx3_course_hud_draw_markers(hud,s,o,index,mode,rules,r,banks);
 r->current_draw_state=prior;
 if(!ssx3_renderer_view_stack_pop(r,view)&&!error)error=EIO;
 if(!error){hud->previous_player=index;hud->previous_player_known=1;}
 return error;
}

static int ssx3_course_hud_split_icon(const struct ssx3_course_hud *hud,
 const struct ssx3_course_hud_asset *asset,float x,float y,unsigned side,unsigned marker,
 float bottom,float fade_top,float fade_bottom,float inverse,unsigned priority,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 const struct ssx3_ui_texture_element *e=asset->element;if(!e)return ENODATA;
 float half=ssx3_native_original_mul_f32(asset->height,0.5f);
 float y0=ssx3_native_original_sub_f32(y,half),y1=ssx3_native_original_add_f32(y,half);
 enum ssx3_numeric_order a=ssx3_native_original_compare_f32(y0,hud->viewport[1]);
 enum ssx3_numeric_order b=ssx3_native_original_compare_f32(y1,bottom);
 if((a!=SSX3_NUM_GREATER&&a!=SSX3_NUM_UNORDERED)||
    (b!=SSX3_NUM_LESS&&b!=SSX3_NUM_UNORDERED))return 0;
 float alpha=1.0f;double difference=0.0;int fading=0;
 a=ssx3_native_original_compare_f32(y0,fade_top);
 if(a==SSX3_NUM_LESS){difference=ssx3_native_pc24_sub_extended(fade_top,y0);fading=1;}
 else if(ssx3_native_original_compare_f32(y1,fade_bottom)==SSX3_NUM_GREATER){
  difference=ssx3_native_pc24_sub_extended(y1,fade_bottom);fading=1;
 }
 if(fading){
  double v=ssx3_native_pc24_mul_extended(difference,inverse);
  alpha=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(v,1.0f));
  if(ssx3_native_original_compare_f32(alpha,0.0f)==SSX3_NUM_LESS)alpha=0.0f;
 }
 uint32_t alpha_bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(alpha,128.0f));
 int32_t opacity;memcpy(&opacity,&alpha_bits,sizeof opacity);
 float width=marker?ssx3_native_original_mul_f32(asset->width,0.5f):asset->width;
 float x0=side?x:ssx3_native_original_sub_f32(x,width);
 float x1=side?ssx3_native_original_add_f32(x,width):x;
 float u0=e->coordinate[1],u1=e->coordinate[2];
 if(marker){float mid=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(u1),ssx3_native_pc24_load_extended(u0)),0.5f));if(side)u0=mid;else u1=mid;}
 else if(!side){float t=u0;u0=u1;u1=t;}
 float v0=e->coordinate[0],v1=e->coordinate[3];
 struct ssx3_native_strip_vertex vertices[4]={
  {u0,v0,128,128,128,opacity,{x0,y0,0.0f}},{u1,v0,128,128,128,opacity,{x1,y0,0.0f}},
  {u0,v1,128,128,128,opacity,{x0,y1,0.0f}},{u1,v1,128,128,128,opacity,{x1,y1,0.0f}}};
 uint16_t low=(uint16_t)(uint32_t)e->texture_selector;
 memcpy(&r->current_draw_state->texture_id[0],&low,sizeof low);
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|(priority<<26);
 ssx3_native_produce_strip(r,banks,4,vertices);
 return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}

int ssx3_course_hud_draw_split(struct ssx3_course_hud *hud,struct ssx3_course_hud_shared *s,
 struct ssx3_course_progress *o,struct ssx3_player *selected,struct ssx3_player *const *players,size_t count,
 const struct ssx3_game_mode_process *mode,const struct ssx3_frontend_rules *rules,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 struct ssx3_native_view_matrix_stack *view,unsigned side)
{
 if(!hud||!s||!o||!r||!banks||!view)return EINVAL;
 if(o->reset_pending||!o->enabled||!selected||!o->geometry)return 0;
 if(!s->initialized)return ENODATA;
 int32_t index=selected->selection_index;
 if(index<0||(size_t)index>=count||count>6||!players)return EINVAL;
 int error=ssx3_course_hud_update_display(hud,o,index,count);if(error)return error;
 float x=side?hud->viewport[0]:ssx3_native_original_add_f32(hud->viewport[0],hud->viewport[2]);
 if(!ssx3_renderer_state_scope_available(r))return EBUSY;
 if(!ssx3_renderer_view_stack_push(r,view))return EBUSY;
 struct ssx3_render_state *prior=r->current_draw_state;
 prior[1]=prior[0];r->current_draw_state=prior+1;
 *r->current_draw_state=r->globals->default_state;
 struct ssx3_render_state *state=r->current_draw_state;
 state->raster=(state->raster&UINT32_C(0xfff3ffff))|UINT32_C(0x00100000);
 state->raster&=UINT32_C(0xfffe7fff);
 state->raster=(state->raster&UINT32_C(0xffff8a7f))|UINT32_C(0x00000a00);
 state->raster=(state->raster&UINT32_C(0xffffff97))|UINT32_C(0x14);
 ssx3_renderer_view_stack_identity(r,view);
 const struct ssx3_ui_texture_element *e=s->assets[0].element;
 if(!e)error=ENODATA;
 else {
  double centered=ssx3_native_pc24_mul_pair_extended(o->center_fraction,10000.0f);
  float base=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(centered,o->rows[index].distance));
  float upper=ssx3_native_original_add_f32(base,10000.0f);
  float half=ssx3_native_original_mul_f32(o->line_half_width,0.5f);
  float x0=ssx3_native_original_sub_f32(x,half),x1=ssx3_native_original_add_f32(x,half);
  float y0=hud->viewport[1],y1=ssx3_native_original_add_f32(y0,hud->viewport[3]);
  float u0=e->coordinate[1],u1=e->coordinate[2],v0=e->coordinate[0],v1=e->coordinate[3];
  struct ssx3_native_strip_vertex vertices[4]={
   {u0,v0,128,128,128,128,{x0,y1,0.0f}},{u1,v0,128,128,128,128,{x1,y1,0.0f}},
   {u0,v1,128,128,128,128,{x0,y0,0.0f}},{u1,v1,128,128,128,128,{x1,y0,0.0f}}};
  uint16_t low=(uint16_t)(uint32_t)e->texture_selector;
  memcpy(&state->texture_id[0],&low,sizeof low);
  state->sort_mode=(state->sort_mode&UINT32_C(0x03ffffff))|UINT32_C(0x28000000);
  ssx3_native_produce_strip(r,banks,4,vertices);
  error=ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
  float inverse=ssx3_native_original_div_f32(1.0f,o->visible_distance);
  float fade_top=ssx3_native_original_add_f32(y0,o->visible_distance);
  float fade_bottom=ssx3_native_original_sub_f32(y1,o->visible_distance);
  for(size_t i=0;!error&&i<count;i++){
   float distance=o->rows[i].distance;
   if(ssx3_native_original_compare_f32(distance,base)==SSX3_NUM_LESS||
      ssx3_native_original_compare_f32(distance,upper)==SSX3_NUM_GREATER)continue;
   unsigned asset=8,priority=13;
   if((int32_t)i!=index){if(!players[i]){error=ENODATA;break;}
    if(ssx3_player_view_icon_class(players[i])){asset=10;priority=14;}else{asset=9;priority=15;}}
   double d=ssx3_native_pc24_sub_extended(distance,base);
   d=ssx3_native_pc24_mul_extended(d,hud->viewport_distance_scale);
   float y=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(d,y1));
   error=ssx3_course_hud_split_icon(hud,&s->assets[asset],x,y,side,0,y1,fade_top,fade_bottom,inverse,priority,r,banks);
  }
  int suppress=0;
  if(!error&&o->geometry->marker_count){
   if(!rules)error=ENODATA;
   else if(rules->flags&UINT32_C(0x200)){int32_t current,round,elapsed;uint8_t flag_b,flag_a;
    error=ssx3_game_mode_hud_state(mode,&current,&round,&flag_b,&elapsed,&flag_a);if(!error)suppress=flag_a!=0;}
  }
  for(size_t i=0;!error&&i<o->geometry->marker_count;i++){
   const struct ssx3_course_marker *mark=&o->geometry->markers[i];
   if(ssx3_native_original_compare_f32(mark->distance,base)==SSX3_NUM_LESS||
      ssx3_native_original_compare_f32(mark->distance,upper)==SSX3_NUM_GREATER||(mark->kind==1&&suppress))continue;
   if(mark->kind<0||mark->kind>2){error=ERANGE;break;}
   double d=ssx3_native_pc24_sub_extended(mark->distance,base);
   d=ssx3_native_pc24_mul_extended(d,hud->viewport_distance_scale);
   float y=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(d,y1));
   error=ssx3_course_hud_split_icon(hud,&s->assets[5+(unsigned)mark->kind],x,y,side,1,y1,fade_top,fade_bottom,inverse,12,r,banks);
  }
 }
 r->current_draw_state=prior;
 if(!ssx3_renderer_view_stack_pop(r,view)&&!error)error=EIO;
 if(!error){hud->previous_player=index;hud->previous_player_known=1;}
 return error;
}
