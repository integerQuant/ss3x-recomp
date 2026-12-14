#include "platform/common/install.h"
#include "audio/speech/speech.h"
#include "frontend/options/game_options.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/menus/context_factory.h"
#include "frontend/startup/owner.h"
#include "services/game/game_configuration.h"
#include "services/game/game_services.h"
#include "services/game/game_start_services.h"
#include "services/process/game_process_context.h"
#include "services/process/system_manager.h"
#include "audio/process/sound_process.h"
#include "services/game/game_music.h"
#include "frontend/ui/actions.h"
#include "rendering/display/settings.h"
#include "rendering/renderer/renderer.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/input.h"
#include "frontend/ui/selector.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/text.h"
#include <errno.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
struct options_reset;struct options_position;struct options_video;
struct ssx3_fe_game_options {
 struct ssx3_fe_ui_context context;
 struct ssx3_native_first_state *frontend;
 struct ssx3_fe_game_options **owner_slot;
 struct ssx3_ui_screen *screen;
 struct ssx3_ui_context *return_context;
 struct options_reset *reset;
 struct options_position *position;
 struct options_video *video;
 unsigned activate_phase,return_phase,reset_phase,speed_populated;
 int reload_timer_wait;
};
static const struct ssx3_ui_context_ops options_ops;
static int close_reset(struct ssx3_fe_game_options *,int *);
static int close_position(struct ssx3_fe_game_options *,int *);
static int close_video(struct ssx3_fe_game_options *,int *);
static int destroyed(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{
 struct ssx3_fe_game_options *o=(void *)base;if(!o||!o->frontend||owner!=&o->frontend->context_owner)return 0;
 struct ssx3_fe_game_options *local=o;int error=0;
 return ssx3_fe_game_options_close(o->owner_slot&&*o->owner_slot==o?o->owner_slot:&local,&error);
}
int ssx3_fe_game_options_construct(struct ssx3_fe_game_options **slot,struct ssx3_native_first_state *f,int *error)
{
 if(!error)return 0;*error=0;if(!slot||(*slot&&!(*slot)->context.base.registered)||!f||!f->process||!f->ui_engine){*error=EINVAL;return 0;}
 struct ssx3_fe_game_options *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&o->context,f->ui_engine);o->frontend=f;o->owner_slot=slot;
 o->context.base.identity=28;o->context.base.ops=&options_ops;
 o->context.base.allocation_owner=&f->context_owner;o->context.base.destroy_allocation=destroyed;*slot=o;return 1;
}
struct ssx3_ui_context *ssx3_fe_game_options_ui(struct ssx3_fe_game_options *o)
{return o?&o->context.base:NULL;}
int ssx3_fe_game_options_close(struct ssx3_fe_game_options **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}
 struct ssx3_fe_game_options *o=*slot;if(!o)return 1;
 if(o->context.base.registered){*error=EBUSY;return 0;}
 if(!close_reset(o,error)||!close_position(o,error)||!close_video(o,error))return 0;
 ssx3_ui_context_close(&o->context.base);if(o->owner_slot&&*o->owner_slot==o)*o->owner_slot=NULL;
 free(o);*slot=NULL;return 1;
}
static struct ssx3_ui_object *find(struct ssx3_fe_game_options *o,const char *name)
{return o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id(name)):NULL;}
static int locale_key(struct ssx3_ui_object *object,const char *name,int *error)
{
 if(!object)return 1;if(!object->definition||object->definition->node_kind!=7){*error=EINVAL;return 0;}
 struct ssx3_ui_text *text=(void *)object;text->text_key=ssx3_ui_name_id(name);object->flags&=~UINT32_C(4);return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_game_options *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;
 if(!o->activate_phase){enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,
   ssx3_ui_name_id("19game_opt"),p->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;return 0;}
  o->activate_phase=1;}
 if(o->activate_phase==1){if(o->screen&&ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}o->activate_phase=2;}
 if(o->activate_phase==2){struct ssx3_game_configuration *config=NULL;
  if(!ssx3_game_services_configuration(p->services,&config,error))return 0;
  struct ssx3_ui_object *first=find(o,"1"),*second=find(o,"2");
  if(!first||!second){*error=EINVAL;return 0;}
  first->flags=(first->flags&~UINT32_C(0x40))|0x20u;second->flags=(second->flags&~UINT32_C(0x40))|0x20u;
  struct ssx3_ui_object *menu=find(o,"Menu");if(menu){if(!menu->definition||menu->definition->node_kind!=3){*error=EINVAL;return 0;}
   if(!ssx3_ui_menu_select_index((struct ssx3_ui_menu *)menu,2,error))return 0;}
  struct ssx3_ui_object *control=find(o,"4lb");
  if(control){if(!control->definition||control->definition->node_kind!=2){*error=EINVAL;return 0;}
   struct ssx3_ui_selector *selector=(void *)control;
   static const char *const names[]={"kT_CMNMPH","kT_CMNKPH"};
   while(o->speed_populated<2){if(!ssx3_ui_selector_add_locale(selector,ssx3_ui_name_id(names[o->speed_populated]),0,error))return 0;
    ++o->speed_populated;}
   unsigned index=(config->current.flags>>19)&1u;ssx3_ui_selector_select(selector,(uint8_t)index);}
  if(!locale_key(find(o,"tLanguage"),"kT_19SpeedUnits",error)||
     !locale_key(find(o,"4 help text"),"kT_19HELPSpeedunits",error))return 0;
  o->activate_phase=3;
 }
 return 1;
}
static int refresh_screen(struct ssx3_fe_game_options *o,int *error)
{
 if(!o->screen)return 1;
 for(size_t i=0;i<o->screen->graph.count;i++){
  struct ssx3_ui_object *object=o->screen->graph.objects[i];if(!object||!object->definition)continue;
  if(object->definition->node_kind==7)object->flags&=~UINT32_C(4);
  else if(object->definition->node_kind==2&&!ssx3_ui_selector_refresh((void *)object,error))return 0;
 }
 return 1;
}
static int transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{(void)base;(void)requested;if(!complete||!error)return 0;*error=0;*complete=0;return 1;}
static int apply(struct ssx3_ui_context *base,int active,int *error)
{(void)active;return !base->first_screen||ssx3_ui_screen_set_active(base->first_screen,1,error);}
static int poll(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;if(!complete||!error)return 0;*error=0;*complete=0;return 1;}
/* Position8D920 and video8F060 return true at the real phase6 poll. */
static int popup_poll(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;if(!complete||!error)return 0;*error=0;*complete=1;return 1;}
static void deactivate(struct ssx3_ui_context *base,int arg){(void)base;(void)arg;}
static int close_screens(struct ssx3_ui_context *base,int *error)
{if(!error)return 0;*error=0;ssx3_ui_context_close_screens(base);((struct ssx3_fe_game_options *)base)->screen=NULL;((struct ssx3_fe_game_options *)base)->activate_phase=0;((struct ssx3_fe_game_options *)base)->speed_populated=0;return 1;}
static int parent(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error);
static int parent_operation(struct ssx3_ui_context *,struct ssx3_ui_context *,uint32_t,int *,int *);
static int open_reset(struct ssx3_fe_game_options *o,int *error);
static int open_position(struct ssx3_fe_game_options *o,int *error);
static int open_video(struct ssx3_fe_game_options *o,int *error);
static int command(struct ssx3_ui_context *base,struct ssx3_ui_screen *screen,uint32_t code)
{(void)base;(void)screen;(void)code;return 0;}
static int query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)base;(void)object;(void)index;if(!answer||!error)return 0;*error=0;*answer=0x100u+(code!=9);return 1;}
static int pair_query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,uint32_t *answer,int *error)
{(void)base;(void)object;if(!answer||!error)return 0;*error=0;*answer=code?0x100u:0;return 1;}
static int selector_query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,uint32_t *answer,int *error)
{(void)base;(void)object;(void)code;if(!answer||!error)return 0;*error=0;*answer=0x101;return 1;}
/* Popup vtables285510/285710 inherit7A280's empty notice and73600/10/20's
 * 0x101 queries. These are distinct from the parent's option callbacks. */
