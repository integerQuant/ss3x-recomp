#include "services/saves/autosave.h"
#include "frontend/lodge/attributes_screen.h"
#include "frontend/lodge/attributes.h"
#include "frontend/equipment/buy.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/delegate.h"
#include "frontend/menus/context_factory.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "services/game/game_configuration.h"
#include "services/game/game_music.h"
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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_fe_lodge_attributes {struct ssx3_fe_ui_context context;struct ssx3_fe_lodge_attributes **slot;
 struct ssx3_native_first_state *frontend;struct ssx3_ui_screen *screen;struct ssx3_ui_object *menu;
 struct ssx3_lodge_attributes transaction;struct ssx3_fe_buy *buy;struct ssx3_ui_context *successor;
 unsigned phase,transfer,commit_phase;int sticky_error;};
static const struct ssx3_ui_context_ops ops;
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_lodge_attributes *o=(void *)base;if(!o||owner!=&o->frontend->context_owner)return 0;int e=0;return ssx3_fe_lodge_attributes_close(&o,&e);}
struct ssx3_ui_context *ssx3_fe_lodge_attributes_ui(struct ssx3_fe_lodge_attributes *o){return o?&o->context.base:NULL;}
int ssx3_fe_lodge_attributes_construct(struct ssx3_fe_lodge_attributes **slot,struct ssx3_native_first_state *f,int *error)
{
 if(!error)return 0;*error=0;if(!slot||(*slot&&!(*slot)->context.base.registered)||!f||!f->process||!f->ui_engine||!f->fe_delegate||!f->process->selected_cursor){*error=EINVAL;return 0;}
 struct ssx3_fe_lodge_attributes *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}ssx3_fe_ui_context_construct(&o->context,f->ui_engine);o->slot=slot;o->frontend=f;
 o->context.base.identity=41;o->context.base.equipment_category=0;o->context.base.ops=&ops;o->context.base.allocation_owner=&f->context_owner;o->context.base.destroy_allocation=destroy;
 *slot=o;*f->process->selected_cursor=-1;if(!ssx3_fe_ui_delegate_player_controller(f->fe_delegate,0,&o->context.base.controller_mask,error))return 0;
 return ssx3_game_services_lodge_attributes_open(f->process->services,&o->transaction,error);
}
int ssx3_fe_lodge_attributes_close(struct ssx3_fe_lodge_attributes **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}struct ssx3_fe_lodge_attributes *o=*slot;if(!o)return 1;
 if(o->context.base.registered){*error=EBUSY;return 0;}if(!ssx3_fe_buy_close(&o->buy,error))return 0;
 if(o->successor&&o->transfer<3){if(!ssx3_ui_context_retire(o->successor)){*error=EBUSY;return 0;}o->successor=NULL;}
 ssx3_ui_context_close(&o->context.base);if(o->slot&&*o->slot==o)*o->slot=NULL;free(o);*slot=NULL;return 1;
}
static struct ssx3_ui_object *node(struct ssx3_fe_lodge_attributes *o,const char *name)
{return o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id(name)):NULL;}
static int text(struct ssx3_fe_lodge_attributes *o,const char *name,const char *value,int *error)
{struct ssx3_ui_object *v=node(o,name);if(!v)return 1;if(!v->definition||v->definition->node_kind!=7||!o->frontend->process->text_globals){*error=EINVAL;return 0;}
 size_t n=strlen(value);if(n>=128){*error=EOVERFLOW;return 0;}uint16_t wide[128];for(size_t i=0;i<=n;i++)wide[i]=(uint8_t)value[i];((struct ssx3_ui_text *)v)->text_key=0;
 return ssx3_ui_text_set_wide((void *)v,wide,n,&o->frontend->process->text_globals->separator,error);}
