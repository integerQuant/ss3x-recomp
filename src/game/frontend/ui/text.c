#include "frontend/ui/text.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/group.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/fonts.h"
#include "frontend/ui/context.h"
#include "frontend/menus/menu_layout.h"
#include "frontend/ui/engine.h"
#include "rendering/fonts/font_measure.h"
#include "rendering/renderer/internal.h"
#include <string.h>
#include <stdlib.h>
#include <errno.h>
struct ssx3_ui_text_globals ssx3_native_process_ui_text={
 .separator=0x5c,.shadow_x=2.0f,.shadow_y=2.0f,
 .default_vector={0.5f,0.0f,0.0f,0.0f}
};
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
void ssx3_ui_text_globals_initialize(struct ssx3_ui_text_globals *globals)
{
 *globals=(struct ssx3_ui_text_globals){.separator=0x5c,.shadow_x=2.0f,.shadow_y=2.0f,
  .default_vector={0.5f,0.0f,0.0f,0.0f}};
}
void ssx3_ui_text_construct(struct ssx3_ui_text *text,struct ssx3_ui_screen *screen,
 const float initial[3],const float defaults[4])
{
 ssx3_ui_object_construct(&text->object,initial);text->object.screen=screen;
 /* 1A8B30 clears bits 3–6 and sets bit 2. The unconsumed preserved bit 7
  * is not represented; the load replaces bits 0–2 before use. */
 text->text_flags=4;
 text->line_count=0;text->line_starts=NULL;text->text_buffer=NULL;text->text_key=0;
 text->text_capacity=text->line_capacity=0;
 memcpy(text->default_first,defaults,4*sizeof(float));
 memcpy(text->default_second,defaults,4*sizeof(float));
}
int ssx3_ui_text_load(struct ssx3_ui_text *text,const void *data,size_t bytes,
 const struct ssx3_ui_node_definition *definition)
{
 if(bytes<0x28)return 0;
 const unsigned char *record=data;
 if((record[0x22]&1u)&&bytes<0x2c)return 0;
 ssx3_ui_object_load_mesh_header(&text->object,definition->identifier,definition->source_flags,definition);
 text->text_flags=(unsigned char)((text->text_flags&~3u)|(record[0x20]&3u));
 text->text_flags=(unsigned char)((text->text_flags&~4u)|((record[0x22]&1u)<<2));
 text->text_key=u32(record+0x24);
 text->object.flags&=~UINT32_C(4);
 if(text->text_flags&4u){
  for(unsigned i=0;i<4;i++){
   float value=ssx3_native_original_i32_f32((int32_t)record[0x28+i]);
   text->explicit_color[i]=ssx3_native_original_div_f32(value,255.0f);
  }
 }
 return 1;
}
/* 1A88E0: count is cleared before releasing the two distinct owners. */
void ssx3_ui_text_clear(struct ssx3_ui_text *text)
{
 text->line_count=0;
 free(text->line_starts);text->line_starts=NULL;
 free(text->text_buffer);text->text_buffer=NULL;
 text->text_capacity=text->line_capacity=0;
}
static int text_copy(struct ssx3_ui_text *text,const uint16_t *source,size_t length,int *error)
{
 if(!text->text_buffer||length>=text->text_capacity){
  uint16_t *next=malloc((length+1)*sizeof *next);
  if(!next){ssx3_ui_text_clear(text);*error=ENOMEM;return 0;}
  memcpy(next,source,(length+1)*sizeof *next);
  free(text->text_buffer);
  text->text_buffer=next;text->text_capacity=(uint16_t)(length+1);
 }else if(source!=text->text_buffer)memmove(text->text_buffer,source,(length+1)*sizeof *source);
 return 1;
}
/* 1A89A0 and 1A8930. Repeated separators and CR each split one line;
 * the original retains its signed 8-bit line-count result. */
