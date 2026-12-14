#include "services/saves/autoload_popup.h"
#include "gameplay/session/owner.h"
#include "gameplay/views/viewport_effect.h"
#include "frontend/startup/owner.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/input.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/text.h"
#include "frontend/ui/fonts.h"
#include "frontend/ui/locale.h"
#include "rendering/fonts/font_measure.h"
#include "services/game/game_services.h"
#include "services/game/game_configuration.h"
#include "services/process/game_process_context.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum popup_node { WHITE,RED,GREY,BIG_OUTLINE,BIG_SHAPE,SMALL_OUTLINE,SMALL_SHAPE,
 SHADOW,BLACK,MENU,BUTTONS,TEXT,TITLE,POST,ENTER_TEXT,TEXT_PAIR,STATIC_LABEL,
 ENTER_BACKGROUND,POPUP_NODE_COUNT };
struct ssx3_autoload_popup {
 struct ssx3_fe_ui_context context;
 struct ssx3_native_first_state *frontend;struct ssx3_native_first_state_process *process;
 struct ssx3_native_gameplay_state *game;struct ssx3_ui_context_owner allocation;
 struct ssx3_autoload_popup **owner_slot;
 struct ssx3_autoload_popup *submenu;
 struct ssx3_autoload_keyboard *keyboard;
 int32_t submenu_index,submenu_pending;
 uint8_t submenu_pending_valid;
 struct ssx3_ui_screen *screen;
 struct ssx3_ui_object *nodes[POPUP_NODE_COUNT];
 struct ssx3_ui_object *options[5];
 float positions[POPUP_NODE_COUNT][3];
 float white_extent[3],small_extent[3],enter_extent[3];
 unsigned background_style;
 float option_width;
 float option_y_offset,option_x_offset,previous_option_y;
 float body_end[3];
 uint8_t right_align_options;
 int32_t depth_shift;
 int32_t option_count,selected_option;
 uint8_t allow_cancel,cancelled;
 uint32_t input_limit;
 int32_t context_value;
 uint8_t notify_parent,layout_active;
 uint8_t configured;
 int32_t animation_frame,animation_duration;
 float animation_step[2];
 int layout_error;
 struct ssx3_autoload_popup_layout layout;
 float selected_color[4],unselected_color[4];
 char *input_text,*keyboard_caption;
 float background_scale[3];
 unsigned screen_phase,screen_open;int screen_error;
};
/* The keyboard is a separately registered child of the popup. */
struct ssx3_autoload_keyboard {
 struct ssx3_fe_ui_context context;
 struct ssx3_native_first_state *frontend;struct ssx3_native_first_state_process *process;
 struct ssx3_native_gameplay_state *game;struct ssx3_ui_context_owner allocation;
 struct ssx3_autoload_keyboard **owner_slot;
 struct ssx3_autoload_popup *popup_parent;
 struct ssx3_ui_screen *screen;
 struct ssx3_ui_object *back_common,*back_expanded,*back_regular;
 char text[64],visible_text[64],masked_text[64];
 uint16_t *caption;
 float text_position[3],text_extent[3],cursor_extent[3],cursor_position[3];
 uint32_t input_limit,buffer_limit;
 int32_t cursor,viewport,length,key,selection_state,screen_mode,previous_key,previous_direction;
 uint8_t upper,shift,allow[2][84],screen_phase,text_pending,screen_initialized;
 uint8_t clear_on_input,allow_delete,close_on_enter,confirmed;
 int native_error;
};
/* 79EF0: set a real text node according to the popup label kind. */
static int ui_set_label(struct ssx3_native_first_state_process *process,struct ssx3_ui_object *object,
 const struct ssx3_autoload_popup_label *label,int *error)
{
 if(!object||!object->definition||object->definition->node_kind!=7||!process||
    !process->text_globals){*error=EINVAL;return 0;}
 struct ssx3_ui_text *text=(struct ssx3_ui_text *)object;
 const uint16_t *separator=&process->text_globals->separator;
 if(label->kind==3){text->text_key=label->value.locale_key;object->flags&=~UINT32_C(4);return 1;}
 if(label->kind==1){
  const uint16_t *source=label->value.wide;if(!source){*error=EINVAL;return 0;}
  size_t length=0;while(source[length])++length;
  text->text_key=0;return ssx3_ui_text_set_wide(text,source,length,separator,error);
 }
 if(label->kind==0||label->kind==2){
  const char *source=label->kind==0?"":label->value.narrow;
  if(!source){*error=EINVAL;return 0;}
  text->text_key=0;object->flags|=4u;text->text_flags&=(uint8_t)~8u;
  size_t length=strlen(source);if(length>=511u)return 1;
  uint16_t wide[511];
  for(size_t i=0;i<length;++i){int8_t byte;memcpy(&byte,source+i,1);wide[i]=(uint16_t)(int16_t)byte;}
  wide[length]=0;return ssx3_ui_text_set_wide(text,wide,length,separator,error);
 }
 return 1;
}
static int popup_set_label(struct ssx3_autoload_popup *popup,struct ssx3_ui_object *object,
 const struct ssx3_autoload_popup_label *label,int *error)
{return ui_set_label(popup->process,object,label,error);}
/* 7B680 materializes the keyboard's owned byte string. Wide source units
 * contribute their low byte exactly as the original conversion does. */
static int popup_set_input_text(struct ssx3_autoload_popup *popup,const struct ssx3_autoload_popup_label *label,int *error)
{
 const uint16_t *wide=NULL;const char *narrow=NULL;char fallback[32];
 if(label->kind==0)narrow="";
 else if(label->kind==1)wide=label->value.wide;
 else if(label->kind==2)narrow=label->value.narrow;
 else if(label->kind==3){
  struct ssx3_ui_locale *locale=popup->context.base.engine->locale;
  if(!locale||!ssx3_ui_locale_lookup(locale,label->value.locale_key,&wide,error))return 0;
  if(!wide){snprintf(fallback,sizeof fallback,"String %08x",label->value.locale_key);narrow=fallback;}
 }else return 1;
 if(!wide&&!narrow){*error=EINVAL;return 0;}
 size_t n=0;if(wide){while(wide[n])++n;}else n=strlen(narrow);
 if(n==SIZE_MAX){*error=EOVERFLOW;return 0;}
 char *copy=malloc(n+1u);if(!copy){*error=ENOMEM;return 0;}
 if(wide){for(size_t i=0;i<n;++i)copy[i]=(char)(uint8_t)wide[i];copy[n]=0;}
 else memcpy(copy,narrow,n+1u);
 free(popup->input_text);popup->input_text=copy;return 1;
}
/* 7B7B0 measures the supplied label against the actual text-node font. */
static int popup_measure_label(struct ssx3_autoload_popup *popup,struct ssx3_ui_object *object,
 const struct ssx3_autoload_popup_label *label,float bounds[4],int *error)
{
 if(!object||!object->definition||object->definition->node_kind!=7){*error=EINVAL;return 0;}
 struct ssx3_ui_text *text=(struct ssx3_ui_text *)object;
 struct ssx3_ui_engine *engine=popup->context.base.engine;
 struct ssx3_native_font_resource *font=engine->fonts?engine->fonts->entries[text->text_flags&3u].font:NULL;
 if(!font){*error=ENOENT;return 0;}
 font->style.scale_x=ssx3_native_original_mul_f32(object->scale[0],font->style.base_scale_x);
 font->style.scale_y=ssx3_native_original_mul_f32(object->scale[1],font->style.base_scale_y);
 if(label->kind==0){bounds[2]=bounds[3]=0.0f;return 1;}
 const uint16_t *source=NULL;uint16_t *owned=NULL;char fallback[32];
 if(label->kind==1)source=label->value.wide;
 else if(label->kind==3){
  if(!engine->locale||!ssx3_ui_locale_lookup(engine->locale,label->value.locale_key,&source,error))return 0;
  if(!source){snprintf(fallback,sizeof fallback,"String %08x",label->value.locale_key);}
 }else if(label->kind!=2)return 1;
 if(label->kind==2||(label->kind==3&&!source)){
  const char *narrow=label->kind==2?label->value.narrow:fallback;
  if(!narrow){*error=EINVAL;return 0;}size_t length=strlen(narrow);
  if(length>(SIZE_MAX/sizeof(uint16_t))-1u){*error=EOVERFLOW;return 0;}
  owned=malloc((length+1u)*sizeof *owned);if(!owned){*error=ENOMEM;return 0;}
  for(size_t i=0;i<length;++i){int8_t byte;memcpy(&byte,narrow+i,1);owned[i]=(uint16_t)(int16_t)byte;}
  owned[length]=0;source=owned;
 }
 if(!source){*error=EINVAL;return 0;}
 ssx3_native_font_measure16(&font->style,font->style.scale_x,font->style.scale_y,source,bounds,0);
 free(owned);return 1;
}
/* 7C6D0: menu queries use the real child list and popup color state. */
static int popup_menu_query(struct ssx3_ui_context *context,struct ssx3_ui_object *object,
 uint32_t code,uint32_t value,uint32_t *answer,int *error)
{
 (void)value;if(!error)return 0;*error=0;
 if(!context||!object||!answer){*error=EINVAL;return 0;}
 struct ssx3_autoload_popup *popup=(struct ssx3_autoload_popup *)context;
 *answer=0x101;
 if(code==5){
  if(!object->definition||object->definition->node_kind!=3){*error=EINVAL;return 0;}
  struct ssx3_ui_menu *menu=(struct ssx3_ui_menu *)object;
  struct ssx3_ui_object *child=menu->group.first;
  for(unsigned i=0;i<menu->selection_limit;++i){
   if(!child){*error=EINVAL;return 0;}
   struct ssx3_ui_object *target=child==popup->nodes[TEXT_PAIR]?popup->nodes[STATIC_LABEL]:child;
   if(!target){*error=EINVAL;return 0;}
   memcpy(target->color,i==menu->selected_index?popup->selected_color:popup->unselected_color,sizeof target->color);
   child=child->next;
  }
 }else if(code==6)*answer=popup->cancelled?0:0x101;
 else if(code==7)*answer=popup->allow_cancel?0x101:0;
 else if(code==8||code==9)*answer=0;
 return 1;
}
/* 7B080: only the nodes belonging to the current background receive the
 * new scale. Null nodes are skipped in source order. */
static void popup_scale_background(struct ssx3_autoload_popup *popup,const float scale[3])
{
 static const enum popup_node normal[]={WHITE,RED};
 static const enum popup_node shaped[]={SMALL_SHAPE,SMALL_OUTLINE,BIG_SHAPE,BIG_OUTLINE,SHADOW};
 const enum popup_node *nodes=NULL;unsigned count=0;
 if(popup->background_style==0){nodes=normal;count=2;}
 else if(popup->background_style==1){nodes=shaped;count=5;}
 else if(popup->background_style==2){
  if(popup->nodes[BLACK])memcpy(popup->nodes[BLACK]->scale,scale,sizeof popup->nodes[BLACK]->scale);
  return;
 }
 for(unsigned i=0;i<count;i++)if(popup->nodes[nodes[i]])
  memcpy(popup->nodes[nodes[i]]->scale,scale,sizeof popup->nodes[nodes[i]]->scale);
}
static void popup_show_node(struct ssx3_autoload_popup *popup,enum popup_node node,int visible)
{
 struct ssx3_ui_object *object=popup->nodes[node];if(!object)return;
 if(visible)object->flags|=0x40u;else object->flags&=~UINT32_C(0x40);
}
/* 7AE00 applies the selected background's visibility and text colors. */
static void popup_set_background(struct ssx3_autoload_popup *popup,unsigned style)
{
 popup->background_style=style;
 if(style>2)return;
 static const enum popup_node style0_on[]={GREY,WHITE,RED};
 static const enum popup_node style0_off[]={BIG_SHAPE,BIG_OUTLINE,SMALL_SHAPE,SMALL_OUTLINE,SHADOW,BLACK};
 static const enum popup_node style1_on[]={GREY,BIG_SHAPE,BIG_OUTLINE,SMALL_SHAPE,SMALL_OUTLINE,SHADOW};
 static const enum popup_node style1_off[]={WHITE,RED,BLACK};
 static const enum popup_node style2_off[]={WHITE,RED,BIG_SHAPE,BIG_OUTLINE,SMALL_SHAPE,SMALL_OUTLINE,SHADOW,GREY};
 const enum popup_node *on=style==0?style0_on:style==1?style1_on:NULL;
 const enum popup_node *off=style==0?style0_off:style==1?style1_off:style2_off;
 unsigned on_count=style==0?3u:style==1?6u:0u,off_count=style==0?6u:style==1?3u:8u;
 for(unsigned i=0;i<on_count;++i)popup_show_node(popup,on[i],1);
 for(unsigned i=0;i<off_count;++i)popup_show_node(popup,off[i],0);
 if(style==2)popup_show_node(popup,BLACK,1);
 const float white[4]={1,1,1,1},black[4]={1,0,0,0},highlight[4]={1,0.4f,0.72f,0.79f};
 static const enum popup_node texts[]={TEXT,POST,TITLE,ENTER_TEXT};
 for(unsigned i=0;i<4;++i)if(popup->nodes[texts[i]])
  memcpy(popup->nodes[texts[i]]->color,style==2?white:black,sizeof white);
 memcpy(popup->selected_color,style==2?highlight:white,sizeof white);
 memcpy(popup->unselected_color,style==2?white:black,sizeof white);
}
/* 7BAB0: update the actual object alignment and translate its position.
 * The text class inherits B9D70, which returns the object parameters. */
static int popup_align(struct ssx3_ui_object *object,unsigned alignment,float supplied,int *error)
{
 if(!object)return 1;
 if(((object->flags>>13)&0x3fu)==alignment)return 1;
 float extent[3];
 if(object->node_ops&&object->node_ops->extent)object->node_ops->extent(object,extent);
 else if(object->definition&&object->definition->node_kind==7)
  memcpy(extent,object->parameters,sizeof extent);
 else {*error=ENOTSUP;return 0;}
 object->flags=(object->flags&~UINT32_C(0x7e000))|((alignment&0x3fu)<<13);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(supplied,0.0f);
 if(order==SSX3_NUM_EQUAL)
  supplied=ssx3_native_original_mul_f32(extent[0],0.5f);
 if(alignment==9||alignment==10)
  object->position[0]=ssx3_native_original_sub_f32(object->position[0],supplied);
 else if(alignment==17||alignment==18)
  object->position[0]=ssx3_native_original_add_f32(object->position[0],supplied);
 return 1;
}
/* 7A010: grow the running width only for a strict ordered comparison. */
static void popup_accumulate_bounds(float cursor[3],const float bounds[4])
{
 if(ssx3_native_original_compare_f32(bounds[2],cursor[0])==SSX3_NUM_GREATER)cursor[0]=bounds[2];
 cursor[1]=ssx3_native_original_add_f32(bounds[3],cursor[1]);
}
/* 7BB80 measures each actual line in order, retaining the font's real
 * scale publication and the source's three-unit inter-line addition. */
