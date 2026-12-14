#include "gameplay/hud/course_progress_hud.h"
#include "grid/world/course_progress.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/ui/textures.h"
#include "frontend/ui/fonts.h"
#include "rendering/fonts/font_resource.h"
#include "rendering/fonts/font_measure.h"
#include "rendering/fonts/font_draw.h"
#include <stdio.h>
#include "frontend/ui/engine.h"
#include "frontend/ui/first_state_context.h"
#include <errno.h>
#include <string.h>
void ssx3_course_hud_shared_construct(struct ssx3_course_hud_shared *s)
{
 static const struct {const char *name;float width,height;} initial[11]={
  {"radarline",8,8},{"radar1P ply",43,23},{"radar1P encpu",30,18},
  {"radar1P enply",24,15},{"offup",20,12},{"chkstart",40,8},
  {"chkpt",40,8},{"chkstart",40,8},{"radar2P ply",17,24},
  {"radar2P encpu",14,19},{"radar2P enply",14,19}};
 memset(s,0,sizeof *s);for(size_t i=0;i<11;i++){
  s->assets[i].name=initial[i].name;s->assets[i].width=initial[i].width;s->assets[i].height=initial[i].height;
 }
}
int ssx3_course_hud_construct(struct ssx3_course_hud *hud,struct ssx3_course_hud_shared *s)
{
 if(!hud||!s)return EINVAL;if(s->instances==UINT32_MAX)return EOVERFLOW;
 hud->previous_player=-1;hud->previous_player_known=1;
 const float viewport[4]={0.0f,0.0f,640.0f,480.0f};
 int error=ssx3_course_hud_layout(hud,s,viewport);if(error)return error;
 ++s->instances;return 0;
}
int ssx3_course_hud_bind(struct ssx3_course_hud *hud,struct ssx3_course_hud_shared *s,const struct ssx3_ui_textures *textures,const struct ssx3_ui_fonts *fonts,const float viewport[4])
{
 if(!hud||!s||!textures||!fonts||!viewport||!s->instances)return EINVAL;
 if(!s->initialized){
 for(size_t i=0;i<11;i++){
  uint32_t id=ssx3_ui_name_id(s->assets[i].name);s->assets[i].element=NULL;
  for(size_t j=0;j<textures->element_count;j++)if(textures->elements[j].identifier==id){s->assets[i].element=&textures->elements[j];break;}
 }
 uint32_t font_id=ssx3_ui_name_id("fefont");s->font=NULL;
 for(unsigned i=0;i<fonts->count;i++)if(fonts->entries[i].name==font_id){s->font=fonts->entries[i].font;break;}
 s->initialized=1;
 }
 return ssx3_course_hud_layout(hud,s,viewport);
}
int ssx3_course_hud_destroy(struct ssx3_course_hud_shared *s)
{if(!s||!s->instances)return EINVAL;if(!--s->instances)s->initialized=0;return 0;}
int ssx3_course_hud_layout(struct ssx3_course_hud *hud,const struct ssx3_course_hud_shared *s,const float viewport[4])
{
 if(!hud||!s||!viewport)return EINVAL;
 float text_height=30.0f;
 if(s->initialized){
  if(!s->font||!s->font->constructed)return ENODATA;
  text_height=ssx3_native_original_mul3_f32(ssx3_native_original_i32_f32(s->font->data.line_height),
   s->font->style.base_scale_y,0x1.5559b4p-1f);
 }
 float halfwidth=ssx3_native_original_mul_add_f32(viewport[2],0.5f,viewport[0]);
 double bottom=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(viewport[1]),ssx3_native_pc24_load_extended(viewport[3]));
 bottom=ssx3_native_pc24_sub_memory_extended(bottom,text_height);
 hud->text_x=halfwidth;hud->text_y=ssx3_native_pc24_store_extended(bottom);
 hud->top=viewport[1];hud->bottom=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(bottom,12.0f));
 hud->center_x=halfwidth;hud->inner_top=ssx3_native_original_add_f32(text_height,viewport[1]);hud->inner_bottom=hud->bottom;
 double extent=ssx3_native_pc24_sub_extended(hud->bottom,hud->top);
 extent=ssx3_native_pc24_sub_memory_extended(extent,12.0f);
 float stored_extent=ssx3_native_pc24_store_extended(extent);
 hud->distance_scale=ssx3_native_original_div_f32(stored_extent,10000.0f);
 memcpy(hud->viewport,viewport,sizeof hud->viewport);
 hud->viewport_distance_scale=ssx3_native_original_div_f32(viewport[3],10000.0f);return 0;
}