static int popup_notice(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{(void)base;(void)object;(void)code;if(!error)return 0;*error=0;return 1;}
static int popup_query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)index;return selector_query(base,object,code,answer,error);}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;if(!object)return 1;
 struct ssx3_fe_game_options *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;
 struct ssx3_game_configuration *config=NULL;if(!ssx3_game_services_configuration(p->services,&config,error))return 0;
 if(code==9){
  if(object->identifier==ssx3_ui_name_id("4lb")){
   if(!object->definition||object->definition->node_kind!=2){*error=EINVAL;return 0;}
   struct ssx3_ui_selector *selector=(void *)object;
   config->current.flags=(config->current.flags&~UINT32_C(0x80000))|(selector->selected?UINT32_C(0x80000):0);
  }
  if(!ssx3_native_process_renderer_settings(p,error))return 0;
  p->settings_dirty[0]=1;return 1;
 }
 if(code==6){
  if(!o->return_phase){ssx3_game_configuration_store(config);o->return_phase=1;}
  if(o->return_phase==1){if(!ssx3_native_process_renderer_settings(p,error))return 0;o->return_phase=2;}
  if(o->return_phase==2){if(!p->locale||!p->files||!p->file_priority){*error=EINVAL;return 0;}
   if(!ssx3_ui_locale_set_language(p->locale,(uint8_t)((config->current.flags>>22)&7u),p->files,p->file_priority,error))return 0;
   if(!refresh_screen(o,error))return 0;o->return_phase=3;}
  if(o->return_phase==3){if(!ssx3_fe_delegate_create_back(o->frontend,base,object->command,&o->return_context,error))return 0;
   o->return_phase=4;}
  if(o->return_phase==4&&o->return_context){enum ssx3_ui_engine_status status=ssx3_ui_engine_register_primary(base->engine,o->return_context);
   if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EINVAL;return 0;}o->return_phase=5;}
  return 1;
 }
 /* The real calibration and reset modal owners are reconstructed below. */
 if(code==7)return open_reset(o,error);
 if(code==5){
  if(object->identifier==ssx3_ui_name_id("6"))return open_position(o,error);
  if(object->identifier==ssx3_ui_name_id("7"))return open_video(o,error);
  return 1;
 }
 return 1;
}
static const struct ssx3_ui_context_ops options_ops={
 .activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,
 .close_screens=close_screens,.parent_notify=parent,.parent_notify_operation=parent_operation,.update_input=ssx3_native_ui_input_fe_update,
 .draw=ssx3_fe_ui_context_draw_screens,.handle_command=command,.menu_query=query,.menu_notify=notice,
 .pair_query=pair_query,.selector_query=selector_query
};
struct options_video {struct ssx3_fe_ui_context context;struct ssx3_fe_game_options *owner;struct ssx3_ui_screen *screen;uint8_t page;};
struct options_position {struct ssx3_fe_ui_context context;struct ssx3_fe_game_options *owner;struct ssx3_ui_screen *screen;int32_t x,y;uint8_t accepted;};
struct options_reset {struct ssx3_fe_ui_context context;struct ssx3_fe_game_options *owner;struct ssx3_ui_screen *screen;uint8_t accepted;};
static int reset_destroy(struct ssx3_ui_context_owner *allocation,struct ssx3_ui_context *base)
{
 struct options_reset *r=(void *)base;if(!r||!r->owner||allocation!=&r->owner->frontend->context_owner||base->registered)return 0;
 struct ssx3_fe_game_options *owner=r->owner;ssx3_ui_context_close(base);if(owner->reset==r)owner->reset=NULL;free(r);return 1;
}
static int reset_activate(struct ssx3_ui_context *base,int *error)
{
 struct options_reset *r=(void *)base;base->identity=(int32_t)ssx3_ui_name_id("111resetopts");
 enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&r->screen,base,
  ssx3_ui_name_id("111resetopts"),r->owner->frontend->process->ui_object_initial);
 if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;return 0;}
 if(r->screen&&ssx3_ui_event_enqueue(&r->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}return 1;
}
static int reset_query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)base;(void)object;(void)index;if(!answer||!error)return 0;*error=0;*answer=(code>=7&&code<=9)?0x100u:0x101u;return 1;}
static int reset_notice(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;if(!object||code!=5)return 1;struct options_reset *r=(void *)base;
 if(object->identifier==ssx3_ui_name_id("yes"))r->accepted=1;
 else if(object->identifier==ssx3_ui_name_id("no"))r->accepted=0;
 else return 1;
 enum ssx3_ui_engine_status status=ssx3_ui_engine_request_close_primary(base->engine,1);
 if(status!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}return 1;
}
static int reset_close(struct ssx3_ui_context *base,int *error)
{if(!error)return 0;*error=0;ssx3_ui_context_close_screens(base);((struct options_reset *)base)->screen=NULL;return 1;}
static int reset_parent(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{(void)base;(void)child;(void)event;if(!error)return 0;*error=0;return 1;}
static const struct ssx3_ui_context_ops reset_ops={.activate=reset_activate,.transition=transition,.apply_activation=apply,
 .poll_deactivation=poll,.deactivate=deactivate,.close_screens=reset_close,.parent_notify=reset_parent,
 .update_input=ssx3_native_ui_input_fe_update,.draw=ssx3_fe_ui_context_draw_screens,.handle_command=command,
 .menu_query=reset_query,.menu_notify=reset_notice,.pair_query=selector_query,.selector_query=selector_query};
static int close_reset(struct ssx3_fe_game_options *o,int *error)
{if(!o->reset)return 1;if(o->reset->context.base.registered){*error=EBUSY;return 0;}
 if(!reset_destroy(&o->frontend->context_owner,&o->reset->context.base)){*error=EIO;return 0;}return 1;}
static int open_reset(struct ssx3_fe_game_options *o,int *error)
{
 if(o->reset){*error=EBUSY;return 0;}struct options_reset *r=calloc(1,sizeof *r);if(!r){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&r->context,o->context.base.engine);r->owner=o;r->context.base.parent=&o->context.base;
 r->context.base.ops=&reset_ops;r->context.base.allocation_owner=&o->frontend->context_owner;
 r->context.base.destroy_allocation=reset_destroy;o->reset=r;
 enum ssx3_ui_engine_status status=ssx3_ui_engine_register_modal(o->context.base.engine,&r->context.base);
 if(status!=SSX3_UI_ENGINE_OK){*error=status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;}return 1;
}
static int position_destroy(struct ssx3_ui_context_owner *allocation,struct ssx3_ui_context *base)
{
 struct options_position *v=(void *)base;if(!v||!v->owner||allocation!=&v->owner->frontend->context_owner||base->registered)return 0;
 struct ssx3_fe_game_options *owner=v->owner;ssx3_ui_context_close(base);if(owner->position==v)owner->position=NULL;free(v);return 1;
}
static int close_position(struct ssx3_fe_game_options *o,int *error)
{if(!o->position)return 1;if(o->position->context.base.registered){*error=EBUSY;return 0;}
 if(!position_destroy(&o->frontend->context_owner,&o->position->context.base)){*error=EIO;return 0;}return 1;}
static int position_activate(struct ssx3_ui_context *base,int *error)
{
 struct options_position *v=(void *)base;struct ssx3_native_first_state_process *p=v->owner->frontend->process;
 enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&v->screen,base,
  ssx3_ui_name_id("24screen_position"),p->ui_object_initial);
 if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;return 0;}
 if(v->screen){if(ssx3_ui_event_enqueue(&v->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
  base->identity=(int32_t)ssx3_ui_name_id("24screen_position");}
 struct ssx3_game_configuration *c=NULL;if(!ssx3_game_services_configuration(p->services,&c,error))return 0;
 uint8_t xb=(uint8_t)(c->current.values>>16),yb=(uint8_t)(c->current.values>>8);int8_t sx,sy;
 memcpy(&sx,&xb,1);memcpy(&sy,&yb,1);v->x=sx;v->y=sy;return 1;
}
static int position_close_screens(struct ssx3_ui_context *base,int *error)
{if(!error)return 0;*error=0;ssx3_ui_context_close_screens(base);((struct options_position *)base)->screen=NULL;return 1;}
static const struct ssx3_ui_context_ops position_ops;
/* The controller and component callers enter the same admitted operation;
 * input selection remains in its original controller caller below. */
int ssx3_fe_game_options_position_action(struct ssx3_ui_context *base,
 enum ssx3_fe_position_action action,int *error)
{
 if(!error)return 0;*error=0;
 if(!base||base->ops!=&position_ops||action<SSX3_FE_POSITION_NONE||action>SSX3_FE_POSITION_DOWN){*error=EINVAL;return 0;}
 struct options_position *v=(void *)base;
 if(action==SSX3_FE_POSITION_CONFIRM||action==SSX3_FE_POSITION_CANCEL){
  unsigned sound=action==SSX3_FE_POSITION_CONFIRM?6u:3u;
  if(base->engine->sound&&(!base->engine->sound->play||!base->engine->sound->play(base->engine->sound,sound,error)))return 0;
  v->accepted=action==SSX3_FE_POSITION_CONFIRM;base->state_flags|=0x80u;
  if(ssx3_ui_engine_request_close_primary(base->engine,1)!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}
 }else if(action!=SSX3_FE_POSITION_NONE){
  unsigned i=(unsigned)action-(unsigned)SSX3_FE_POSITION_LEFT;
  static const char *const names[]={"hl left","hl right","hl up","hl down"};
  if(i==0)--v->x;else if(i==1)++v->x;else if(i==2)++v->y;else --v->y;
  const struct ssx3_ui_action *a=v->screen?ssx3_ui_action_by_id(&v->screen->actions,ssx3_ui_name_id(names[i])):NULL;
  if(a&&ssx3_ui_event_enqueue(&v->screen->events,a->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
 }
 if((v->x < -30||v->x>30||v->y < -30||v->y>30)&&base->engine->sound){
  if(!base->engine->sound->play||!base->engine->sound->play(base->engine->sound,4,error))return 0;}
 if(v->x < -30)v->x=-30;else if(v->x>30)v->x=30;
 if(v->y < -30)v->y=-30;else if(v->y>30)v->y=30;
 if(!v->owner->frontend->process->renderer||!v->owner->frontend->process->renderer->owner){*error=EINVAL;return 0;}
 ssx3_native_renderer_set_viewport_offset(v->owner->frontend->process->renderer->owner,v->x,v->y);return 1;
}
static int position_update(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 int error=0,active=0;unsigned slot;
 for(slot=0;slot<4;slot++){if(!ssx3_native_ui_input_select_active(input,slot,&active))goto failed;if(active)break;}
 if(slot==4)return 1;
 int value=0;enum ssx3_fe_position_action action=SSX3_FE_POSITION_NONE;
 if(!ssx3_native_ui_input_action(input,0x7a,&value))goto failed;
 if(value)action=SSX3_FE_POSITION_CONFIRM;
 else {if(!ssx3_native_ui_input_action(input,0x7b,&value))goto failed;
  if(value)action=SSX3_FE_POSITION_CANCEL;
  else {static const uint8_t ids[]={0x74,0x75,0x72,0x73};
   for(unsigned i=0;i<4;i++){if(!ssx3_native_ui_input_action(input,ids[i],&value))goto failed;
    if(value){action=(enum ssx3_fe_position_action)(SSX3_FE_POSITION_LEFT+i);break;}}}
 }
 if(!ssx3_fe_game_options_position_action(base,action,&error))goto failed;return 1;
failed:if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
static const struct ssx3_ui_context_ops position_ops={.activate=position_activate,.transition=transition,.apply_activation=apply,
 .poll_deactivation=popup_poll,.deactivate=deactivate,.close_screens=position_close_screens,.parent_notify=reset_parent,
 .update_input=position_update,.draw=ssx3_fe_ui_context_draw_screens,.handle_command=command,
 .menu_query=popup_query,.menu_notify=popup_notice,.pair_query=selector_query,.selector_query=selector_query};
static int open_position(struct ssx3_fe_game_options *o,int *error)
{
 if(o->position){*error=EBUSY;return 0;}struct options_position *v=calloc(1,sizeof *v);if(!v){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&v->context,o->context.base.engine);v->owner=o;v->context.base.parent=&o->context.base;
 v->context.base.ops=&position_ops;v->context.base.allocation_owner=&o->frontend->context_owner;
 v->context.base.destroy_allocation=position_destroy;o->position=v;
 enum ssx3_ui_engine_status status=ssx3_ui_engine_register_modal(o->context.base.engine,&v->context.base);
 if(status!=SSX3_UI_ENGINE_OK){*error=status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;}return 1;
}
static int video_destroy(struct ssx3_ui_context_owner *allocation,struct ssx3_ui_context *base)
{
 struct options_video *v=(void *)base;if(!v||!v->owner||allocation!=&v->owner->frontend->context_owner||base->registered)return 0;
 struct ssx3_fe_game_options *owner=v->owner;ssx3_ui_context_close(base);if(owner->video==v)owner->video=NULL;free(v);return 1;
}
static int close_video(struct ssx3_fe_game_options *o,int *error)
{if(!o->video)return 1;if(o->video->context.base.registered){*error=EBUSY;return 0;}
 if(!video_destroy(&o->frontend->context_owner,&o->video->context.base)){*error=EIO;return 0;}return 1;}
static struct ssx3_ui_object *video_find(struct options_video *v,const char *name)
{return v->screen?ssx3_ui_graph_find(&v->screen->graph,ssx3_ui_name_id(name)):NULL;}
static int video_activate(struct ssx3_ui_context *base,int *error)
{
 struct options_video *v=(void *)base;enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&v->screen,base,
  ssx3_ui_name_id("156thx"),v->owner->frontend->process->ui_object_initial);
 if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;return 0;}
 if(v->screen&&ssx3_ui_event_enqueue(&v->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
 struct ssx3_ui_object *bright=video_find(v,"brightxbox");if(bright)bright->flags|=0x40u;
 if(!locale_key(video_find(v,"Text0000"),"kT_THXBrightness",error))return 0;v->page=0;return 1;
}
static int video_transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{(void)base;(void)requested;if(!error||!complete)return 0;*error=0;*complete=1;return 1;}
static const struct ssx3_ui_context_ops video_ops;
int ssx3_fe_game_options_video_confirm(struct ssx3_ui_context *base,int *error)
{
 if(!error)return 0;*error=0;if(!base||base->ops!=&video_ops){*error=EINVAL;return 0;}
 struct options_video *v=(void *)base;
 if(!v->page){struct ssx3_ui_object *bright=video_find(v,"brightxbox"),*bars=video_find(v,"barsxbox"),*second=video_find(v,"Text0001");
  if(bright)bright->flags&=~UINT32_C(0x40);if(bars)bars->flags|=0x40u;if(second)second->flags&=~UINT32_C(0x40);
  if(!locale_key(video_find(v,"Text0000"),"kT_THXBars",error))return 0;v->page=1;
 }else base->state_flags=(uint16_t)((base->state_flags&0xc7ffu)|0x780u);
 if(base->engine->sound&&(!base->engine->sound->play||!base->engine->sound->play(base->engine->sound,6,error)))return 0;
 return 1;
}
static int video_pre_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base,int *consumed,int *error)
{
 if(!error||!consumed)return 0;*error=0;*consumed=1;int confirm=0;
 if(!ssx3_native_ui_input_action(input,0x7a,&confirm)){*error=EIO;return 0;}
 return !confirm||ssx3_fe_game_options_video_confirm(base,error);
}
static int video_close_screens(struct ssx3_ui_context *base,int *error)
{if(!error)return 0;*error=0;ssx3_ui_context_close_screens(base);((struct options_video *)base)->screen=NULL;return 1;}
static const struct ssx3_ui_context_ops video_ops={.activate=video_activate,.transition=video_transition,.apply_activation=apply,
 .poll_deactivation=popup_poll,.deactivate=deactivate,.close_screens=video_close_screens,.parent_notify=reset_parent,
 .update_input=ssx3_native_ui_input_fe_update,.draw=ssx3_fe_ui_context_draw_screens,.handle_command=command,
 .menu_query=popup_query,.menu_notify=popup_notice,.pair_query=selector_query,.selector_query=selector_query,.pre_screen_input=video_pre_input};
static int open_video(struct ssx3_fe_game_options *o,int *error)
{
 if(o->video){*error=EBUSY;return 0;}struct options_video *v=calloc(1,sizeof *v);if(!v){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&v->context,o->context.base.engine);v->owner=o;v->context.base.parent=&o->context.base;
 v->context.base.identity=27;v->context.base.ops=&video_ops;v->context.base.allocation_owner=&o->frontend->context_owner;
 v->context.base.destroy_allocation=video_destroy;o->video=v;
 enum ssx3_ui_engine_status status=ssx3_ui_engine_register_modal(o->context.base.engine,&v->context.base);
 if(status!=SSX3_UI_ENGINE_OK){*error=status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;}return 1;
}
static int parent(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_fe_game_options *o=(void *)base;
 if(event!=22||!child)return 1;
 if(child->identity==(int32_t)ssx3_ui_name_id("24screen_position")){
  if(!o->position||child!=&o->position->context.base){*error=EINVAL;return 0;}
  struct ssx3_native_first_state_process *p=o->frontend->process;struct ssx3_game_configuration *config=NULL;
  if(!ssx3_game_services_configuration(p->services,&config,error))return 0;
  if(o->position->accepted){
   uint32_t bits=((uint32_t)(uint8_t)o->position->x<<16)|((uint32_t)(uint8_t)o->position->y<<8);
   config->current.values=(config->current.values&UINT32_C(0xff0000ff))|bits;
   p->settings_dirty[0]=1;ssx3_game_configuration_store(config);return 1;
  }
  if(!p->renderer||!p->renderer->owner){*error=EINVAL;return 0;}
  uint8_t xb=(uint8_t)(config->current.values>>16),yb=(uint8_t)(config->current.values>>8);int8_t x,y;
  memcpy(&x,&xb,1);memcpy(&y,&yb,1);ssx3_native_renderer_set_viewport_offset(p->renderer->owner,x,y);ssx3_game_configuration_store(config);return 1;
 }
 if(child->identity!=(int32_t)ssx3_ui_name_id("111resetopts")){struct ssx3_game_configuration *config=NULL;
  if(!ssx3_game_services_configuration(o->frontend->process->services,&config,error))return 0;
  ssx3_game_configuration_store(config);return 1;}
 if(!o->reset||child!=&o->reset->context.base){*error=EINVAL;return 0;}
 if(!o->reset->accepted){struct ssx3_game_configuration *config=NULL;
  if(!ssx3_game_services_configuration(o->frontend->process->services,&config,error))return 0;
  ssx3_game_configuration_store(config);return 1;}
 struct ssx3_native_first_state_process *p=o->frontend->process;struct ssx3_game_configuration *config=NULL;
 if(!ssx3_game_services_configuration(p->services,&config,error))return 0;
 if(!o->reset_phase){
  if(!p->process_context||!p->process_context->system_manager){*error=EINVAL;return 0;}
  int mode=p->process_context->system_manager->video_mode;uint32_t flags=config->current.flags;
  if(mode==2)flags=(flags&UINT32_C(0xffdfffff))|UINT32_C(0x00100000);
  else if(mode==1)flags=(flags&UINT32_C(0xffefffff))|UINT32_C(0x00200000);
  else flags&=UINT32_C(0xffcfffff);
  config->current.flags=ssx3_host_language_flags((flags&UINT32_C(0xd237ffff))|UINT32_C(0x12000000),0);
  config->current.values&=UINT32_C(0xff0000ff);ssx3_game_configuration_store(config);
  p->settings_dirty[0]=1;o->reset_phase=1;
 }
 if(o->reset_phase==1){struct ssx3_ui_object *control=find(o,"4lb");
  if(control){if(!control->definition||control->definition->node_kind!=2){*error=EINVAL;return 0;}
   struct ssx3_ui_selector *selector=(void *)control;unsigned index=(config->current.flags>>19)&1u;
   ssx3_ui_selector_select(selector,(uint8_t)index);}
  o->reset_phase=2;
 }
 if(o->reset_phase==2){if(!p->audio||!p->audio->owner){*error=EINVAL;return 0;}
  int native=ssx3_native_sound_context_reload_language_attempt(p->audio->owner,&o->reload_timer_wait);if(native){*error=native;return 0;}o->reset_phase=3;}
 if(o->reset_phase==3){ssx3_game_configuration_store(config);o->reset_phase=0;}
 return 1;
}

/* Retain the actual modal notification while existing speech callbacks hold
 * native stream loans. The UI engine preserves depth/list effects once; this
 * owner resumes only its already-admitted reset phase. Other EBUSY results
 * remain real failures rather than successful completion. */
static int parent_operation(struct ssx3_ui_context *base,struct ssx3_ui_context *child,
 uint32_t event,int *complete,int *error)
{
 if(!complete||!error)return 0;*complete=0;
 struct ssx3_fe_game_options *owner=(void *)base;owner->reload_timer_wait=0;
 if(parent(base,child,event,error)){*complete=1;return 1;}
 if(event!=0x16u||*error!=EBUSY||owner->reset_phase!=2||!owner->reset||
    child!=&owner->reset->context.base||!owner->frontend->process->audio||
    !owner->frontend->process->audio->owner)return 0;
 if(!owner->reload_timer_wait)return 0;
 *error=0;return 1;
}