static int popup_measure_lines(struct ssx3_autoload_popup *popup,struct ssx3_ui_object *object,
 uint16_t *copy,size_t length,int narrow,float cursor[3],int *error)
{
 struct ssx3_ui_text *text=(struct ssx3_ui_text *)object;
 struct ssx3_ui_engine *engine=popup->context.base.engine;
 struct ssx3_native_font_resource *font=engine->fonts?engine->fonts->entries[text->text_flags&3u].font:NULL;
 if(!font){*error=ENOENT;return 0;}
 font->style.scale_x=ssx3_native_original_mul_f32(object->scale[0],font->style.base_scale_x);
 font->style.scale_y=ssx3_native_original_mul_f32(object->scale[1],font->style.base_scale_y);
 uint16_t separator=popup->process->text_globals->separator;
 if(narrow)separator=0x5c;
 size_t begin=0;
 for(size_t i=0;i<=length;){
  size_t split=i;while(split<length&&copy[split]!=13&&
    !((narrow||separator<=127)&&copy[split]==separator&&copy[split+1]==separator))++split;
  if(split==length&&split==begin)break;
  uint16_t saved=copy[split];copy[split]=0;float bounds[4];
  ssx3_native_font_measure16(&font->style,font->style.scale_x,font->style.scale_y,copy+begin,bounds,0);
  copy[split]=saved;
  bounds[3]=ssx3_native_original_mul3_f32(ssx3_native_original_i32_f32(font->data.line_height),
                                          object->scale[1],font->style.base_scale_y);
  popup_accumulate_bounds(cursor,bounds);cursor[1]=ssx3_native_original_add_f32(cursor[1],3.0f);
  if(split==length)break;
  i=split+((saved!=13)?2u:1u);begin=i;
 }
 return 1;
}
/* 7C050 wraps a mutable copy at actual font advances, then publishes the
 * source text only after its line measurements have committed. */
static int popup_wrap_wide(struct ssx3_autoload_popup *popup,struct ssx3_ui_object *object,
 const uint16_t *source,float cursor[3],int *error)
{
 if(!source||!object||!object->definition||object->definition->node_kind!=7||
    !popup->process->text_globals){*error=EINVAL;return 0;}
 struct ssx3_ui_text *text=(struct ssx3_ui_text *)object;object->flags|=0x80u;
 struct ssx3_ui_engine *engine=popup->context.base.engine;
 struct ssx3_native_font_resource *font=engine->fonts?engine->fonts->entries[text->text_flags&3u].font:NULL;
 if(!font)return 1;
 size_t length=0;while(source[length])++length;
 if(length>INT32_MAX||length>(SIZE_MAX/sizeof(uint16_t))-1u){*error=EOVERFLOW;return 0;}
 uint16_t *copy=malloc((length+1u)*sizeof *copy);if(!copy){*error=ENOMEM;return 0;}
 memcpy(copy,source,(length+1u)*sizeof *copy);
 uint16_t separator=popup->process->text_globals->separator;
 size_t i=0;int32_t last_space=-1;float width=0.0f;
 while(i<length){uint16_t c=copy[i];
  if(separator<=127&&c==separator&&copy[i+1]==separator){last_space=-1;width=0.0f;i+=2;continue;}
  if(c==13){last_space=-1;width=0.0f;++i;continue;}
  float advance=ssx3_native_font_advance16(&font->data.lookup,c);
  advance=ssx3_native_original_mul_f32(advance,object->scale[0]);
  width=ssx3_native_original_add_f32(advance,width);if(c==0x20)last_space=(int32_t)i;
  if(last_space>=0&&ssx3_native_original_compare_f32(width,object->parameters[0])==SSX3_NUM_GREATER){
   copy[last_space]=13;i=(size_t)last_space;last_space=-1;width=0.0f;
  }++i;
 }
 int ok=popup_measure_lines(popup,object,copy,length,0,cursor,error);
 if(ok){text->text_key=0;ok=ssx3_ui_text_set_wide(text,copy,length,&separator,error);}
 free(copy);return ok;
}
/* 7BDF0/7BF20 find the width immediately before the first overflow.
 * A doubled separator resets the running width without creating a fake line. */
static int popup_width_before_wrap(struct ssx3_autoload_popup *popup,struct ssx3_ui_object *object,
 const struct ssx3_autoload_popup_label *label,float *out,int *error)
{
 if(label->kind==0||label->kind>3)return 1;
 if(!object||!object->definition||object->definition->node_kind!=7){*error=EINVAL;return 0;}
 struct ssx3_ui_text *text=(struct ssx3_ui_text *)object;object->flags|=0x80u;
 struct ssx3_ui_engine *engine=popup->context.base.engine;
 struct ssx3_native_font_resource *font=engine->fonts?engine->fonts->entries[text->text_flags&3u].font:NULL;
 if(!font)return 1;
 const uint16_t *wide=NULL;const char *narrow=NULL;char fallback[32];
 if(label->kind==1)wide=label->value.wide;
 else if(label->kind==2)narrow=label->value.narrow;
 else {if(!engine->locale||!ssx3_ui_locale_lookup(engine->locale,label->value.locale_key,&wide,error))return 0;
  if(!wide){snprintf(fallback,sizeof fallback,"String %08x",label->value.locale_key);narrow=fallback;}}
 if(!wide&&!narrow){*error=EINVAL;return 0;}
 uint16_t separator=popup->process->text_globals->separator;
 if(narrow)separator=0x5c;
 float width=0.0f;
 for(size_t i=0;;++i){
  uint16_t c;if(wide)c=wide[i];else {int8_t b;memcpy(&b,narrow+i,1);c=(uint16_t)(int16_t)b;}
  if(!c)break;
  if((narrow||separator<=127)&&c==separator){uint16_t next;
   if(wide)next=wide[i+1];else {int8_t b;memcpy(&b,narrow+i+1,1);next=(uint16_t)(int16_t)b;}
   if(next==separator){width=0.0f;++i;continue;}}
  if(narrow&&c==13&&c!=separator){width=0.0f;continue;}
  float advance=ssx3_native_font_advance16(&font->data.lookup,c);
  advance=ssx3_native_original_mul_f32(advance,object->scale[0]);
  width=ssx3_native_original_add_f32(width,advance);
  if(ssx3_native_original_compare_f32(width,object->parameters[0])==SSX3_NUM_GREATER){
   *out=ssx3_native_original_sub_f32(width,advance);return 1;}
 }
 *out=width;return 1;
}
/* 7DB90 dispatches the real label encoding, with the locale-miss path
 * returning before the ordinary trailing ten-unit margin. */
static int popup_render_label(struct ssx3_autoload_popup *popup,struct ssx3_ui_object *object,
 const struct ssx3_autoload_popup_label *label,float cursor[3],int *error)
{
 if(label->kind==0)return popup_set_label(popup,object,label,error);
 struct ssx3_autoload_popup_label resolved=*label;char fallback[32];int margin=1;
 if(label->kind==3){
  const uint16_t *wide=NULL;struct ssx3_ui_locale *locale=popup->context.base.engine->locale;
  if(!locale||!ssx3_ui_locale_lookup(locale,label->value.locale_key,&wide,error))return 0;
  if(wide){resolved.kind=1;resolved.value.wide=wide;}
  else {snprintf(fallback,sizeof fallback,"String %08x",label->value.locale_key);
   resolved.kind=2;resolved.value.narrow=fallback;margin=0;}
 }
 if(resolved.kind==1){if(!popup_wrap_wide(popup,object,resolved.value.wide,cursor,error))return 0;}
 else if(resolved.kind==2){
  const char *s=resolved.value.narrow;if(!s){*error=EINVAL;return 0;}size_t n=strlen(s);
  if(n>(SIZE_MAX/sizeof(uint16_t))-1u){*error=EOVERFLOW;return 0;}
  uint16_t *wide=malloc((n+1u)*sizeof *wide);if(!wide){*error=ENOMEM;return 0;}
  for(size_t i=0;i<n;++i){int8_t b;memcpy(&b,s+i,1);wide[i]=(uint16_t)(int16_t)b;}wide[n]=0;
  int ok=!n||popup_measure_lines(popup,object,wide,n,1,cursor,error);free(wide);
  if(!ok||!popup_set_label(popup,object,&resolved,error))return 0;
 }
 if(margin)cursor[1]=ssx3_native_original_add_f32(cursor[1],10.0f);
 return 1;
}
/* 7D480's title operation, including the actual text transfer and measure. */
static int popup_layout_title(struct ssx3_autoload_popup *popup,const struct ssx3_autoload_popup_label *label,
 float cursor[3],int right_aligned,int *error)
{
 struct ssx3_ui_object *title=popup->nodes[TITLE];if(!title)return 1;
 if(!label->kind){title->flags&=~UINT32_C(0x40);return 1;}
 if(!popup_set_label(popup,title,label,error))return 0;
 title->flags|=UINT32_C(0x40);
 float bounds[4]={0};if(!popup_measure_label(popup,title,label,bounds,error))return 0;
 popup_accumulate_bounds(cursor,bounds);
 cursor[1]=ssx3_native_original_add_f32(cursor[1],5.0f);
 return !right_aligned||popup_align(title,17,0.0f,error);
}
/* 7D0F0's -1 branch constructs the editable row from the real static
 * label, text node and owned keyboard input. */
static int popup_layout_entry(struct ssx3_autoload_popup *popup,const struct ssx3_autoload_popup_label *caption,
 const struct ssx3_autoload_popup_label *initial,float cursor[3],int *error)
{
 struct ssx3_ui_object *label=popup->nodes[STATIC_LABEL],*entry=popup->nodes[ENTER_TEXT];
 float position[3]={0},extent[3]={0},measured[4]={0};
 if(label){
  if(!popup_set_label(popup,label,caption,error))return 0;
  if(label->node_ops&&label->node_ops->extent)label->node_ops->extent(label,extent);
  else if(label->definition&&label->definition->node_kind==7)memcpy(extent,label->parameters,sizeof extent);
  else {*error=ENOTSUP;return 0;}
  if(!popup_measure_label(popup,label,caption,measured,error))return 0;
  memcpy(position,label->position,sizeof position);label->flags&=~UINT32_C(0x20);label->flags|=0x40u;
 }
 if(entry){
  if(!label){*error=EINVAL;return 0;}
  if(!popup_set_input_text(popup,initial,error))return 0;
  double x=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(position[0]),measured[2]);
  entry->position[0]=ssx3_native_pc24_add_store(x,10.0f);
  entry->position[1]=position[1];entry->position[2]=position[2];
  float bounds[4]={0,0,extent[0],extent[1]};popup_accumulate_bounds(cursor,bounds);
  entry->flags&=~UINT32_C(0x20);entry->flags|=0x40u;
 }
 if(popup->nodes[TEXT_PAIR]){popup->nodes[TEXT_PAIR]->flags&=~UINT32_C(0x20);popup->nodes[TEXT_PAIR]->flags|=0x40u;}
 if(popup->nodes[ENTER_BACKGROUND])popup->nodes[ENTER_BACKGROUND]->flags|=0x40u;
 return 1;
}
/* 7D0F0's ordinary branch followed by 7D300's actual choice operations. */
static int popup_layout_choices(struct ssx3_autoload_popup *popup,const struct ssx3_autoload_popup_label choices[5],
 int32_t *count,const struct ssx3_autoload_popup_label *caption,const struct ssx3_autoload_popup_label *initial,float cursor[3],int *error)
{
 struct ssx3_ui_object *menu_object=popup->nodes[MENU],*buttons=popup->nodes[BUTTONS];
 struct ssx3_ui_object *entry=popup->nodes[ENTER_TEXT];
 if(!count||*count < -1||*count>5||!menu_object||!menu_object->definition||
    menu_object->definition->node_kind!=3){*error=EINVAL;return 0;}
 struct ssx3_ui_menu *menu=(struct ssx3_ui_menu *)menu_object;
 if(*count==0||*count==1)menu->menu_flags|=8u;else menu->menu_flags&=(uint8_t)~8u;
 popup->option_x_offset=popup->option_width=0.0f;
 int special=*count==-1;float extent[3],stored_bounds[4]={0};
 if(special){if(!popup_layout_entry(popup,caption,initial,cursor,error))return 0;*count=1;}
 else {
  static const enum popup_node hide[]={TEXT_PAIR,STATIC_LABEL,ENTER_TEXT};
  for(unsigned i=0;i<sizeof hide/sizeof hide[0];++i)if(popup->nodes[hide[i]]){
   popup->nodes[hide[i]]->flags|=0x20u;popup->nodes[hide[i]]->flags&=~UINT32_C(0x40);
  }
  if(popup->nodes[ENTER_BACKGROUND])popup->nodes[ENTER_BACKGROUND]->flags&=~UINT32_C(0x40);
  if(!entry){*error=EINVAL;return 0;}
  if(entry->node_ops&&entry->node_ops->extent)entry->node_ops->extent(entry,extent);
  else if(entry->definition&&entry->definition->node_kind==7)memcpy(extent,entry->parameters,sizeof extent);
  else {*error=ENOTSUP;return 0;}
  stored_bounds[2]=extent[0];stored_bounds[3]=extent[1];popup_accumulate_bounds(cursor,stored_bounds);
 }
 if(!buttons){*error=EINVAL;return 0;}
 if(*count)buttons->flags|=0x40u;else buttons->flags&=~UINT32_C(0x40);
 for(unsigned i=(unsigned)*count;i<5;++i)if(popup->options[i]){
  popup->options[i]->flags|=0x20u;popup->options[i]->flags&=~UINT32_C(0x40);
 }
 for(unsigned i=0;i<(unsigned)*count;++i){struct ssx3_ui_object *object=popup->options[i];if(!object)continue;
  if(!popup_set_label(popup,object,&choices[i],error))return 0;
  if(object->node_ops&&object->node_ops->extent)object->node_ops->extent(object,extent);
  else if(object->definition&&object->definition->node_kind==7)memcpy(extent,object->parameters,sizeof extent);
  else {*error=ENOTSUP;return 0;}
  float measured[4]={0};if(!popup_measure_label(popup,object,&choices[i],measured,error))return 0;
  if(ssx3_native_original_compare_f32(measured[2],popup->option_width)==SSX3_NUM_GREATER)
   popup->option_width=measured[2];
  stored_bounds[2]=extent[0];stored_bounds[3]=extent[1];popup_accumulate_bounds(cursor,stored_bounds);
  object->flags&=~UINT32_C(0x20);object->flags|=0x40u;
 }
 cursor[1]=ssx3_native_original_add_f32(cursor[1],10.0f);if(special)*count=-1;return 1;
}
/* The ordered node-restoration prefix of 7D650. */
static int popup_restore_nodes(struct ssx3_autoload_popup *popup,int *error)
{
 static const enum popup_node shaped[]={WHITE,RED,BIG_SHAPE,BIG_OUTLINE,
  SMALL_SHAPE,SMALL_OUTLINE,SHADOW,ENTER_BACKGROUND};
 static const enum popup_node plain[]={MENU,BUTTONS,TEXT,TITLE,POST,ENTER_TEXT,TEXT_PAIR};
 for(unsigned i=0;i<sizeof shaped/sizeof shaped[0];++i){
  enum popup_node n=shaped[i];struct ssx3_ui_object *object=popup->nodes[n];
  if(object){object->scale[0]=object->scale[1]=object->scale[2]=1.0f;
   memcpy(object->position,popup->positions[n],sizeof object->position);}
 }
 for(unsigned i=0;i<sizeof plain/sizeof plain[0];++i){
  enum popup_node n=plain[i];struct ssx3_ui_object *object=popup->nodes[n];
  if(!object)continue;
  memcpy(object->position,popup->positions[n],sizeof object->position);
  if((n==TEXT||n==TITLE||n==POST)&&!popup_align(popup->nodes[TEXT],9,0.0f,error))return 0;
 }
 for(unsigned i=0;i<5;++i)
  if(popup->options[i]&&!popup_align(popup->options[i],10,
      ssx3_native_original_mul_f32(popup->option_width,0.5f),error))return 0;
 return 1;
}
/* The 79CD0 call in 7D650 passes {472,0,0}; all three actual text nodes
 * inherit B9D70/B9D90. The middle node receives its retained Y and Z. */
