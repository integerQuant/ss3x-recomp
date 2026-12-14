#include "frontend/ui/text_list.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/context.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/fonts.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/scrollbar.h"
#include "frontend/ui/input.h"
#include "rendering/fonts/font_measure.h"
#include "rendering/renderer/renderer.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

static struct ssx3_ui_engine *engine(struct ssx3_ui_text_list *list)
{return list->children.object.screen->context->engine;}
static uint32_t read32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
struct ssx3_native_font_resource *ssx3_ui_text_list_font(struct ssx3_ui_text_list *list)
{struct ssx3_ui_fonts *fonts=engine(list)->fonts;return fonts?fonts->entries[(list->style>>1)&3u].font:NULL;}
void ssx3_ui_text_list_clear(struct ssx3_ui_text_list *list)
{
 for(unsigned i=0;i<list->row_count;i++)free(list->rows[i]);
 free(list->rows);list->rows=NULL;list->row_count=0;list->first_row=0;
}
/* 1ACE00, ownership established before publishing a new row. */
int ssx3_ui_text_list_append_row(struct ssx3_ui_text_list *list,const uint16_t *source,int *error)
{
 if(!list||!source||!error){if(error)*error=EINVAL;return 0;}
 *error=0;if(list->row_count==UINT16_MAX){*error=EOVERFLOW;return 0;}
 size_t count=0;while(source[count]){if(count==(SIZE_MAX/sizeof(uint16_t))-1){*error=EOVERFLOW;return 0;}++count;}
 uint16_t *copy=malloc((count+1)*sizeof *copy);if(!copy){*error=ENOMEM;return 0;}
 memcpy(copy,source,(count+1)*sizeof *copy);
 uint16_t **rows=realloc(list->rows,((size_t)list->row_count+1)*sizeof *rows);
 if(!rows){free(copy);*error=ENOMEM;return 0;}
 list->rows=rows;list->rows[list->row_count++]=copy;return 1;
}
const uint16_t *ssx3_ui_text_list_row(const struct ssx3_ui_text_list *list,int32_t index)
{return index>=0&&(uint32_t)index<list->row_count?list->rows[index]:NULL;}
/* 1AD4F0 uses a literal pair of backslashes, unlike the separate text node's
 * mutable separator. With no space it breaks at cursor-1 and drops that cell. */
