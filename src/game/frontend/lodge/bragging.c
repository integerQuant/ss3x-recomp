#include "frontend/lodge/bragging.h"
#include "frontend/lodge/brag_player.h"
#include "frontend/lodge/brag_values.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/menus/context_factory.h"
#include "frontend/startup/owner.h"
#include "services/process/game_process_context.h"
#include "services/game/game_services.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/input.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/selector.h"
#include "frontend/ui/text.h"
#include "frontend/ui/controller_overlay.h"
#include "rendering/renderer/internal.h"
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
struct ssx3_fe_bragging {
 struct ssx3_fe_ui_context context;struct ssx3_fe_bragging **slot;
 struct ssx3_native_first_state *frontend;struct ssx3_ui_screen *screen;
 struct ssx3_fe_brag_player player[2];struct ssx3_ui_context *successor;
 const uint8_t *rows;unsigned row_count,phase,return_phase;int activation_error,return_error;
};
static const struct ssx3_ui_context_ops ops;
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_bragging *o=(void *)base;if(!o||!o->frontend||owner!=&o->frontend->context_owner)return 0;
 int error=0;struct ssx3_fe_bragging *local=o;return ssx3_fe_bragging_close(&local,&error);}
int ssx3_fe_bragging_construct(struct ssx3_fe_bragging **slot,struct ssx3_native_first_state *f,int *error)
{
 if(!error)return 0;*error=0;
 if(!slot||(*slot&&!(*slot)->context.base.registered)||!f||!f->process||!f->ui_engine||!f->process->services||!f->process->selected_cursor){*error=EINVAL;return 0;}
 struct ssx3_fe_bragging *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&o->context,f->ui_engine);o->slot=slot;o->frontend=f;
 o->context.base.identity=21;o->context.base.ops=&ops;o->context.base.allocation_owner=&f->context_owner;o->context.base.destroy_allocation=destroy;
 *f->process->selected_cursor=-1;*slot=o;return 1;
}
struct ssx3_ui_context *ssx3_fe_bragging_context(struct ssx3_fe_bragging *o){return o?&o->context.base:NULL;}
int ssx3_fe_bragging_close(struct ssx3_fe_bragging **slot,int *error)
{
 if(!slot||!error)return 0;*error=0;struct ssx3_fe_bragging *o=*slot;if(!o)return 1;
 if(o->context.base.registered){*error=EBUSY;return 0;}
 if(o->successor&&o->return_phase<3){
  if(o->successor->registered||!ssx3_ui_context_retire(o->successor)){*error=EBUSY;return 0;}
  o->successor=NULL;
 }
 ssx3_ui_context_close(&o->context.base);if(o->slot&&*o->slot==o)*o->slot=NULL;free(o);*slot=NULL;return 1;
}
static struct ssx3_ui_object *node(struct ssx3_fe_bragging *o,const char *name)
{return o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id(name)):NULL;}
static int action(struct ssx3_fe_bragging *o,const char *name,int *error)
{const struct ssx3_ui_action *a=ssx3_ui_action_by_id(&o->screen->actions,ssx3_ui_name_id(name));
 if(a&&a->number!=UINT16_MAX&&ssx3_ui_event_enqueue(&o->screen->events,a->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}return 1;}
static const uint8_t *rows_for_event(int8_t event,unsigned *count)
{
 static const uint8_t a[]={0,1,2,3,4,5},b[]={1,2,3,4,5,6,7},c[]={1,2,3,4,5};
 if(event==0){*count=6;return a;}if(event==4){*count=5;return c;}
 if(event==1||event==2||event==3||event==5){*count=7;return b;}*count=0;return NULL;
}
static int selected_character_name(struct ssx3_fe_bragging *o,unsigned player,const char **name,int *error)
{
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(o->frontend->process->services,&characters,error))return 0;
 unsigned active=0;for(unsigned i=0;i<6;i++){
  unsigned index=characters->active_selections[i];if(index>=6){*error=EINVAL;return 0;}
  int32_t controller;if(!ssx3_game_services_selection_controller(o->frontend->process->services,index,&controller,error))return 0;
  if(controller>=0){if(active++==player){*name=ssx3_character_selected_name(characters,i);if(!*name){*error=ENODATA;return 0;}return 1;}}
 }
 *error=ENODATA;return 0;
}
static int set_ascii(struct ssx3_ui_object *object,const char *value,int *error)
{
 if(!object||!object->definition||object->definition->node_kind!=7){*error=EINVAL;return 0;}
 uint16_t text[128];size_t n=0;while(value[n]&&n<127){text[n]=(uint16_t)(int16_t)(int8_t)value[n];n++;}
 if(value[n]){*error=EOVERFLOW;return 0;}text[n]=0;struct ssx3_ui_text *t=(void *)object;t->text_key=0;
 return ssx3_ui_text_set_wide(t,text,n,&ssx3_native_process_ui_text.separator,error);
}
static int configure(struct ssx3_ui_context *base,struct ssx3_ui_object *v,int *error)
{
 if(!error)return 0;*error=0;if(!v){*error=EINVAL;return 0;}struct ssx3_fe_bragging *o=(void *)base;
 for(unsigned p=0;p<2;p++){
  char name[20];snprintf(name,sizeof name,"%uMenu",p+1);
  if(v->identifier==ssx3_ui_name_id(name)){
   if(!v->definition||v->definition->node_kind!=3){*error=EINVAL;return 0;}
   o->player[p].menu=NULL;if(!ssx3_ui_node_set_active(v,1,error))return 0;
   o->player[p].menu=(void *)v;v->flags|=1u;((struct ssx3_ui_menu *)v)->menu_flags|=1u;return 1;}
  snprintf(name,sizeof name,"player%u info",p+1);if(v->identifier==ssx3_ui_name_id(name)){o->player[p].info=v;return 1;}
  snprintf(name,sizeof name,"Player%u title",p+1);int label=v->identifier==ssx3_ui_name_id(name);
  snprintf(name,sizeof name,"Player%u name",p+1);label|=v->identifier==ssx3_ui_name_id(name);
  if(label){const char *value=NULL;if(!selected_character_name(o,p,&value,error))return 0;return set_ascii(v,value,error);}
  for(unsigned i=0;i<8;i++){snprintf(name,sizeof name,"%u%u",p+1,i+1);
   if(v->identifier==ssx3_ui_name_id(name)){
    if(!v->definition||v->definition->node_kind!=2){*error=EINVAL;return 0;}
    o->player[p].selectors[i]=(void *)v;v->flags&=~UINT32_C(1);v->command=p;((struct ssx3_ui_selector *)v)->style|=0x20u;return 1;}}
 }
 return 1;
}
static void visible(struct ssx3_fe_bragging *o,const char *name,int value)
{struct ssx3_ui_object *v=node(o,name);if(v)ssx3_ui_object_set_visible(v,value);}
/* 9A0F0 hides the real unused rows and their authored decorations. */
static void hide_unused(struct ssx3_fe_bragging *o,struct ssx3_fe_brag_player *p)
{
 for(unsigned i=0;i<8;i++)if(!(p->row_mask&(1u<<i))&&p->selectors[i]){
  struct ssx3_ui_object *v=&p->selectors[i]->object;v->flags|=0x20u;ssx3_ui_object_set_visible(v,0);
  char name[32];static const char *const patterns[]={"%uarrw_left","%uarrw_right","%uarrw_left1","%uarrw_right1"};
  for(unsigned j=0;j<4;j++){snprintf(name,sizeof name,patterns[j],i);visible(o,name,0);}
  snprintf(name,sizeof name,"%u",i+1);visible(o,name,0);
  snprintf(name,sizeof name,"box%u",i+1);visible(o,name,0);
  snprintf(name,sizeof name,"w1%u",i+1);visible(o,name,0);
  snprintf(name,sizeof name,"w2%u",i+1);visible(o,name,0);
 }
}
static int add_choice(struct ssx3_ui_selector *s,const char *text,uint32_t value,int localized,int *error)
{return localized?ssx3_ui_selector_add_locale(s,ssx3_ui_name_id(text),value,error):ssx3_ui_selector_add_literal(s,text,value,error);}
static int fill_selector(struct ssx3_ui_selector *s,unsigned kind,uint32_t selected,int *error)
{
 if(!s){*error=EINVAL;return 0;}ssx3_ui_selector_clear(s);
 if(kind==0){static const char *const names[]={"kT_CMNOff","5s","10s","15s","20s"};
  static const uint32_t values[]={0,5,10,15,20};
  for(unsigned i=0;i<5;i++)if(!add_choice(s,names[i],values[i],i==0,error))return 0;
 }else if(kind==7){static const char *const names[]={"kT_CMNOff","3000","5000","10000","15000"};
  static const uint32_t values[]={0,3000,5000,10000,15000};
  for(unsigned i=0;i<5;i++)if(!add_choice(s,names[i],values[i],i==0,error))return 0;
 }else if(kind<=6){if(!add_choice(s,"kT_CMNNo",0,1,error)||!add_choice(s,"kT_CMNYes",1,1,error))return 0;}
 else {*error=EINVAL;return 0;}
 unsigned index=0;for(unsigned i=0;i<s->count;i++)if(s->entries[i].value==selected){index=i;break;}
 ssx3_ui_selector_select(s,(uint8_t)index);return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_bragging *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;
 if(o->activation_error){*error=o->activation_error;return 0;}
 if(!o->phase){enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,ssx3_ui_name_id("65bragrights"),p->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EIO;goto failed;}o->phase=1;}
 if(o->phase==1){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;goto failed;}
  if(base->state_flags&0x10u){ssx3_fe_brag_player_set_ready(&o->player[0],0);ssx3_fe_brag_player_set_ready(&o->player[1],0);}o->phase=2;}
 if(o->phase==2){int8_t event;if(!ssx3_game_services_mode_current_event(p->services,&event,error))goto failed;
  o->rows=rows_for_event(event,&o->row_count);uint32_t mask=o->row_count?(1u<<o->row_count)-1u:0;
  for(unsigned player=0;player<2;player++){o->player[player].row_mask=mask;hide_unused(o,&o->player[player]);}
  static const char *const labels[]={"kT_OVRCMNGiveHeadStart","kT_FEGiveFullBoost","kT_OVRCMNGiveFastRec","kT_OVRCMNTakeNoUber","kT_OVRCMNTakeLeakAd","kT_OVRCMNTakeBaseChar","kT_OVRCMNTakeHalfPts","kT_OVRCMNStartInHole"};
  for(unsigned row=0;row<o->row_count;row++){
   char name[8];snprintf(name,sizeof name,"%u",row+1);struct ssx3_ui_object *label=node(o,name);
   if(label){if(!label->definition||label->definition->node_kind!=7){*error=EINVAL;goto failed;}
    ((struct ssx3_ui_text *)label)->text_key=ssx3_ui_name_id(labels[o->rows[row]]);label->flags&=~UINT32_C(4);}
   for(unsigned player=0;player<2;player++)if(!fill_selector(o->player[player].selectors[row],o->rows[row],
      (uint32_t)ssx3_fe_brag_value_get(&p->frontend_rules,player,o->rows[row]),error))goto failed;
  }
  visible(o,"ongroup",0);o->phase=3;}
 return 1;