static void popup_set_text_bounds(struct ssx3_autoload_popup *popup,const float input[3])
{
 struct ssx3_ui_object *text=popup->nodes[TEXT];
 struct ssx3_ui_object *post=popup->nodes[POST];
 struct ssx3_ui_object *title=popup->nodes[TITLE];
 if(text)memcpy(text->parameters,input,sizeof text->parameters);
 if(post)for(unsigned i=0;i<2;++i)
  if(ssx3_native_original_compare_f32(input[i],0.0f)!=SSX3_NUM_EQUAL)post->parameters[i]=input[i];
 if(title)memcpy(title->parameters,input,sizeof title->parameters);
}
/* 7DEC0 and 7DE30 use the title's retained transform as their baseline. */
static int popup_layout_body(struct ssx3_autoload_popup *popup,const struct ssx3_autoload_popup_label *label,
 float cursor[3],int right_aligned,int *error)
{
 struct ssx3_ui_object *text=popup->nodes[TEXT];
 if(text){
  memcpy(text->position,popup->positions[TITLE],sizeof text->position);
  text->position[1]=ssx3_native_original_add_f32(text->position[1],cursor[1]);
  if(right_aligned){float measured[3]={0};
   if(!popup_width_before_wrap(popup,text,label,&measured[0],error))return 0;
   if(ssx3_native_original_compare_f32(measured[0],cursor[0])==SSX3_NUM_GREATER)
    popup_set_text_bounds(popup,measured);
  }
  if(!popup_render_label(popup,text,label,cursor,error))return 0;
  if(right_aligned&&!popup_align(text,17,0.0f,error))return 0;
 }
 memcpy(popup->body_end,cursor,sizeof popup->body_end);popup->option_y_offset=cursor[1];return 1;
}
static int popup_layout_footer(struct ssx3_autoload_popup *popup,const struct ssx3_autoload_popup_label *label,
 float cursor[3],int right_aligned,int *error)
{
 struct ssx3_ui_object *post=popup->nodes[POST];if(!post||!label->kind)return 1;
 memcpy(post->position,popup->positions[TITLE],sizeof post->position);
 post->position[1]=ssx3_native_original_add_f32(post->position[1],cursor[1]);
 if(!popup_render_label(popup,post,label,cursor,error))return 0;
 return !right_aligned||popup_align(post,17,0.0f,error);
}
/* 7D520 centers the live menu against Option0, positions its text-pair,
 * and optionally switches the five choices to right alignment. */
static int popup_place_options(struct ssx3_autoload_popup *popup,int *error)
{
 struct ssx3_ui_object *menu=popup->nodes[MENU];if(!menu)return 1;
 struct ssx3_ui_object *first=popup->options[0],*pair=popup->nodes[TEXT_PAIR];
 if(!first||!pair){*error=EINVAL;return 0;}
 double x=ssx3_native_pc24_sub_extended(640.0f,popup->option_width);
 x=ssx3_native_pc24_divide_memory(x,2.0f);
 float offset=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(x,first->position[0]));
 menu->position[0]=ssx3_native_original_add_f32(popup->positions[MENU][0],offset);
 menu->position[1]=ssx3_native_original_add_f32(popup->positions[MENU][1],popup->option_y_offset);
 menu->position[2]=popup->positions[MENU][2];
 x=ssx3_native_pc24_sub_extended(pair->position[0],offset);
 pair->position[0]=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(x,5.0f));
 if(popup->right_align_options)for(unsigned i=0;i<5;++i)
  if(popup->options[i]&&!popup_align(popup->options[i],18,
       ssx3_native_original_mul_f32(popup->option_width,0.5f),error))return 0;
 popup->previous_option_y=popup->option_y_offset;popup->option_x_offset=offset;
 return 1;
}
/* 7BA50 moves the buttons relative to their captured baseline. */
static void popup_place_buttons(struct ssx3_autoload_popup *popup)
{
 struct ssx3_ui_object *buttons=popup->nodes[BUTTONS];if(!buttons)return;
 buttons->position[0]=ssx3_native_original_add_f32(popup->positions[BUTTONS][0],popup->option_x_offset);
 buttons->position[1]=ssx3_native_original_add_f32(popup->positions[BUTTONS][1],popup->previous_option_y);
 buttons->position[2]=popup->positions[BUTTONS][2];
}
/* 79E20, 7B150 and 7B340 compute the real background scale and translate
 * its nodes and controls. Intermediate stores follow the original PC24 path. */
static int popup_position_geometry(struct ssx3_autoload_popup *popup,const float cursor[3],
 const float offset[3],int right_aligned,int *error)
{
 unsigned style=popup->background_style;
 if(style==0||style==1){
  const float *extent=style==0?popup->white_extent:popup->small_extent;
  double x=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(cursor[0]),style==0?15.0f:20.0f);
  x=ssx3_native_pc24_divide_memory(x,extent[0]);
  if(style==1)x=ssx3_native_pc24_mul_registers(x,1.05);
  popup->background_scale[0]=ssx3_native_pc24_store_extended(x);
  double y=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(cursor[1]),style==0?10.0f:15.0f);
  popup->background_scale[1]=ssx3_native_pc24_div_store(y,extent[1]);
  enum popup_node primary=style==0?WHITE:SMALL_SHAPE;
  static const enum popup_node normal_tail[]={RED};
  static const enum popup_node shaped_tail[]={SMALL_OUTLINE,BIG_SHAPE,BIG_OUTLINE,SHADOW};
  const enum popup_node *tail=style==0?normal_tail:shaped_tail;unsigned tail_count=style==0?1u:4u;
  struct ssx3_ui_object *first=popup->nodes[primary];
  if(!first){for(unsigned i=0;i<tail_count;++i)if(popup->nodes[tail[i]]){*error=EINVAL;return 0;}}
  float common_y=0.0f;
  if(first){
   double y0=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(cursor[1]),2.0f);
   y0=ssx3_native_pc24_add_memory_extended(y0,popup->positions[TITLE][1]);
   y0=ssx3_native_pc24_add_memory_extended(y0,offset[1]);
   y0=ssx3_native_pc24_sub_memory_extended(y0,style==0?5.0f:7.5f);
   common_y=ssx3_native_pc24_store_extended(y0);
   first->position[0]=ssx3_native_original_add_f32(popup->positions[primary][0],offset[0]);
   first->position[1]=common_y;first->position[2]=popup->positions[primary][2];
  }
  for(unsigned i=0;i<tail_count;++i){enum popup_node n=tail[i];struct ssx3_ui_object *object=popup->nodes[n];
   if(object){object->position[0]=ssx3_native_original_add_f32(popup->positions[n][0],offset[0]);
    object->position[1]=common_y;object->position[2]=popup->positions[n][2];}}
 }else if(style==2)popup->background_scale[0]=popup->background_scale[1]=1.0f;
 double x=0.0;
 if(!right_aligned){
  double centered=ssx3_native_pc24_sub_extended(640.0f,cursor[0]);
  float stored=ssx3_native_pc24_div_store(centered,2.0f);
  x=ssx3_native_pc24_sub_extended(stored,popup->positions[TITLE][0]);
 }
 float text_offset=ssx3_native_pc24_add_store(x,offset[0]);
 static const enum popup_node controls[]={MENU,BUTTONS};
 for(unsigned i=0;i<2;++i){struct ssx3_ui_object *o=popup->nodes[controls[i]];if(o){
  o->position[0]=ssx3_native_original_add_f32(o->position[0],offset[0]);
  o->position[1]=ssx3_native_original_add_f32(o->position[1],offset[1]);}}
 static const enum popup_node texts[]={TEXT,TITLE,POST};
 for(unsigned i=0;i<3;++i){struct ssx3_ui_object *o=popup->nodes[texts[i]];if(o){
  o->position[0]=ssx3_native_original_add_f32(right_aligned?320.0f:o->position[0],text_offset);
  o->position[1]=ssx3_native_original_add_f32(o->position[1],offset[1]);}}
 return 1;
}
/* 7B550 sizes the editable text and its background using the real retained
 * menu, caption and text transforms. */
static int popup_size_entry(struct ssx3_autoload_popup *popup,const float cursor[3],int *error)
{
 struct ssx3_ui_object *entry=popup->nodes[ENTER_TEXT],*menu=popup->nodes[MENU],*caption=popup->nodes[STATIC_LABEL];
 if(!entry||!menu||!caption||!entry->definition||entry->definition->node_kind!=7){*error=EINVAL;return 0;}
 float difference=ssx3_native_original_sub_f32(entry->position[0],caption->position[0]);
 double width=ssx3_native_pc24_sub_extended(cursor[0],difference);
 entry->parameters[0]=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(width,10.0f));
 float padded=ssx3_native_original_add_f32(entry->parameters[0],6.0f);
 float scale=ssx3_native_original_div_f32(padded,popup->enter_extent[0]);
 struct ssx3_ui_object *background=popup->nodes[ENTER_BACKGROUND];if(!background)return 1;
 double x=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(padded),2.0f);
 background->position[0]=ssx3_native_pc24_add_store(x,entry->position[0]);
 double y=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(popup->enter_extent[1]),2.0f);
 y=ssx3_native_pc24_add_memory_extended(y,menu->position[1]);
 y=ssx3_native_pc24_add_memory_extended(y,entry->position[1]);
 background->position[1]=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(y,3.0f));
 background->position[2]=entry->position[2];
 background->scale[0]=scale;background->scale[1]=background->scale[2]=1.0f;
 return 1;
}
/* 7C8C0 measures the real input and ellipsis, trims only when necessary,
 * and transfers the displayed byte string to the actual entry text node. */
static int popup_publish_input(struct ssx3_autoload_popup *popup,int *error)
{
 struct ssx3_ui_object *entry=popup->nodes[ENTER_TEXT];
 if(!entry||!popup->input_text){*error=EINVAL;return 0;}
 size_t length=strlen(popup->input_text);
 if(length>(size_t)popup->input_limit+3u||length>SIZE_MAX-4u){*error=EOVERFLOW;return 0;}
 char *copy=malloc(length+4u);if(!copy){*error=ENOMEM;return 0;}
 memcpy(copy,popup->input_text,length+1u);
 struct ssx3_autoload_popup_label dots={.kind=2,.value.narrow="..."};
 struct ssx3_autoload_popup_label contents={.kind=2,.value.narrow=copy};
 float ellipsis[4],measured[4];
 if(!popup_measure_label(popup,entry,&dots,ellipsis,error)||
    !popup_measure_label(popup,entry,&contents,measured,error)){free(copy);return 0;}
 double available=ssx3_native_pc24_sub_extended(entry->parameters[0],ellipsis[2]);
 available=ssx3_native_pc24_sub_memory_extended(available,1.0f);
 if(ssx3_native_pc24_compare_registers(available,ssx3_native_pc24_load_extended(measured[2]))==SSX3_NUM_LESS){
  do {if(!length){free(copy);*error=EOVERFLOW;return 0;}copy[--length]=0;
   if(!popup_measure_label(popup,entry,&contents,measured,error)){free(copy);return 0;}
  }while(ssx3_native_pc24_compare_registers(available,ssx3_native_pc24_load_extended(measured[2]))==SSX3_NUM_LESS);
  memcpy(copy+length,"...",4);
 }
 int ok=popup_set_label(popup,entry,&contents,error);free(copy);return ok;
}
static void popup_shift_object_depth(struct ssx3_ui_object *object,uint8_t amount)
{
 if(object){uint32_t flags=object->flags;
  uint32_t depth=((flags>>8)+amount)&31u;
  object->flags=(flags&~UINT32_C(0x1f00))|(depth<<8);}
}
/* 7C2D0 updates the live object flags, including the three button glyphs
 * looked up afresh on each call and all five optional choices. */
static void popup_shift_depth(struct ssx3_autoload_popup *popup,uint8_t amount)
{
 static const enum popup_node order[]={WHITE,RED,BIG_SHAPE,BIG_OUTLINE,
  SMALL_SHAPE,SMALL_OUTLINE,SHADOW,GREY,BLACK,TEXT,TITLE,POST,
  ENTER_TEXT,STATIC_LABEL,ENTER_BACKGROUND};
 static const char *const glyphs[]={"ngca","xba","ps2x"};
 for(unsigned i=0;i<sizeof order/sizeof order[0];++i)
  popup_shift_object_depth(popup->nodes[order[i]],amount);
 for(unsigned i=0;i<3;++i)
  popup_shift_object_depth(ssx3_ui_graph_find(&popup->screen->graph,ssx3_ui_name_id(glyphs[i])),amount);
 for(unsigned i=0;i<5;++i)popup_shift_object_depth(popup->options[i],amount);
}
/* 7D650: restore the retained graph before applying a changed layout. */
static int popup_restore_layout(struct ssx3_autoload_popup *popup,int *error)
{
 if(!error)return 0;*error=0;
 if(!popup||!popup->screen){*error=EINVAL;return 0;}
 if(!popup_restore_nodes(popup,error))return 0;
 const float reset_bounds[3]={472.0f,0.0f,0.0f};popup_set_text_bounds(popup,reset_bounds);
 popup->background_scale[0]=popup->background_scale[1]=popup->background_scale[2]=1.0f;
 popup_shift_depth(popup,(uint8_t)(0u-(uint32_t)popup->depth_shift));
 return 1;
}
/* 7A790 modifies the first color component of the live controls and
 * device-glyph nodes, retaining the remaining components. */