int ssx3_ui_text_list_append_wrapped(struct ssx3_ui_text_list *list,const uint16_t *source,int *error)
{
 if(!list||!source||!error){if(error)*error=EINVAL;return 0;}*error=0;
 struct ssx3_ui_object *object=&list->children.object;object->flags|=4u;
 struct ssx3_native_font_resource *font=ssx3_ui_text_list_font(list);if(!font)return 1;
 size_t length=0;while(source[length]){if(length==INT32_MAX){*error=EOVERFLOW;return 0;}++length;}
 uint16_t *copy=malloc((length+1)*sizeof *copy);if(!copy){*error=ENOMEM;return 0;}
 memcpy(copy,source,(length+1)*sizeof *copy);
 size_t cursor=0,start=0;int32_t space=-1;float width=0.0f;int ok=1;
 while(cursor<length){
  if(copy[cursor]=='\\'&&copy[cursor+1]=='\\'){
   copy[cursor]=0;ok=ssx3_ui_text_list_append_row(list,copy+start,error);if(!ok)break;
   space=-1;width=0.0f;cursor+=2;start=cursor;continue;
  }
  float advance=ssx3_native_original_mul_f32(ssx3_native_font_advance16(&font->data.lookup,copy[cursor]),object->scale[0]);
  width=ssx3_native_original_add_f32(advance,width);if(copy[cursor]==' ')space=(int32_t)cursor;
  if(ssx3_native_original_compare_f32(width,object->parameters[0])==SSX3_NUM_GREATER){
   if(space<0)space=(int32_t)cursor-1;
   if(space>0){copy[space]=0;ok=ssx3_ui_text_list_append_row(list,copy+start,error);if(!ok)break;
    cursor=(size_t)space;start=cursor+1;space=-1;width=0.0f;}
  }
  ++cursor;
 }
 if(ok&&start!=cursor)ok=ssx3_ui_text_list_append_row(list,copy+start,error);
 free(copy);return ok;
}
int ssx3_ui_text_list_append_locale(struct ssx3_ui_text_list *list,uint32_t key,int *error)
{
 if(!error)return 0;*error=0;list->locale_key=key;struct ssx3_ui_locale *locale=engine(list)->locale;
 if(!locale)return 1;const uint16_t *text=NULL;if(!ssx3_ui_locale_lookup(locale,key,&text,error))return 0;
 if(text&&!ssx3_ui_text_list_append_wrapped(list,text,error))return 0;list->children.object.flags|=4u;return 1;
}
/* 1AD890 -> 1AD870 rebuilds rows for the current live locale key. */
int ssx3_ui_text_list_refresh(struct ssx3_ui_text_list *list,int *error)
{
 if(!error)return 0;*error=0;if(!list->locale_key||!engine(list)->locale)return 1;
 const uint16_t *text=NULL;if(!ssx3_ui_locale_lookup(engine(list)->locale,list->locale_key,&text,error))return 0;
 if(text){ssx3_ui_text_list_clear(list);if(!ssx3_ui_text_list_append_wrapped(list,text,error))return 0;}
 list->children.object.flags|=4u;return 1;
}
int ssx3_ui_text_list_load(struct ssx3_ui_text_list *list,const void *record,size_t bytes,
 const struct ssx3_ui_node_definition *definition,int *error)
{
 if(!error)return 0;*error=0;if(!list||!record||bytes<0x2c){*error=EINVAL;return 0;}
 const unsigned char *p=record;ssx3_ui_object_load_mesh_header(&list->children.object,definition->identifier,definition->source_flags,definition);
 list->style=(uint8_t)((list->style&~6u)|((p[0x20]<<1)&6u));
 list->style=(uint8_t)((list->style&~8u)|((p[0x21]&1u)<<3));
 uint32_t key=read32(p+0x24);if(key){ssx3_ui_text_list_clear(list);if(!ssx3_ui_text_list_append_locale(list,key,error))return 0;}
 if(list->style&8u)for(unsigned i=0;i<4;i++)list->shadow_color[i]=ssx3_native_original_div_f32(ssx3_native_original_i32_f32(p[0x28+i]),255.0f);
 return 1;
}
static float line_height(struct ssx3_ui_text_list *list,struct ssx3_native_font_resource *font)
{return ssx3_native_original_mul3_f32(ssx3_native_original_i32_f32(font->data.line_height),font->style.base_scale_y,list->children.object.scale[1]);}
static float line_spacing(struct ssx3_ui_text_list *list,struct ssx3_native_font_resource *font,int for_input)
{
 float first=for_input?list->children.object.scale[1]:font->style.base_scale_y;
 float second=for_input?font->style.base_scale_y:list->children.object.scale[1];
 double product=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(font->data.line_height),first);
 return ssx3_native_pc24_add_store(ssx3_native_pc24_mul_extended(product,second),3.0f);
}
static int count_rows(struct ssx3_ui_text_list *list,struct ssx3_native_font_resource *font,int for_input)
{
 uint8_t low=(uint8_t)ssx3_native_original_divide_integer(list->children.object.parameters[1],line_spacing(list,font,for_input));
 return low<128?low:(int)low-256;
}
int ssx3_ui_text_list_visible_rows(struct ssx3_ui_text_list *list)
{
 struct ssx3_native_font_resource *font=ssx3_ui_text_list_font(list);if(!font)return 0;
 /* Original low byte is signed, including out-of-range wrap. */
 return count_rows(list,font,0);
}
int ssx3_ui_text_list_step(struct ssx3_ui_text_list *list,int direction,int *consumed)
{
 *consumed=0;struct ssx3_native_font_resource *font=ssx3_ui_text_list_font(list);if(!font)return 1;
 int visible=count_rows(list,font,1);
 if(!(list->style&1u)){
  if(direction<0){if(list->first_row)--list->first_row;*consumed=1;}
  else if(direction>0){if((int)list->first_row<(int)list->row_count-visible)++list->first_row;*consumed=1;}
 }else{
  if(direction<0){if(list->selected)--list->selected;*consumed=1;}
  else if(direction>0){if((int)list->selected<(int)list->row_count-1)++list->selected;*consumed=1;}
  else{uint16_t bits=(uint16_t)(list->selected-list->first_row);int distance=bits<32768?bits:(int)bits-65536;
   if(distance<0)list->first_row=list->selected;else if(distance>=visible)list->first_row=(uint16_t)(list->selected-visible+1);}
 }
 return 1;
}
static int input(struct ssx3_ui_object *object,struct ssx3_native_ui_input *in,int *consumed,int *error)
{
 struct ssx3_ui_text_list *list=(void *)object;*consumed=0;if(!ssx3_ui_text_list_font(list))return 1;
 int up=0,down=0;if(!ssx3_native_ui_input_navigation(in,(int8_t)list->navigation[0],&up)){*error=EIO;return 0;}
 if(!up&&!ssx3_native_ui_input_navigation(in,(int8_t)list->navigation[1],&down)){*error=EIO;return 0;}
 return ssx3_ui_text_list_step(list,up?-1:down?1:0,consumed);
}
static void draw(struct ssx3_ui_object *object,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks,float x,float y)
{
 struct ssx3_ui_text_list *list=(void *)object;int error=0;
 if(!(object->flags&4u)&&!ssx3_ui_text_list_refresh(list,&error))goto fail;
 struct ssx3_native_font_resource *font=ssx3_ui_text_list_font(list);if(!font)return;
 struct ssx3_native_font_instance *style=&font->style;
 style->scale_x=ssx3_native_original_mul_f32(object->scale[0],style->base_scale_x);
 style->scale_y=ssx3_native_original_mul_f32(object->scale[1],style->base_scale_y);
 if(list->style&8u){style->shadow_color[0]=object->color[0];memcpy(style->shadow_color+1,list->shadow_color+1,3*sizeof(float));style->shadow_x=style->shadow_y=2.0f;}
 else style->shadow_x=style->shadow_y=0.0f;
 renderer->current_draw_state->sort_mode=(renderer->current_draw_state->sort_mode&0x03ffffffu)|((((object->flags>>8)&31u)+10u)<<26);
 x=ssx3_native_original_add_f32(x,object->position[0]);y=ssx3_native_original_add_f32(y,object->position[1]);
 int visible=ssx3_ui_text_list_visible_rows(list);float height=line_height(list,font);
 float spacing=line_spacing(list,font,0);
 for(int i=0;i<visible;i++){
  uint16_t index=(uint16_t)(list->first_row+i);if(index>=list->row_count)break;
  const uint16_t *row=list->rows[(unsigned)list->first_row+(unsigned)i];
  memcpy(style->color,(list->style&1u)&&index==list->selected?list->selected_color:object->color,sizeof style->color);
  float bounds[4];ssx3_native_font_measure16(style,object->scale[0],object->scale[1],row,bounds,0);
  float px=x,py=y;unsigned anchor=(object->flags>>13)&63u;
  if(!(anchor&1u))py=(anchor&4u)?ssx3_native_original_sub_f32(py,height):ssx3_native_original_sub_product(py,height,0.5f);
  if(!(anchor&8u))px=(anchor&0x20u)?ssx3_native_original_sub_f32(px,bounds[2]):ssx3_native_original_sub_product(px,bounds[2],0.5f);
  y=ssx3_native_original_add_f32(y,spacing);py=ssx3_native_original_add_f32(py,list->offset);
  ssx3_native_font_draw16(renderer,banks,style,px,py,row);if(ssx3_renderer_has_error(renderer))return;
 }
 if(list->scrollbar&&!ssx3_ui_scrollbar_update_checked(list->scrollbar,list->first_row,visible,list->row_count,&error))goto fail;
 return;
fail:
 if(!engine(list)->native_error)engine(list)->native_error=error?error:EIO;ssx3_renderer_native_fail(renderer);
}
static void destroy(struct ssx3_ui_object *object)
{
 struct ssx3_ui_text_list *list=(void *)object;ssx3_ui_text_list_clear(list);
 for(struct ssx3_ui_object *child=list->children.first;child;){struct ssx3_ui_object *next=child->next;child->node_ops->destroy(child);free(child);child=next;}
 ssx3_ui_object_destroy_base(object);
}
/* The original list uses its own animation update, not group child traversal. */
static void update(struct ssx3_ui_object *object,uint32_t frame){ssx3_ui_object_update(object,frame);}
static const struct ssx3_ui_node_ops ops={.draw=draw,.destroy=destroy,.update=update,.input=input};
void ssx3_ui_text_list_construct(struct ssx3_ui_text_list *list,struct ssx3_ui_screen *screen,const float initial[3])
{
 memset(list,0,sizeof *list);ssx3_ui_group_construct(&list->children,initial);
 list->children.object.screen=screen;list->children.object.node_ops=&ops;list->style=0;
 for(unsigned i=0;i<4;i++)list->navigation[i]=(uint8_t)i;
}
