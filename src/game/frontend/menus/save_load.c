#include "frontend/menus/save_load.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/startup/owner.h"
#include "frontend/menus/context_factory.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/input.h"
#include "frontend/ui/menu.h"
#include "services/saves/autoload_popup.h"
#include "services/game/game_services.h"
#include "frontend/ui/locale.h"
#include <errno.h>
#include <stdlib.h>

struct ssx3_fe_save_load {
 struct ssx3_fe_ui_context context;
 struct ssx3_native_first_state *frontend;
 struct ssx3_fe_save_load **slot;
 struct ssx3_ui_screen *screen;
 struct ssx3_autoload_popup *confirm;
 struct ssx3_ui_context *next;
 unsigned activate_phase;
 uint8_t confirmation_player,accepted;
};
static const struct ssx3_ui_context_ops save_load_ops;
static int close_confirmation(struct ssx3_fe_save_load *,int *);
static int open_confirmation(struct ssx3_fe_save_load *,int *);
static int parent(struct ssx3_ui_context *,struct ssx3_ui_context *,uint32_t,int *);
static int registration(struct ssx3_ui_engine *e,struct ssx3_ui_context *next,int *error)
{
 if(!next)return 1;
 enum ssx3_ui_engine_status st=ssx3_ui_engine_register_primary(e,next);
 if(st==SSX3_UI_ENGINE_OK)return 1;
 *error=e->native_error?e->native_error:st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;
}
int ssx3_fe_save_load_close(struct ssx3_fe_save_load **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}
 struct ssx3_fe_save_load *o=*slot;if(!o)return 1;
 if(o->context.base.registered){*error=EBUSY;return 0;}
 if(!close_confirmation(o,error))return 0;
 ssx3_ui_context_close(&o->context.base);
 if(o->slot&&*o->slot==o)*o->slot=NULL;free(o);*slot=NULL;return 1;
}
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{
 struct ssx3_fe_save_load *o=(void *)base;
 if(!o||owner!=&o->frontend->context_owner)return 0;
 struct ssx3_fe_save_load *local=o;int error=0;
 return ssx3_fe_save_load_close(&local,&error);
}
int ssx3_fe_save_load_construct(struct ssx3_fe_save_load **slot,
 struct ssx3_native_first_state *frontend,int *error)
{
 if(!error)return 0;*error=0;
 if(!slot||(*slot&&!(*slot)->context.base.registered)||!frontend||!frontend->process||
    !frontend->process->selected_cursor||!frontend->process->startup_flag||!frontend->ui_engine){*error=EINVAL;return 0;}
 struct ssx3_fe_save_load *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&o->context,frontend->ui_engine);
 o->frontend=frontend;o->slot=slot;o->context.base.identity=32;
 o->context.base.ops=&save_load_ops;o->context.base.allocation_owner=&frontend->context_owner;
 o->context.base.destroy_allocation=destroy;
 *frontend->process->selected_cursor=-1;*slot=o;return 1;
}
struct ssx3_ui_context *ssx3_fe_save_load_ui(struct ssx3_fe_save_load *o)
{return o?&o->context.base:NULL;}
/*90B90: source literal names3/2 are distinct from the numbered labels. */
static int configure(struct ssx3_ui_context *base,struct ssx3_ui_object *v,int *error)
{
 (void)base;if(!error)return 0;*error=0;if(!v){*error=EINVAL;return 0;}
 static const char *const names[]={"1saveoptions","2loadoptions","3loadreplay","4new game","3","2"};
 static const uint32_t commands[]={0,2,1,3,0x300,0x200};
 for(unsigned i=0;i<6;i++)if(v->identifier==ssx3_ui_name_id(names[i])){v->command=commands[i];break;}
 return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_save_load *o=(void *)base;
 if(!o->activate_phase){
  enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,
   ssx3_ui_name_id("25saveload"),o->frontend->process->ui_object_initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;}
  o->activate_phase=1;
 }
 if(o->activate_phase==1){
  if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
  o->activate_phase=2;
 }
 return 1;
}
static int transition(struct ssx3_ui_context *b,int request,int *done,int *error)
{(void)b;(void)request;if(!done||!error)return 0;*done=0;*error=0;return 1;}
static int apply(struct ssx3_ui_context *b,int active,int *error)
{(void)active;return !b->first_screen||ssx3_ui_screen_set_active(b->first_screen,1,error);}
static int poll(struct ssx3_ui_context *b,int *done,int *error)
{(void)b;if(!done||!error)return 0;*done=0;*error=0;return 1;}
static void deactivate(struct ssx3_ui_context *b,int value){(void)b;(void)value;}
static int close_screens(struct ssx3_ui_context *base,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_fe_save_load *o=(void *)base;
 ssx3_ui_context_close_screens(base);o->screen=NULL;o->activate_phase=0;return 1;
}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *screen,uint32_t value)
{(void)b;(void)screen;(void)value;return 0;}
/*90C60:8/9 yield100; every other original query yields101. */
static int query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,
 uint32_t index,uint32_t *answer,int *error)
{(void)b;(void)v;(void)index;if(!answer||!error)return 0;*error=0;*answer=code>=8&&code<=9?0x100:0x101;return 1;}
static int pair_query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t *answer,int *error)
{(void)b;(void)v;(void)code;if(!answer||!error)return 0;*error=0;*answer=0x101;return 1;}
/*90DE0 stores3 before either the confirmation or the real delegate call. */
int ssx3_fe_save_load_notify(struct ssx3_fe_save_load *o,struct ssx3_ui_object *v,uint32_t code,uint8_t controller,int *error)
{
 if(!error)return 0;*error=0;if(!o){*error=EINVAL;return 0;}if(!v)return 1;
 struct ssx3_ui_context *base=&o->context.base;
 if(code==5){
  uint32_t prior=v->command;v->command=3;
  if(prior==3){o->confirmation_player=controller;return open_confirmation(o,error);}
  uint32_t request=prior;
  if(prior>3)request|=UINT32_C(1)<<(controller&31u);
  if(!ssx3_fe_delegate_create_next(o->frontend,base,request,&o->next,error))return 0;
 }else if(code==6){
  if(!ssx3_fe_delegate_create_back(o->frontend,base,v->command,&o->next,error))return 0;
 }else return 1;
 return registration(base->engine,o->next,error);
}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *v,uint32_t code,int *error)
{return ssx3_fe_save_load_notify((void *)base,v,code,base->current_controller,error);}
static const struct ssx3_ui_context_ops save_load_ops={
 .activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,
 .deactivate=deactivate,.close_screens=close_screens,.parent_notify=parent,
 .update_input=ssx3_native_ui_input_fe_update,.draw=ssx3_fe_ui_context_draw_screens,
 .handle_command=command,.configure_node=configure,.menu_query=query,.menu_notify=notice,
 .pair_query=pair_query,.selector_query=pair_query};

