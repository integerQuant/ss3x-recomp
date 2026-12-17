#include "frontend/options/controller_options.h"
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
#include "frontend/ui/selector.h"
#include "frontend/ui/text.h"
#include "services/process/game_process_input.h"
#include "input/process_input.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>

struct controller_reset;
struct ssx3_fe_controller_options {
 struct ssx3_fe_ui_context context;struct ssx3_fe_controller_options **slot;
 struct ssx3_native_first_state *frontend;struct ssx3_ui_screen *screen;
 struct ssx3_ui_context *return_context;struct controller_reset *reset;
 unsigned activate_phase,return_phase,selector_phase;
 int32_t rumble_timer[2];uint8_t rumble_flags,motors_owned;
};
struct controller_reset {struct ssx3_fe_ui_context context;struct ssx3_fe_controller_options *parent;struct ssx3_ui_screen *screen;int accepted;};
static const struct ssx3_ui_context_ops options_ops,reset_ops;
static int close_reset(struct ssx3_fe_controller_options *,int *);
static int motors(struct ssx3_fe_controller_options *,unsigned,float,float,int *);
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_controller_options *o=(void *)base;if(!o||!o->frontend||owner!=&o->frontend->context_owner)return 0;int e=0;struct ssx3_fe_controller_options *v=o;return ssx3_fe_controller_options_close(&v,&e);}
int ssx3_fe_controller_options_construct(struct ssx3_fe_controller_options **slot,struct ssx3_native_first_state *f,int *error)
{
 if(!error)return 0;*error=0;if(!slot||(*slot&&!(*slot)->context.base.registered)||!f||!f->ui_engine||!f->process){*error=EINVAL;return 0;}
 struct ssx3_fe_controller_options *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&o->context,f->ui_engine);o->frontend=f;o->slot=slot;o->context.base.identity=31;
 o->context.base.ops=&options_ops;o->context.base.allocation_owner=&f->context_owner;o->context.base.destroy_allocation=destroy;*slot=o;
 f->process->settings_dirty[3]=0;return 1;
}
struct ssx3_ui_context *ssx3_fe_controller_options_ui(struct ssx3_fe_controller_options *o)
{return o?&o->context.base:NULL;}
int ssx3_fe_controller_options_close(struct ssx3_fe_controller_options **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}struct ssx3_fe_controller_options *o=*slot;if(!o)return 1;
 if(o->context.base.registered){*error=EBUSY;return 0;}if(!close_reset(o,error))return 0;
 for(unsigned i=0;i<2;i++)if((o->motors_owned&(1u<<i))&&!motors(o,i,0,0,error))return 0;
 ssx3_ui_context_close(&o->context.base);if(o->slot&&*o->slot==o)*o->slot=NULL;free(o);*slot=NULL;return 1;
}
static struct ssx3_ui_object *find(struct ssx3_fe_controller_options *o,const char *name)
{return o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id(name)):NULL;}
static int text_key(struct ssx3_ui_object *object,const char *key,int *error)
{
 if(!object)return 1;if(!object->definition||object->definition->node_kind!=7){*error=EINVAL;return 0;}
 ((struct ssx3_ui_text *)object)->text_key=ssx3_ui_name_id(key);object->flags&=~UINT32_C(4);return 1;
}
static void visible(struct ssx3_fe_controller_options *o,const char *name,int value)
{struct ssx3_ui_object *v=find(o,name);if(v)ssx3_ui_object_set_visible(v,value);}
static void diagram(struct ssx3_fe_controller_options *o,int use_default)
{
 visible(o,"CtrlXBOX_default",use_default);visible(o,"default text",use_default);
 visible(o,"CtrlXBOX_pro",!use_default);visible(o,"pro text",!use_default);
}
/* 909A0 preserves each original stored PC24 stage before motor publication. */
static int motors(struct ssx3_fe_controller_options *o,unsigned player,float left,float right,int *error)
{
 struct ssx3_native_game_process_context *p=o->frontend->process->process_context;
 if(!p||!p->engine||!p->engine->input){*error=ENODEV;return 0;}
 double v=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(left),0.9133333563804626f);
 float a=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(v,18.518518447875977f));
 if(ssx3_native_original_compare_f32(0.0f,a)==SSX3_NUM_GREATER)a=0.0f;
 float b=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(right),0.9916666746139526f));
 float motor[2];const float divs[2]={972.22222900390625f,3888.888916015625f};
 const float offsets[2]={0.1f,0.5f},other[2]={0.5f,80.0f};
 for(unsigned i=0;i<2;i++){
  v=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(a),divs[i]);
  float x=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(v,offsets[i]));
  v=ssx3_native_pc24_sub_extended(b,other[i]);
  float y=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(v,200.0f));
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(x,y);
  float z=order==SSX3_NUM_GREATER?x:y;
  motor[i]=ssx3_native_original_compare_f32(0.0f,z)==SSX3_NUM_GREATER?0.0f:z;
 }
 if(!ssx3_native_process_input_set_motors(p->engine->input,player,motor[0],motor[1],error))return 0;
 if(left!=0.0f||right!=0.0f)o->motors_owned|=(uint8_t)(1u<<player);else o->motors_owned&=(uint8_t)~(1u<<player);return 1;
}
static int refresh(struct ssx3_fe_controller_options *o,int *error)
{
 static const char *const names[]={"1lb","2lb","3lb","4lb"};
 for(unsigned i=0;i<4;i++){
  struct ssx3_ui_object *v=find(o,names[i]);if(!v)continue;
  if(!v->definition||v->definition->node_kind!=2){*error=EINVAL;return 0;}
  int rumble;int32_t scheme;if(!ssx3_game_services_controller_options_get(o->frontend->process->services,i%2,&rumble,&scheme,error))return 0;
  struct ssx3_ui_selector *selector=(void *)v;uint32_t value=i<2?(uint32_t)rumble:(uint32_t)scheme;
  for(unsigned j=0;j<selector->count;j++)if(selector->entries[j].value==value){ssx3_ui_selector_select(selector,(uint8_t)j);break;}
  if(i==2)diagram(o,scheme==0);
 }
 return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_controller_options *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;
 if(!o->activate_phase){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,ssx3_ui_name_id("22control"),p->ui_object_initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;return 0;}o->activate_phase=1;}
 if(o->activate_phase==1){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
  o->rumble_timer[0]=o->rumble_timer[1]=0;o->activate_phase=2;}
 static const char *const names[]={"1lb","2lb","3lb","4lb"};
 static const char *const keys[]={"kT_CMNOff","kT_CMNOn","kT_20PresetDefault","kT_OVRCMNPro"};
 while(o->activate_phase==2&&o->selector_phase<8){unsigned i=o->selector_phase/2,j=o->selector_phase%2;struct ssx3_ui_object *v=find(o,names[i]);
  if(v){if(!v->definition||v->definition->node_kind!=2){*error=EINVAL;return 0;}
   if(!ssx3_ui_selector_add_locale((void *)v,ssx3_ui_name_id(keys[(i<2?0:2)+j]),j,error))return 0;}
  ++o->selector_phase;}
 if(o->activate_phase==2){struct ssx3_game_configuration *config=NULL;if(!ssx3_game_services_configuration(p->services,&config,error))return 0;
  struct ssx3_ui_object *trigger=ssx3_ui_graph_find(&o->screen->graph,0x0bc51fe1);
  struct ssx3_ui_object *grab=ssx3_ui_graph_find(&o->screen->graph,0x0bc514d8);
  struct ssx3_ui_object *boost=ssx3_ui_graph_find(&o->screen->graph,0x0bc51498);
  if(ssx3_ui_text_is(trigger)&&ssx3_ui_text_is(grab)){
   ((struct ssx3_ui_text *)trigger)->text_key=((struct ssx3_ui_text *)grab)->text_key;
   trigger->flags&=~UINT32_C(4);
  }
  if(!text_key(boost,"kT_CMNBoostTweak",error))return 0;
  if(((config->current.flags>>22)&7u)==3){visible(o,"help_vibrationSP",1);visible(o,"help_controllerSP",1);visible(o,"title configure controllerSP",1);
   visible(o,"help_vibration",0);visible(o,"help_controller",0);visible(o,"title configure controller",0);
   if(!text_key(find(o,"controller1p"),"kT_22Controller1PXBOX",error)||!text_key(find(o,"controller2p"),"kT_22Controller2PXBOX",error))return 0;}
  /*91D58/91EAE retains kind4 and invokes its configuration restore+4. */
  ssx3_game_configuration_restore(config);o->activate_phase=3;}
 if(o->activate_phase==3){if(!motors(o,0,0,0,error))return 0;o->activate_phase=4;}
 if(o->activate_phase==4){if(!motors(o,1,0,0,error))return 0;o->activate_phase=5;}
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
{
 if(!error)return 0;*error=0;struct ssx3_fe_controller_options *o=(void *)base;
 if(!motors(o,0,0,0,error)||!motors(o,1,0,0,error))return 0;
 ssx3_ui_context_close_screens(base);o->screen=NULL;o->activate_phase=0;o->selector_phase=0;return 1;
}
static int update_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 if(!ssx3_native_ui_input_fe_update(input,base))return 0;
 struct ssx3_fe_controller_options *o=(void *)base;int error=0;
 for(unsigned i=0;i<2;i++)if(o->rumble_flags&(1u<<i)){
  if(o->rumble_timer[i]>0)--o->rumble_timer[i];else{
   if(!motors(o,i,0,0,&error)){if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;}
   o->rumble_flags&=(uint8_t)~(1u<<i);o->rumble_timer[i]=0;}}
 return 1;
}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *screen,uint32_t v)
{(void)b;(void)screen;(void)v;return 0;}
static int query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{
 (void)index;if(!answer||!error)return 0;*error=0;*answer=0x101;struct ssx3_fe_controller_options *o=(void *)b;
 if(code==5&&v&&v->definition&&v->definition->node_kind==3){unsigned selected=((struct ssx3_ui_menu *)v)->selected_index;
  if(selected==2||selected==3){int rumble;int32_t scheme;if(!ssx3_game_services_controller_options_get(o->frontend->process->services,selected-2,&rumble,&scheme,error))return 0;diagram(o,scheme==0);}}
 else if(code==6)*answer=0;else if(code==9)*answer=0x100;return 1;
}
static int pair_query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t *answer,int *error)
{(void)b;(void)v;if(!answer||!error)return 0;*error=0;*answer=code?0x100:0;return 1;}
static int selector_query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t *answer,int *error)
{(void)b;(void)v;(void)code;if(!answer||!error)return 0;*error=0;*answer=0x101;return 1;}
static int reset_destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct controller_reset *r=(void *)base;if(!r||!r->parent||owner!=&r->parent->frontend->context_owner||base->registered)return 0;
 struct ssx3_fe_controller_options *parent=r->parent;ssx3_ui_context_close(base);if(parent->reset==r)parent->reset=NULL;free(r);return 1;}
