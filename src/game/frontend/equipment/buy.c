#include "frontend/equipment/buy.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/delegate.h"
#include "frontend/startup/owner.h"
#include "services/game/game_configuration.h"
#include "services/game/game_services.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/text.h"
#include "frontend/ui/input.h"
#include "frontend/ui/preferences.h"
#include "frontend/ui/controller_overlay.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_fe_buy {struct ssx3_fe_ui_context context;struct ssx3_fe_buy **slot;struct ssx3_native_first_state *frontend;struct ssx3_ui_screen *screen;char name[128];uint32_t item_key,question_key;unsigned question_literal;int32_t cost,credit;unsigned remaining,activate_phase;int activate_error;uint8_t player,accepted;};
static int key(struct ssx3_ui_object *v,uint32_t id,int *error)
{if(!v)return 1;if(!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}((struct ssx3_ui_text *)v)->text_key=id;v->flags&=~UINT32_C(4);return 1;}
static int ascii(struct ssx3_fe_buy *b,struct ssx3_ui_object *v,const char *s,int *error)
{if(!v)return 1;if(!v->definition||v->definition->node_kind!=7||!s||!b->frontend->process->text_globals){*error=EINVAL;return 0;}size_t n=strlen(s);if(n>1023){*error=EOVERFLOW;return 0;}uint16_t wide[1024];for(size_t i=0;i<=n;i++)wide[i]=(unsigned char)s[i];((struct ssx3_ui_text *)v)->text_key=0;return ssx3_ui_text_set_wide((void *)v,wide,n,&b->frontend->process->text_globals->separator,error);}
static int money(struct ssx3_fe_buy *b,struct ssx3_ui_object *v,int32_t value,int *error)
{struct ssx3_game_configuration *c=NULL;if(!ssx3_game_services_configuration(b->frontend->process->services,&c,error))return 0;unsigned language=(c->current.flags>>22)&7u;char sep=language==0?',':language==2?'.':' ';int prefix=language!=1&&language!=3;uint32_t magnitude=value<0?0u-(uint32_t)value:(uint32_t)value;int32_t signed_magnitude;memcpy(&signed_magnitude,&magnitude,4);char raw[16],out[32];snprintf(raw,sizeof raw,"%d",signed_magnitude);size_t n=0,len=strlen(raw);if(prefix){out[n++]='$';out[n++]=' ';}if(value<0)out[n++]='-';for(size_t i=0;i<len;i++){if(i&&(len-i)%3==0)out[n++]=sep;out[n++]=raw[i];}if(!prefix){out[n++]=' ';out[n++]='$';}out[n]=0;return ascii(b,v,out,error);}
static int buy_configure(struct ssx3_ui_context *base,struct ssx3_ui_object *v,int *error)
{struct ssx3_fe_buy *b=(void *)base;uint32_t id=v->identifier;
 if(id==ssx3_ui_name_id("item type"))return key(v,b->item_key,error);
 if(id==ssx3_ui_name_id("item name"))return ascii(b,v,b->name,error);
 /* 7D040 uses an actual empty literal question (kind2), not a locale key. */
 if(id==ssx3_ui_name_id("question"))return b->question_literal?ascii(b,v,"",error):key(v,b->question_key,error);
 if(id==ssx3_ui_name_id("group credit")){if(!b->remaining)ssx3_ui_object_set_visible(v,0);return 1;}
 if(id==ssx3_ui_name_id("group cash")){if(b->remaining)ssx3_ui_object_set_visible(v,0);return 1;}
 if(id==ssx3_ui_name_id("cost_answer"))return b->remaining?1:money(b,v,b->cost,error);
 if(id==ssx3_ui_name_id("you have_answer"))return b->remaining?1:money(b,v,b->credit,error);
 if(id==ssx3_ui_name_id("credits remain")&&b->remaining){char value[16];snprintf(value,sizeof value,"%u",b->remaining);return ascii(b,v,value,error);}return 1;}
static int poll(struct ssx3_ui_context *b,int *complete,int *error){(void)b;*complete=0;*error=0;return 1;}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *s,uint32_t v){(void)b;(void)s;(void)v;return 0;}
static int selector_query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t *answer,int *error){(void)b;(void)v;(void)code;*error=0;*answer=0x101;return 1;}