static void popup_controls_alpha(struct ssx3_autoload_popup *popup,float alpha)
{
 static const enum popup_node controls[]={BUTTONS,TEXT,POST,TITLE,TEXT_PAIR};
 static const char *const glyphs[]={"ngca","xba","ps2x"};
 for(unsigned i=0;i<sizeof controls/sizeof controls[0];++i)
  if(popup->nodes[controls[i]])popup->nodes[controls[i]]->color[0]=alpha;
 for(unsigned i=0;i<3;++i){struct ssx3_ui_object *node=ssx3_ui_graph_find(&popup->screen->graph,ssx3_ui_name_id(glyphs[i]));
  if(node)node->color[0]=alpha;}
 for(unsigned i=0;i<5;++i)if(popup->options[i])popup->options[i]->color[0]=alpha;
}
/* 7D090: admit the actual menu selection and then publish its selected
 * and unselected colors through the popup's real menu query. */
static int popup_finish_layout(struct ssx3_autoload_popup *popup,int *error)
{
 if(!error)return 0;*error=0;
 if(!popup||!popup->screen){*error=EINVAL;return 0;}
 struct ssx3_ui_object *object=popup->nodes[MENU];if(!object)return 1;
 if(!object->definition||object->definition->node_kind!=3){*error=EINVAL;return 0;}
 popup_controls_alpha(popup,1.0f);
 object->flags&=~UINT32_C(0x20);
 int32_t selection=(int32_t)((uint32_t)popup->selected_option+1u);
 int32_t minimum=popup->option_count==-1?0:1;
 int32_t maximum=popup->option_count==-1?1:popup->option_count;
 if(selection<minimum)selection=minimum;else if(selection>maximum)selection=maximum;
 if(!ssx3_ui_menu_select_index((struct ssx3_ui_menu *)object,(uint8_t)selection,error))return 0;
 if(!ssx3_ui_node_set_active(object,1,error))return 0;
 uint32_t ignored;
 return popup_menu_query(&popup->context.base,object,5,0,&ignored,error);
}
/* 7DFB0 consumes the retained typed popup description against the live
 * graph. The labels remain borrowed through the popup's real lifetime. */
static int popup_apply_layout(struct ssx3_autoload_popup *popup,int *error)
{
 struct ssx3_autoload_popup_layout *layout=&popup->layout;
 if(!ssx3_autoload_popup_bind_nodes(popup,error))return 0;
 popup->context_value=layout->context_value;popup->notify_parent=layout->notify_parent;
 popup->allow_cancel=layout->allow_cancel;popup->option_count=layout->choice_count;
 popup->right_align_options=layout->right_align_choices;
 float cursor[3]={layout->width,0,0};
 if(ssx3_native_original_compare_f32(cursor[0],0.0f)==SSX3_NUM_EQUAL)
  cursor[0]=layout->right_align_text?300.0f:472.0f;
 if(!popup_layout_title(popup,&layout->title,cursor,layout->right_align_text,error))return 0;
 if(!popup_layout_body(popup,&layout->body,cursor,layout->right_align_text,error))return 0;
 if(!popup_layout_choices(popup,layout->choices,&layout->choice_count,&layout->caption,&layout->initial,cursor,error))return 0;
 if(!popup_place_options(popup,error))return 0;
 popup_place_buttons(popup);
 if(!popup_layout_footer(popup,&layout->footer,cursor,layout->right_align_text,error))return 0;
 popup->depth_shift=layout->depth_shift;
 if(popup->depth_shift)popup_shift_depth(popup,(uint8_t)popup->depth_shift);
 popup_set_background(popup,layout->background_style);
 popup->selected_option=layout->selected;popup->input_limit=layout->input_limit;
 if(!popup_position_geometry(popup,cursor,layout->offset,layout->right_align_text,error))return 0;
 if(layout->choice_count==-1){
  if(!popup_size_entry(popup,cursor,error)||!popup_publish_input(popup,error))return 0;
 }
 return 1;
}
/* First 7DFB0 pass, admitted by 7E140 before its animation. */
int ssx3_autoload_popup_prepare_layout(struct ssx3_autoload_popup *popup,
 const struct ssx3_autoload_popup_layout *layout,int *error)
{
 if(!error)return 0;*error=0;
 if(!popup||!popup->screen||!layout||popup->layout_active){*error=EINVAL;return 0;}
 popup->layout=*layout;popup->layout_active=1;
 if(!popup_apply_layout(popup,error)){popup->layout_error=*error?*error:EIO;return 0;}
 return 1;
}
/* 7E2F0 refreshes only after the first layout has been admitted. */
int ssx3_autoload_popup_refresh_layout(struct ssx3_autoload_popup *popup,
 const struct ssx3_autoload_popup_layout *layout,int *error)
{
 if(!error)return 0;*error=0;
 if(!popup||!popup->screen||!layout){*error=EINVAL;return 0;}
 if(popup->layout_error){*error=popup->layout_error;return 0;}
 popup->layout=*layout;
 if(!popup->layout_active)return 1;
 if(!popup_restore_layout(popup,error)||!popup_apply_layout(popup,error))goto failed;
 popup_scale_background(popup,popup->background_scale);
 if(!popup_finish_layout(popup,error))goto failed;
 return 1;
failed:
 popup->layout_error=*error?*error:EIO;return 0;
}
/* The constructor's 78B80 description remains live until popup retirement. */
int ssx3_autoload_popup_set_layout(struct ssx3_autoload_popup *popup,
 const struct ssx3_autoload_popup_layout *layout,int *error)
{
 if(!error)return 0;*error=0;
 if(!popup||!layout){*error=EINVAL;return 0;}
 if(popup->layout_error){*error=popup->layout_error;return 0;}
 if(popup->layout_active)return ssx3_autoload_popup_refresh_layout(popup,layout,error);
 popup->layout=*layout;popup->configured=1;return 1;
}
static int popup_activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_autoload_popup *popup=(struct ssx3_autoload_popup *)base;
 return ssx3_autoload_popup_open_screen(popup,error);
}
/* 1AAA60 transfers this actual allocation to the UI primary list. */
int ssx3_autoload_popup_register(struct ssx3_autoload_popup *popup,int *error)
{
 if(!error)return 0;*error=0;
 if(!popup||!popup->configured){*error=EINVAL;return 0;}
 enum ssx3_ui_engine_status status=ssx3_ui_engine_register_modal(popup->context.base.engine,&popup->context.base);
 if(status!=SSX3_UI_ENGINE_OK){*error=status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;}
 return 1;
}
int ssx3_autoload_popup_context_value(const struct ssx3_autoload_popup *popup,int32_t *value)
{
 if(!popup||!value||!popup->layout_active||popup->layout_error)return 0;
 *value=popup->context_value;return 1;
}
/* The five style-1 popup targets are concrete 1B05C0 meshes; that draw
 * consumes X/Y scale only. 7E140's third sample is an uninitialized local. */
static void popup_scale_shaped_xy(struct ssx3_autoload_popup *popup,float x,float y)
{
 static const enum popup_node shaped[]={SMALL_SHAPE,SMALL_OUTLINE,BIG_SHAPE,BIG_OUTLINE,SHADOW};
 for(unsigned i=0;i<sizeof shaped/sizeof shaped[0];++i){struct ssx3_ui_object *o=popup->nodes[shaped[i]];
  if(o){o->scale[0]=x;o->scale[1]=y;}}
}
/* 7E140: the Start action number is the actual opening duration. */
static int popup_transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{
 struct ssx3_autoload_popup *popup=(struct ssx3_autoload_popup *)base;
 if(!complete||!error)return 0;*complete=0;*error=0;
 if(!popup->screen||!popup->configured){*error=EINVAL;return 0;}
 if(popup->layout_error){*error=popup->layout_error;return 0;}
 if(requested){
  popup->layout_active=1;
  if(!popup_apply_layout(popup,error)){popup->layout_error=*error?*error:EIO;return 0;}
  const float initial[3]={0.2f,0.2f,1.0f};popup_scale_background(popup,initial);
  if(popup->background_style==1)popup_controls_alpha(popup,0.0f);
  const struct ssx3_ui_action *action=ssx3_ui_action_by_id(&popup->screen->actions,ssx3_ui_name_id("Start"));
  popup->animation_duration=action?(int32_t)action->number:25;
  if(popup->animation_duration==1)popup->animation_duration=2;
  popup->animation_frame=1;
  float denominator=ssx3_native_original_i32_f32(popup->animation_duration-1);
  for(unsigned i=0;i<2;++i){
   double difference=ssx3_native_pc24_sub_extended(popup->background_scale[i],0.2f);
   popup->animation_step[i]=ssx3_native_pc24_div_store(difference,denominator);
  }
 }
 if(popup->background_style==1){
  float frame=ssx3_native_original_i32_f32(popup->animation_frame);
  float x=ssx3_native_original_mul_add_f32(frame,popup->animation_step[0],0.2f);
  float y=ssx3_native_original_mul_add_f32(frame,popup->animation_step[1],0.2f);
  popup_scale_shaped_xy(popup,x,y);
  if(popup->animation_frame<popup->animation_duration){++popup->animation_frame;return 1;}
 }else popup_scale_background(popup,popup->background_scale);
 *complete=1;return 1;
}
static int popup_apply_activation(struct ssx3_ui_context *base,int active,int *error)
{(void)active;return popup_finish_layout((struct ssx3_autoload_popup *)base,error);}
static int popup_poll_deactivation(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;if(!complete||!error)return 0;*error=0;*complete=1;return 1;}
/* 7C7B0 updates the real parent before processing this popup's input. */
static int popup_update_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_autoload_popup *popup=(struct ssx3_autoload_popup *)base;
 if(popup->notify_parent){struct ssx3_ui_context *parent=base->parent;
  if(!parent||!parent->ops||!parent->ops->update_input){if(!base->engine->native_error)base->engine->native_error=ENOTSUP;return 0;}
  if(!parent->ops->update_input(input,parent))return 0;
 }
 return ssx3_native_ui_input_fe_update(input,base);
}
/* Popup +50 is the concrete 73610 leaf. +48/other popup operations must be
 * connected before this owner is registered with UIEngine. */
static int popup_pair_query(struct ssx3_ui_context *context,struct ssx3_ui_object *object,
 uint32_t code,uint32_t *answer,int *error)
{
 if(!error)return 0;if(!context||!object||!answer){*error=EINVAL;return 0;}
 (void)code;*answer=0x101;*error=0;return 1;
}
static int popup_handle_command(struct ssx3_ui_context *context,struct ssx3_ui_screen *screen,uint32_t command)
{(void)context;(void)screen;(void)command;return 0;}
static void popup_deactivate(struct ssx3_ui_context *context,int argument)
{(void)context;(void)argument;} /* 73590 */
static int popup_close_screens(struct ssx3_ui_context *context,int *error)
{
 if(!error)return 0;*error=0;
 struct ssx3_autoload_popup *popup=(struct ssx3_autoload_popup *)context;
 popup->screen_open=0;ssx3_ui_context_close_screens(context);
 popup->screen=NULL;popup->screen_phase=0;popup->screen_error=0;
 memset(popup->nodes,0,sizeof popup->nodes);memset(popup->options,0,sizeof popup->options);
 return 1;
}
static int keyboard_initialize_text(struct ssx3_autoload_keyboard *,const char *,int *);
static int popup_open_keyboard(struct ssx3_autoload_popup *,int *);
/* 7C1E0 creates a real nested yes/no popup, retaining its borrowed label
 * in the parent until the UI actor retires the child. */
static int popup_open_choice(struct ssx3_autoload_popup *popup,unsigned index,int *error)
{
 if(index>=5||popup->submenu){*error=EINVAL;return 0;}
 if(!(popup->game?ssx3_autoload_popup_construct_gameplay(&popup->submenu,popup->game,&popup->context.base,error):ssx3_autoload_popup_construct(&popup->submenu,popup->frontend,&popup->context.base,error)))return 0;
 struct ssx3_autoload_popup_layout layout={0};
 layout.choice_count=2;layout.choices[0].kind=layout.choices[1].kind=3;
 layout.choices[0].value.locale_key=ssx3_ui_name_id("kT_CMNYes");
 layout.choices[1].value.locale_key=ssx3_ui_name_id("kT_CMNNo");
 layout.offset[0]=30.0f;layout.offset[1]=40.0f;
 uint32_t depth=(uint32_t)popup->depth_shift+3u;memcpy(&layout.depth_shift,&depth,sizeof depth);
 layout.selected=popup->layout.details[index].selected;
 layout.body=popup->layout.details[index].label;
 layout.allow_cancel=1;layout.right_align_text=1;
 if(!ssx3_autoload_popup_set_layout(popup->submenu,&layout,error))return 0;
 popup->submenu_index=(int32_t)index;popup->submenu_pending_valid=0;
 return ssx3_autoload_popup_register(popup->submenu,error);
}
static int popup_child_event(struct ssx3_ui_context *base,struct ssx3_ui_context *child,
 uint32_t event,int *error)
{
 struct ssx3_autoload_popup *popup=(struct ssx3_autoload_popup *)base;
 if(!error)return 0;*error=0;
 if(event==21){
  if(popup->keyboard&&child==&popup->keyboard->context.base)
   return keyboard_initialize_text(popup->keyboard,popup->input_text,error);
  return 1;
 }
 if(event>=15&&event<=20){
  if(event==16||event==20){popup->submenu_pending=-1;popup->submenu_pending_valid=1;}
  struct ssx3_ui_context *head=base->engine->first_primary_context;
  if(head)head->state_flags=(uint16_t)((head->state_flags&0xc6ffu)|0x680u);
  if(event==15){uint32_t value=(uint32_t)popup->submenu_index+15u;
   memcpy(&popup->submenu_pending,&value,sizeof value);popup->submenu_pending_valid=1;}
  return 1;
 }
 if(event==22){
  if(popup->keyboard&&child==&popup->keyboard->context.base)popup->keyboard=NULL;
  if(popup->submenu&&child==&popup->submenu->context.base){
   popup->submenu=NULL;
   if(!popup->submenu_pending_valid){*error=EINVAL;return 0;}
   if(popup->submenu_pending!=-1){
    struct ssx3_ui_context *parent=base->parent;
    if(!parent||!parent->ops||!parent->ops->parent_notify){*error=ENOTSUP;return 0;}
    if(!parent->ops->parent_notify(parent,base,(uint32_t)popup->submenu_pending,error))return 0;
   }
  }
 }
 return 1;
}
/* 7DC90: option activation is reported to the real parent, and nested
 * choices and text entry retain their concrete child owners. */
