#include "frontend/options/sound_options.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/menus/context_factory.h"
#include "frontend/startup/owner.h"
#include "services/game/game_configuration.h"
#include "services/game/game_services.h"
#include "services/game/game_music.h"
#include "audio/process/sound_process.h"
#include "audio/process/sound_master_settings.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/slider.h"
#include "frontend/ui/selector.h"
#include "frontend/ui/input.h"
#include <errno.h>
#include <stdlib.h>

struct sound_reset;
struct ssx3_fe_sound_options {
 struct ssx3_fe_ui_context context;struct ssx3_fe_sound_options **slot;
 struct ssx3_native_first_state *frontend;struct ssx3_ui_screen *screen;
 struct ssx3_ui_context *return_context;struct sound_reset *reset;
 unsigned activate_phase,refresh_phase,selector_phase,return_phase,reset_phase;
};
struct sound_reset {struct ssx3_fe_ui_context context;struct ssx3_fe_sound_options *parent;struct ssx3_ui_screen *screen;int accepted;};
static const struct ssx3_ui_context_ops options_ops,reset_ops;
static int close_reset(struct ssx3_fe_sound_options *,int *);
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_sound_options *o=(void *)base;if(!o||!o->frontend||owner!=&o->frontend->context_owner)return 0;int e=0;struct ssx3_fe_sound_options *v=o;return ssx3_fe_sound_options_close(&v,&e);}
int ssx3_fe_sound_options_construct(struct ssx3_fe_sound_options **slot,struct ssx3_native_first_state *f,int *error)
{
 if(!error)return 0;*error=0;if(!slot||!f||!f->ui_engine||!f->process){*error=EINVAL;return 0;}
 if(*slot&&!(*slot)->context.base.registered){*error=EBUSY;return 0;}
 struct ssx3_fe_sound_options *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&o->context,f->ui_engine);o->frontend=f;o->slot=slot;o->context.base.identity=29;
 o->context.base.ops=&options_ops;o->context.base.allocation_owner=&f->context_owner;o->context.base.destroy_allocation=destroy;*slot=o;
 f->process->settings_dirty[1]=0;return 1;
}
struct ssx3_ui_context *ssx3_fe_sound_options_ui(struct ssx3_fe_sound_options *o)
{return o?&o->context.base:NULL;}
int ssx3_fe_sound_options_close(struct ssx3_fe_sound_options **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}struct ssx3_fe_sound_options *o=*slot;if(!o)return 1;
 if(o->context.base.registered){*error=EBUSY;return 0;}if(!close_reset(o,error))return 0;
 ssx3_ui_context_close(&o->context.base);if(o->slot&&*o->slot==o)*o->slot=NULL;free(o);*slot=NULL;return 1;
}
static struct ssx3_ui_object *find(struct ssx3_fe_sound_options *o,const char *name)
{return o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id(name)):NULL;}
/* Gain values and their current dereferencing consumers run on Source.
 * Audio clock callbacks borrow the volume address without reading it; music
 * updates here may perform real file work and must not hold the audio actor. */
static int sound_apply(struct ssx3_fe_sound_options *o,unsigned which,uint32_t flags,int *error)
{
 struct ssx3_native_first_state_process *p=o->frontend->process;
 if(!p->audio||!p->audio->owner||!p->audio->owner->process){*error=EINVAL;return 0;}
 if(p->audio->owner->source_stopped||p->audio->owner->process->retiring){*error=EBUSY;return 0;}
 struct ssx3_sound_master_settings *s=&p->audio->owner->settings;int e=0;
 switch(which){case 0:e=ssx3_sound_settings_option_a(s,(int32_t)(flags&15u));break;
 case 1:e=ssx3_sound_settings_option_b(s,(int32_t)((flags>>8)&15u));break;
 case 2:e=ssx3_sound_settings_option_c(s,(int32_t)((flags>>4)&15u));break;
 case 3:e=ssx3_sound_settings_secondary(s,(uint8_t)((flags>>17)&1u));break;
 case 4:e=ssx3_sound_settings_extra(s,(uint8_t)((flags>>16)&1u));break;
 default:e=EINVAL;break;}if(e){*error=e;return 0;}return 1;
}
/* 900C0 initializes the actual sliders and selectors, and applies the live
 * audio effect after each existing control, preserving its completed prefix. */
