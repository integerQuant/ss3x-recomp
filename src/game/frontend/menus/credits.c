#include "frontend/menus/credits.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/menus/context_factory.h"
#include "frontend/startup/owner.h"
#include "frontend/ui/preferences.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/text_list.h"
#include "frontend/ui/input.h"
#include "frontend/ui/fonts.h"
#include "services/game/game_services.h"
#include "services/process/game_process_context.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include "rendering/fonts/font_measure.h"
#include "rendering/renderer/renderer.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct ssx3_fe_credits {
 struct ssx3_fe_ui_context context;
 struct ssx3_fe_credits **slot;
 struct ssx3_native_first_state *frontend;
 struct ssx3_ui_screen *screen;
 struct ssx3_ui_object *bitmap;
 struct ssx3_ui_text_list *text;
 struct ssx3_ui_context *return_context;
 uint8_t *preference;
 int32_t position,speed;
 int activate_error;
 unsigned activate_phase,return_phase;
};
static const struct ssx3_ui_context_ops ops;
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_credits *c=(void *)base;if(!c||owner!=&c->frontend->context_owner)return 0;int e=0;return ssx3_fe_credits_close(&c,&e);}
int ssx3_fe_credits_construct(struct ssx3_fe_credits **slot,struct ssx3_native_first_state *frontend,int *error)
{
 if(!error)return 0;*error=0;
 if(!slot||(*slot&&!(*slot)->context.base.registered)||!frontend||!frontend->process||!frontend->process->selected_cursor||!frontend->ui_engine){*error=EINVAL;return 0;}
 struct ssx3_fe_credits *c=calloc(1,sizeof *c);if(!c){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&c->context,frontend->ui_engine);c->frontend=frontend;c->slot=slot;
 c->context.base.identity=36;c->context.base.ops=&ops;c->context.base.allocation_owner=&frontend->context_owner;c->context.base.destroy_allocation=destroy;
 c->position=-100;c->speed=1;
 if(!ssx3_ui_preferences_bind(&frontend->process->menu_preferences,36,&c->preference)){free(c);*error=EINVAL;return 0;}
 *frontend->process->selected_cursor=-1;*slot=c;return 1;
}
struct ssx3_ui_context *ssx3_fe_credits_ui(struct ssx3_fe_credits *c){return c?&c->context.base:NULL;}
int ssx3_fe_credits_close(struct ssx3_fe_credits **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}struct ssx3_fe_credits *c=*slot;if(!c)return 1;
 if(c->context.base.registered){*error=EBUSY;return 0;}ssx3_ui_context_close(&c->context.base);
 if(c->slot&&*c->slot==c)*c->slot=NULL;free(c);*slot=NULL;return 1;
}
static struct ssx3_ui_object *find(struct ssx3_fe_credits *c,const char *name)
{return c->screen?ssx3_ui_graph_find(&c->screen->graph,ssx3_ui_name_id(name)):NULL;}
static struct ssx3_ui_menu *menu(struct ssx3_fe_credits *c)
{struct ssx3_ui_object *o=find(c,"Menu");return o&&o->definition&&o->definition->node_kind==3?(void *)o:NULL;}
/* Exact 8BE90 locale ordering, including the authored gaps and suffixes. */
static int append_credits(struct ssx3_fe_credits *c,int *error)
{
 static const struct {unsigned first,end;} ranges[]={{0,7},{7,47},{49,75},{75,81},{90,146},{154,168}};
 static const char *const inserts[][3]={{"kT_CREDITS006a","kT_CREDITS006b",NULL},{NULL},{"kT_CREDITS074a",NULL},{"kT_CREDITS087","kT_CREDITS088",NULL},{"kT_CREDITS147","kT_CREDITS148",NULL},{NULL}};
 char key[32];
 for(unsigned i=0;i<sizeof ranges/sizeof ranges[0];i++){
  for(unsigned number=ranges[i].first;number<ranges[i].end;number++){
   snprintf(key,sizeof key,"kT_CREDITS%03u",number);
   if(!ssx3_ui_text_list_append_locale(c->text,ssx3_ui_name_id(key),error))return 0;
  }
  for(unsigned j=0;inserts[i][j];j++)if(!ssx3_ui_text_list_append_locale(c->text,ssx3_ui_name_id(inserts[i][j]),error))return 0;
  if(i==4)for(unsigned number=152;number<=153;number++){
   snprintf(key,sizeof key,"kT_CREDITS%03u",number);
   if(!ssx3_ui_text_list_append_locale(c->text,ssx3_ui_name_id(key),error))return 0;
  }
 }
 return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_credits *c=(void *)base;
 if(c->activate_error){*error=c->activate_error;return 0;}
 if(!c->activate_phase){
  enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&c->screen,base,ssx3_ui_name_id("26credits"),c->frontend->process->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;return 0;}c->activate_phase=1;
 }
 if(c->activate_phase==1){
  if(ssx3_ui_event_enqueue(&c->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
  struct ssx3_ui_object *m=find(c,"Menu0000");if(m){if(!m->definition||m->definition->node_kind!=3){*error=EINVAL;return 0;}((struct ssx3_ui_menu *)m)->menu_flags|=8u;}
  /* The original overwrites the first bitmap pointer with the second. */
  c->bitmap=find(c,"Bitmap0000");if(c->bitmap)ssx3_ui_object_set_visible(c->bitmap,0);
  c->bitmap=find(c,"Bitmap0001");if(c->bitmap)ssx3_ui_object_set_visible(c->bitmap,0);
  c->activate_phase=2;
 }

 return 1;
}
static int transition(struct ssx3_ui_context *b,int request,int *complete,int *error)
{(void)b;(void)request;*complete=0;*error=0;return 1;}
static int poll(struct ssx3_ui_context *b,int *complete,int *error)
{(void)b;*complete=0;*error=0;return 1;}
/* Source +14 (8BE90) follows the opening actions. +C (8BDE0) only
 * constructs the screen and its initial event/bitmap owners. */
static int apply(struct ssx3_ui_context *base,int active,int *error)
{
 (void)active;struct ssx3_fe_credits *c=(void *)base;
 if(c->activate_error){*error=c->activate_error;return 0;}
 if(c->activate_phase==2){
  struct ssx3_ui_object *text=find(c,"TextScroll");
  if(text){if(!text->definition||text->definition->node_kind!=16){*error=EINVAL;return 0;}c->text=(void *)text;
   float extent[3];memcpy(extent,text->parameters,sizeof extent);extent[0]=600.0f;
   ssx3_ui_node_set_extent(text,extent);ssx3_ui_object_set_visible(text,0);
   if(!append_credits(c,error)){c->activate_error=*error?*error:EIO;return 0;}
  }
  c->activate_phase=3;
 }
 struct ssx3_ui_menu *m=menu(c);if(m&&!ssx3_ui_menu_select_index(m,*c->preference,error))return 0;
 return !c->screen||ssx3_ui_screen_set_active(c->screen,1,error);
}

static void deactivate(struct ssx3_ui_context *base,int arg)
{(void)arg;struct ssx3_fe_credits *c=(void *)base;struct ssx3_ui_menu *m=menu(c);if(m)*c->preference=m->selected_index;}
static int close_screens(struct ssx3_ui_context *base,int *error)
{*error=0;ssx3_ui_context_close_screens(base);struct ssx3_fe_credits *c=(void *)base;c->screen=NULL;c->bitmap=NULL;c->text=NULL;c->activate_phase=0;return 1;}
static int parent(struct ssx3_ui_context *b,struct ssx3_ui_context *child,uint32_t event,int *error)
{(void)b;(void)child;(void)event;*error=0;return 1;}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *screen,uint32_t v)
{(void)b;(void)screen;(void)v;return 0;}
static int query(struct ssx3_ui_context *b,struct ssx3_ui_object *o,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)b;(void)o;(void)index;*error=0;*answer=code==6||code==8||code==9?0x100:0x101;return 1;}
static int pair_query(struct ssx3_ui_context *b,struct ssx3_ui_object *o,uint32_t code,uint32_t *answer,int *error)
{(void)b;(void)o;(void)code;*error=0;*answer=0x101;return 1;}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *o,uint32_t code,int *error)
{
 *error=0;if(!o||code!=6)return 1;struct ssx3_fe_credits *c=(void *)base;
 if(!c->return_phase){if(!ssx3_fe_delegate_create_back(c->frontend,base,o->command,&c->return_context,error))return 0;c->return_phase=1;}
 if(c->return_phase==1&&c->return_context){enum ssx3_ui_engine_status status=ssx3_ui_engine_register_primary(base->engine,c->return_context);
  if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EINVAL;return 0;}c->return_phase=2;}
 return 1;
}
void ssx3_fe_credits_adjust_speed(struct ssx3_fe_credits *c,int direction)
{if(direction<0){if(c->speed>-8)--c->speed;}else if(direction>0&&c->speed<8)++c->speed;}
static int pre_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base,int *consumed,int *error)
{
 int slower=0,faster=0;*consumed=0;
 /* UI-input vtable2838C8+40/+44:75A90(72),75AA0(73). */
 if(!ssx3_native_ui_input_action(input,0x72,&slower)||(!slower&&!ssx3_native_ui_input_action(input,0x73,&faster))){*error=EIO;return 0;}
 if(slower||faster){ssx3_fe_credits_adjust_speed((void *)base,slower?-1:1);*consumed=1;}return 1;
}
static int update(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_fe_credits *c=(void *)base;struct ssx3_native_first_state_process *p=c->frontend->process;
 uint32_t bits=(uint32_t)c->position+(uint32_t)c->speed;memcpy(&c->position,&bits,sizeof bits);
 *p->selected_cursor=-1;int error=0;
 /* 8C5E0 with the inherited negative player: inspect both active selections
  * only in the original two-player session, in first-then-second order. */
 if(!ssx3_game_services_ensure(p->services,&error))goto failed;
 if(p->process_context->game_mode.selection.session==2)for(unsigned player=0;player<2;player++){
  int32_t controller=-1;if(!ssx3_game_services_active_controller(p->services,player,&controller,&error))goto failed;
  if(controller!=-1){if(controller<0||controller>=4||!p->actions||!p->actions->controller_slots[controller]||!p->actions->controller_slots[controller]->device){error=ENODEV;goto failed;}
   if(!ssx3_native_controller_has_handle(p->actions->controller_slots[controller]->device)){*p->selected_cursor=controller;break;}}
 }
 return ssx3_native_ui_input_fe_update(input,base);
failed:if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
static int signed_byte(uint32_t bits){unsigned value=bits&255u;return value<128?(int)value:(int)value-256;}
static int32_t signed_word(uint32_t bits){int32_t value;memcpy(&value,&bits,sizeof value);return value;}
/* 8C130 draws the actual rows before the normal screen graph. It does not
 * animate or interpolate them at the presentation refresh rate. */
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{
 struct ssx3_fe_credits *c=(void *)base;
 if(c->text){struct ssx3_native_font_resource *font=ssx3_ui_text_list_font(c->text);
  if(font){struct ssx3_ui_object *object=&c->text->children.object;struct ssx3_native_font_instance *style=&font->style;
   double height=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(font->data.line_height),object->scale[1]);
   height=ssx3_native_pc24_mul_extended(height,style->base_scale_y);
   int spacing=signed_byte(ssx3_native_pc24_integer_low_word(height)+3u);
   if(!spacing||(c->position==INT32_MIN&&spacing==-1))goto invalid;
   int visible=signed_byte(ssx3_native_original_divide_integer(object->parameters[1],ssx3_native_original_i32_f32(spacing)));
   int start=c->position/spacing;int remainder=c->position%spacing;if(remainder<0)remainder=-remainder;
   float y=object->position[1];int bitmap_visible=0;
   renderer->current_draw_state->sort_mode=(renderer->current_draw_state->sort_mode&0x03ffffffu)|0x58000000u;
   for(int i=0;i<visible;i++){
    const uint16_t *row=ssx3_ui_text_list_row(c->text,signed_word((uint32_t)start+(uint32_t)i));
    if(row){while(*row==' ')++row;
     float py=c->position>0?ssx3_native_original_sub_f32(y,ssx3_native_original_i32_f32(remainder)):ssx3_native_original_add_f32(y,ssx3_native_original_i32_f32(remainder));
     if(*row=='~'&&c->bitmap){float extent[3];if(c->bitmap->node_ops->extent)c->bitmap->node_ops->extent(c->bitmap,extent);else memcpy(extent,c->bitmap->parameters,sizeof extent);
      c->bitmap->position[0]=ssx3_native_pc24_div_store(ssx3_native_pc24_sub_extended(640.0f,extent[0]),2.0f);c->bitmap->position[1]=py;c->bitmap->position[2]=object->position[2];ssx3_ui_object_set_visible(c->bitmap,1);bitmap_visible=1;
     }else{float sx=object->scale[0],sy=object->scale[1];
      if(*row=='^'){++row;for(unsigned k=0;k<4;k++)style->color[k]=1.0f;}
      else{memcpy(style->color,object->color,sizeof style->color);sx=ssx3_native_original_sub_f32(sx,0.1f);sy=ssx3_native_original_sub_f32(sy,0.1f);}
      float bounds[4];ssx3_native_font_measure16(style,sx,sy,row,bounds,0);
      float px=ssx3_native_pc24_div_store(ssx3_native_pc24_sub_extended(640.0f,bounds[2]),2.0f);
      style->scale_x=ssx3_native_original_mul_f32(sx,style->base_scale_x);style->scale_y=ssx3_native_original_mul_f32(sy,style->base_scale_y);
      ssx3_native_font_draw16(renderer,banks,style,px,py,row);style->scale_x=style->base_scale_x;style->scale_y=style->base_scale_y;
      if(ssx3_renderer_has_error(renderer))return;
     }
    }
    y=ssx3_native_original_add_f32(y,ssx3_native_original_i32_f32(spacing));
   }
   if(!bitmap_visible&&c->bitmap)ssx3_ui_object_set_visible(c->bitmap,0);
   uint32_t span=(uint32_t)visible*(uint32_t)spacing;
   int32_t bottom=signed_word((uint32_t)c->text->row_count*(uint32_t)spacing+span),top=signed_word(0u-span);
   if(c->position<top&&c->speed<0)c->position=bottom;
   if(c->position>bottom&&c->speed>0)c->position=top;
  }
 }
 ssx3_fe_ui_context_draw_screens(base,renderer,banks);return;
invalid:if(!base->engine->native_error)base->engine->native_error=EDOM;ssx3_renderer_native_fail(renderer);
}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,
 .deactivate=deactivate,.close_screens=close_screens,.parent_notify=parent,.update_input=update,.handle_command=command,.draw=draw,
 .menu_query=query,.menu_notify=notice,.pair_query=pair_query,.selector_query=pair_query,.pre_screen_input=pre_input};