static int popup_notice(struct ssx3_ui_context *base,struct ssx3_ui_object *object,
 uint32_t code,int *error)
{
 struct ssx3_autoload_popup *popup=(struct ssx3_autoload_popup *)base;
 if(!error)return 0;*error=0;
 if(code==5){
  if(!popup->option_count){popup->cancelled=1;return 1;}
  popup->cancelled=0;
  for(unsigned i=0;i<5;++i)if(object==popup->options[i]){
   if(popup->layout.details[i].label.kind)return popup_open_choice(popup,i,error);
   struct ssx3_ui_context *parent=base->parent;
   if(!parent||!parent->ops||!parent->ops->parent_notify){*error=ENOTSUP;return 0;}
   return parent->ops->parent_notify(parent,base,i+15u,error);
  }
  if(object==popup->nodes[TEXT_PAIR])return popup_open_keyboard(popup,error);
  return 1;
 }
 if(code==6){
  if(!popup->allow_cancel)return 1;
  struct ssx3_ui_context *parent=base->parent;
  if(!parent||!parent->ops||!parent->ops->parent_notify){*error=ENOTSUP;return 0;}
  return parent->ops->parent_notify(parent,base,20,error);
 }
 if(code==7||code==8)return 1;
 if(code==13){
  if(!popup->keyboard){*error=EINVAL;return 0;}
  struct ssx3_autoload_popup_label label={.kind=2,.value.narrow=popup->keyboard->text};
  if(!popup_set_input_text(popup,&label,error))return 0;
  if(popup->nodes[ENTER_TEXT]&&popup->input_text[0])return popup_publish_input(popup,error);
  return 1;
 }
 struct ssx3_ui_context *parent=base->parent;
 if(!parent||!parent->ops||!parent->ops->menu_notify){*error=ENOTSUP;return 0;}
 return parent->ops->menu_notify(parent,object,code,error);
}
static const struct ssx3_ui_context_ops popup_ops={
 .activate=popup_activate,.transition=popup_transition,.apply_activation=popup_apply_activation,
 .poll_deactivation=popup_poll_deactivation,.deactivate=popup_deactivate,
 .close_screens=popup_close_screens,.update_input=popup_update_input,
 .handle_command=popup_handle_command,.draw=ssx3_fe_ui_context_draw_screens,.pair_query=popup_pair_query,
 .menu_query=popup_menu_query,.parent_notify=popup_child_event,.menu_notify=popup_notice
};
static int popup_destroy_allocation(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{
 struct ssx3_autoload_popup *popup=(struct ssx3_autoload_popup *)base;
 if(!popup||owner!=(popup->game?&popup->allocation:popup->frontend?&popup->frontend->context_owner:NULL))return 0;
 struct ssx3_autoload_popup **slot=popup->owner_slot,*local=popup;int error=0;
 return ssx3_autoload_popup_close(slot&&*slot==popup?slot:&local,&error);
}
static int popup_construct(struct ssx3_autoload_popup **out,struct ssx3_native_first_state *frontend,
 struct ssx3_native_first_state_process *process,struct ssx3_native_gameplay_state *game,struct ssx3_ui_engine *engine,
 struct ssx3_ui_context *parent,int *error)
{
 if(!error)return 0;*error=0;
 if(!out||*out||!process||!engine||!process->ui_object_initial||!parent||parent->engine!=engine){*error=EINVAL;return 0;}
 if(game){int e=ssx3_native_gameplay_viewport_retain_child(game);if(e){*error=e;return 0;}}
 struct ssx3_autoload_popup *popup=calloc(1,sizeof *popup);if(!popup){if(game)ssx3_native_gameplay_viewport_release_child(game);*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&popup->context,engine);popup->context.base.ops=&popup_ops;popup->context.base.parent=parent;
 popup->context.base.allocation_owner=game?&popup->allocation:&frontend->context_owner;popup->context.base.destroy_allocation=popup_destroy_allocation;
 popup->owner_slot=out;
 popup->selected_option=-1;popup->allow_cancel=1;
 popup->input_limit=63;
 popup->background_scale[0]=popup->background_scale[1]=popup->background_scale[2]=1.0f;
 popup->selected_color[0]=popup->selected_color[1]=popup->selected_color[2]=popup->selected_color[3]=1.0f;
 popup->unselected_color[0]=1.0f;
 popup->frontend=frontend;popup->process=process;popup->game=game;*out=popup;return 1;
}
int ssx3_autoload_popup_construct(struct ssx3_autoload_popup **out,struct ssx3_native_first_state *frontend,struct ssx3_ui_context *parent,int *error)
{return frontend?popup_construct(out,frontend,frontend->process,NULL,frontend->ui_engine,parent,error):(error?(*error=EINVAL,0):0);}
int ssx3_autoload_popup_construct_gameplay(struct ssx3_autoload_popup **out,struct ssx3_native_gameplay_state *game,struct ssx3_ui_context *parent,int *error)
{return game&&game->process?popup_construct(out,NULL,game->process->frontend,game,game->ui,parent,error):(error?(*error=EINVAL,0):0);}
/* 7A750: screen ownership is retained even if its first event fails. */
int ssx3_autoload_popup_open_screen(struct ssx3_autoload_popup *popup,int *error)
{
 if(!error)return 0;*error=0;if(!popup){*error=EINVAL;return 0;}
 if(popup->screen_error){*error=popup->screen_error;return 0;}
 if(!popup->screen_phase){enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(popup->context.base.engine,
   &popup->screen,&popup->context.base,ssx3_ui_name_id("popup"),popup->process->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK){popup->screen_error=status==SSX3_UI_ENGINE_NOMEM?ENOMEM:ENOTSUP;*error=popup->screen_error;return 0;}
  popup->screen_open=1;popup->screen_phase=1;}
 if(popup->screen_phase==1){if(ssx3_ui_event_enqueue(&popup->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}popup->screen_phase=2;}
 return 1;
}
/* 7A9E0 snapshots each real node's position; the three shape extents come
 * from their concrete virtual operations, preserving a missing node. */
int ssx3_autoload_popup_bind_nodes(struct ssx3_autoload_popup *popup,int *error)
{
 static const char *const names[POPUP_NODE_COUNT]={"whitefg","redbg","grey background","Big outline","Big shape",
  "Small outline","Small shape","Shadow","black bg","Menu0000","buttons","popupText","popupTitle",
  "popupPost","EnterTextBox","TextBoxPair","StaticTextBoxLabel","EnterBackground"};
 if(!error)return 0;*error=0;if(!popup||!popup->screen){*error=EINVAL;return 0;}
 for(unsigned i=0;i<POPUP_NODE_COUNT;++i){
  struct ssx3_ui_object *object=ssx3_ui_graph_find(&popup->screen->graph,ssx3_ui_name_id(names[i]));
  if(!object)continue;
  if(i!=GREY&&i!=BLACK&&i!=STATIC_LABEL)
   memcpy(popup->positions[i],object->position,sizeof object->position);
  float *extent=i==WHITE?popup->white_extent:i==SMALL_SHAPE?popup->small_extent:i==ENTER_BACKGROUND?popup->enter_extent:NULL;
  if(extent){if(!object->node_ops||!object->node_ops->extent){*error=ENOTSUP;return 0;}object->node_ops->extent(object,extent);}
  popup->nodes[i]=object;
 }
 static const char *const options[5]={"Option0","Option1","Option2","Option3","Option4"};
 for(unsigned i=0;i<5;++i){struct ssx3_ui_object *option=ssx3_ui_graph_find(&popup->screen->graph,ssx3_ui_name_id(options[i]));
  if(option)popup->options[i]=option;}
 return 1;
}
static int keyboard_destroy(struct ssx3_ui_context_owner *,struct ssx3_ui_context *);
int ssx3_autoload_popup_close(struct ssx3_autoload_popup **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}
 struct ssx3_autoload_popup *popup=*slot;if(!popup)return 1;
 if(popup->context.base.registered){*error=EBUSY;return 0;}
 if(popup->submenu&&!ssx3_autoload_popup_close(&popup->submenu,error))return 0;
 if(popup->keyboard){
  if(popup->keyboard->context.base.registered){*error=EBUSY;return 0;}
  if(!keyboard_destroy(popup->keyboard->context.base.allocation_owner,&popup->keyboard->context.base)){*error=EIO;return 0;}
 }
 ssx3_ui_context_close(&popup->context.base);if(popup->game){int e=ssx3_native_gameplay_viewport_release_child(popup->game);if(e){*error=e;return 0;}}free(popup->input_text);free(popup->keyboard_caption);free(popup);*slot=NULL;return 1;
}

int ssx3_autoload_popup_abort_gameplay(struct ssx3_autoload_popup **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}struct ssx3_autoload_popup *popup=*slot;if(!popup)return 1;
 if(!popup->game){*error=EINVAL;return 0;}
 if(popup->submenu&&!ssx3_autoload_popup_abort_gameplay(&popup->submenu,error))return 0;
 if(popup->keyboard){struct ssx3_ui_context *base=&popup->keyboard->context.base;
  if(base->activation_pending||base->input_pending||base->retirement_deactivate_pending){*error=EBUSY;return 0;}
  base->retirement_notify_pending=0;if(base->engine->pending_primary==base)base->engine->pending_primary=NULL;
  if(base->ops&&base->ops->close_screens&&!base->ops->close_screens(base,error))return 0;
  if(!ssx3_ui_context_retire(base)){*error=EBUSY;return 0;}}
 struct ssx3_ui_context *base=&popup->context.base;
 if(base->activation_pending||base->input_pending||base->retirement_deactivate_pending){*error=EBUSY;return 0;}
 base->retirement_notify_pending=0;if(base->engine->pending_primary==base)base->engine->pending_primary=NULL;
 if(base->ops&&base->ops->close_screens&&!base->ops->close_screens(base,error))return 0;
 if(!ssx3_ui_context_retire(base)){*error=EBUSY;return 0;}return 1;
}

static const struct ssx3_ui_context_ops keyboard_ops;
/* Original 2F8F08: normal keyboard characters and source-disabled slots. */
static const unsigned char keyboard_normal[85]=
 "@***@@@@@@@@@@~1234567890-=@@QWERTYUIOP[]\\@ASDFGHJKL;'*@@ZXCVBNM,./**@@**** @**@***@";
static const unsigned char keyboard_shifted[85]=
 "@***@@@@@@@@@@~!@#$%^&*()_+@@qwertyuiop{}|@asdfghjkl:\"*@@zxcvbnm<>?**@@**** @**@***@";
static int keyboard_refresh(struct ssx3_autoload_keyboard *,int *);
static int keyboard_update_text(struct ssx3_autoload_keyboard *,int,int *);
static int keyboard_update_cursor(struct ssx3_autoload_keyboard *,int *);
static int keyboard_move_down(struct ssx3_autoload_keyboard *,int,int *);
int ssx3_ui_keyboard_select_current(struct ssx3_autoload_keyboard *,int,int *);
/* 73070: both keyboard labels and cursor nodes use the same source key
 * names, including the special keys which do not contain a printable byte. */
static int keyboard_node_name(unsigned key,int cursor,char name[32])
{
 const char *suffix=NULL;char one[2]={0,0};char numbered[8];
 if(key>=84)return 0;
 switch(key){
 case 0:suffix="ESC";break;
 case 27:suffix="back";break;
 case 28:suffix="tab";break;
 case 42:suffix="caps";break;
 case 55:suffix="enter";break;
 case 56:suffix="Lshift";break;
 case 69:suffix="arrUp";break;
 case 70:suffix="clear";break;
 case 75:suffix="space";break;
 case 76:suffix="arrLeft";break;
 case 79:suffix="arrDown";break;
 case 83:suffix="arrRight";break;
 default:
  if(key>=4&&key<=13){snprintf(numbered,sizeof numbered,"Q%u",key-3);suffix=numbered;}
  else {one[0]=(char)keyboard_normal[key];if(one[0]=='*')return 0;suffix=one;}
 }
 snprintf(name,32,"%s%s",cursor?"cursor_":"keyboard_",suffix);return 1;
}
/* The actual Fullkeyboard text, sprite and mesh targets inherit B9D00 at
 * virtual +20. This controls visibility independently of activation. */
static void keyboard_set_visible(struct ssx3_ui_object *object,int visible)
{object->flags=(object->flags&~UINT32_C(0x40))|(visible?UINT32_C(0x40):0);}
static int keyboard_enabled(const struct ssx3_autoload_keyboard *keyboard,unsigned key)
{
 int normal=keyboard->upper^keyboard->shift;
 if(key>=15&&key<=26)normal=!keyboard->shift;
 return keyboard->allow[normal?0:1][key]!=0;
}
/* 73BB0/73BE0/73C20/73C50 walk a column in 14-key steps until
 * an enabled source entry is found. */
