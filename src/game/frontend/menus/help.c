#include "frontend/menus/help.h"
#include "frontend/startup/owner.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/menus/context_factory.h"
#include "frontend/ui/delegate.h"
#include "services/saves/autoload_popup.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/input.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/text.h"
#include "frontend/ui/preferences.h"
#include "services/game/game_services.h"
#include "services/game/game_music.h"
#include "services/game/game_configuration.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

struct help_reset;
struct ssx3_fe_help {
 struct ssx3_fe_ui_context context;
 struct ssx3_native_first_state *frontend;
 struct ssx3_fe_help **owner_slot;
 struct ssx3_ui_screen *screen;
 struct ssx3_autoload_keyboard *keyboard;
 struct help_reset *reset;
 uint8_t *preference;
 uint8_t accepted,enabled;
 unsigned activate_phase;
 int activate_error;
};
struct help_reset {
 struct ssx3_fe_ui_context context;
 struct ssx3_fe_help *parent;
 struct ssx3_ui_screen *screen;
 uint8_t accepted;
};
static const struct ssx3_ui_context_ops help_ops,reset_ops;
static int help_notice(struct ssx3_ui_context *,struct ssx3_ui_object *,uint32_t,int *);
static int reset_destroy(struct ssx3_ui_context_owner *,struct ssx3_ui_context *);
static void request_close(struct ssx3_ui_engine *engine)
{
 struct ssx3_ui_context *head=engine->first_primary_context;
 if(head)head->state_flags=(uint16_t)((head->state_flags&0xc6ffu)|0x680u);
}
static int set_locale(struct ssx3_ui_object *object,const char *name,int *error)
{
 if(!object)return 1;
 if(!object->definition||object->definition->node_kind!=7){*error=EINVAL;return 0;}
 struct ssx3_ui_text *text=(struct ssx3_ui_text *)object;
 text->text_key=ssx3_ui_name_id(name);object->flags&=~UINT32_C(4);return 1;
}
static int help_destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{
 struct ssx3_fe_help *help=(struct ssx3_fe_help *)base;
 if(!help||!help->frontend||owner!=&help->frontend->context_owner)return 0;
 struct ssx3_fe_help *local=help;int error=0;
 return ssx3_fe_help_close(help->owner_slot&&*help->owner_slot==help?help->owner_slot:&local,&error);
}
int ssx3_fe_help_construct(struct ssx3_fe_help **slot,struct ssx3_native_first_state *frontend,
 int reset_preference,int *error)
{
 if(!error)return 0;*error=0;
 if(!slot||(*slot&&!(*slot)->context.base.registered)||!frontend||!frontend->ui_engine||!frontend->process||!frontend->process->selected_cursor){*error=EINVAL;return 0;}
 struct ssx3_fe_help *help=calloc(1,sizeof *help);if(!help){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&help->context,frontend->ui_engine);
 help->frontend=frontend;help->owner_slot=slot;
 help->context.base.identity=24;help->context.base.ops=&help_ops;
 help->context.base.allocation_owner=&frontend->context_owner;help->context.base.destroy_allocation=help_destroy;
 *frontend->process->selected_cursor=-1;*slot=help;
 if(!ssx3_ui_preferences_bind(&frontend->process->menu_preferences,24,&help->preference)){*error=EINVAL;return 0;}
 if(reset_preference)*help->preference=0;return 1;
}
struct ssx3_ui_context *ssx3_fe_help_context(struct ssx3_fe_help *help)
{return help?&help->context.base:NULL;}
int ssx3_fe_help_close(struct ssx3_fe_help **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}
 struct ssx3_fe_help *help=*slot;if(!help)return 1;
 if(help->context.base.registered){*error=EBUSY;return 0;}
 if(help->reset){if(help->reset->context.base.registered){*error=EBUSY;return 0;}
  if(!reset_destroy(&help->frontend->context_owner,&help->reset->context.base)){*error=EIO;return 0;}}
 if(help->keyboard&&!ssx3_ui_keyboard_close(&help->keyboard,error))return 0;
 ssx3_ui_context_close(&help->context.base);free(help);*slot=NULL;return 1;
}
static int help_configure(struct ssx3_ui_context *base,struct ssx3_ui_object *object,int *error)
{
 (void)base;if(!error)return 0;*error=0;if(!object){*error=EINVAL;return 0;}
 static const char *const names[]={"1","2","3","4","5","6","7","8"};
 static const uint32_t commands[]={28,29,31,30,32,36,36,34};
 for(unsigned i=0;i<8;++i)if(object->identifier==ssx3_ui_name_id(names[i])){object->command=commands[i];break;}
 return 1;
}
static int help_activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_help *help=(struct ssx3_fe_help *)base;
 if(help->activate_error){*error=help->activate_error;return 0;}
 if(!help->activate_phase){
  enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&help->screen,base,
   ssx3_ui_name_id("18options"),help->frontend->process->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:status==SSX3_UI_ENGINE_NOMEM?ENOMEM:ENOTSUP;goto failed;}
  help->activate_phase=1;
 }
 if(help->activate_phase==1){
  if(help->screen&&ssx3_ui_event_enqueue(&help->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;goto failed;}
  help->accepted=0;help->enabled=1;help->activate_phase=2;
 }
 if(help->activate_phase==2){
  struct ssx3_game_configuration *configuration=NULL;
  if(!ssx3_game_services_configuration(help->frontend->process->services,&configuration,error))goto failed;
  if(((configuration->current.flags>>22)&7u)==3u&&help->screen){
   if(!set_locale(ssx3_ui_graph_find(&help->screen->graph,ssx3_ui_name_id("3")),"kT_TITLEConfigureControllerXBOX",error)||
      !set_locale(ssx3_ui_graph_find(&help->screen->graph,ssx3_ui_name_id("3 help configure")),"kT_18HELPControllerXBOX",error))goto failed;
  }
  ssx3_game_configuration_restore(configuration);help->activate_phase=3;
 }
 return 1;
failed:help->activate_error=*error?*error:EIO;return 0;
}
static int help_transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{(void)base;(void)requested;if(!complete||!error)return 0;*error=0;*complete=0;return 1;}
static int help_apply(struct ssx3_ui_context *base,int active,int *error)
{
 (void)active;struct ssx3_fe_help *help=(struct ssx3_fe_help *)base;
 if(!base->first_screen)return 1;
 struct ssx3_ui_object *menu=ssx3_ui_graph_find(&base->first_screen->graph,ssx3_ui_name_id("Menu"));
 if(menu){if(!menu->definition||menu->definition->node_kind!=3){*error=EINVAL;return 0;}
  if(!ssx3_ui_menu_select_index((struct ssx3_ui_menu *)menu,*help->preference,error))return 0;}
 return ssx3_ui_screen_set_active(base->first_screen,1,error);
}
static int help_poll(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;if(!complete||!error)return 0;*error=0;*complete=0;return 1;}
static void help_deactivate(struct ssx3_ui_context *base,int argument)
{
 (void)argument;struct ssx3_fe_help *help=(struct ssx3_fe_help *)base;
 if(base->first_screen){struct ssx3_ui_object *menu=ssx3_ui_graph_find(&base->first_screen->graph,ssx3_ui_name_id("Menu"));
  if(menu){if(menu->definition&&menu->definition->node_kind==3)*help->preference=((struct ssx3_ui_menu *)menu)->selected_index;
   else if(!base->engine->native_error)base->engine->native_error=EINVAL;}}
}
static int help_close_screens(struct ssx3_ui_context *base,int *error)
{if(!error)return 0;*error=0;ssx3_ui_context_close_screens(base);struct ssx3_fe_help *help=(struct ssx3_fe_help *)base;help->screen=NULL;help->activate_phase=0;return 1;}
static int help_pre_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base,int *consumed,int *error)
{
 if(!input||!consumed||!error)return 0;*error=0;*consumed=0;
 ((struct ssx3_fe_help *)base)->frontend->process->settings_controller=input->selected_index;return 1;
}
static int help_update(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_fe_help *help=(struct ssx3_fe_help *)base;
 *help->frontend->process->selected_cursor=-1;return ssx3_native_ui_input_fe_update(input,base);
}
static int help_query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{
 if(!answer||!error)return 0;*error=0;struct ssx3_fe_help *help=(struct ssx3_fe_help *)base;
 if(code==8||code==9){*answer=0x100;return 1;}
 if(code==6){
  if(!object||!object->definition||object->definition->node_kind!=3){*error=EINVAL;return 0;}
  struct ssx3_ui_object *child=((struct ssx3_ui_menu *)object)->group.first;
  while(child&&index--)child=child->next;
  if(!child){*error=EINVAL;return 0;}
  if(child->identifier!=ssx3_ui_name_id("8")){*answer=0x101;return 1;}
 }else if(code!=7){*answer=0x101;return 1;}
 *answer=help->enabled?0x101:1;return 1;
}
static int reset_destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{
 struct help_reset *reset=(struct help_reset *)base;
 if(!reset||!reset->parent||owner!=&reset->parent->frontend->context_owner||base->registered)return 0;
 struct ssx3_fe_help *parent=reset->parent;ssx3_ui_context_close(base);
 if(parent->reset==reset)parent->reset=NULL;free(reset);return 1;
}
static int reset_activate(struct ssx3_ui_context *base,int *error)
{
 struct help_reset *reset=(struct help_reset *)base;base->identity=(int32_t)ssx3_ui_name_id("111resetopts");
 enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&reset->screen,base,
  ssx3_ui_name_id("111resetopts"),reset->parent->frontend->process->ui_object_initial);
 if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:status==SSX3_UI_ENGINE_NOMEM?ENOMEM:ENOTSUP;return 0;}
 if(reset->screen&&ssx3_ui_event_enqueue(&reset->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
 return 1;
}
static int reset_apply(struct ssx3_ui_context *base,int active,int *error)
{(void)active;return !base->first_screen||ssx3_ui_screen_set_active(base->first_screen,1,error);}
static void reset_deactivate(struct ssx3_ui_context *base,int argument){(void)base;(void)argument;}
static int reset_close_screens(struct ssx3_ui_context *base,int *error)
{if(!error)return 0;*error=0;ssx3_ui_context_close_screens(base);((struct help_reset *)base)->screen=NULL;return 1;}
static int reset_query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)base;(void)object;(void)index;if(!answer||!error)return 0;*error=0;*answer=code>=7&&code<=9?0x100:0x101;return 1;}
static int pair_query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,uint32_t *answer,int *error)
{(void)base;(void)object;(void)code;if(!answer||!error)return 0;*error=0;*answer=0x101;return 1;}
static int reset_notice(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;if(!object||code!=5)return 1;
 struct help_reset *reset=(struct help_reset *)base;
 if(object->identifier==ssx3_ui_name_id("yes")){reset->accepted=1;request_close(base->engine);}
 else if(object->identifier==ssx3_ui_name_id("no")){reset->accepted=0;request_close(base->engine);}
 return 1;
}
static int reset_parent(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{(void)base;(void)child;(void)event;if(!error)return 0;*error=0;return 1;}
static int no_command(struct ssx3_ui_context *base,struct ssx3_ui_screen *screen,uint32_t command)
{(void)base;(void)screen;(void)command;return 0;}
static const struct ssx3_ui_context_ops reset_ops={
 .activate=reset_activate,.transition=help_transition,.apply_activation=reset_apply,.poll_deactivation=help_poll,
 .deactivate=reset_deactivate,.close_screens=reset_close_screens,.parent_notify=reset_parent,
 .update_input=ssx3_native_ui_input_fe_update,.draw=ssx3_fe_ui_context_draw_screens,
 .handle_command=no_command,.menu_query=reset_query,.menu_notify=reset_notice,.pair_query=pair_query
};
static int open_reset(struct ssx3_fe_help *help,int *error)
{
 if(help->reset){*error=EBUSY;return 0;}
 struct help_reset *reset=calloc(1,sizeof *reset);if(!reset){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&reset->context,help->context.base.engine);reset->parent=help;
 reset->context.base.parent=&help->context.base;reset->context.base.ops=&reset_ops;
 reset->context.base.allocation_owner=&help->frontend->context_owner;reset->context.base.destroy_allocation=reset_destroy;
 help->reset=reset;
 enum ssx3_ui_engine_status status=ssx3_ui_engine_register_modal(help->context.base.engine,&reset->context.base);
 if(status!=SSX3_UI_ENGINE_OK){*error=status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;}
 help->frontend->process->settings_dirty[4]=1;help->enabled=0;return 1;
}
static int has_dirty_options(const struct ssx3_native_first_state_process *process)
{return !process->settings_dirty[4]&&(process->settings_dirty[0]||process->settings_dirty[1]||process->settings_dirty[2]||process->settings_dirty[3]);}
static int transition_out(struct ssx3_fe_help *help,int retire,int *error)
{
 if(retire)help->context.base.state_flags|=0x80u;
 if(!help->screen){*error=EINVAL;return 0;}
 const struct ssx3_ui_action *action=ssx3_ui_action_by_id(&help->screen->actions,ssx3_ui_name_id("TransitionOut"));
 if(action&&ssx3_ui_event_enqueue(&help->screen->events,action->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
 return 1;
}
static int help_notice(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_fe_help *help=(struct ssx3_fe_help *)base;
 if(code==13){
  if(!help->keyboard||!help->frontend->process->audio){*error=EINVAL;return 0;}
  int recognized=0;
  if(!ssx3_game_services_apply_cheat(help->frontend->process->services,
      help->frontend->process->audio->owner,ssx3_ui_keyboard_text(help->keyboard),&recognized,error))return 0;
  struct ssx3_ui_sound *sound=base->engine->sound;
  if(sound){
   if(!sound->play){*error=EINVAL;return 0;}
   if(!sound->play(sound,recognized?6u:4u,error))return 0;
  }
  /*91645/91657 clear the borrow after the actual effect and sound. The
   * UI actor retains the registered child until its genuine retirement. */
  help->keyboard=NULL;return 1;
 }
 if(code==6){
  if(has_dirty_options(help->frontend->process))return open_reset(help,error);
  help->frontend->process->settings_dirty[4]=0;return transition_out(help,1,error);
 }
 if(code!=5)return 1;if(!object){*error=EINVAL;return 0;}
 if(object->identifier==ssx3_ui_name_id("6")){
  if(!ssx3_ui_keyboard_construct(&help->keyboard,help->frontend,base,error))return 0;
  if(!ssx3_ui_keyboard_set_text(help->keyboard,"",error)||!ssx3_ui_keyboard_set_caption(help->keyboard,"",error))return 0;
  if(!ssx3_ui_keyboard_enable_key(help->keyboard,75,1,2)){*error=EINVAL;return 0;}
  return ssx3_ui_keyboard_register(help->keyboard,error);
 }
 if(object->identifier==ssx3_ui_name_id("8")){
  if(has_dirty_options(help->frontend->process))return open_reset(help,error);
  help->frontend->process->settings_dirty[4]=0;if(!transition_out(help,1,error))return 0;
  /* 917F4 returns after the real TransitionOut unless the confirmed
   * save result enabled the delegate/factory continuation. */
  if(!help->accepted)return 1;
  /* 91804 writes the delegate's identity before factory dispatch. */
  if(base->engine->delegate){
   struct ssx3_fe_ui_delegate *delegate=help->frontend->fe_delegate;
   if(!delegate||base->engine->delegate!=&delegate->base){*error=EINVAL;return 0;}
   delegate->return_context_identity=24;delegate->return_context_identity_set=1;
  }
 }
 struct ssx3_ui_context *next=NULL;
 if(!ssx3_fe_delegate_create_next(help->frontend,base,object->command,&next,error))return 0;
 if(next){enum ssx3_ui_engine_status status=ssx3_ui_engine_register_primary(base->engine,next);
  if(status!=SSX3_UI_ENGINE_OK){*error=status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;}}
 return 1;
}
static int help_parent(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_fe_help *help=(struct ssx3_fe_help *)base;
 if(event==21){
  if(!child||!child->first_screen){*error=EINVAL;return 0;}
  struct ssx3_ui_object *text=ssx3_ui_graph_find(&child->first_screen->graph,ssx3_ui_name_id("reset text"));
  return set_locale(text,"kT_FESaveOptionsQuesXBOX",error);
 }
 if(event==22&&!child){*error=EINVAL;return 0;}
 if(event==22&&child->identity==(int32_t)ssx3_ui_name_id("111resetopts")){
  if(!help->reset||child!=&help->reset->context.base){*error=EINVAL;return 0;}
  struct ssx3_ui_object *object=help->screen?ssx3_ui_graph_find(&help->screen->graph,ssx3_ui_name_id("8")):NULL;
  if(object){help->accepted=help->reset->accepted;help->enabled=1;
   return help_notice(base,object,help->accepted?5u:6u,error);}
 }
 return 1;
}
static const struct ssx3_ui_context_ops help_ops={
 .activate=help_activate,.transition=help_transition,.apply_activation=help_apply,.poll_deactivation=help_poll,
 .deactivate=help_deactivate,.close_screens=help_close_screens,.parent_notify=help_parent,
 .update_input=help_update,.draw=ssx3_fe_ui_context_draw_screens,.handle_command=no_command,
 .menu_query=help_query,.menu_notify=help_notice,.pair_query=pair_query,.configure_node=help_configure,.pre_screen_input=help_pre_input
};