static int reset_activate(struct ssx3_ui_context *base,int *error)
{
 struct controller_reset *r=(void *)base;base->identity=(int32_t)ssx3_ui_name_id("111resetopts");
 enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&r->screen,base,ssx3_ui_name_id("111resetopts"),r->parent->frontend->process->ui_object_initial);
 if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;return 0;}
 if(ssx3_ui_event_enqueue(&r->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}return 1;
}
static int reset_query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)b;(void)v;(void)index;if(!answer||!error)return 0;*error=0;*answer=code>=7&&code<=9?0x100:0x101;return 1;}
static int reset_notice(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;if(!object||code!=5)return 1;struct controller_reset *r=(void *)base;
 if(object->identifier==ssx3_ui_name_id("yes"))r->accepted=1;else if(object->identifier==ssx3_ui_name_id("no"))r->accepted=0;else return 1;
 enum ssx3_ui_engine_status st=ssx3_ui_engine_request_close_primary(base->engine,1);if(st!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}return 1;
}
static int reset_close(struct ssx3_ui_context *base,int *error)
{if(!error)return 0;*error=0;ssx3_ui_context_close_screens(base);((struct controller_reset *)base)->screen=NULL;return 1;}
static int reset_parent(struct ssx3_ui_context *b,struct ssx3_ui_context *child,uint32_t event,int *error)
{(void)b;(void)child;(void)event;if(!error)return 0;*error=0;return 1;}
static const struct ssx3_ui_context_ops reset_ops={.activate=reset_activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,
 .close_screens=reset_close,.parent_notify=reset_parent,.update_input=ssx3_native_ui_input_fe_update,.draw=ssx3_fe_ui_context_draw_screens,
 .handle_command=command,.menu_query=reset_query,.menu_notify=reset_notice,.pair_query=selector_query,.selector_query=selector_query};
