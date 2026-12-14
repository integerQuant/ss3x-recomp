#include "frontend/options/hud_options.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/menus/context_factory.h"
#include "frontend/startup/owner.h"
#include "services/game/game_configuration.h"
#include "services/game/game_services.h"
#include "services/process/process_callbacks.h"
#include "services/process/game_process_context.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/input.h"
#include <errno.h>
#include <stdlib.h>

struct hud_reset;
struct ssx3_fe_hud_options {
 struct ssx3_fe_ui_context context;struct ssx3_fe_hud_options **slot;
 struct ssx3_native_first_state *frontend;struct ssx3_ui_screen *screen;
 struct ssx3_ui_context *return_context;struct hud_reset *reset;
 unsigned activate_phase,return_phase;
};
struct hud_reset {struct ssx3_fe_ui_context context;struct ssx3_fe_hud_options *parent;struct ssx3_ui_screen *screen;int accepted;};
static const struct ssx3_ui_context_ops options_ops,reset_ops;
static int close_reset(struct ssx3_fe_hud_options *,int *);
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_hud_options *o=(void *)base;if(!o||!o->frontend||owner!=&o->frontend->context_owner)return 0;int e=0;struct ssx3_fe_hud_options *v=o;return ssx3_fe_hud_options_close(&v,&e);}
int ssx3_fe_hud_options_construct(struct ssx3_fe_hud_options **slot,struct ssx3_native_first_state *f,int *error)
{
 if(!error)return 0;*error=0;if(!slot||(*slot&&!(*slot)->context.base.registered)||!f||!f->ui_engine||!f->process){*error=EINVAL;return 0;}
 struct ssx3_fe_hud_options *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&o->context,f->ui_engine);o->frontend=f;o->slot=slot;o->context.base.identity=30;
 o->context.base.ops=&options_ops;o->context.base.allocation_owner=&f->context_owner;o->context.base.destroy_allocation=destroy;*slot=o;
 f->process->settings_dirty[2]=0;return 1;
}
struct ssx3_ui_context *ssx3_fe_hud_options_ui(struct ssx3_fe_hud_options *o)
{return o?&o->context.base:NULL;}
int ssx3_fe_hud_options_close(struct ssx3_fe_hud_options **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}struct ssx3_fe_hud_options *o=*slot;if(!o)return 1;
 if(o->context.base.registered){*error=EBUSY;return 0;}if(!close_reset(o,error))return 0;
 ssx3_ui_context_close(&o->context.base);if(o->slot&&*o->slot==o)*o->slot=NULL;free(o);*slot=NULL;return 1;
}
/* 906E0 visits the three actual authored nodes, then clears Menu's bit0. */
static int refresh(struct ssx3_fe_hud_options *o,int *error)
{
 struct ssx3_game_configuration *config=NULL;
 if(!ssx3_game_services_configuration(o->frontend->process->services,&config,error))return 0;
 struct ssx3_ui_object *object=o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id("Menu")):NULL;if(!object)return 1;
 if(!object->definition||object->definition->node_kind!=3){*error=EINVAL;return 0;}
 struct ssx3_ui_menu *menu=(void *)object;unsigned selected=config->current.values&3u;
 static const char *const labels[]={"1","2","3"};
 for(unsigned i=0;i<3;i++){
  struct ssx3_ui_object *node=ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id(labels[i]));if(!node)continue;
  node->command=i;ssx3_ui_object_set_visible(node,i==selected);
  if(i==selected&&!ssx3_ui_menu_select_index(menu,(uint8_t)i,error))return 0;
 }
 object->flags&=~UINT32_C(1);return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_hud_options *o=(void *)base;
 if(!o->activate_phase){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,ssx3_ui_name_id("21hud_opt"),o->frontend->process->ui_object_initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;return 0;}o->activate_phase=1;}
 if(o->activate_phase==1){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}o->activate_phase=2;}
 return refresh(o,error);
}
static int transition(struct ssx3_ui_context *b,int request,int *complete,int *error)
{(void)b;(void)request;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static int apply(struct ssx3_ui_context *b,int active,int *error)
{(void)active;return !b->first_screen||ssx3_ui_screen_set_active(b->first_screen,1,error);}
static int poll(struct ssx3_ui_context *b,int *complete,int *error)
{(void)b;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static void deactivate(struct ssx3_ui_context *b,int arg){(void)b;(void)arg;}
static int close_screens(struct ssx3_ui_context *base,int *error)
{if(!error)return 0;*error=0;struct ssx3_fe_hud_options *o=(void *)base;ssx3_ui_context_close_screens(base);o->screen=NULL;o->activate_phase=0;return 1;}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *screen,uint32_t v)
{(void)b;(void)screen;(void)v;return 0;}
static int query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)b;(void)v;(void)index;if(!answer||!error)return 0;*error=0;*answer=code==6?0:code==9?0x100:0x101;return 1;}
static int pair_query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t *answer,int *error)
{(void)b;(void)v;(void)code;if(!answer||!error)return 0;*error=0;*answer=0x101;return 1;}
static int reset_destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct hud_reset *r=(void *)base;if(!r||!r->parent||owner!=&r->parent->frontend->context_owner||base->registered)return 0;
 struct ssx3_fe_hud_options *parent=r->parent;ssx3_ui_context_close(base);if(parent->reset==r)parent->reset=NULL;free(r);return 1;}