static int buy_activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_buy *b=(void *)base;if(b->activate_error){*error=b->activate_error;return 0;}
 if(!b->activate_phase){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&b->screen,base,ssx3_ui_name_id("139buy_popup"),b->frontend->process->ui_object_initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;b->activate_error=*error;return 0;}b->activate_phase=1;}
 if(b->activate_phase==1){if(ssx3_ui_event_enqueue(&b->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}b->activate_phase=2;}return 1;
}
static int buy_apply(struct ssx3_ui_context *base,int active,int *error)
{
 (void)active;struct ssx3_fe_buy *b=(void *)base;struct ssx3_ui_object *v=b->screen?ssx3_ui_graph_find(&b->screen->graph,ssx3_ui_name_id("Menu")):NULL;
 if(v){uint8_t *preference=NULL;if(!v->definition||v->definition->node_kind!=3||!ssx3_ui_preferences_bind(&b->frontend->process->menu_preferences,7,&preference)){*error=EINVAL;return 0;}
  if(!ssx3_ui_menu_select_index((void *)v,*preference,error))return 0;}
 return !base->first_screen||ssx3_ui_screen_set_active(base->first_screen,1,error);
}
static void buy_deactivate(struct ssx3_ui_context *base,int arg)
{
 (void)arg;struct ssx3_fe_buy *b=(void *)base;struct ssx3_ui_object *v=b->screen?ssx3_ui_graph_find(&b->screen->graph,ssx3_ui_name_id("Menu")):NULL;
 if(v){uint8_t *preference=NULL;if(!v->definition||v->definition->node_kind!=3||!ssx3_ui_preferences_bind(&b->frontend->process->menu_preferences,7,&preference)){if(!base->engine->native_error)base->engine->native_error=EINVAL;return;}*preference=((struct ssx3_ui_menu *)v)->selected_index;}
}
static int buy_transition(struct ssx3_ui_context *base,int r,int *complete,int *error)
{(void)base;(void)r;if(!complete||!error)return 0;*error=0;*complete=0;return 1;}
static int buy_close_screens(struct ssx3_ui_context *base,int *error)
{if(!error)return 0;*error=0;ssx3_ui_context_close_screens(base);struct ssx3_fe_buy *b=(void *)base;b->screen=NULL;b->activate_phase=0;b->activate_error=0;return 1;}
static int buy_query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)b;(void)v;(void)index;if(!answer||!error)return 0;*error=0;*answer=code>=7&&code<=9?0x100:0x101;return 1;}
static int buy_notice(struct ssx3_ui_context *base,struct ssx3_ui_object *v,uint32_t code,int *error)
{if(!error)return 0;*error=0;if(v&&code==5)((struct ssx3_fe_buy *)base)->accepted=v->identifier==ssx3_ui_name_id("yes");return 1;}
static int buy_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_fe_buy *b=(void *)base;struct ssx3_native_first_state_process *p=b->frontend->process;int error=0;int32_t controller=-1;*p->selected_cursor=-1;
 if(!ssx3_game_services_active_controller(p->services,b->player,&controller,&error))goto fail;
 if(controller!=-1){if(controller<0||controller>=4||!p->actions||!p->actions->controller_slots[controller]||!p->actions->controller_slots[controller]->device){error=ENODEV;goto fail;}
  if(!ssx3_native_controller_has_handle(p->actions->controller_slots[controller]->device))*p->selected_cursor=controller;}
 if(!ssx3_native_ui_input_fe_update(input,base)){error=base->engine->native_error?base->engine->native_error:EIO;goto fail;}return 1;
fail:if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
static void buy_draw(struct ssx3_ui_context *base,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 struct ssx3_fe_buy *b=(void *)base;ssx3_fe_ui_context_draw_screens(base,r,banks);int32_t controller=*b->frontend->process->selected_cursor;
 if(controller!=-1){int error=0;if(controller<0||controller>=32||!ssx3_native_ui_controller_overlay_draw(b->frontend,r,banks,1u<<(unsigned)controller,&error))if(!base->engine->native_error)base->engine->native_error=error?error:EIO;}
}
static const struct ssx3_ui_context_ops buy_ops={.activate=buy_activate,.transition=buy_transition,.apply_activation=buy_apply,.poll_deactivation=poll,.deactivate=buy_deactivate,.close_screens=buy_close_screens,
 .update_input=buy_input,.draw=buy_draw,.handle_command=command,.configure_node=buy_configure,.menu_query=buy_query,.menu_notify=buy_notice,.pair_query=selector_query,.selector_query=selector_query};

static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_buy *b=(void *)base;if(!b||owner!=&b->frontend->context_owner||base->registered)return 0;ssx3_ui_context_close(base);if(b->slot&&*b->slot==b)*b->slot=NULL;free(b);return 1;}
struct ssx3_ui_context *ssx3_fe_buy_ui(struct ssx3_fe_buy *b){return b?&b->context.base:NULL;}
int ssx3_fe_buy_accepted(const struct ssx3_fe_buy *b){return b&&b->accepted;}
int ssx3_fe_buy_close(struct ssx3_fe_buy **slot,int *error)
{if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}struct ssx3_fe_buy *b=*slot;if(!b)return 1;if(b->context.base.registered){*error=EBUSY;return 0;}if(!destroy(&b->frontend->context_owner,&b->context.base)){*error=EIO;return 0;}*slot=NULL;return 1;}
int ssx3_fe_buy_open(struct ssx3_fe_buy **slot,struct ssx3_native_first_state *f,struct ssx3_ui_context *parent,uint8_t player,const struct ssx3_fe_buy_content *content,int *error)
{if(!error)return 0;*error=0;if(!slot||*slot||!f||!f->process||!f->ui_engine||!f->fe_delegate||!f->process->selected_cursor||!parent||parent->engine!=f->ui_engine||player>=2||!content||!content->name||!content->item_key||!content->question_key){*error=EINVAL;return 0;}size_t n=strlen(content->name);if(n>=128){*error=EOVERFLOW;return 0;}
 struct ssx3_fe_buy *b=calloc(1,sizeof *b);if(!b){*error=ENOMEM;return 0;}ssx3_fe_ui_context_construct(&b->context,f->ui_engine);b->slot=slot;b->frontend=f;b->player=player;memcpy(b->name,content->name,n+1);b->item_key=ssx3_ui_name_id(content->item_key);b->question_key=ssx3_ui_name_id(content->question_key);b->question_literal=!*content->question_key;b->cost=content->cost;b->credit=content->credit;b->remaining=content->remaining;
 b->context.base.identity=7;b->context.base.equipment_category=(int8_t)player;b->context.base.parent=parent;b->context.base.ops=&buy_ops;b->context.base.allocation_owner=&f->context_owner;b->context.base.destroy_allocation=destroy;*slot=b;*f->process->selected_cursor=-1;
 if(!ssx3_fe_ui_delegate_player_controller(f->fe_delegate,player,&b->context.base.controller_mask,error))return 0;enum ssx3_ui_engine_status st=ssx3_ui_engine_register_modal(f->ui_engine,&b->context.base);if(st!=SSX3_UI_ENGINE_OK){*error=f->ui_engine->native_error?f->ui_engine->native_error:EINVAL;return 0;}return 1;}