int ssx3_ui_text_set_wide(struct ssx3_ui_text *text,const uint16_t *source,size_t length,
 const uint16_t *live_separator,int *error)
{
 text->object.flags|=4u;text->text_flags|=8u;
 if(length>800){ssx3_ui_text_clear(text);return 1;}
 if(!text_copy(text,source,length,error))return 0;
 uint16_t separator=*live_separator;unsigned count=1;
 for(size_t i=0;i<length;){
  if(text->text_buffer[i]==separator&&text->text_buffer[i+1]==separator){i+=2;++count;}
  else {if(text->text_buffer[i]==13)++count;++i;}
 }
 uint8_t low=(uint8_t)count;int8_t signed_count;memcpy(&signed_count,&low,1);
 text->line_count=signed_count;
 if(text->line_count<=1)return 1;
 /* A wrapped positive source count would allocate fewer pointer slots than
  * the actual split produces. Fail at ownership admission instead of
  * creating an undersized native array. */
 if(count>127u){ssx3_ui_text_clear(text);*error=EOVERFLOW;return 0;}
 if(!text->line_starts||count>text->line_capacity){
  uint16_t **lines=realloc(text->line_starts,count*sizeof *lines);
  if(!lines){ssx3_ui_text_clear(text);*error=ENOMEM;return 0;}
  text->line_starts=lines;text->line_capacity=(uint16_t)count;
 }
 text->line_starts[0]=text->text_buffer;
 separator=*live_separator;
 size_t next=1;
 for(size_t i=0;i<length;){
  if(text->text_buffer[i]==separator&&text->text_buffer[i+1]==separator){
   text->text_buffer[i]=0;i+=2;text->line_starts[next++]=text->text_buffer+i;
  }else if(text->text_buffer[i]==13){
   text->text_buffer[i]=0;++i;text->line_starts[next++]=text->text_buffer+i;
  }else ++i;
 }
 return 1;
}
int ssx3_ui_text_set_wrapped(struct ssx3_ui_text *text,const uint16_t *source,size_t length,
 const uint16_t *live_separator,int *error)
{
 text->object.flags|=4u;
 struct ssx3_ui_engine *engine=text->object.screen->context->engine;
 struct ssx3_ui_fonts *fonts=engine->fonts;
 unsigned index=text->text_flags&3u;
 struct ssx3_native_font_resource *font=fonts?fonts->entries[index].font:NULL;
 if(!font)return 1; /* The original font-missing branch returns here. */
 if(length>INT32_MAX||length>(SIZE_MAX/sizeof(uint16_t))-1u){*error=EOVERFLOW;return 0;}
 if(length>800)return ssx3_ui_text_set_wide(text,source,length,live_separator,error);
 if(!text_copy(text,source,length,error))return 0;
 uint16_t *copy=text->text_buffer;
 size_t cursor=0;int32_t last_space=-1;float width=0.0f;
 uint16_t separator=*live_separator;
 while(cursor<length){
  uint16_t code=copy[cursor];
  if(code==separator&&copy[cursor+1]==separator){
   last_space=-1;width=0.0f;cursor+=2;continue;
  }
  const struct ssx3_native_glyph *glyph=ssx3_native_font_find_glyph(&font->data.lookup,code);
  float advance=glyph?ssx3_native_original_i32_f32(glyph->advance):0.0f;
  advance=ssx3_native_original_mul_f32(advance,text->object.scale[0]);
  width=ssx3_native_original_add_f32(advance,width);
  if(code==0x20)last_space=(int32_t)cursor;
  if(ssx3_native_original_compare_f32(width,text->object.parameters[0])==SSX3_NUM_GREATER&&last_space>=0){
   copy[(size_t)last_space]=13;cursor=(size_t)last_space;last_space=-1;width=0.0f;
  }
  separator=*live_separator;++cursor;
 }
 return ssx3_ui_text_set_wide(text,copy,length,live_separator,error);
}
/* 1A9410: localization is borrowed only across the synchronous direct or
 * font-wrapped copy. The UI actor owns font and locale lifetime. */
int ssx3_ui_text_resolve(struct ssx3_ui_text *text,struct ssx3_ui_locale *locale,
 const uint16_t *separator,int *error)
{
 if(!text->text_key||!locale)return 1;
 const uint16_t *source;
 if(!ssx3_ui_locale_lookup(locale,text->text_key,&source,error))return 0;
 if(source){
  size_t length=0;while(source[length])++length;
  if((text->object.flags&0x80u)||(text->text_flags&0x40u)){
   if(!ssx3_ui_text_set_wrapped(text,source,length,separator,error))return 0;
  }else if(!ssx3_ui_text_set_wide(text,source,length,separator,error))return 0;
 }
 text->object.flags|=4u;return 1;
}
/* 1A8E9C–1A8F86: the process owns the font style and text globals. This
 * writes its real effective scale/color/shadow state before any measurement. */
void ssx3_ui_text_prepare_font(const struct ssx3_ui_text *text,struct ssx3_native_font_instance *font,
 float base_x,float base_y,const struct ssx3_ui_text_globals *globals)
{
 font->scale_x=ssx3_native_original_mul_f32(text->object.scale[0],base_x);
 font->scale_y=ssx3_native_original_mul_f32(text->object.scale[1],base_y);
 const float *color;
 if((text->object.flags&0x20u)&&(text->text_flags&0x10u))color=text->default_first;
 else if(!(text->object.flags&8u)&&(text->text_flags&0x20u))color=text->default_second;
 else color=text->object.color;
 memcpy(font->color,color,4*sizeof(float));
 if(text->text_flags&4u){
  memcpy(&font->shadow_color[0],&text->object.color[0],sizeof(float));
  memcpy(&font->shadow_color[1],&text->explicit_color[1],3*sizeof(float));
  memcpy(&font->shadow_x,&globals->shadow_x,sizeof(float));
  memcpy(&font->shadow_y,&globals->shadow_y,sizeof(float));
 }else {font->shadow_x=0.0f;font->shadow_y=0.0f;}
}

