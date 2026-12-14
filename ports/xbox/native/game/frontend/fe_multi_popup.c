#include "frontend/fe_multi_popup.h"
#include "frontend/first_state_owner.h"
#include "frontend/ui_context_registration.h"
#include "frontend/ui_input.h"
#include "frontend/ui_screen.h"
#include "frontend/ui_menu.h"
#include <errno.h>
#include <stdlib.h>

static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_multi_popup *p=(struct ssx3_fe_multi_popup *)base;
 if(p->activation_error){*error=p->activation_error;return 0;}
 if(!p->activation_phase){
  base->identity=(int32_t)ssx3_ui_name_id("86multiplayermode");
  enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&p->screen,base,
   (uint32_t)base->identity,p->frontend->process->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK){
   p->activation_error=base->engine->native_error?base->engine->native_error:
    status==SSX3_UI_ENGINE_NOMEM?ENOMEM:ENOTSUP;*error=p->activation_error;return 0;
  }
  p->activation_phase=1;
 }
 if(p->activation_phase==1){
  if(p->screen&&ssx3_ui_event_enqueue(&p->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
  p->activation_phase=2;
 }
 return 1;
}
static int configure(struct ssx3_ui_context *base,struct ssx3_ui_object *object,int *error)
{
 (void)base;
 if(object->identifier==ssx3_ui_name_id("menu0000")){
  if(!object->definition||object->definition->node_kind!=3){*error=EINVAL;return 0;}
  struct ssx3_ui_menu *menu=(struct ssx3_ui_menu *)object;
  object->flags|=1u;menu->menu_flags|=4u;menu->selected_index=0;menu->selection_limit=2;
  unsigned count=0;for(struct ssx3_ui_object *child=menu->group.first;child;child=child->next)++count;
  menu->item_count=(unsigned char)count;menu->window_start=0;object->flags|=0x80u;
 }else if(object->identifier==ssx3_ui_name_id("0"))object->command=0;
 else if(object->identifier==ssx3_ui_name_id("1"))object->command=1;
 return 1;
}
static int transition(struct ssx3_ui_context *base,int request,int *complete,int *error)
{(void)base;(void)request;(void)error;*complete=1;return 1;}
static int apply(struct ssx3_ui_context *base,int active,int *error)
{(void)active;return !base->first_screen||ssx3_ui_screen_set_active(base->first_screen,1,error);}
static int deactivation(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;(void)error;*complete=1;return 1;}
static void deactivate(struct ssx3_ui_context *base,int argument){(void)base;(void)argument;}
static int handle_command(struct ssx3_ui_context *base,struct ssx3_ui_screen *screen,uint32_t command)
{(void)base;(void)screen;(void)command;return 0;}
static int notify_parent(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{(void)base;(void)child;(void)event;*error=0;return 1;}
static int notify(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{
 struct ssx3_fe_multi_popup *p=(struct ssx3_fe_multi_popup *)base;
 if(code!=5u&&code!=6u)return 1;
 if(code==5u){if(!object){*error=EINVAL;return 0;}p->selected=1;p->frontend->process->multiplayer_mode=object->command!=0;}
 else p->selected=0;
 struct ssx3_ui_context *head=base->engine->first_primary_context;
 if(head)head->state_flags=(uint16_t)((head->state_flags&0xc6ffu)|0x680u);
 return 1;
}
static int query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,uint32_t arg,uint32_t *answer,int *error)
{
 (void)base;
 if(code==2u||code==3u){
  if(!object||!object->definition||object->definition->node_kind!=3){*error=EINVAL;return 0;}
  unsigned char index=(unsigned char)arg;
  if(code==2u&&!ssx3_ui_menu_select_index((struct ssx3_ui_menu *)object,(unsigned char)(index-1u),error))return 0;
  if(!ssx3_ui_menu_select_index((struct ssx3_ui_menu *)object,(unsigned char)(index+1u),error))return 0;
 }
 *answer=0x101u;return 1;
}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,
 .poll_deactivation=deactivation,.deactivate=deactivate,.close_screens=ssx3_ui_context_close_screens_callback,
 .parent_notify=notify_parent,.update_input=ssx3_native_ui_input_fe_update,.handle_command=handle_command,.draw=ssx3_fe_ui_context_draw_screens,
 .menu_query=query,.menu_notify=notify,.configure_node=configure};
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{
 if(!owner||!base)return 0;
 struct ssx3_fe_multi_popup *p=(struct ssx3_fe_multi_popup *)base;
 if(owner!=&p->allocation_owner||!p->frontend||base->engine!=p->frontend->ui_engine||
    !p->owner_slot||*p->owner_slot!=p)return 0;
 *p->owner_slot=NULL;
 ssx3_ui_context_close(base);free(p);return 1;
}
int ssx3_fe_multi_popup_open(struct ssx3_fe_multi_popup **slot,struct ssx3_native_first_state *frontend,
 struct ssx3_ui_context *parent,uint8_t controller_mask,int *error)
{
 if(!error)return 0;*error=0;
 if(!slot||*slot||!frontend||!frontend->process||!frontend->ui_engine||!parent||parent->engine!=frontend->ui_engine){*error=EINVAL;return 0;}
 struct ssx3_fe_multi_popup *p=calloc(1,sizeof *p);if(!p){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&p->context,frontend->ui_engine);p->context.base.parent=parent;
 p->context.base.controller_mask=controller_mask;
 p->context.base.ops=&ops;p->context.base.allocation_owner=&p->allocation_owner;p->context.base.destroy_allocation=destroy;
 p->frontend=frontend;p->owner_slot=slot;*slot=p;
 enum ssx3_ui_engine_status status=ssx3_ui_engine_register_modal(frontend->ui_engine,&p->context.base);
 if(status!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}return 1;
}
struct ssx3_ui_context *ssx3_fe_multi_popup_context(struct ssx3_fe_multi_popup *p)
{return p?&p->context.base:NULL;}
int ssx3_fe_multi_popup_selected(const struct ssx3_fe_multi_popup *p){return p?p->selected:0;}
int ssx3_fe_multi_popup_close(struct ssx3_fe_multi_popup **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}
 struct ssx3_fe_multi_popup *p=*slot;if(!p)return 1;
 if(p->context.base.registered){*error=EBUSY;return 0;}
 if(!destroy(&p->allocation_owner,&p->context.base)){*error=EINVAL;return 0;}
 return 1;
}
