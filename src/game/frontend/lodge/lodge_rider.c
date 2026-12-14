#include "frontend/lodge/lodge_rider.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/delegate.h"
#include "frontend/menus/context_factory.h"
#include "frontend/riders/cheat_character.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "frontend/riders/character_process.h"
#include "services/saves/autoload_popup.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/text.h"
#include "frontend/ui/input.h"
#include "frontend/ui/preferences.h"
#include "frontend/ui/controller_overlay.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_fe_lodge_rider {
 struct ssx3_fe_ui_context context;struct ssx3_fe_lodge_rider **slot;
 struct ssx3_native_first_state *frontend;struct ssx3_ui_screen *screen;
 struct ssx3_autoload_keyboard *keyboard;struct ssx3_fe_cheat_character *cheat;
 struct ssx3_ui_context *successor;unsigned phase,transfer;int has_cheat;
};
static const struct ssx3_ui_context_ops ops;
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_lodge_rider *o=(void *)base;if(!o||owner!=&o->frontend->context_owner)return 0;int e=0;return ssx3_fe_lodge_rider_close(&o,&e);}
struct ssx3_ui_context *ssx3_fe_lodge_rider_ui(struct ssx3_fe_lodge_rider *o){return o?&o->context.base:NULL;}
int ssx3_fe_lodge_rider_construct(struct ssx3_fe_lodge_rider **slot,struct ssx3_native_first_state *f,int *error)
{
 if(!error)return 0;*error=0;if(!slot||(*slot&&!(*slot)->context.base.registered)||!f||!f->process||!f->ui_engine||!f->fe_delegate||!f->process->selected_cursor){*error=EINVAL;return 0;}
 struct ssx3_fe_lodge_rider *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&o->context,f->ui_engine);o->slot=slot;o->frontend=f;o->context.base.identity=40;o->context.base.equipment_category=0;
 o->context.base.ops=&ops;o->context.base.allocation_owner=&f->context_owner;o->context.base.destroy_allocation=destroy;*slot=o;*f->process->selected_cursor=-1;
 return ssx3_fe_ui_delegate_player_controller(f->fe_delegate,0,&o->context.base.controller_mask,error);
}
int ssx3_fe_lodge_rider_close(struct ssx3_fe_lodge_rider **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}struct ssx3_fe_lodge_rider *o=*slot;if(!o)return 1;if(o->context.base.registered){*error=EBUSY;return 0;}
 if(o->keyboard&&!ssx3_ui_keyboard_close(&o->keyboard,error))return 0;
 if(o->cheat&&!ssx3_fe_cheat_character_close(&o->cheat,error))return 0;
 if(o->successor&&o->transfer<3){if(!ssx3_ui_context_retire(o->successor)){*error=EBUSY;return 0;}o->successor=NULL;}
 ssx3_ui_context_close(&o->context.base);if(o->slot&&*o->slot==o)*o->slot=NULL;free(o);*slot=NULL;return 1;
}
static int configure(struct ssx3_ui_context *base,struct ssx3_ui_object *v,int *error)
{
 if(!error)return 0;*error=0;if(!v){*error=EINVAL;return 0;}struct ssx3_fe_lodge_rider *o=(void *)base;
 static const char *const names[]={"Option_1","Option_2","Option_3","Option_4","Option_5","Option_6","Option_7"};
 for(unsigned i=0;i<7;i++)if(v->identifier==ssx3_ui_name_id(names[i])){v->command=i+9;return 1;}
 if(v->identifier==ssx3_ui_name_id("rider name")){
  struct ssx3_character_process *c=NULL;int32_t ch;if(!ssx3_game_services_characters(o->frontend->process->services,&c,error)||!ssx3_game_services_current_character(o->frontend->process->services,0,&ch,error))return 0;
  const char *name=ssx3_character_name(c,ch,0);if(!name||!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}
  size_t n=strlen(name);if(n>=512){*error=EOVERFLOW;return 0;}uint16_t wide[512];for(size_t i=0;i<=n;i++)wide[i]=(uint8_t)name[i];((struct ssx3_ui_text *)v)->text_key=0;
  return ssx3_ui_text_set_wide((void *)v,wide,n,&ssx3_native_process_ui_text.separator,error);
 }return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_lodge_rider *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;
 if(!o->phase){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,ssx3_ui_name_id("155rider_details_conquer"),p->ui_object_initial);if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EIO;return 0;}o->phase=1;}
 if(o->phase==1){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}o->phase=2;}
 if(o->phase==2){struct ssx3_character_process *c=NULL;int32_t ch;unsigned count;
  if(!ssx3_game_services_characters(p->services,&c,error)||!ssx3_game_services_current_character(p->services,0,&ch,error))return 0;
  if(ch<0||!ssx3_character_rider_detail_count(c,0,(unsigned)ch,&count)){*error=EINVAL;return 0;}o->has_cheat=count!=0;o->phase=3;}
 return 1;
}
static int transition(struct ssx3_ui_context *b,int request,int *complete,int *error){(void)b;(void)request;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static int poll(struct ssx3_ui_context *b,int *complete,int *error){(void)b;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static int apply(struct ssx3_ui_context *b,int value,int *error)
{(void)value;struct ssx3_fe_lodge_rider *o=(void *)b;struct ssx3_ui_object *menu=o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id("Menu")):NULL;
 if(menu){uint8_t *preference=NULL;if(!menu->definition||menu->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,40,&preference)){*error=EINVAL;return 0;}if(!ssx3_ui_menu_select_index((void *)menu,*preference,error))return 0;}
 return !b->first_screen||ssx3_ui_screen_set_active(b->first_screen,1,error);}