static void keyboard_scan_column(struct ssx3_autoload_keyboard *keyboard,int start,int step)
{
 while(!keyboard_enabled(keyboard,(unsigned)start))start+=step;
 keyboard->key=start;
}
static int keyboard_alternate_enabled(const struct ssx3_autoload_keyboard *keyboard,unsigned key)
{
 int normal=keyboard->upper^keyboard->shift;
 if(key>=15&&key<=26)normal=!keyboard->shift;
 return keyboard->allow[normal?1:0][key]!=0;
}
/* 74BA0, including its 74200, 74280 and 744D0 special cases. */
static int keyboard_move_down(struct ssx3_autoload_keyboard *keyboard,int initial,int *error)
{
 (void)error;int key=keyboard->key;
 int normal=keyboard->upper^keyboard->shift;if(key>=15&&key<=26)normal=!keyboard->shift;
 int previous=keyboard->previous_key,direction=keyboard->previous_direction;
 if(initial){keyboard->previous_direction=1;keyboard->previous_key=key;
  if(direction==0&&(keyboard->selection_state==2||keyboard->selection_state==0)&&
      keyboard_enabled(keyboard,(unsigned)previous)){keyboard->key=previous;return 1;}}
 int target=-1,fallback=0;
 if(key==4){target=16;fallback=1;}
 else if(key==5){target=18;fallback=1;}
 else if(key>=57&&key<=65){target=75;fallback=2;}
 else if(key==66){target=76;fallback=2;}
 else if(key==76){
  if(keyboard_enabled(keyboard,0)){keyboard->key=9;return 1;}
  target=23;fallback=2;
 }else if(key==75){target=19;fallback=2;}
 if(target>=0){
  if(keyboard_enabled(keyboard,(unsigned)target)){keyboard->key=target;return 1;}
  if(keyboard_alternate_enabled(keyboard,(unsigned)target))keyboard->selection_state=!normal;
  if(fallback==1)keyboard_scan_column(keyboard,key+14,14);
  else keyboard_scan_column(keyboard,key-56,14);
  return 1;
 }
 key=key>=70&&key<=83?key-70:key+14;
 while(keyboard_normal[key]=='*')++key;
 keyboard->key=key;
 int alternate=keyboard_alternate_enabled(keyboard,(unsigned)key);
 if(!keyboard_enabled(keyboard,(unsigned)key)){
  if(!keyboard_move_down(keyboard,0,error))return 0;
  if(alternate)keyboard->selection_state=!normal;
 }else keyboard->selection_state=2;
 return 1;
}
/* 74A30 and its 74140/74320/74470 edge transitions. */
static void keyboard_move_up(struct ssx3_autoload_keyboard *keyboard,int initial)
{
 int key=keyboard->key,normal=keyboard->upper^keyboard->shift;
 if(key>=15&&key<=26)normal=!keyboard->shift;
 int previous=keyboard->previous_key,direction=keyboard->previous_direction;
 if(initial){keyboard->previous_direction=0;keyboard->previous_key=key;
  if(direction==1&&(keyboard->selection_state==2||keyboard->selection_state==0)&&
     keyboard_enabled(keyboard,(unsigned)previous)){keyboard->key=previous;return;}}
 int target=-1,start=key+56;
 if(key==76||key==79){target=66;start=key-14;}
 else if(key>=14&&key<=27){
  if(keyboard_enabled(keyboard,0)){
   if(key==16||key==17){keyboard->key=4;return;}
   if(key==18){keyboard->key=5;return;}
  }else if(key>=15&&key<=22){target=75;if(key==20)start=62;}
  else if(key==23)target=76;
  else if(key==26)target=83;
  else if(key==24||key==25)target=79;
 }else if(key>=5&&key<=8)target=75;
 else if(key>=9&&key<=10)target=76;
 else if(key>=11&&key<=12)target=79;
 if(target>=0){
  if(keyboard_enabled(keyboard,(unsigned)target)){keyboard->key=target;return;}
  if(keyboard_alternate_enabled(keyboard,(unsigned)target))keyboard->selection_state=!normal;
  keyboard_scan_column(keyboard,start,-14);return;
 }
 key=key>=0&&key<=13?key+70:key-14;
 while(keyboard_normal[key]=='*')--key;
 keyboard->key=key;int alternate=keyboard_alternate_enabled(keyboard,(unsigned)key);
 if(!keyboard_enabled(keyboard,(unsigned)key)){
  keyboard_move_up(keyboard,0);if(alternate)keyboard->selection_state=!normal;
 }else keyboard->selection_state=2;
}
/* 739A0/73A90 move across the six 14-key rows. */
static void keyboard_move_horizontal(struct ssx3_autoload_keyboard *keyboard,int right,int initial)
{
 int key=keyboard->key,normal=keyboard->upper^keyboard->shift;
 if(key>=15&&key<=26)normal=!keyboard->shift;
 int previous=keyboard->previous_key,direction=keyboard->previous_direction;
 if(initial){keyboard->previous_direction=right?3:2;keyboard->previous_key=key;
  if(!right&&direction==3){keyboard->key=previous;return;}
  if(right&&direction==2&&(keyboard->selection_state==2||keyboard->selection_state==0)&&
     keyboard_enabled(keyboard,(unsigned)previous)){keyboard->key=previous;return;}}
 if(right){key=(key%14==13)?key-13:key+1;while(keyboard_normal[key]=='*')++key;}
 else {key=(key%14==0)?key+13:key-1;while(keyboard_normal[key]=='*')--key;}
 keyboard->key=key;int alternate=keyboard_alternate_enabled(keyboard,(unsigned)key);
 if(!keyboard_enabled(keyboard,(unsigned)key)){
  keyboard_move_horizontal(keyboard,right,0);if(alternate)keyboard->selection_state=!normal;
 }else keyboard->selection_state=2;
}
/* 74DB0 updates the actual key labels and both layers of cursor nodes. */
static int keyboard_refresh(struct ssx3_autoload_keyboard *keyboard,int *error)
{
 if(!keyboard->screen)return 1;
 static const float disabled[4]={0.4f,0,0,0};
 static const float enabled[4]={1,1,1,1};
 static const float cursor_off[4]={0.3f,0,0,0};
 static const float cursor_on[4]={1,0,0,0};
 for(unsigned key=0;key<84;++key){
  char name[32];if(!keyboard_node_name(key,0,name))continue;
  struct ssx3_ui_object *object=ssx3_ui_graph_find(&keyboard->screen->graph,ssx3_ui_name_id(name));
  unsigned char ch=keyboard_normal[key];
  if(ch!='@'&&ch!=' '){
   if(!keyboard_enabled(keyboard,(unsigned)keyboard->key)&&!keyboard_move_down(keyboard,0,error))return 0;
   int normal=keyboard->upper^keyboard->shift;if(key>=15&&key<=26)normal=!keyboard->shift;
   char value[2]={(char)(normal?keyboard_normal[key]:keyboard_shifted[key]),0};
   if(object){struct ssx3_autoload_popup_label label={.kind=2,.value.narrow=value};
    if(!ui_set_label(keyboard->process,object,&label,error))return 0;
    memcpy(object->color,keyboard_enabled(keyboard,key)?enabled:disabled,sizeof enabled);}
  }else if(object){
   const char *locale=NULL;char value[8];
   memcpy(object->color,keyboard_enabled(keyboard,key)?enabled:disabled,sizeof enabled);
   switch(key){
   case 0:locale="kT_POPUPKeyboardESC";break;
   case 27:locale="kT_POPUPKeyboardBackspace";break;
   case 28:locale="kT_POPUPKeyboardTab";memcpy(object->color,enabled,sizeof enabled);break;
   case 42:locale="kT_POPUPKeyboardCapsLock";memcpy(object->color,enabled,sizeof enabled);break;
   case 55:locale="kT_POPUPKeyboardEnter";break;
   case 56:locale="kT_POPUPKeyboardShift";break;
   case 70:locale="kT_POPUPKeyboardClear";break;
   case 75:locale="kT_POPUPKeyboardSpace";break;
   default:break;
   }
   if(key==0||(key>=4&&key<=13)){
    keyboard_set_visible(object,keyboard->screen_mode!=1);
   }
   if(key>=4&&key<=13){snprintf(value,sizeof value,"Q%u",key-3);
    struct ssx3_autoload_popup_label label={.kind=2,.value.narrow=value};
    if(!ui_set_label(keyboard->process,object,&label,error))return 0;
   }else if(locale){struct ssx3_autoload_popup_label label={.kind=3,.value.locale_key=ssx3_ui_name_id(locale)};
    if(!ui_set_label(keyboard->process,object,&label,error))return 0;}
  }
  if(!keyboard_node_name(key,1,name))continue;
  object=ssx3_ui_graph_find(&keyboard->screen->graph,ssx3_ui_name_id(name));
  if(object){
   if(keyboard->screen_mode==1&&key<=13){keyboard_set_visible(object,0);}
   else {if(keyboard->screen_mode!=1)memcpy(object->color,cursor_off,sizeof cursor_off);
    keyboard_set_visible(object,1);}
  }
 }
 char name[32];if(keyboard_node_name((unsigned)keyboard->key,1,name)){
  struct ssx3_ui_object *object=ssx3_ui_graph_find(&keyboard->screen->graph,ssx3_ui_name_id(name));
  if(object)memcpy(object->color,cursor_on,sizeof cursor_on);
 }
 return 1;
}
static int keyboard_destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{
 struct ssx3_autoload_keyboard *keyboard=(struct ssx3_autoload_keyboard *)base;
 if(!keyboard||owner!=(keyboard->game?&keyboard->allocation:keyboard->frontend?&keyboard->frontend->context_owner:NULL)||base->registered)return 0;
 struct ssx3_autoload_keyboard **slot=keyboard->owner_slot;
 ssx3_ui_context_close(base);if(keyboard->game&&ssx3_native_gameplay_viewport_release_child(keyboard->game))return 0;free(keyboard->caption);
 if(slot&&*slot==keyboard)*slot=NULL;
 free(keyboard);return 1;
}
static int keyboard_construct(struct ssx3_autoload_keyboard **slot,struct ssx3_native_first_state *frontend,
 struct ssx3_native_first_state_process *process,struct ssx3_native_gameplay_state *game,struct ssx3_ui_engine *engine,
 struct ssx3_ui_context *parent,int *error)
{
 if(!error)return 0;*error=0;
 if(!slot||*slot||!process||!engine||!parent||parent->engine!=engine){*error=EINVAL;return 0;}
 if(game){int e=ssx3_native_gameplay_viewport_retain_child(game);if(e){*error=e;return 0;}}
 struct ssx3_autoload_keyboard *keyboard=calloc(1,sizeof *keyboard);if(!keyboard){if(game)ssx3_native_gameplay_viewport_release_child(game);*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&keyboard->context,engine);
 keyboard->frontend=frontend;keyboard->process=process;keyboard->game=game;keyboard->owner_slot=slot;keyboard->context.base.parent=parent;
 keyboard->context.base.allocation_owner=game?&keyboard->allocation:&frontend->context_owner;
 keyboard->context.base.destroy_allocation=keyboard_destroy;keyboard->context.base.ops=&keyboard_ops;
 keyboard->buffer_limit=63;
 keyboard->upper=1;keyboard->key=29;keyboard->selection_state=2;
 keyboard->screen_mode=1;keyboard->previous_key=43;keyboard->close_on_enter=1;
 for(unsigned i=0;i<84;++i){
  int enabled=keyboard_normal[i]!='*'&&i!=28&&i!=69&&i!=79&&i!=41&&i!=75;
  if(i<14)enabled=0;keyboard->allow[0][i]=keyboard->allow[1][i]=(uint8_t)enabled;
 }
 *slot=keyboard;return 1;
}
int ssx3_ui_keyboard_construct(struct ssx3_autoload_keyboard **slot,struct ssx3_native_first_state *frontend,struct ssx3_ui_context *parent,int *error)
{return frontend?keyboard_construct(slot,frontend,frontend->process,NULL,frontend->ui_engine,parent,error):(error?(*error=EINVAL,0):0);}
int ssx3_ui_keyboard_construct_gameplay(struct ssx3_autoload_keyboard **slot,struct ssx3_native_gameplay_state *game,struct ssx3_ui_context *parent,int *error)
{return game&&game->process?keyboard_construct(slot,NULL,game->process->frontend,game,game->ui,parent,error):(error?(*error=EINVAL,0):0);}
/* 738F0 is called by the screen after the complete graph has been built. */
static int keyboard_configure_node(struct ssx3_ui_context *base,struct ssx3_ui_object *object,int *error)
{
 struct ssx3_autoload_keyboard *keyboard=(struct ssx3_autoload_keyboard *)base;
 if(!object||!error)return 0;*error=0;
 if(object->identifier==ssx3_ui_name_id("HelpGroup"))object->flags&=~UINT32_C(0x40);
 else if(object->identifier==ssx3_ui_name_id("back_com"))keyboard->back_common=object;
 else if(object->identifier==ssx3_ui_name_id("back_exp"))keyboard->back_expanded=object;
 else if(object->identifier==ssx3_ui_name_id("back_reg"))keyboard->back_regular=object;
 return 1;
}
/* 738D0 only requests retirement of the current primary context for the
 * keyboard's confirm and cancel notices. */
static int keyboard_notice(struct ssx3_ui_context *base,struct ssx3_ui_object *object,
 uint32_t code,int *error)
{
 (void)object;if(!error)return 0;*error=0;
 if(code==5||code==6){struct ssx3_ui_context *head=base->engine->first_primary_context;
  if(head)head->state_flags=(uint16_t)((head->state_flags&0xc6ffu)|0x680u);}
 return 1;
}
/* 756F0 is the real pre-screen consumer for the admitted controller. */
static int keyboard_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base,
 int *consumed,int *error)
{
 struct ssx3_autoload_keyboard *keyboard=(struct ssx3_autoload_keyboard *)base;
 if(!consumed||!error)return 0;*consumed=1;*error=0;
 int value=0;if(!ssx3_native_ui_input_action(input,0x7d,&value)){*error=EIO;return 0;}
 if(value)return 1;
 char name[32];const float dark[4]={0.3f,0,0,0},bright[4]={1,0,0,0};
 if(keyboard_node_name((unsigned)keyboard->key,1,name)){
  struct ssx3_ui_object *node=ssx3_ui_graph_find(&keyboard->screen->graph,ssx3_ui_name_id(name));
  if(node)memcpy(node->color,dark,sizeof dark);
 }
 static const uint8_t actions[]={0x74,0x75,0x72,0x73,0x7a,0x7c,0x7b,0x7e,0x80};
 unsigned selected=sizeof actions;for(unsigned i=0;i<sizeof actions;++i){
  if(!ssx3_native_ui_input_action(input,actions[i],&value)){*error=EIO;return 0;}
  if(value){selected=i;break;}}
 int changed=1;uint32_t sound=1;
 switch(selected){
 case 0:keyboard_move_horizontal(keyboard,0,1);break;
 case 1:keyboard_move_horizontal(keyboard,1,1);break;
 case 2:keyboard_move_up(keyboard,1);break;
 case 3:if(!keyboard_move_down(keyboard,1,error))return 0;break;
 case 4:if(!ssx3_ui_keyboard_select_current(keyboard,0,error))return 0;break;
 case 5:changed=0;break;
 case 6:{struct ssx3_ui_context *head=base->engine->first_primary_context;
  if(head)head->state_flags=(uint16_t)((head->state_flags&0xc6ffu)|0x680u);
  struct ssx3_ui_context *parent=base->parent;
  if(!parent||!parent->ops||!parent->ops->menu_notify){*error=ENOTSUP;return 0;}
  if(!parent->ops->menu_notify(parent,NULL,14,error))return 0;sound=6;break;}
 case 7:keyboard->upper=!keyboard->upper;if(!keyboard_refresh(keyboard,error))return 0;break;
 case 8:keyboard->shift=!keyboard->shift;if(!keyboard_refresh(keyboard,error))return 0;break;
 default:changed=0;break;
 }
 if(keyboard_node_name((unsigned)keyboard->key,1,name)){
  struct ssx3_ui_object *node=ssx3_ui_graph_find(&keyboard->screen->graph,ssx3_ui_name_id(name));
  if(node)memcpy(node->color,bright,sizeof bright);
 }
 if(changed&&base->engine->sound){
  if(!base->engine->sound->play){*error=EINVAL;return 0;}
  if(!base->engine->sound->play(base->engine->sound,sound,error))return 0;
 }
 return 1;
}
/* 73710 retains a partially opened screen and advances only after its
 * actual first event and process configuration are available. */