static int refresh(struct ssx3_fe_sound_options *o,int *error)
{
 struct ssx3_game_configuration *config=NULL;if(!ssx3_game_services_configuration(o->frontend->process->services,&config,error))return 0;
 static const char *const names[]={"2sl","3sl","4sl","5lb","6lb"};
 while(o->refresh_phase<5){unsigned i=o->refresh_phase;struct ssx3_ui_object *v=find(o,names[i]);
  if(!v){++o->refresh_phase;o->selector_phase=0;continue;}
  if(!v->definition||v->definition->node_kind!=(i<3?6u:2u)){*error=EINVAL;return 0;}
  uint32_t flags=config->current.flags;
  if(i<3){struct ssx3_ui_slider *slider=(void *)v;slider->count=12;slider->value=(int32_t)((flags>>(i==0?0:i==1?8:4))&15u);}
  else {struct ssx3_ui_selector *selector=(void *)v;
   if(!o->selector_phase){if(!o->context.base.engine->locale){*error=ENODATA;return 0;}ssx3_ui_selector_clear(selector);o->selector_phase=1;}
   if(o->selector_phase==1){if(!ssx3_ui_selector_add_locale(selector,ssx3_ui_name_id("kT_CMNOff"),0,error))return 0;o->selector_phase=2;}
   if(o->selector_phase==2){if(!ssx3_ui_selector_add_locale(selector,ssx3_ui_name_id("kT_CMNOn"),1,error))return 0;o->selector_phase=3;}
   if(o->selector_phase==3){ssx3_ui_selector_select(selector,(uint8_t)((flags>>(i==3?17:16))&1u));o->selector_phase=4;}
  }
  if(!sound_apply(o,i,flags,error))return 0;++o->refresh_phase;o->selector_phase=0;
 }
 o->refresh_phase=0;return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_sound_options *o=(void *)base;
 if(!o->activate_phase){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,ssx3_ui_name_id("141advsettings"),o->frontend->process->ui_object_initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;return 0;}o->activate_phase=1;}
 if(o->activate_phase==1){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}o->activate_phase=2;}
 if(o->activate_phase==2){struct ssx3_ui_object *v=find(o,"1lb");if(v){v->flags|=0x20u;ssx3_ui_object_set_visible(v,0);}
  v=find(o,"toggle_box1");if(v)ssx3_ui_object_set_visible(v,0);o->activate_phase=3;}
 if(o->activate_phase==3){if(!refresh(o,error))return 0;o->activate_phase=4;}
 if(o->activate_phase==4){struct ssx3_ui_object *v=find(o,"ongroup");if(v)ssx3_ui_object_set_visible(v,0);o->activate_phase=5;}
 if(o->activate_phase==5){struct ssx3_ui_object *v=find(o,"fegroup");if(v)ssx3_ui_object_set_visible(v,1);o->activate_phase=6;}return 1;
}
static int transition(struct ssx3_ui_context *b,int r,int *complete,int *error)
{(void)b;(void)r;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static int apply(struct ssx3_ui_context *b,int active,int *error)
{(void)active;return !b->first_screen||ssx3_ui_screen_set_active(b->first_screen,1,error);}
static int poll(struct ssx3_ui_context *b,int *complete,int *error)
{(void)b;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static void deactivate(struct ssx3_ui_context *b,int arg){(void)b;(void)arg;}
static int close_screens(struct ssx3_ui_context *base,int *error)
{if(!error)return 0;*error=0;struct ssx3_fe_sound_options *o=(void *)base;ssx3_ui_context_close_screens(base);o->screen=NULL;o->activate_phase=o->refresh_phase=o->selector_phase=0;return 1;}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *s,uint32_t v){(void)b;(void)s;(void)v;return 0;}
static int query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)b;(void)v;(void)index;if(!answer||!error)return 0;*error=0;*answer=code==6?0:code==9?0x100:0x101;return 1;}
static int pair_query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t *answer,int *error)
{(void)b;(void)v;if(!answer||!error)return 0;*error=0;*answer=code?0x100:0;return 1;}
static int selector_query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t *answer,int *error)
{(void)b;(void)v;(void)code;if(!answer||!error)return 0;*error=0;*answer=0x101;return 1;}
static int reset_destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct sound_reset *r=(void *)base;if(!r||!r->parent||owner!=&r->parent->frontend->context_owner||base->registered)return 0;
 struct ssx3_fe_sound_options *parent=r->parent;ssx3_ui_context_close(base);if(parent->reset==r)parent->reset=NULL;free(r);return 1;}
static int reset_activate(struct ssx3_ui_context *base,int *error)
{struct sound_reset *r=(void *)base;base->identity=(int32_t)ssx3_ui_name_id("111resetopts");
 enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&r->screen,base,ssx3_ui_name_id("111resetopts"),r->parent->frontend->process->ui_object_initial);
 if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;return 0;}
 if(ssx3_ui_event_enqueue(&r->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}return 1;}