static int money(struct ssx3_fe_lodge_attributes *o,const char *node_name,int32_t value,int *error)
{struct ssx3_game_configuration *c=NULL;if(!ssx3_game_services_configuration(o->frontend->process->services,&c,error))return 0;
 unsigned lang=(c->current.flags>>22)&7u;char sep=lang==0?',':lang==2?'.':' ';int prefix=lang!=1&&lang!=3;uint32_t mag=value<0?0u-(uint32_t)value:(uint32_t)value;int32_t signed_mag;memcpy(&signed_mag,&mag,4);
 char raw[16],out[32];snprintf(raw,sizeof raw,"%d",signed_mag);size_t n=0,len=strlen(raw);if(prefix){out[n++]='$';out[n++]=' ';}if(value<0)out[n++]='-';
 for(size_t i=0;i<len;i++){if(i&&(len-i)%3==0)out[n++]=sep;out[n++]=raw[i];}if(!prefix){out[n++]=' ';out[n++]='$';}out[n]=0;return text(o,node_name,out,error);}
static void bars(struct ssx3_fe_lodge_attributes *o)
{
 for(unsigned i=0;i<7;i++){char name[32];int32_t v=o->transaction.original[i];
  snprintf(name,sizeof name,"Vector%u",i);struct ssx3_ui_object *bar=node(o,name);if(bar){float x[3]={ssx3_native_original_div_mul_f32((float)v,55.0f,185.0f),12.0f,0};ssx3_ui_node_set_extent(bar,x);ssx3_ui_object_set_visible(bar,1);}
  snprintf(name,sizeof name,"under%u",i);bar=node(o,name);if(bar){uint32_t sum=(uint32_t)v+(uint32_t)o->transaction.pending[i];int32_t total;memcpy(&total,&sum,4);
   float x[3]={ssx3_native_original_div_mul_f32((float)total,55.0f,185.0f),12.0f,0};ssx3_ui_node_set_extent(bar,x);ssx3_ui_object_set_visible(bar,1);}}
}
static int level(struct ssx3_fe_lodge_attributes *o,unsigned row,int *error)
{
 char name[32],value[32];int32_t v=o->transaction.original[row]+o->transaction.pending[row];
 snprintf(name,sizeof name,"lvl%u",row);snprintf(value,sizeof value,"%d.%d",v/5,(v%5)*2);
 return text(o,name,value,error);
}
static int refresh(struct ssx3_fe_lodge_attributes *o,int *error)
{
 for(unsigned i=0;i<7;i++){char name[32];int32_t price;
  if(!level(o,i,error))return 0;
  snprintf(name,sizeof name,"cost%u",i);if(!ssx3_lodge_attributes_price(&o->transaction,i,&price,error)||!money(o,name,price,error))return 0;
  struct ssx3_ui_object *cost=node(o,name);if(cost&&o->transaction.tier[i]>10)ssx3_ui_object_set_visible(cost,0);
 }
 bars(o);
 return money(o,"AttributeCost",o->transaction.cost,error)&&money(o,"CurrentMoney",o->transaction.credit,error);
}
static int configure(struct ssx3_ui_context *base,struct ssx3_ui_object *v,int *error)
{if(!error)return 0;*error=0;if(!v){*error=EINVAL;return 0;}struct ssx3_fe_lodge_attributes *o=(void *)base;
 if(v->identifier==ssx3_ui_name_id("AttribMenu")){o->menu=v;return 1;}
 if(v->identifier==ssx3_ui_name_id("Buy_yes"))v->command=0;else if(v->identifier==ssx3_ui_name_id("Buy_no"))v->command=1;
 else if(v->identifier==ssx3_ui_name_id("BuyAttributesPrompt")){if(!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}((struct ssx3_ui_text *)v)->text_key=ssx3_ui_name_id("kT_OVRCMNBuyAttributesColon");v->flags&=~UINT32_C(4);}return 1;}
static int activate(struct ssx3_ui_context *b,int *error)
{struct ssx3_fe_lodge_attributes *o=(void *)b;struct ssx3_native_first_state_process *p=o->frontend->process;
 if(o->sticky_error){*error=o->sticky_error;return 0;}
 if(!o->phase){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(b->engine,&o->screen,b,ssx3_ui_name_id("33buyattribs"),p->ui_object_initial);if(st!=SSX3_UI_ENGINE_OK){*error=b->engine->native_error?b->engine->native_error:EIO;goto fail;}o->phase=1;}
 if(o->phase==1){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;goto fail;}o->phase=2;}
 if(o->phase==2){if(!o->menu){*error=ENODATA;goto fail;}if(!refresh(o,error))goto fail;o->phase=3;}
 if(o->phase==3){if(!p->audio||!ssx3_native_game_audio_set_mode(p->audio,3,error))goto fail;o->phase=4;}return 1;