static int close_reset(struct ssx3_fe_controller_options *o,int *error)
{if(!o->reset)return 1;if(o->reset->context.base.registered){*error=EBUSY;return 0;}if(!reset_destroy(&o->frontend->context_owner,&o->reset->context.base)){*error=EIO;return 0;}return 1;}
static int open_reset(struct ssx3_fe_controller_options *o,int *error)
{
 if(o->reset){*error=EBUSY;return 0;}struct controller_reset *r=calloc(1,sizeof *r);if(!r){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&r->context,o->context.base.engine);r->parent=o;r->context.base.parent=&o->context.base;r->context.base.ops=&reset_ops;
 r->context.base.allocation_owner=&o->frontend->context_owner;r->context.base.destroy_allocation=reset_destroy;o->reset=r;
 enum ssx3_ui_engine_status st=ssx3_ui_engine_register_modal(o->context.base.engine,&r->context.base);if(st!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}return 1;
}
static int parent(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_fe_controller_options *o=(void *)base;
 if(event==21)return motors(o,0,0,0,error)&&motors(o,1,0,0,error);
 if(event==22&&child&&child->identity==(int32_t)ssx3_ui_name_id("111resetopts")){
  if(!o->reset||child!=&o->reset->context.base){*error=EINVAL;return 0;}
  if(o->reset->accepted){if(!ssx3_game_services_controller_options_reset(o->frontend->process->services,error)||!refresh(o,error))return 0;o->frontend->process->settings_dirty[3]=1;}}
 return 1;
}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;if(!object)return 1;struct ssx3_fe_controller_options *o=(void *)base;
 if(code==9){static const char *const names[]={"1lb","2lb","3lb","4lb"};unsigned i;
  for(i=0;i<4;i++)if(object->identifier==ssx3_ui_name_id(names[i]))break;
  if(i<4){if(!object->definition||object->definition->node_kind!=2){*error=EINVAL;return 0;}
   struct ssx3_ui_selector *sel=(void *)object;if(sel->selected>=sel->count){*error=EINVAL;return 0;}
   uint32_t value=sel->entries[sel->selected].value;unsigned player=i%2;
   if(!ssx3_game_services_controller_options_set(o->frontend->process->services,player,i>=2,(int32_t)value,error))return 0;
   if(i<2){int enabled;int32_t scheme;if(!ssx3_game_services_controller_options_get(o->frontend->process->services,player,&enabled,&scheme,error))return 0;
    if(!motors(o,player,enabled?10.0f:0.0f,enabled?10.0f:0.0f,error))return 0;
    if(enabled){o->rumble_timer[player]=60;o->rumble_flags|=(uint8_t)(1u<<player);}}
   else diagram(o,value==0);}
  o->frontend->process->settings_dirty[3]=1;return 1;}
 if(code==7)return open_reset(o,error);
 if(code==6){if(!o->return_phase){if(!ssx3_game_services_commit_current_selection(o->frontend->process->services,error))return 0;o->return_phase=1;}
  if(o->return_phase==1){if(!ssx3_fe_delegate_create_back(o->frontend,base,object->command,&o->return_context,error))return 0;o->return_phase=2;}
  if(o->return_phase==2&&o->return_context){enum ssx3_ui_engine_status st=ssx3_ui_engine_register_primary(base->engine,o->return_context);
   if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EINVAL;return 0;}o->return_phase=3;}return 1;}
 return 1;
}
static const struct ssx3_ui_context_ops options_ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,
 .close_screens=close_screens,.parent_notify=parent,.update_input=update_input,.draw=ssx3_fe_ui_context_draw_screens,
 .handle_command=command,.menu_query=query,.menu_notify=notice,.pair_query=pair_query,.selector_query=selector_query};
