#include "frontend/menus/rule_select.h"
#include "frontend/menus/rules.h"
#include "frontend/menus/rules_ui.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/delegate.h"
#include "frontend/menus/context_factory.h"
#include "frontend/menus/help.h"
#include "frontend/startup/owner.h"
#include "services/process/game_process_context.h"
#include "services/game/game_services.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/controller_overlay.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/pair.h"
#include "frontend/ui/selector.h"
#include "frontend/ui/text.h"
#include "frontend/ui/input.h"
#include "frontend/ui/preferences.h"
#include "rendering/renderer/internal.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

struct ssx3_fe_rule_select {
 struct ssx3_fe_ui_context context;struct ssx3_fe_rule_select **slot;
 struct ssx3_native_first_state *frontend;struct ssx3_ui_screen *screen;
 struct ssx3_frontend_rules *rules;const uint8_t *rows;unsigned count,phase,return_phase;
 int8_t disabled[14];uint8_t *preference;struct ssx3_ui_context *successor;
};
static const struct ssx3_ui_context_ops ops;
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_rule_select *o=(void *)base;if(!o||!o->frontend||owner!=&o->frontend->context_owner)return 0;int e=0;struct ssx3_fe_rule_select *v=o;return ssx3_fe_rule_select_close(&v,&e);}
int ssx3_fe_rule_select_construct(struct ssx3_fe_rule_select **slot,struct ssx3_native_first_state *f,int *error)
{
 if(!error)return 0;*error=0;
 if(!slot||(*slot&&!(*slot)->context.base.registered)||!f||!f->ui_engine||!f->process||!f->process->process_context||!f->process->selected_cursor){*error=EINVAL;return 0;}
 struct ssx3_fe_rule_select *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&o->context,f->ui_engine);o->slot=slot;o->frontend=f;
 o->rules=&f->process->frontend_rules;o->context.base.identity=20;
 o->context.base.equipment_category=0;o->context.base.ops=&ops;o->context.base.allocation_owner=&f->context_owner;
 o->context.base.destroy_allocation=destroy;*f->process->selected_cursor=-1;*slot=o;
 if(!ssx3_ui_preferences_bind(&f->process->menu_preferences,20,&o->preference)){*error=EINVAL;return 0;}
 return ssx3_fe_ui_delegate_player_controller(f->fe_delegate,0,&o->context.base.controller_mask,error);
}
struct ssx3_ui_context *ssx3_fe_rule_select_context(struct ssx3_fe_rule_select *o){return o?&o->context.base:NULL;}
int ssx3_fe_rule_select_close(struct ssx3_fe_rule_select **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}struct ssx3_fe_rule_select *o=*slot;if(!o)return 1;
 if(o->context.base.registered){*error=EBUSY;return 0;}
 if(o->return_phase<2&&o->successor){
  if(o->successor->registered||!ssx3_ui_context_retire(o->successor)){*error=EBUSY;return 0;}
  o->successor=NULL;
 }
 ssx3_ui_context_close(&o->context.base);
 if(o->slot&&*o->slot==o)*o->slot=NULL;free(o);*slot=NULL;return 1;
}
static struct ssx3_ui_object *find(struct ssx3_fe_rule_select *o,const char *name)
{return o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id(name)):NULL;}
static int animation(struct ssx3_fe_rule_select *o,const char *name,int *error)
{const struct ssx3_ui_action *a=ssx3_ui_action_by_id(&o->screen->actions,ssx3_ui_name_id(name));
 if(a&&ssx3_ui_event_enqueue(&o->screen->events,a->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}return 1;}
static int help_text(struct ssx3_fe_rule_select *o,unsigned rule,int *error)
{struct ssx3_ui_object *v=find(o,"rule help");const char *name=ssx3_frontend_rule_help(rule);if(!v)return 1;
 if(!name||!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}((struct ssx3_ui_text *)v)->text_key=ssx3_ui_name_id(name);v->flags&=~UINT32_C(4);return 1;}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_rule_select *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;
 if(!o->phase){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,ssx3_ui_name_id("11my_rules"),p->ui_object_initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EIO;return 0;}o->phase=1;}
 if(o->phase==1){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}o->phase=2;}
 if(o->phase==2){int8_t event;if(!ssx3_game_services_mode_current_event(p->services,&event,error))return 0;
  o->rows=ssx3_frontend_rules_rows((uint8_t)event,&o->count);
  if(!o->rows||!o->count){*error=ENOTSUP;return 0;}memset(o->disabled,0,sizeof o->disabled);ssx3_frontend_rules_clear(o->rules);
  if(!ssx3_frontend_rules_populate(o->screen,o->rules,o->rows,o->count,0,o->disabled,error))return 0;o->phase=3;}
 if(o->phase==3){struct ssx3_ui_object *v=find(o,"Menu");if(!v||!v->definition||v->definition->node_kind!=3){*error=EINVAL;return 0;}
  struct ssx3_ui_menu *menu=(void *)v;unsigned children=0;
  for(struct ssx3_ui_object *child=menu->group.first;child;child=child->next)children++;
  if(children>255){*error=EOVERFLOW;return 0;}v->flags|=0x80u;menu->menu_flags|=4u;
  menu->selected_index=0;menu->selection_limit=(uint8_t)o->count;menu->item_count=(uint8_t)children;menu->window_start=0;
  if(!ssx3_ui_menu_select_index(menu,0,error)||!help_text(o,o->rows[0],error)||
     !ssx3_frontend_rules_finish_activation(o->screen,o->count,error))return 0;o->phase=4;}
 return 1;
}
static int transition(struct ssx3_ui_context *b,int request,int *complete,int *error)
{(void)b;(void)request;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static int apply(struct ssx3_ui_context *b,int active,int *error)
{(void)active;return !b->first_screen||ssx3_ui_screen_set_active(b->first_screen,1,error);}
static int poll(struct ssx3_ui_context *b,int *complete,int *error)
{(void)b;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static void deactivate(struct ssx3_ui_context *b,int x)
{(void)x;struct ssx3_fe_rule_select *o=(void *)b;if(!o->screen)return;struct ssx3_ui_object *v=find(o,"Menu");
 if(v&&v->definition&&v->definition->node_kind==3)*o->preference=((struct ssx3_ui_menu *)v)->selected_index;
 else if(v&&!b->engine->native_error)b->engine->native_error=EINVAL;}
static int close_screens(struct ssx3_ui_context *b,int *error)
{if(!error)return 0;*error=0;struct ssx3_fe_rule_select *o=(void *)b;ssx3_ui_context_close_screens(b);o->screen=NULL;o->phase=0;return 1;}
static int parent(struct ssx3_ui_context *b,struct ssx3_ui_context *child,uint32_t event,int *error)
{(void)b;(void)child;(void)event;if(!error)return 0;*error=0;return 1;}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *screen,uint32_t value)
{(void)b;(void)screen;(void)value;return 0;}
static int query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{
 (void)object;if(!answer||!error)return 0;*error=0;struct ssx3_fe_rule_select *o=(void *)base;
 if(code==4){if(!ssx3_frontend_rules_populate(o->screen,o->rules,o->rows,o->count,index,o->disabled,error))return 0;*answer=0x101;return 1;}
 if(code==9){*answer=0x100;return 1;}if(code!=1){*answer=0x101;return 1;}
 if(index>=o->count){*error=EINVAL;return 0;}unsigned rule=o->rows[index];int enabled=rule==0||o->disabled[rule-1]<=0;*answer=(uint32_t)enabled;
 if(enabled&&!help_text(o,rule,error))return 0;
 if(!rule||enabled){struct ssx3_ui_object *left=find(o,"arrw_left"),*right=find(o,"arrw_right");
  if(left)ssx3_ui_object_set_visible(left,rule!=0);if(right)ssx3_ui_object_set_visible(right,rule!=0);
  if(!animation(o,rule?"greyedout":"normal",error))return 0;}
 return 1;
}
static int pair_query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t *answer,int *error)
{(void)b;(void)code;if(!answer||!error)return 0;*error=0;if(!v){*error=EINVAL;return 0;}*answer=0x100u+(v->identifier==ssx3_ui_name_id("0"));return 1;}
static int selector_query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t *answer,int *error)
{(void)b;(void)v;(void)code;if(!answer||!error)return 0;*error=0;*answer=0x101;return 1;}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *v,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;if(!v)return 1;struct ssx3_fe_rule_select *o=(void *)base;
 if(code==9){if(!v->definition||v->definition->node_kind!=2||v->command>14){*error=EINVAL;return 0;}
  struct ssx3_ui_selector *s=(void *)v;if(s->selected>=s->count){*error=EINVAL;return 0;}
  uint32_t value=s->entries[s->selected].value;ssx3_frontend_rules_set(o->rules,(int32_t)v->command,value);
  ssx3_frontend_rules_dependencies(o->rules,o->disabled,v->command,value);
  return ssx3_frontend_rules_recolor(o->screen,o->count,o->disabled,error);}
 if(code==7){if(!ssx3_fe_help_construct(&o->frontend->help_context,o->frontend,1,error))return 0;
  struct ssx3_ui_context *h=ssx3_fe_help_context(o->frontend->help_context);h->state_flags=(uint16_t)((h->state_flags&0xc1ffu)|0x100u);
  enum ssx3_ui_engine_status st=ssx3_ui_engine_register_ordinary(base->engine,h,0,0);if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EINVAL;return 0;}return 1;}
 if(code==5||code==6){if(code==5){if(!v->definition||v->definition->node_kind!=5){*error=EINVAL;return 0;}
   struct ssx3_ui_pair *pair=(void *)v;struct ssx3_ui_object *selector=pair->second;
   if(!selector||!selector->definition||selector->definition->node_kind!=2){*error=EINVAL;return 0;}
   if(selector->command!=0)return 1;}
  if(!o->return_phase){int ok=code==5?ssx3_fe_delegate_create_next(o->frontend,base,v->command,&o->successor,error):
    ssx3_fe_delegate_create_back(o->frontend,base,v->command,&o->successor,error);if(!ok)return 0;o->return_phase=1;}
  if(o->return_phase==1&&o->successor){enum ssx3_ui_engine_status st=ssx3_ui_engine_register_primary(base->engine,o->successor);
   if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EINVAL;return 0;}}
  if(code==6)ssx3_frontend_rules_clear(o->rules);o->return_phase=2;return 1;}
 return 1;
}
static int update_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_fe_rule_select *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;
 int error=0;int32_t controller=-1;*p->selected_cursor=-1;
 if(!ssx3_game_services_active_controller(p->services,0,&controller,&error))goto failed;
 if(controller!=-1){if(controller<0||controller>=4||!p->actions||!p->actions->controller_slots[controller]||!p->actions->controller_slots[controller]->device){error=ENODEV;goto failed;}
  if(!ssx3_native_controller_has_handle(p->actions->controller_slots[controller]->device))*p->selected_cursor=controller;}
 if(!ssx3_native_ui_input_fe_update(input,base)){error=base->engine->native_error?base->engine->native_error:EIO;goto failed;}return 1;
failed:if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 struct ssx3_fe_rule_select *o=(void *)base;ssx3_fe_ui_context_draw_screens(base,r,banks);int32_t controller=*o->frontend->process->selected_cursor;
 if(controller!=-1){int error=0;if(controller<0||controller>=32||!ssx3_native_ui_controller_overlay_draw(o->frontend,r,banks,1u<<(unsigned)controller,&error))
  if(!r->native_error){if(error)r->native_error=error;else ssx3_renderer_native_fail(r);}}
}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,
 .deactivate=deactivate,.close_screens=close_screens,.parent_notify=parent,.update_input=update_input,.draw=draw,.handle_command=command,
 .menu_query=query,.menu_notify=notice,.pair_query=pair_query,.selector_query=selector_query};