static void deactivate(struct ssx3_ui_context *b,int value)
{(void)value;struct ssx3_fe_lodge_rider *o=(void *)b;struct ssx3_ui_object *menu=o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id("Menu")):NULL;
 if(menu){uint8_t *preference=NULL;if(!menu->definition||menu->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,40,&preference)){if(!b->engine->native_error)b->engine->native_error=EINVAL;return;}*preference=((struct ssx3_ui_menu *)menu)->selected_index;}}
static int close_screens(struct ssx3_ui_context *b,int *error){if(!error)return 0;*error=0;struct ssx3_fe_lodge_rider *o=(void *)b;ssx3_ui_context_close_screens(b);o->screen=NULL;o->phase=0;return 1;}
static int parent(struct ssx3_ui_context *b,struct ssx3_ui_context *child,uint32_t code,int *error)
{if(!error)return 0;*error=0;struct ssx3_fe_lodge_rider *o=(void *)b;if(!ssx3_game_services_ensure(o->frontend->process->services,error))return 0;if(code!=22)return 1;if(!child){*error=EINVAL;return 0;}
 if(o->keyboard&&child==ssx3_ui_keyboard_context(o->keyboard)&&ssx3_ui_keyboard_confirmed(o->keyboard)){const char *name=ssx3_ui_keyboard_text(o->keyboard);if(!name){*error=EINVAL;return 0;}if(*name)return ssx3_game_services_rider_name(o->frontend->process->services,0,name,error);}
 if(child->identity==(int32_t)ssx3_ui_name_id("131cheat_char")){int accepted=0;int32_t variant=0;if(!o->cheat||child!=ssx3_fe_cheat_character_context(o->cheat)||!ssx3_fe_cheat_character_result(o->cheat,&accepted,&variant)){*error=EINVAL;return 0;}if(accepted)return ssx3_game_services_character_variant_commit(o->frontend->process->services,0,variant,error);}return 1;}