static int reset_query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)b;(void)v;(void)index;if(!answer||!error)return 0;*error=0;*answer=code>=7&&code<=9?0x100:0x101;return 1;}
static int reset_notice(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{if(!error)return 0;*error=0;if(!object||code!=5)return 1;struct sound_reset *r=(void *)base;
 if(object->identifier==ssx3_ui_name_id("yes"))r->accepted=1;else if(object->identifier==ssx3_ui_name_id("no"))r->accepted=0;else return 1;
 if(ssx3_ui_engine_request_close_primary(base->engine,1)!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}return 1;}
static int reset_close(struct ssx3_ui_context *base,int *error)
{if(!error)return 0;*error=0;ssx3_ui_context_close_screens(base);((struct sound_reset *)base)->screen=NULL;return 1;}
static int reset_parent(struct ssx3_ui_context *b,struct ssx3_ui_context *child,uint32_t event,int *error)
{(void)b;(void)child;(void)event;if(!error)return 0;*error=0;return 1;}
static const struct ssx3_ui_context_ops reset_ops={.activate=reset_activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,
 .close_screens=reset_close,.parent_notify=reset_parent,.update_input=ssx3_native_ui_input_fe_update,.draw=ssx3_fe_ui_context_draw_screens,
 .handle_command=command,.menu_query=reset_query,.menu_notify=reset_notice,.pair_query=selector_query,.selector_query=selector_query};
static int close_reset(struct ssx3_fe_sound_options *o,int *error)
{if(!o->reset)return 1;if(o->reset->context.base.registered){*error=EBUSY;return 0;}if(!reset_destroy(&o->frontend->context_owner,&o->reset->context.base)){*error=EIO;return 0;}return 1;}
static int open_reset(struct ssx3_fe_sound_options *o,int *error)
{if(o->reset){*error=EBUSY;return 0;}struct sound_reset *r=calloc(1,sizeof *r);if(!r){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&r->context,o->context.base.engine);r->parent=o;r->context.base.parent=&o->context.base;r->context.base.ops=&reset_ops;
 r->context.base.allocation_owner=&o->frontend->context_owner;r->context.base.destroy_allocation=reset_destroy;o->reset=r;
 if(ssx3_ui_engine_register_modal(o->context.base.engine,&r->context.base)!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}return 1;}
static int parent(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_fe_sound_options *o=(void *)base;struct ssx3_game_configuration *config=NULL;
 if(!ssx3_game_services_configuration(o->frontend->process->services,&config,error))return 0;
 if(event==22&&child&&child->identity==(int32_t)ssx3_ui_name_id("111resetopts")){
  if(!o->reset||child!=&o->reset->context.base){*error=EINVAL;return 0;}
  if(o->reset->accepted){
   if(!o->reset_phase){config->current.flags=(config->current.flags&UINT32_C(0xffff1aaa))|UINT32_C(0x00071aaa);config->current.values=(config->current.values&~UINT32_C(8))|4u;ssx3_game_configuration_store(config);o->reset_phase=1;}
   while(o->reset_phase<=5){if(!sound_apply(o,o->reset_phase-1,config->current.flags,error))return 0;++o->reset_phase;}
   if(o->reset_phase==6){if(!refresh(o,error))return 0;o->reset_phase=7;}
  }
  o->frontend->process->settings_dirty[1]=1;o->reset_phase=0;
 }
 return 1;
}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;if(!object)return 1;struct ssx3_fe_sound_options *o=(void *)base;
 struct ssx3_game_configuration *config=NULL;if(!ssx3_game_services_configuration(o->frontend->process->services,&config,error))return 0;
 if(code==9){static const char *const names[]={"2sl","3sl","4sl","5lb","6lb"};
  for(unsigned i=0;i<5;i++)if(object->identifier==ssx3_ui_name_id(names[i])){
   if(!object->definition||object->definition->node_kind!=(i<3?6u:2u)){*error=EINVAL;return 0;}
   unsigned shift=i==0?0:i==1?8:i==2?4:i==3?17:16;
   if(i>=3&&((struct ssx3_ui_selector *)object)->selected>=((struct ssx3_ui_selector *)object)->count){*error=EINVAL;return 0;}
   uint32_t mask=i<3?15u:1u,value=i<3?(uint32_t)((struct ssx3_ui_slider *)object)->value:((struct ssx3_ui_selector *)object)->entries[((struct ssx3_ui_selector *)object)->selected].value;
   config->current.flags=(config->current.flags&~(mask<<shift))|((value&mask)<<shift);
   if(!sound_apply(o,i,config->current.flags,error))return 0;break;}
  o->frontend->process->settings_dirty[1]=1;return 1;}
 if(code==7)return open_reset(o,error);
 if(code==6){if(!o->return_phase){ssx3_game_configuration_store(config);o->return_phase=1;}
  while(o->return_phase<=5){if(!sound_apply(o,o->return_phase-1,config->current.flags,error))return 0;++o->return_phase;}
  if(o->return_phase==6){if(!ssx3_fe_delegate_create_back(o->frontend,base,object->command,&o->return_context,error))return 0;o->return_phase=7;}
  if(o->return_phase==7&&o->return_context){if(ssx3_ui_engine_register_primary(base->engine,o->return_context)!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EINVAL;return 0;}o->return_phase=8;}return 1;}
 return 1;
}
static const struct ssx3_ui_context_ops options_ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,
 .close_screens=close_screens,.parent_notify=parent,.update_input=ssx3_native_ui_input_fe_update,.draw=ssx3_fe_ui_context_draw_screens,
 .handle_command=command,.menu_query=query,.menu_notify=notice,.pair_query=pair_query,.selector_query=selector_query};