fail:o->sticky_error=*error?*error:EIO;return 0;}
static int transition(struct ssx3_ui_context *b,int request,int *complete,int *error)
{struct ssx3_fe_lodge_attributes *o=(void *)b;if(!complete||!error)return 0;*complete=0;*error=0;if(request)bars(o);return 1;}
static int apply(struct ssx3_ui_context *b,int value,int *error)
{(void)value;struct ssx3_fe_lodge_attributes *o=(void *)b;struct ssx3_ui_object *menu=node(o,"Menu");
 if(menu){uint8_t *pref=NULL;if(!menu->definition||menu->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,41,&pref)){*error=EINVAL;return 0;}if(!ssx3_ui_menu_select_index((void *)menu,*pref,error))return 0;}
 if(b->first_screen&&!ssx3_ui_screen_set_active(b->first_screen,1,error))return 0;return o->menu?ssx3_ui_node_set_active(o->menu,1,error):(*error=ENODATA,0);}
static int poll(struct ssx3_ui_context *b,int *complete,int *error){(void)b;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static void deactivate(struct ssx3_ui_context *b,int value)
{(void)value;struct ssx3_fe_lodge_attributes *o=(void *)b;struct ssx3_ui_object *menu=node(o,"Menu");if(menu){uint8_t *pref=NULL;
 if(!menu->definition||menu->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,41,&pref)){if(!b->engine->native_error)b->engine->native_error=EINVAL;return;}*pref=((struct ssx3_ui_menu *)menu)->selected_index;}}
static int close_screens(struct ssx3_ui_context *b,int *error){if(!error)return 0;*error=0;struct ssx3_fe_lodge_attributes *o=(void *)b;ssx3_ui_context_close_screens(b);o->screen=NULL;o->menu=NULL;o->phase=0;return 1;}
static int parent(struct ssx3_ui_context *b,struct ssx3_ui_context *child,uint32_t code,int *error)
{if(!error)return 0;*error=0;struct ssx3_fe_lodge_attributes *o=(void *)b;if(code!=22)return 1;
 if(!o->buy||child!=ssx3_fe_buy_ui(o->buy)){*error=EINVAL;return 0;}if(!ssx3_fe_buy_accepted(o->buy))return 1;
 if(!o->commit_phase){uint32_t remaining=(uint32_t)o->transaction.credit-(uint32_t)o->transaction.cost;memcpy(&o->transaction.credit,&remaining,4);o->transaction.cost=0;o->commit_phase=1;}
 if(o->commit_phase==1){if(!money(o,"AttributeCost",0,error))return 0;struct ssx3_ui_object *popup=node(o,"PopupGroup");if(popup)ssx3_ui_object_set_visible(popup,0);
  if(!o->menu||!ssx3_ui_node_set_active(o->menu,1,error))return 0;o->commit_phase=2;}
 if(o->commit_phase==2){if(!ssx3_game_services_lodge_attributes_commit(o->frontend->process->services,&o->transaction,error))return 0;o->commit_phase=3;ssx3_autosave_request(o->frontend->process);}
 if(o->commit_phase==3){if(!refresh(o,error))return 0;o->commit_phase=4;}return 1;}