/* The source resolves text, optionally updates the shared debug-W buffer,
 * then selects the live font and publishes its effective style. A NULL
 * result is the original absent-text/font early return, not a drawn node. */
int ssx3_ui_text_begin_draw(struct ssx3_ui_text *text,struct ssx3_ui_text_globals *globals,
 struct ssx3_native_font_resource **out,int *error)
{
 *out=NULL;
 struct ssx3_ui_engine *engine=text->object.screen->context->engine;
 if(!text->text_buffer || !(text->object.flags&4u))
  if(!ssx3_ui_text_resolve(text,engine->locale,&globals->separator,error))return 0;
 engine=text->object.screen->context->engine;
 struct ssx3_ui_locale *locale=engine->locale;
 struct ssx3_ui_fonts *fonts=engine->fonts;
 struct ssx3_native_font_resource *font=fonts?fonts->entries[text->text_flags&3u].font:NULL;
 if(locale && (locale->mode_flags&8u)){
  if(!font)return 1;
  float advance=ssx3_native_font_advance8(&font->data.lookup,'W');
  float scaled=ssx3_native_original_mul_f32(advance,text->object.scale[0]);
  uint32_t bits=ssx3_native_original_divide_integer(text->object.parameters[0],scaled);
  int32_t count;memcpy(&count,&bits,sizeof count);
  unsigned n=(count>0 && count<1024)?(unsigned)count:0;
  for(unsigned i=0;i<n;i++)globals->debug_w_text[i]='W';
  globals->debug_w_text[n]=0;
 }
 if(!text->text_buffer)return 1;
 /* Re-fetch after resolve, which may enter the actual font/locale owner. */
 fonts=engine->fonts;
 font=fonts?fonts->entries[text->text_flags&3u].font:NULL;
 if(!font)return 1;
 ssx3_ui_text_prepare_font(text,&font->style,font->style.base_scale_x,
                           font->style.base_scale_y,globals);
 *out=font;return 1;
}