static int keyboard_activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_autoload_keyboard *keyboard=(struct ssx3_autoload_keyboard *)base;
 struct ssx3_native_first_state_process *process=keyboard->process;
 if(keyboard->native_error){*error=keyboard->native_error;return 0;}
 if(!keyboard->screen_phase){
  enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&keyboard->screen,base,
   ssx3_ui_name_id("Fullkeyboard"),process->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK){*error=status==SSX3_UI_ENGINE_NOMEM?ENOMEM:ENOTSUP;keyboard->native_error=*error;return 0;}
  keyboard->screen_phase=1;
 }
 if(keyboard->screen_phase==1){
  if(ssx3_ui_event_enqueue(&keyboard->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;keyboard->native_error=*error;return 0;}
  keyboard->screen_phase=2;
 }
 if(keyboard->screen_phase==2){
  struct ssx3_game_configuration *configuration=NULL;
  if(!ssx3_game_services_configuration(process->services,&configuration,error)){keyboard->native_error=*error?*error:EIO;return 0;}
  unsigned language=(configuration->current.flags>>22)&7u;
  const char *left=NULL,*right=NULL;
  if(language==0||language==2){left="Lxbox";right="Rxbox";}
  else if(language==1){left="LxboxFR";right="RxboxFR";}
  else if(language==3){left="LxboxSP";right="RxboxSP";}
  if(left){struct ssx3_ui_object *node=ssx3_ui_graph_find(&keyboard->screen->graph,ssx3_ui_name_id(right));
   if(node)node->flags|=0x40u;
   node=ssx3_ui_graph_find(&keyboard->screen->graph,ssx3_ui_name_id(left));if(node)node->flags|=0x40u;}
  keyboard->screen_phase=3;
 }
 return 1;
}
/* 7DC90 admits the keyboard before extracting the displayed static label.
 * The parent owns that copied caption until its child has retired. */
static int popup_open_keyboard(struct ssx3_autoload_popup *popup,int *error)
{
 if(!keyboard_construct(&popup->keyboard,popup->frontend,popup->process,popup->game,popup->context.base.engine,&popup->context.base,error))return 0;
 popup->keyboard->popup_parent=popup;
 int32_t requested;memcpy(&requested,&popup->input_limit,sizeof requested);
 popup->keyboard->buffer_limit=requested<0?0u:requested>63?63u:(uint32_t)requested;
 enum ssx3_ui_engine_status status=ssx3_ui_engine_register_modal(
  popup->context.base.engine,&popup->keyboard->context.base);
 if(status!=SSX3_UI_ENGINE_OK){*error=status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;}
 struct ssx3_ui_object *object=popup->nodes[STATIC_LABEL];
 if(object){
  if(!object->definition||object->definition->node_kind!=7){*error=EINVAL;return 0;}
  struct ssx3_ui_text *text=(struct ssx3_ui_text *)object;
  const uint16_t *wide=text->text_buffer;size_t length=0;
  if(wide)while(wide[length])++length;
  char *caption=malloc(length+1);if(!caption){*error=ENOMEM;return 0;}
  for(size_t i=0;i<length;++i)caption[i]=(char)(uint8_t)wide[i];
  caption[length]=0;free(popup->keyboard_caption);popup->keyboard_caption=caption;
 }
 return 1;
}
/* 74F40 followed by 72F00: retain the source string and cursor state,
 * refresh the actual screen when it is present, then apply its caption. */
static int keyboard_assign_text(struct ssx3_autoload_keyboard *keyboard,const char *source,int *error)
{
 if(!keyboard||!source){*error=EINVAL;return 0;}
 size_t length=strlen(source);if(length>=sizeof keyboard->text){*error=EOVERFLOW;return 0;}
 keyboard->text_pending=1;if(source!=keyboard->text)memcpy(keyboard->text,source,length+1);
 keyboard->cursor=keyboard->length=(int32_t)length;
 keyboard->viewport=0;
 keyboard->allow[0][55]=keyboard->allow[1][55]=(uint8_t)(length>=keyboard->input_limit);
 if(!keyboard_refresh(keyboard,error))return 0;
 if(keyboard->screen_initialized&&!keyboard_update_text(keyboard,0,error))return 0;
 return 1;
}
int ssx3_ui_keyboard_set_text(struct ssx3_autoload_keyboard *keyboard,const char *source,int *error)
{if(!error)return 0;*error=0;return keyboard_assign_text(keyboard,source,error);}
/*72F40 owns the UTF16 caption before its screen exists. Narrow callers
 * retain the original signed-byte expansion at their own admission boundary. */
int ssx3_ui_keyboard_set_caption_wide(struct ssx3_autoload_keyboard *keyboard,const uint16_t *caption,int *error)
{
 if(!error)return 0;*error=0;if(!keyboard||!caption){*error=EINVAL;return 0;}
 if(keyboard->screen){
  struct ssx3_ui_object *object=ssx3_ui_graph_find(&keyboard->screen->graph,ssx3_ui_name_id("StaticValue"));
  if(object){struct ssx3_autoload_popup_label label={.kind=1,.value.wide=caption};
   return ui_set_label(keyboard->process,object,&label,error);}return 1;
 }
 size_t count=0;while(caption[count])++count;
 if(count>SIZE_MAX/sizeof(uint16_t)-1u){*error=EOVERFLOW;return 0;}
 uint16_t *copy=malloc((count+1u)*sizeof *copy);if(!copy){*error=ENOMEM;return 0;}
 memcpy(copy,caption,(count+1u)*sizeof *copy);free(keyboard->caption);keyboard->caption=copy;return 1;
}
int ssx3_ui_keyboard_set_caption(struct ssx3_autoload_keyboard *keyboard,const char *caption,int *error)
{
 if(!error)return 0;*error=0;if(!keyboard||!caption){*error=EINVAL;return 0;}
 if(keyboard->screen){
  struct ssx3_ui_object *object=ssx3_ui_graph_find(&keyboard->screen->graph,ssx3_ui_name_id("StaticValue"));
  if(object){struct ssx3_autoload_popup_label label={.kind=2,.value.narrow=caption};
   return ui_set_label(keyboard->process,object,&label,error);}return 1;
 }
 size_t count=strlen(caption);if(count>SIZE_MAX/sizeof(uint16_t)-1u){*error=EOVERFLOW;return 0;}
 uint16_t *copy=malloc((count+1u)*sizeof *copy);if(!copy){*error=ENOMEM;return 0;}
 for(size_t i=0;i<count;i++){int8_t byte;memcpy(&byte,caption+i,1);copy[i]=(uint16_t)(int16_t)byte;}
 copy[count]=0;free(keyboard->caption);keyboard->caption=copy;return 1;
}

int ssx3_ui_keyboard_enable_key(struct ssx3_autoload_keyboard *keyboard,unsigned key,int enabled,unsigned mode)
{
 if(!keyboard||key>=84||mode>2)return 0;
 if(mode==0||mode==2)keyboard->allow[0][key]=(uint8_t)!!enabled;
 if(mode==1||mode==2)keyboard->allow[1][key]=(uint8_t)!!enabled;
 return 1;
}
int ssx3_ui_keyboard_register(struct ssx3_autoload_keyboard *keyboard,int *error)
{
 if(!error)return 0;*error=0;if(!keyboard){*error=EINVAL;return 0;}
 enum ssx3_ui_engine_status status=ssx3_ui_engine_register_modal(keyboard->context.base.engine,&keyboard->context.base);
 if(status!=SSX3_UI_ENGINE_OK){*error=status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;}return 1;
}
const char *ssx3_ui_keyboard_text(const struct ssx3_autoload_keyboard *keyboard)
{return keyboard?keyboard->text:NULL;}
struct ssx3_ui_context *ssx3_ui_keyboard_context(struct ssx3_autoload_keyboard *keyboard)
{return keyboard?&keyboard->context.base:NULL;}
int ssx3_ui_keyboard_confirmed(const struct ssx3_autoload_keyboard *keyboard)
{return keyboard&&keyboard->confirmed;}
int ssx3_ui_keyboard_configure_rider_name(struct ssx3_autoload_keyboard *keyboard,int *error)
{
 if(!error)return 0;*error=0;if(!keyboard||keyboard->screen){*error=EINVAL;return 0;}
 keyboard->buffer_limit=8;keyboard->allow_delete=1;keyboard->context.base.controller_mask=15;
 keyboard->key=55;
 static const unsigned disabled[]={14,39,40,52,26,25,53,64,65,66};
 if(!ssx3_ui_keyboard_enable_key(keyboard,75,1,2)){*error=EINVAL;return 0;}
 for(unsigned i=15;i<=24;i++)if(!ssx3_ui_keyboard_enable_key(keyboard,i,0,1)){*error=EINVAL;return 0;}
 for(unsigned i=0;i<sizeof disabled/sizeof disabled[0];i++)
  if(!ssx3_ui_keyboard_enable_key(keyboard,disabled[i],0,2)){*error=EINVAL;return 0;}
 return 1;
}
/*93256..933B1: same authored key restrictions, source controller mask,
 *73040(1) minimum length and clear-on-first-character flag. */
int ssx3_ui_keyboard_configure_profile_name(struct ssx3_autoload_keyboard *keyboard,uint8_t mask,int *error)
{
 if(!ssx3_ui_keyboard_configure_rider_name(keyboard,error))return 0;
 keyboard->context.base.controller_mask=mask;keyboard->input_limit=1;keyboard->clear_on_input=1;
 return 1;
}

int ssx3_ui_keyboard_close(struct ssx3_autoload_keyboard **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}
 if(!*slot)return 1;struct ssx3_autoload_keyboard *keyboard=*slot;
 if(keyboard->owner_slot!=slot){*error=EINVAL;return 0;}
 if(keyboard->context.base.registered){*error=EBUSY;return 0;}
 if(!keyboard_destroy(keyboard->context.base.allocation_owner,&keyboard->context.base)){*error=EIO;return 0;}
 return 1;
}
static int keyboard_initialize_text(struct ssx3_autoload_keyboard *keyboard,const char *source,int *error)
{
 if(!keyboard_assign_text(keyboard,source,error))return 0;
 const char *caption=keyboard->popup_parent->keyboard_caption?keyboard->popup_parent->keyboard_caption:"";
 return ssx3_ui_keyboard_set_caption(keyboard,caption,error);
}
/* 75020: edit the owned 64-byte source string and issue the actual parent
 * notices; visual text/viewport refresh remains the 74D10 operation. */
int ssx3_ui_keyboard_select_current(struct ssx3_autoload_keyboard *keyboard,int supplied,int *error)
{
 int key=keyboard->key,redraw_clear=0,viewport_changed=0;
 if(keyboard->clear_on_input&&key!=55&&key!=70){
  keyboard->clear_on_input=0;keyboard->key=70;redraw_clear=1;
  if(!ssx3_ui_keyboard_select_current(keyboard,0,error)){keyboard->key=key;return 0;}keyboard->key=key;
 }
 if(!supplied&&keyboard_enabled(keyboard,(unsigned)key)){
  size_t length=strlen(keyboard->text);
  if(key==0||key==55){
   if(key==0||keyboard->close_on_enter){struct ssx3_ui_context *head=keyboard->context.base.engine->first_primary_context;
    if(head)head->state_flags=(uint16_t)((head->state_flags&0xc6ffu)|0x680u);}
   if(key==55)keyboard->confirmed=1;
   struct ssx3_ui_context *parent=keyboard->context.base.parent;
   if(!parent||!parent->ops||!parent->ops->menu_notify){*error=ENOTSUP;return 0;}
   if(!parent->ops->menu_notify(parent,NULL,key==55?13u:14u,error))return 0;
  }else if(key==27){
   if((size_t)keyboard->cursor!=length){
    if(keyboard->cursor>0){--keyboard->cursor;
     memmove(keyboard->text+keyboard->cursor,keyboard->text+keyboard->cursor+1,length-(size_t)keyboard->cursor);
     if(keyboard->viewport==keyboard->cursor+1){--keyboard->viewport;viewport_changed=1;}
     length=strlen(keyboard->text);if((size_t)keyboard->length>length)keyboard->length=(int32_t)length;}
   }else if(keyboard->viewport==keyboard->cursor)keyboard->viewport=0;
   else if(keyboard->cursor>0){--keyboard->cursor;keyboard->text[keyboard->cursor]=0;keyboard->length=keyboard->cursor;}
  }else if(key==42){keyboard->upper=!keyboard->upper;if(!keyboard_refresh(keyboard,error))return 0;}
  else if(key==56){keyboard->shift=!keyboard->shift;if(!keyboard_refresh(keyboard,error))return 0;}
  else if(key==70){memset(keyboard->text,0,sizeof keyboard->text);keyboard->cursor=keyboard->viewport=keyboard->length=0;}
  else if(key==76){if(keyboard->viewport==keyboard->cursor){if(keyboard->viewport) --keyboard->viewport;viewport_changed=1;}
   if(keyboard->cursor>0)--keyboard->cursor;}
  else if(key==83){if((size_t)keyboard->cursor!=length){if(keyboard->cursor<(int32_t)length-1)++keyboard->cursor;
    if(keyboard->length==keyboard->cursor)++keyboard->length;}}
  else if(key!=28&&key!=69&&key!=79&&!(key>=4&&key<=13)){
   if(key!=75||keyboard_enabled(keyboard,75)){
    int normal=keyboard->upper^keyboard->shift;if(key>=15&&key<=26)normal=!keyboard->shift;
    char ch=(char)(normal?keyboard_normal[key]:keyboard_shifted[key]);
    int at_end=(size_t)keyboard->cursor==length;keyboard->text[keyboard->cursor]=ch;
    int32_t last=(int32_t)keyboard->buffer_limit-1;
    if(at_end&&keyboard->cursor==last){keyboard->text[keyboard->cursor+1]=0;keyboard->length=keyboard->cursor+1;}
    else {if(keyboard->cursor<last)++keyboard->cursor;
     if(at_end){keyboard->text[keyboard->cursor]=0;++keyboard->length;}}
   }
  }
 }
 if(key!=56&&keyboard->shift){keyboard->shift=0;if(!keyboard_refresh(keyboard,error))return 0;}
 if(!keyboard_update_text(keyboard,viewport_changed,error))return 0;
 size_t length=strlen(keyboard->text);
 if(keyboard->allow_delete)keyboard->allow[0][75]=keyboard->allow[1][75]=(uint8_t)(length!=0);
 keyboard->allow[0][55]=keyboard->allow[1][55]=(uint8_t)(length>=keyboard->input_limit);
 if(!keyboard_refresh(keyboard,error))return 0;
 if(redraw_clear){char name[32];if(keyboard_node_name(70,1,name)){
  struct ssx3_ui_object *node=ssx3_ui_graph_find(&keyboard->screen->graph,ssx3_ui_name_id(name));
  const float dark[4]={0.3f,0,0,0};if(node)memcpy(node->color,dark,sizeof dark);}}
 return 1;
}
/* 1B1210 zero-extends each source byte before the same
 * glyph measurement used by the native UTF-16 path. */