static int reset_activate(struct ssx3_ui_context *base,int *error)
{
 struct hud_reset *r=(void *)base;base->identity=(int32_t)ssx3_ui_name_id("111resetopts");
 enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&r->screen,base,ssx3_ui_name_id("111resetopts"),r->parent->frontend->process->ui_object_initial);
 if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;return 0;}
 if(ssx3_ui_event_enqueue(&r->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}return 1;
}
static int reset_query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)b;(void)v;(void)index;if(!answer||!error)return 0;*error=0;*answer=code>=7&&code<=9?0x100:0x101;return 1;}
static int reset_notice(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;if(!object||code!=5)return 1;struct hud_reset *r=(void *)base;
 if(object->identifier==ssx3_ui_name_id("yes"))r->accepted=1;else if(object->identifier==ssx3_ui_name_id("no"))r->accepted=0;else return 1;
 enum ssx3_ui_engine_status st=ssx3_ui_engine_request_close_primary(base->engine,1);if(st!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}return 1;
}
static int reset_close(struct ssx3_ui_context *base,int *error)
{if(!error)return 0;*error=0;ssx3_ui_context_close_screens(base);((struct hud_reset *)base)->screen=NULL;return 1;}
static int reset_parent(struct ssx3_ui_context *b,struct ssx3_ui_context *child,uint32_t event,int *error)
{(void)b;(void)child;(void)event;if(!error)return 0;*error=0;return 1;}
static const struct ssx3_ui_context_ops reset_ops={.activate=reset_activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,
 .close_screens=reset_close,.parent_notify=reset_parent,.update_input=ssx3_native_ui_input_fe_update,.draw=ssx3_fe_ui_context_draw_screens,
 .handle_command=command,.menu_query=reset_query,.menu_notify=reset_notice,.pair_query=pair_query,.selector_query=pair_query};
static int close_reset(struct ssx3_fe_hud_options *o,int *error)
{if(!o->reset)return 1;if(o->reset->context.base.registered){*error=EBUSY;return 0;}if(!reset_destroy(&o->frontend->context_owner,&o->reset->context.base)){*error=EIO;return 0;}return 1;}
static int open_reset(struct ssx3_fe_hud_options *o,int *error)
{
 if(o->reset){*error=EBUSY;return 0;}struct hud_reset *r=calloc(1,sizeof *r);if(!r){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&r->context,o->context.base.engine);r->parent=o;r->context.base.parent=&o->context.base;r->context.base.ops=&reset_ops;
 r->context.base.allocation_owner=&o->frontend->context_owner;r->context.base.destroy_allocation=reset_destroy;o->reset=r;
 enum ssx3_ui_engine_status st=ssx3_ui_engine_register_modal(o->context.base.engine,&r->context.base);if(st!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}return 1;
}
static int parent(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_fe_hud_options *o=(void *)base;
 struct ssx3_game_configuration *config=NULL;if(!ssx3_game_services_configuration(o->frontend->process->services,&config,error))return 0;
 if(event==22&&child&&child->identity==(int32_t)ssx3_ui_name_id("111resetopts")){
  if(!o->reset||child!=&o->reset->context.base){*error=EINVAL;return 0;}
  if(o->reset->accepted){config->current.values&=~UINT32_C(3);ssx3_game_configuration_store(config);
   if(!refresh(o,error))return 0;o->frontend->process->settings_dirty[2]=1;}
 }
 return 1;
}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;if(!object)return 1;struct ssx3_fe_hud_options *o=(void *)base;
 struct ssx3_game_configuration *config=NULL;if(!ssx3_game_services_configuration(o->frontend->process->services,&config,error))return 0;
 if(code==1){ssx3_ui_object_set_visible(object,1);o->frontend->process->settings_dirty[2]=1;
  config->current.values=(config->current.values&~UINT32_C(3))|(object->command&3u);return 1;}
 if(code==2){if(object->identifier==ssx3_ui_name_id("1")||object->identifier==ssx3_ui_name_id("2")||object->identifier==ssx3_ui_name_id("3")){ssx3_ui_object_set_visible(object,0);return 1;}return 1;}
 if(code==7)return open_reset(o,error);
 if(code==6){if(!o->return_phase){ssx3_game_configuration_store(config);o->return_phase=1;}
  if(o->return_phase==1){if(!ssx3_fe_delegate_create_back(o->frontend,base,object->command,&o->return_context,error))return 0;o->return_phase=2;}
  if(o->return_phase==2&&o->return_context){enum ssx3_ui_engine_status st=ssx3_ui_engine_register_primary(base->engine,o->return_context);
   if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EINVAL;return 0;}o->return_phase=3;}return 1;}
 return 1;
}
static const struct ssx3_ui_context_ops options_ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,
 .close_screens=close_screens,.parent_notify=parent,.update_input=ssx3_native_ui_input_fe_update,.draw=ssx3_fe_ui_context_draw_screens,
 .handle_command=command,.menu_query=query,.menu_notify=notice,.pair_query=pair_query,.selector_query=pair_query};