/* 1AC0B0 applies the game-defined horizontal and vertical anchors. */
static void text_anchor(const struct ssx3_ui_text *text,float point[2],float width,float height)
{
 unsigned anchor=(text->object.flags>>13)&0x3fu;
 if(!(anchor&1u))
  point[1]=(anchor&4u)?ssx3_native_original_sub_f32(point[1],height):
   ssx3_native_original_sub_product(point[1],height,0.5f);
 if(!(anchor&8u))
  point[0]=(anchor&0x20u)?ssx3_native_original_sub_f32(point[0],width):
   ssx3_native_original_sub_product(point[0],width,0.5f);
}
int ssx3_ui_text_line_bounds(const struct ssx3_ui_text *text,float out[4])
{
 if(!text||!out||!text->object.screen||!text->object.screen->context||!text->text_buffer||text->line_count!=1||
    !(text->object.flags&0x40u)||(text->object.flags&0x20u))return 0;
 const struct ssx3_ui_engine *engine=text->object.screen->context->engine;
 const struct ssx3_native_font_resource *resource=engine->fonts?engine->fonts->entries[text->text_flags&3u].font:NULL;
 if(!resource||!engine->text_globals)return 0;
 struct ssx3_native_font_instance font=resource->style;
 ssx3_ui_text_prepare_font(text,&font,font.base_scale_x,font.base_scale_y,engine->text_globals);
 float bounds[4];ssx3_native_font_measure16(&font,text->object.scale[0],text->object.scale[1],text->text_buffer,bounds,0);
 float height=ssx3_native_original_mul3_f32(ssx3_native_original_i32_f32(resource->data.line_height),text->object.scale[1],font.base_scale_y);
 float point[2]={0,0};
 for(const struct ssx3_ui_object *o=&text->object;o;o=o->parent){
  if(o->flags&0x20u)return 0;
  point[0]=ssx3_native_original_add_f32(point[0],o->position[0]);point[1]=ssx3_native_original_add_f32(point[1],o->position[1]);
 }
 text_anchor(text,point,bounds[2],height);
 point[0]=ssx3_native_original_mul_add_f32(font.asset->origin_x,font.scale_x,point[0]);
 point[1]=ssx3_native_original_mul_add_f32(font.asset->origin_y,font.scale_y,point[1]);
 float right=bounds[2]-bounds[0];if(right<bounds[2])right=bounds[2];
 float bottom=bounds[3]-bounds[1];if(bottom<height)bottom=height;
 out[0]=point[0]+bounds[0];out[1]=point[1]+bounds[1];out[2]=point[0]+right;out[3]=point[1]+bottom;
 return out[2]>=out[0]&&out[3]>=out[1];
}
static void text_node_draw(struct ssx3_ui_object *object,struct ssx3_renderer *renderer,
 struct ssx3_command_banks *banks,float parent_x,float parent_y)
{
 struct ssx3_ui_text *text=(struct ssx3_ui_text *)object;
 struct ssx3_ui_engine *engine=object->screen->context->engine;
 struct ssx3_ui_text_globals *globals=engine->text_globals;
 struct ssx3_native_font_resource *font=NULL;int error=0;
 if(!ssx3_ui_text_begin_draw(text,globals,&font,&error)){
  if(!engine->native_error)engine->native_error=error?error:EIO;
  ssx3_renderer_native_fail(renderer);return;
 }
 if(!font)return;
 float measure_x=object->scale[0],measure_y=object->scale[1];
 struct ssx3_ui_locale *locale=engine->locale;
 renderer->current_draw_state->sort_mode=(renderer->current_draw_state->sort_mode&0x03ffffffu)|
  ((((object->flags>>8)&31u)+10u)<<26);
 float y=ssx3_native_original_add_f32(parent_y,object->position[1]);
 float x=ssx3_native_original_add_f32(parent_x,object->position[0]);
 uint32_t group=object->list_group?object->list_group->object.identifier:0;
 int control_help=object->screen->asset_id==0x0a65d25c&&object->position[0]==48.0f&&object->position[1]==400.0f;
 int footer=(control_help||group==UINT32_C(0x03253174)||group==UINT32_C(0x03277174)||object->identifier==UINT32_C(0x0c35a534))&&
  y>=395.0f&&y<=402.0f&&ssx3_fe_menu_margin(renderer)>0.0f;
 int message_header=object->screen->asset_id==SSX3_FE_MESSAGE_VIEW&&group==0x007b0b25&&ssx3_fe_menu_margin(renderer)>0.0f;
 if(footer){
  if(control_help)x+=ssx3_fe_menu_left(ssx3_fe_menu_margin(renderer))*0.76f;
  y+=6.0f;
 }
 for(int32_t i=0;i<text->line_count;i++){
  const uint16_t *line=i?text->line_starts[i]:text->text_buffer;
  if(locale&&(locale->mode_flags&8u))line=globals->debug_w_text;
  uint16_t temporary[1028];
  int shortened=(text->text_flags&0x40u)&&text->line_count>1;
  if(shortened){
   size_t n=0;while(n<1024&&line[n])++n;
   if(n==1024){
    if(!engine->native_error)engine->native_error=EOVERFLOW;ssx3_renderer_native_fail(renderer);return;
   }
   memcpy(temporary,line,n*sizeof *temporary);
   temporary[n]='.';temporary[n+1]='.';temporary[n+2]='.';temporary[n+3]=0;
   line=temporary;
  }
  float bounds[4];
  ssx3_native_font_measure16(&font->style,measure_x,measure_y,line,bounds,0);
  float height=ssx3_native_original_mul3_f32(ssx3_native_original_i32_f32(font->data.line_height),
                                             object->scale[1],font->style.base_scale_y);
  float point[2]={x,y};text_anchor(text,point,bounds[2],height);
  if(!shortened){
   double next=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(font->data.line_height),font->style.base_scale_y);
   next=ssx3_native_pc24_mul_extended(next,object->scale[1]);
   next=ssx3_native_pc24_add_memory_extended(next,y);
   y=ssx3_native_pc24_add_store(next,3.0f);
  }
  if(footer||message_header){
   struct ssx3_native_font_instance style=font->style;
   style.color[1]=style.color[2]=style.color[3]=1.0f;
   ssx3_native_font_draw16(renderer,banks,&style,point[0],point[1],line);
  }else ssx3_native_font_draw16(renderer,banks,&font->style,point[0],point[1],line);
  if(shortened||ssx3_renderer_has_error(renderer))return;
 }
}
static void text_node_destroy(struct ssx3_ui_object *object)
{
 struct ssx3_ui_text *text=(struct ssx3_ui_text *)object;
 ssx3_ui_text_clear(text);ssx3_ui_object_destroy_base(object);
}
static const struct ssx3_ui_node_ops text_node_ops={text_node_draw,text_node_destroy};
int ssx3_ui_text_is(const struct ssx3_ui_object *object)
{return object&&object->node_ops==&text_node_ops;}
void ssx3_ui_text_bind_node(struct ssx3_ui_text *text)
{text->object.node_ops=&text_node_ops;}