static int keyboard_measure(struct ssx3_autoload_keyboard *keyboard,struct ssx3_ui_object *object,
 const char *bytes,int advance,float bounds[4],int *error)
{
 if(!object||!object->definition||object->definition->node_kind!=7){*error=EINVAL;return 0;}
 struct ssx3_ui_text *text=(struct ssx3_ui_text *)object;
 struct ssx3_ui_engine *engine=keyboard->context.base.engine;
 struct ssx3_native_font_resource *font=engine->fonts?engine->fonts->entries[text->text_flags&3u].font:NULL;
 if(!font){*error=ENOENT;return 0;}
 font->style.scale_x=ssx3_native_original_mul_f32(object->scale[0],font->style.base_scale_x);
 font->style.scale_y=ssx3_native_original_mul_f32(object->scale[1],font->style.base_scale_y);
 uint16_t wide[64];size_t i=0;
 while(bytes[i]&&i<63){wide[i]=(uint8_t)bytes[i];++i;}
 wide[i]=0;ssx3_native_font_measure16(&font->style,font->style.scale_x,font->style.scale_y,wide,bounds,(uint8_t)advance);
 return 1;
}
/* 747F0 publishes the measured character and prefix to the real cursor. */
static int keyboard_update_cursor(struct ssx3_autoload_keyboard *keyboard,int *error)
{
 struct ssx3_ui_object *text=ssx3_ui_graph_find(&keyboard->screen->graph,ssx3_ui_name_id("EnterValue"));
 struct ssx3_ui_object *cursor=ssx3_ui_graph_find(&keyboard->screen->graph,ssx3_ui_name_id("CharacterCursor"));
 if(!text||!cursor){*error=EINVAL;return 0;}
 if(keyboard->cursor<0||keyboard->cursor>63){*error=ERANGE;return 0;}
 if(text->node_ops&&text->node_ops->extent)text->node_ops->extent(text,keyboard->text_extent);
 else memcpy(keyboard->text_extent,text->parameters,sizeof keyboard->text_extent);
 memcpy(keyboard->text_position,text->position,sizeof keyboard->text_position);
 double y=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(keyboard->text_extent[1]),keyboard->text_position[1]);
 y=ssx3_native_pc24_sub_memory_extended(y,keyboard->cursor_extent[1]);
 keyboard->cursor_position[1]=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(y,2.0f));
 float dimensions[3];memcpy(dimensions,keyboard->cursor_extent,sizeof dimensions);
 char character[2]={keyboard->text[keyboard->cursor],0};float bounds[4];
 if(character[0]){if(!keyboard_measure(keyboard,text,character,character[0]==' ',bounds,error))return 0;dimensions[0]=bounds[2];}
 memcpy(cursor->parameters,dimensions,sizeof dimensions);
 int count=keyboard->cursor-keyboard->viewport;
 if(count<0||count>63){*error=EINVAL;return 0;}
 char prefix[64];memcpy(prefix,keyboard->visible_text,(size_t)count);prefix[count]=0;
 if(!keyboard_measure(keyboard,text,prefix,1,bounds,error))return 0;
 keyboard->cursor_position[0]=ssx3_native_original_add_f32(bounds[2],keyboard->text_position[0]);
 memcpy(cursor->position,keyboard->cursor_position,sizeof keyboard->cursor_position);return 1;
}
/* 74560 and 74D10 fit the real byte text into EnterValue, then update the
 * actual arrows and character cursor. */
static int keyboard_update_text(struct ssx3_autoload_keyboard *keyboard,int shrink_end,int *error)
{
 struct ssx3_ui_object *text=ssx3_ui_graph_find(&keyboard->screen->graph,ssx3_ui_name_id("EnterValue"));
 if(!text){*error=EINVAL;return 0;}
 size_t text_length=strlen(keyboard->text);float bounds[4];
 if(!text_length)keyboard->visible_text[0]=0;
 else {
  float limit=keyboard->text_extent[0];
  for(;;){
   int count=keyboard->length-keyboard->viewport;
   if(count<0||keyboard->viewport<0||keyboard->length>63){*error=EINVAL;return 0;}
   memcpy(keyboard->visible_text,keyboard->text+keyboard->viewport,(size_t)count);
   keyboard->visible_text[count]=0;
   if(!keyboard_measure(keyboard,text,keyboard->visible_text,0,bounds,error))return 0;
   float adjusted=limit;
   if((size_t)keyboard->cursor==text_length){
    adjusted=ssx3_native_original_sub_f32(adjusted,keyboard->cursor_extent[0]);
    if(shrink_end&&ssx3_native_original_compare_f32(bounds[2],adjusted)==SSX3_NUM_GREATER)
     adjusted=ssx3_native_original_add_f32(adjusted,keyboard->cursor_extent[0]);
   }
   if(ssx3_native_original_compare_f32(bounds[2],adjusted)!=SSX3_NUM_GREATER)break;
   if(shrink_end)--keyboard->length;else ++keyboard->viewport;
  }
  while(keyboard->length<(int32_t)keyboard->buffer_limit&&ssx3_native_original_sub_compare(keyboard->text_extent[0],keyboard->cursor_extent[0],bounds[2])==SSX3_NUM_GREATER){
   ++keyboard->length;int count=keyboard->length-keyboard->viewport;
   if(count<0||keyboard->viewport<0){*error=EINVAL;return 0;}
   memcpy(keyboard->visible_text,keyboard->text+keyboard->viewport,(size_t)count);
   keyboard->visible_text[count]=0;
   if(!keyboard_measure(keyboard,text,keyboard->visible_text,0,bounds,error))return 0;
  }
 }
 struct ssx3_ui_object *left=ssx3_ui_graph_find(&keyboard->screen->graph,ssx3_ui_name_id("ExtendCursorLeft"));
 struct ssx3_ui_object *right=ssx3_ui_graph_find(&keyboard->screen->graph,ssx3_ui_name_id("ExtendCursorRight"));
 if(!left||!right){*error=EINVAL;return 0;}
 keyboard_set_visible(left,keyboard->viewport!=0);
 keyboard_set_visible(right,text_length&&(size_t)keyboard->length<text_length);
 struct ssx3_autoload_popup_label label={.kind=2,.value.narrow=keyboard->visible_text};
 if(!ui_set_label(keyboard->process,text,&label,error))return 0;
 return keyboard_update_cursor(keyboard,error);
}
/* 75400 activates the actual screen graph and records its cursor geometry. */
static int keyboard_transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{
 struct ssx3_autoload_keyboard *keyboard=(struct ssx3_autoload_keyboard *)base;
 if(!complete||!error)return 0;*error=0;*complete=0;
 if(keyboard->native_error){*error=keyboard->native_error;return 0;}
 if(!requested){*complete=1;return 1;}
 if(!keyboard->screen){*error=EINVAL;return 0;}
 keyboard->screen_initialized=1;keyboard->upper=1;keyboard->shift=0;
 if(!keyboard->text_pending)keyboard->text[0]=0;
 keyboard->cursor=keyboard->viewport=keyboard->length=0;
 if(!keyboard_refresh(keyboard,error))goto failed;
 const char *name=keyboard->screen_mode==0?"regular":keyboard->screen_mode==2?"expanded":"compact";
 if(keyboard->back_common)keyboard_set_visible(keyboard->back_common,keyboard->screen_mode!=0&&keyboard->screen_mode!=2);
 if(keyboard->back_regular)keyboard_set_visible(keyboard->back_regular,keyboard->screen_mode==0);
 if(keyboard->back_expanded)keyboard_set_visible(keyboard->back_expanded,keyboard->screen_mode==2);
 const struct ssx3_ui_action *action=ssx3_ui_action_by_id(&keyboard->screen->actions,ssx3_ui_name_id(name));
 if(action&&ssx3_ui_event_enqueue(&keyboard->screen->events,action->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;goto failed;}
 struct ssx3_ui_object *cursor=ssx3_ui_graph_find(&keyboard->screen->graph,ssx3_ui_name_id("CharacterCursor"));
 struct ssx3_ui_object *text=ssx3_ui_graph_find(&keyboard->screen->graph,ssx3_ui_name_id("EnterValue"));
 if(cursor){if(cursor->node_ops&&cursor->node_ops->extent)cursor->node_ops->extent(cursor,keyboard->cursor_extent);
  else memcpy(keyboard->cursor_extent,cursor->parameters,sizeof keyboard->cursor_extent);
  memcpy(keyboard->cursor_position,cursor->position,sizeof keyboard->cursor_position);}
 if(text){if(text->node_ops&&text->node_ops->extent)text->node_ops->extent(text,keyboard->text_extent);
  else memcpy(keyboard->text_extent,text->parameters,sizeof keyboard->text_extent);
  memcpy(keyboard->text_position,text->position,sizeof keyboard->text_position);
  keyboard->cursor_position[1]=ssx3_native_original_add_f32(keyboard->text_extent[1],keyboard->text_position[1]);}
 struct ssx3_ui_object *bar=ssx3_ui_graph_find(&keyboard->screen->graph,ssx3_ui_name_id("Name bar"));
 if(bar)for(unsigned i=0;i<3;++i)keyboard->text_position[i]=ssx3_native_original_add_f32(keyboard->text_position[i],bar->position[i]);
 static const char *const arrows[]={"ExtendCursorLeft","ExtendCursorRight"};
 for(unsigned i=0;i<2;++i){struct ssx3_ui_object *node=ssx3_ui_graph_find(&keyboard->screen->graph,ssx3_ui_name_id(arrows[i]));
  if(node)keyboard_set_visible(node,0);}
 if(keyboard->text_pending&&!keyboard_assign_text(keyboard,keyboard->text,error))goto failed;
 {struct ssx3_ui_object *node=ssx3_ui_graph_find(&keyboard->screen->graph,ssx3_ui_name_id("StaticValue"));
  if(node){static const uint16_t empty_caption[]={0};
   struct ssx3_autoload_popup_label label={.kind=1,.value.wide=keyboard->caption?keyboard->caption:empty_caption};
   if(!ui_set_label(keyboard->process,node,&label,error))goto failed;}
  free(keyboard->caption);keyboard->caption=NULL;}
 if(!keyboard_update_cursor(keyboard,error))goto failed;
 *complete=1;return 1;
failed:keyboard->native_error=*error?*error:EIO;return 0;
}
static int keyboard_apply_activation(struct ssx3_ui_context *base,int active,int *error)
{
 (void)active;struct ssx3_autoload_keyboard *keyboard=(struct ssx3_autoload_keyboard *)base;
 if(keyboard->cursor==(int32_t)keyboard->buffer_limit)--keyboard->cursor;
 if(!keyboard_update_cursor(keyboard,error))return 0;
 return !base->first_screen||ssx3_ui_screen_set_active(base->first_screen,1,error);
}
static int keyboard_close_screens(struct ssx3_ui_context *base,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_autoload_keyboard *keyboard=(struct ssx3_autoload_keyboard *)base;
 ssx3_ui_context_close_screens(base);keyboard->screen=NULL;keyboard->screen_phase=0;keyboard->screen_initialized=0;
 keyboard->back_common=keyboard->back_expanded=keyboard->back_regular=NULL;return 1;
}
/* The reached keyboard is constructed with category -1 and no +230 parent
 * update. A real gameplay owner requires its own +214 producer before this
 * Source input operation can continue. */
static int keyboard_update_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_autoload_keyboard *keyboard=(struct ssx3_autoload_keyboard *)base;
 struct ssx3_native_game_process_context *process=keyboard->process->process_context;
 if(!process){if(!base->engine->native_error)base->engine->native_error=EINVAL;return 0;}
 if(process->gameplay){if(keyboard->game!=process->gameplay){if(!base->engine->native_error)base->engine->native_error=EINVAL;return 0;}
  if(keyboard->game->state_service.state_block_214)return 1;return ssx3_native_ui_input_fe_update(input,base);}
 if(base->equipment_category>=0){if(!base->engine->native_error)base->engine->native_error=ENOTSUP;return 0;}
 return ssx3_native_ui_input_fe_update(input,base);
}
static void keyboard_draw(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{
 ssx3_fe_ui_context_draw_screens(base,renderer,banks);
 if(base->equipment_category>=0){
  struct ssx3_autoload_keyboard *keyboard=(struct ssx3_autoload_keyboard *)base;
  struct ssx3_native_first_state_process *process=keyboard->process;
  if(!process->process_context||!process->selected_cursor){if(!base->engine->native_error)base->engine->native_error=EINVAL;}
  else if(!process->process_context->gameplay&&*process->selected_cursor!=-1&&!base->engine->native_error)
   base->engine->native_error=ENOTSUP;
 }
}
static int keyboard_parent_event(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{(void)base;(void)child;(void)event;if(!error)return 0;*error=0;return 1;} /* 735E0 */
static const struct ssx3_ui_context_ops keyboard_ops={
 .activate=keyboard_activate,.transition=keyboard_transition,.apply_activation=keyboard_apply_activation,
 .poll_deactivation=popup_poll_deactivation,.deactivate=popup_deactivate,.close_screens=keyboard_close_screens,
 .parent_notify=keyboard_parent_event,.update_input=keyboard_update_input,.handle_command=popup_handle_command,
 .draw=keyboard_draw,.menu_query=popup_menu_query,.menu_notify=keyboard_notice,.pair_query=popup_pair_query,
 .configure_node=keyboard_configure_node,.pre_screen_input=keyboard_input
};