static int notice(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;if(!v||!(code==5||code==6))return 1;struct ssx3_fe_lodge_rider *o=(void *)b;
 if(code==5&&v->command==14){const char *name=NULL;
  if(!ssx3_ui_keyboard_construct(&o->keyboard,o->frontend,b,error)||!ssx3_ui_keyboard_configure_rider_name(o->keyboard,error)||!ssx3_ui_keyboard_register(o->keyboard,error))return 0;
  if(!ssx3_game_services_profile_name(o->frontend->process->services,o->frontend->process->locale,0,&name,error)||!ssx3_ui_keyboard_set_text(o->keyboard,name,error))return 0;return 1;}
 if(code==5&&v->command==11){struct ssx3_character_process *c=NULL;int32_t ch;unsigned count;
  if(!ssx3_game_services_characters(o->frontend->process->services,&c,error)||!ssx3_game_services_current_character(o->frontend->process->services,0,&ch,error))return 0;
  if(ch<0||!ssx3_character_rider_detail_count(c,0,(unsigned)ch,&count)){*error=EINVAL;return 0;}if(!count)return 1;
  if(!ssx3_fe_cheat_character_construct(&o->cheat,o->frontend,b,0,ch,error))return 0;
  enum ssx3_ui_engine_status status=ssx3_ui_engine_register_modal(b->engine,ssx3_fe_cheat_character_context(o->cheat));
  if(status!=SSX3_UI_ENGINE_OK){*error=b->engine->native_error?b->engine->native_error:EINVAL;return 0;}return 1;}
 if(!o->transfer){if(code==5){const struct ssx3_ui_action *a=ssx3_ui_action_by_id(&o->screen->actions,ssx3_ui_name_id("TransitionOut"));
   if(a&&a->number!=UINT16_MAX&&ssx3_ui_event_enqueue(&o->screen->events,a->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}}o->transfer=1;}
 if(o->transfer==1){int ok=code==5?ssx3_fe_delegate_create_next(o->frontend,b,v->command,&o->successor,error):ssx3_fe_delegate_create_back(o->frontend,b,0,&o->successor,error);
  if(!ok)return 0;if(!o->successor){o->transfer=0;return 1;}o->transfer=2;}
 if(o->transfer==2){enum ssx3_ui_engine_status status=ssx3_ui_engine_register_primary(b->engine,o->successor);
  if(status!=SSX3_UI_ENGINE_OK){*error=b->engine->native_error?b->engine->native_error:EINVAL;return 0;}o->transfer=3;}
 return 1;
}
static int query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)b;(void)v;(void)index;if(!answer||!error)return 0;*error=0;*answer=code==8||code==9?0x100u:0x101u;return 1;}
static int input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{struct ssx3_fe_lodge_rider *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;int error=0;int32_t controller=-1;*p->selected_cursor=-1;
 if(!ssx3_game_services_active_controller(p->services,0,&controller,&error))goto fail;
 if(controller!=-1){if(controller<0||controller>=4||!p->actions||!p->actions->controller_slots[controller]||!p->actions->controller_slots[controller]->device){error=ENODEV;goto fail;}
  if(!ssx3_native_controller_has_handle(p->actions->controller_slots[controller]->device))*p->selected_cursor=controller;}
 if(!ssx3_native_ui_input_fe_update(input,base)){error=base->engine->native_error?base->engine->native_error:EIO;goto fail;}return 1;
fail:if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;}
static void draw(struct ssx3_ui_context *b,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{struct ssx3_fe_lodge_rider *o=(void *)b;
 if(!o->has_cheat&&o->screen){struct ssx3_ui_object *v=ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id("Option_3"));
  if(v){v->flags|=UINT32_C(0x20);if(ssx3_native_original_compare_f32(v->color[0],0.5f)==SSX3_NUM_GREATER)v->color[0]=0.5f;}}
 ssx3_fe_ui_context_draw_screens(b,renderer,banks);int32_t c=*o->frontend->process->selected_cursor;
 if(c!=-1){int e=0;if(c<0||c>=32||!ssx3_native_ui_controller_overlay_draw(o->frontend,renderer,banks,1u<<(unsigned)c,&e))if(!renderer->native_error)renderer->native_error=e?e:EIO;}}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *s,uint32_t value){(void)b;(void)s;(void)value;return 0;}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,.parent_notify=parent,.update_input=input,.draw=draw,.handle_command=command,.configure_node=configure,.menu_query=query,.menu_notify=notice};