static int close_confirmation(struct ssx3_fe_save_load *o,int *error)
{return ssx3_autoload_popup_close(&o->confirm,error);}
/*79410/78B80: real shared popup graph, authored Yes/No labels, default No.
 *78D80(1) selects that second option; +18 is initially false. */
static int open_confirmation(struct ssx3_fe_save_load *o,int *error)
{
 if(!o->confirm&&!ssx3_autoload_popup_construct(&o->confirm,o->frontend,&o->context.base,error))return 0;
 const uint16_t *body=NULL;struct ssx3_ui_locale *locale=o->context.base.engine->locale;
 if(!locale||!ssx3_ui_locale_lookup(locale,ssx3_ui_name_id("kT_HELPCreateNewFilePrompt"),&body,error)){
  if(!*error)*error=EINVAL;return 0;}
 if(!body){*error=EINVAL;return 0;}
 struct ssx3_autoload_popup_layout layout={.body={.kind=1,.value.wide=body},
  .choices={{.kind=3,.value.locale_key=ssx3_ui_name_id("kT_CMNYes")},
            {.kind=3,.value.locale_key=ssx3_ui_name_id("kT_CMNNo")}},
  .choice_count=2,.selected=1,.input_limit=63,.context_value=0,.right_align_text=1,
  .background_style=*o->frontend->process->startup_flag?2u:1u};
 o->accepted=0;
 if(!ssx3_autoload_popup_set_layout(o->confirm,&layout,error))return 0;
 return ssx3_autoload_popup_register(o->confirm,error);
}
/*90C80 keeps the original modal notices and operation order. A real failure
 * retains any published profile/model/context effects for outer-owner close. */
static int parent(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_fe_save_load *o=(void *)base;
 if(event!=15&&event!=16&&event!=22)return 1;
 if(!child||child->parent!=base||!o->confirm){*error=EINVAL;return 0;}
 if(event==15||event==16){
  o->accepted=event==15;
  enum ssx3_ui_engine_status st=ssx3_ui_engine_request_close_primary(base->engine,1);
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EINVAL;return 0;}
  return 1;
 }
 if(!o->accepted)return 1;
 int profile=base->equipment_category;if(profile<0)profile=0;
 if(!ssx3_game_services_new_profile(o->frontend->process->services,base->engine->locale,(unsigned)profile,error))return 0;
 *error=ssx3_native_first_state_reset_menu_models(o->frontend);if(*error)return 0;
 uint32_t request=UINT32_C(0x100)|(UINT32_C(1)<<(o->confirmation_player&31u));
 if(!ssx3_fe_delegate_create_next(o->frontend,base,request,&o->next,error)||
    !registration(base->engine,o->next,error))return 0;
 const struct ssx3_ui_action *action=o->screen?ssx3_ui_action_by_id(&o->screen->actions,ssx3_ui_name_id("TransitionOut")):NULL;
 if(action&&ssx3_ui_event_enqueue(&o->screen->events,action->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
 return 1;
}