static int query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)b;(void)v;(void)index;if(!answer||!error)return 0;*error=0;*answer=code==8||code==9?0x100u:0x101u;return 1;}
static int action(struct ssx3_fe_lodge_attributes *o,const char *name,int *error)
{const struct ssx3_ui_action *a=ssx3_ui_action_by_id(&o->screen->actions,ssx3_ui_name_id(name));if(a&&a->number!=UINT16_MAX&&ssx3_ui_event_enqueue(&o->screen->events,a->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}return 1;}
static int sound(struct ssx3_fe_lodge_attributes *o,unsigned id,int *error)
{struct ssx3_ui_sound *s=o->context.base.engine->sound;if(!s)return 1;if(!s->play){*error=ENOTSUP;return 0;}return s->play(s,id,error);}
static int notice(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,int *error)
{if(!error)return 0;*error=0;if(!v||!(code==5||code==6))return 1;struct ssx3_fe_lodge_attributes *o=(void *)b;
 if(code==5){if(o->transaction.cost<=0||o->transaction.cost>o->transaction.credit)return sound(o,4,error);
  struct ssx3_fe_buy_content content={.name="",.item_key="kT_OVRCMNBuyAttributesColon",.question_key="",.cost=o->transaction.cost,.credit=o->transaction.credit,.remaining=0};
  o->commit_phase=0;return ssx3_fe_buy_open(&o->buy,o->frontend,b,0,&content,error);}
 if(!o->transfer){if(!ssx3_fe_delegate_create_back(o->frontend,b,v->command,&o->successor,error))return 0;if(!o->successor)return 1;o->transfer=1;}
 if(o->successor&&o->transfer==1){if(!action(o,"TransitionOut",error))return 0;o->transfer=2;}
 if(o->successor&&o->transfer==2){enum ssx3_ui_engine_status status=ssx3_ui_engine_register_primary(b->engine,o->successor);
  if(status!=SSX3_UI_ENGINE_OK){*error=b->engine->native_error?b->engine->native_error:EINVAL;return 0;}o->transfer=3;}return 1;}
int ssx3_fe_lodge_attributes_adjust(struct ssx3_fe_lodge_attributes *o,int direction,int *accepted,int *error)
{if(!error||!accepted)return 0;*error=0;*accepted=0;if(!o||(direction!=-1&&direction!=1)){*error=EINVAL;return 0;}
 if(!o->menu||!o->menu->definition||o->menu->definition->node_kind!=3){*error=EINVAL;return 0;}unsigned row=((struct ssx3_ui_menu *)o->menu)->selected_index;
 if(!ssx3_lodge_attributes_step(&o->transaction,row,direction,accepted,error))return 0;
 if(*accepted>0&&(!level(o,row,error)||!money(o,"AttributeCost",o->transaction.cost,error)))return 0;
 if(*accepted>0&&!action(o,direction<0?"hl left":"hl right",error))return 0;
 if(*accepted>=0&&!sound(o,*accepted?1:4,error))return 0;bars(o);return 1;}
static int post_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *b,int *error)
{struct ssx3_fe_lodge_attributes *o=(void *)b;int left=0,right=0;if(!ssx3_native_ui_input_action(input,0x74,&left)){*error=EIO;return 0;}
 if(!left&&!ssx3_native_ui_input_action(input,0x75,&right)){*error=EIO;return 0;}if(!left&&!right)return 1;int accepted=0;return ssx3_fe_lodge_attributes_adjust(o,left?-1:1,&accepted,error);}
static int input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *b)
{struct ssx3_fe_lodge_attributes *o=(void *)b;struct ssx3_native_first_state_process *p=o->frontend->process;int error=0;int32_t controller=-1;*p->selected_cursor=-1;
 if(!ssx3_game_services_active_controller(p->services,0,&controller,&error))goto fail;
 if(controller!=-1){if(controller<0||controller>=4||!p->actions||!p->actions->controller_slots[controller]||!p->actions->controller_slots[controller]->device){error=ENODEV;goto fail;}
  if(!ssx3_native_controller_has_handle(p->actions->controller_slots[controller]->device))*p->selected_cursor=controller;}
 if(!ssx3_native_ui_input_fe_update(input,b)){error=b->engine->native_error?b->engine->native_error:EIO;goto fail;}return 1;
fail:if(!b->engine->native_error)b->engine->native_error=error?error:EIO;return 0;}
static void draw(struct ssx3_ui_context *b,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{struct ssx3_fe_lodge_attributes *o=(void *)b;ssx3_fe_ui_context_draw_screens(b,r,banks);int32_t c=*o->frontend->process->selected_cursor;
 if(c!=-1){int error=0;if(c<0||c>=32||!ssx3_native_ui_controller_overlay_draw(o->frontend,r,banks,1u<<(unsigned)c,&error))if(!r->native_error)r->native_error=error?error:EIO;}}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *s,uint32_t value){(void)b;(void)s;(void)value;return 0;}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,.parent_notify=parent,.update_input=input,.post_screen_input=post_input,.draw=draw,.handle_command=command,.configure_node=configure,.menu_query=query,.menu_notify=notice};