failed:o->activation_error=*error?*error:EIO;return 0;
}
static int update_wait(struct ssx3_fe_bragging *o,int *error)
{
 if(o->player[0].ready&&!o->player[1].ready)return action(o,"wait 2",error);
 if(!o->player[0].ready&&o->player[1].ready)return action(o,"wait 1",error);
 return 1;
}
static int transition(struct ssx3_ui_context *base,int request,int *complete,int *error)
{(void)base;(void)request;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static int poll(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static int apply(struct ssx3_ui_context *base,int value,int *error)
{
 (void)value;struct ssx3_fe_bragging *o=(void *)base;
 if(base->first_screen&&!ssx3_ui_screen_set_active(base->first_screen,1,error))return 0;
 if(!update_wait(o,error))return 0;ssx3_fe_brag_player_refresh(&o->player[0]);ssx3_fe_brag_player_refresh(&o->player[1]);return 1;
}
static void deactivate(struct ssx3_ui_context *base,int value){(void)base;(void)value;}
static int close_screens(struct ssx3_ui_context *base,int *error)
{if(!error)return 0;*error=0;struct ssx3_fe_bragging *o=(void *)base;ssx3_ui_context_close_screens(base);o->screen=NULL;
 memset(o->player,0,sizeof o->player);o->phase=0;return 1;}
static int parent(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t code,int *error)
{(void)base;(void)child;(void)code;if(!error)return 0;*error=0;return 1;}
static int command(struct ssx3_ui_context *base,struct ssx3_ui_screen *screen,uint32_t value)
{(void)base;(void)screen;(void)value;return 0;}
static int query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{
 (void)index;if(!answer||!error)return 0;*error=0;struct ssx3_fe_bragging *o=(void *)base;
 if(code==5){int p=o->player[0].menu&&&o->player[0].menu->group.object==object?0:
  o->player[1].menu&&&o->player[1].menu->group.object==object?1:-1;
  if(p<0){*error=EINVAL;return 0;}ssx3_fe_brag_player_refresh(&o->player[p]);}
 if(code==6){*answer=o->player[0].ready&&o->player[1].ready?0x101u:1u;return 1;}
 *answer=(code==8||code==9)?0x100u:0x101u;return 1;
}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_fe_bragging *o=(void *)base;
 if(o->return_error){*error=o->return_error;return 0;}
 if(code==1||code==2){if(!object||object->command>=2){*error=EINVAL;return 0;}
  ssx3_fe_brag_player_refresh(&o->player[object->command]);return 1;}
 if(code==9){if(!object||object->command>=2||!object->definition||object->definition->node_kind!=2){*error=EINVAL;return 0;}
  unsigned player=object->command;int row=ssx3_fe_brag_player_find(&o->player[player],object);
  if(row<0||(unsigned)row>=o->row_count){*error=EINVAL;return 0;}
  struct ssx3_ui_selector *s=(void *)object;uint32_t value=s->selected<s->count?s->entries[s->selected].value:0;
  ssx3_fe_brag_value_set(&o->frontend->process->frontend_rules,player,o->rows[row],value);return 1;}
 if(code==5){if(!object){*error=EINVAL;return 0;}
  if(!o->return_phase){for(unsigned player=0;player<2;player++)if(ssx3_fe_brag_player_find(&o->player[player],object)>=0){
    ssx3_fe_brag_player_set_ready(&o->player[player],1);if(!update_wait(o,error))return 0;break;}
   if(!o->player[0].ready||!o->player[1].ready)return 1;o->return_phase=1;}
  if(o->return_phase==1){if(!ssx3_fe_delegate_create_next(o->frontend,base,object->command,&o->successor,error)){o->return_error=*error?*error:EIO;return 0;}
   if(!o->successor){o->return_phase=0;return 1;}o->return_phase=2;}
 }else if(code==6){if(!object){*error=EINVAL;return 0;}
  if(!o->return_phase){
   if(!ssx3_fe_delegate_create_back(o->frontend,base,object->command,&o->successor,error)){o->return_error=*error?*error:EIO;return 0;}o->return_phase=2;}
 }else return 1;
 if(o->return_phase==2&&o->successor){enum ssx3_ui_engine_status status=ssx3_ui_engine_register_primary(base->engine,o->successor);
  if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EINVAL;o->return_error=*error;return 0;}o->return_phase=3;}
 if(code==6&&o->return_phase>=2&&o->return_phase<4){ssx3_fe_brag_values_reset(&o->frontend->process->frontend_rules);o->return_phase=4;}
 return 1;
}
static int update(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_fe_bragging *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;int error=0;
 *p->selected_cursor=-1;if(!ssx3_game_services_ensure(p->services,&error))goto failed;
 if(p->process_context->game_mode.selection.session==2)for(unsigned player=0;player<2;player++){
  int32_t controller=-1;if(!ssx3_game_services_active_controller(p->services,player,&controller,&error))goto failed;
  if(controller!=-1){if(controller<0||controller>=4||!p->actions||!p->actions->controller_slots[controller]||!p->actions->controller_slots[controller]->device){error=ENODEV;goto failed;}
   if(!ssx3_native_controller_has_handle(p->actions->controller_slots[controller]->device)){*p->selected_cursor=controller;break;}}
 }
 for(unsigned player=0;player<2;player++){
  int32_t controller=-1;if(!ssx3_game_services_selection_controller(p->services,player,&controller,&error))goto failed;
  if(controller<0||controller>=4||!input||!input->controllers||!input->controllers[controller]){error=ENODEV;goto failed;}
  int active=0;if(!ssx3_native_ui_input_select_active(input,(unsigned)controller,&active)){error=EIO;goto failed;}
  if(active&&!o->player[player].ready){int consumed=0;
   if(o->player[player].menu&&!ssx3_ui_node_input(&o->player[player].menu->group.object,input,&consumed,&error))goto failed;
  }else if(o->player[player].ready){int pressed=0;if(!ssx3_native_ui_input_action(input,0x7b,&pressed)){error=EIO;goto failed;}
   if(pressed){ssx3_fe_brag_player_set_ready(&o->player[player],0);hide_unused(o,&o->player[player]);
    if(o->player[player].menu&&!ssx3_ui_menu_select_index(o->player[player].menu,0,&error))goto failed;
    char name[4]={(char)('1'+player),'1',0};if(!action(o,name,&error))goto failed;}}
 }
 return 1;
failed:if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{
 struct ssx3_fe_bragging *o=(void *)base;ssx3_fe_ui_context_draw_screens(base,renderer,banks);
 int32_t controller=*o->frontend->process->selected_cursor;
 if(controller!=-1){int error=0;if(controller<0||controller>=32||!ssx3_native_ui_controller_overlay_draw(o->frontend,renderer,banks,1u<<(unsigned)controller,&error))
  if(!renderer->native_error){if(error)renderer->native_error=error;else ssx3_renderer_native_fail(renderer);}}
}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,
 .poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,.parent_notify=parent,
 .update_input=update,.handle_command=command,.draw=draw,.configure_node=configure,.menu_query=query,.menu_notify=notice};
