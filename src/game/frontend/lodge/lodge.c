#include "frontend/lodge/lodge.h"
#include "services/saves/autosave.h"
#include "platform/common/install.h"
#include "frontend/menus/profile_context.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/delegate.h"
#include "frontend/menus/context_factory.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "services/game/game_music.h"
#include "services/saves/autoload_popup.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/text.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/input.h"
#include "frontend/ui/preferences.h"
#include "frontend/ui/controller_overlay.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include "rendering/renderer/internal.h"
#include <errno.h>
#include <stdlib.h>
struct ssx3_fe_lodge {struct ssx3_fe_ui_context context;struct ssx3_fe_lodge **slot;struct ssx3_native_first_state *frontend;
 struct ssx3_ui_screen *screen;struct ssx3_ui_context *successor;struct ssx3_autoload_popup *confirm[2];struct ssx3_fe_profile_context *profile;
 unsigned phase,transfer,dialog,modal_phase,return_phase;int saved,accepted,pending_second;};
static const struct ssx3_ui_context_ops ops;
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_lodge *o=(void *)base;if(!o||owner!=&o->frontend->context_owner)return 0;int e=0;return ssx3_fe_lodge_close(&o,&e);}
struct ssx3_ui_context *ssx3_fe_lodge_ui(struct ssx3_fe_lodge *o){return o?&o->context.base:NULL;}
int ssx3_fe_lodge_construct(struct ssx3_fe_lodge **slot,struct ssx3_native_first_state *f,int *error)
{
 if(!error)return 0;*error=0;if(!slot||(*slot&&!(*slot)->context.base.registered)||!f||!f->process||!f->ui_engine||!f->fe_delegate||!f->process->selected_cursor){*error=EINVAL;return 0;}
 struct ssx3_fe_lodge *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}ssx3_fe_ui_context_construct(&o->context,f->ui_engine);
 o->slot=slot;o->frontend=f;o->context.base.identity=39;o->context.base.equipment_category=0;o->context.base.ops=&ops;o->context.base.allocation_owner=&f->context_owner;o->context.base.destroy_allocation=destroy;
 *slot=o;*f->process->selected_cursor=-1;int32_t controller=-1;if(!ssx3_game_services_selection_controller(f->process->services,0,&controller,error))return 0;
 uint8_t mask=(uint8_t)(UINT32_C(1)<<((uint32_t)controller&31u));if(!ssx3_fe_ui_delegate_assign_controller(f->fe_delegate,0,mask,error))return 0;o->context.base.controller_mask=mask;return 1;
}
int ssx3_fe_lodge_close(struct ssx3_fe_lodge **slot,int *error)
{if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}struct ssx3_fe_lodge *o=*slot;if(!o)return 1;if(o->context.base.registered){*error=EBUSY;return 0;}
 if(!ssx3_autoload_popup_close(&o->confirm[0],error)||!ssx3_autoload_popup_close(&o->confirm[1],error)||!ssx3_fe_profile_context_close(&o->profile,error))return 0;
 if(o->successor&&o->transfer<3){if(!ssx3_ui_context_retire(o->successor)){*error=EBUSY;return 0;}o->successor=NULL;}
 ssx3_ui_context_close(&o->context.base);if(o->slot&&*o->slot==o)*o->slot=NULL;free(o);*slot=NULL;return 1;}
static int configure(struct ssx3_ui_context *b,struct ssx3_ui_object *v,int *error)
{if(!error)return 0;*error=0;if(!v){*error=EINVAL;return 0;}struct ssx3_fe_lodge *o=(void *)b;
 static const char *const names[]={"option_0","option_1","option_2","option_3","option_4","option_5","option_6","option_7"};
 for(unsigned i=0;i<8;i++)if(v->identifier==ssx3_ui_name_id(names[i])){v->command=i;if(i==7){v->flags|=UINT32_C(0x20);ssx3_ui_object_set_visible(v,0);}return 1;}
 if(v->identifier==ssx3_ui_name_id("option_5b")){v->command=8;return 1;}
 if(v->identifier==ssx3_ui_name_id("title_lodge")){uint32_t peak;if(!ssx3_game_services_selection_filter_value(o->frontend->process->services,0,&peak,error))return 0;
  const char *key=(peak==17||peak==18)?"kT_TITLELodgePeak1":(peak==19||peak==20)?"kT_TITLELodgePeak2":"kT_TITLELodgePeak3";
  if(!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}((struct ssx3_ui_text *)v)->text_key=ssx3_ui_name_id(key);v->flags&=~UINT32_C(4);}return 1;}
static int activate(struct ssx3_ui_context *b,int *error)
{struct ssx3_fe_lodge *o=(void *)b;struct ssx3_native_first_state_process *p=o->frontend->process;
 if(!o->phase){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(b->engine,&o->screen,b,ssx3_ui_name_id("28lodge"),p->ui_object_initial);if(st!=SSX3_UI_ENGINE_OK){*error=b->engine->native_error?b->engine->native_error:EIO;return 0;}o->phase=1;}
 if(o->phase==1){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}o->phase=2;}
 if(o->phase==2){int32_t variant;if(!ssx3_game_services_character_variant(p->services,0,&variant,error))return 0;
  if(!p->audio||!ssx3_native_game_audio_set_mode(p->audio,1,error))return 0;o->saved=0;o->dialog=18;o->phase=3;}return 1;}
static int transition(struct ssx3_ui_context *b,int request,int *complete,int *error){(void)b;(void)request;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static int poll(struct ssx3_ui_context *b,int *complete,int *error){(void)b;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static int apply(struct ssx3_ui_context *b,int value,int *error)
{(void)value;struct ssx3_fe_lodge *o=(void *)b;struct ssx3_ui_object *menu=o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id("Menu")):NULL;
 if(menu){uint8_t *pref=NULL;if(!menu->definition||menu->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,39,&pref)){*error=EINVAL;return 0;}if(!ssx3_ui_menu_select_index((void *)menu,*pref,error))return 0;}
 return !b->first_screen||ssx3_ui_screen_set_active(b->first_screen,1,error);}
static void deactivate(struct ssx3_ui_context *b,int value)
{(void)value;struct ssx3_fe_lodge *o=(void *)b;struct ssx3_ui_object *menu=o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id("Menu")):NULL;
 if(menu){uint8_t *pref=NULL;if(!menu->definition||menu->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,39,&pref)){if(!b->engine->native_error)b->engine->native_error=EINVAL;return;}*pref=((struct ssx3_ui_menu *)menu)->selected_index;}}
static int close_screens(struct ssx3_ui_context *b,int *error){if(!error)return 0;*error=0;struct ssx3_fe_lodge *o=(void *)b;ssx3_ui_context_close_screens(b);o->screen=NULL;o->phase=0;return 1;}
static int action(struct ssx3_fe_lodge *o,const char *name,int *error)
{const struct ssx3_ui_action *a=ssx3_ui_action_by_id(&o->screen->actions,ssx3_ui_name_id(name));if(a&&a->number!=UINT16_MAX&&ssx3_ui_event_enqueue(&o->screen->events,a->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}return 1;}
static int open_confirm(struct ssx3_fe_lodge *o,const char *key,int *error)
{struct ssx3_autoload_popup **slot=&o->confirm[o->dialog==17];if(!*slot&&!ssx3_autoload_popup_construct(slot,o->frontend,&o->context.base,error))return 0;
 const uint16_t *body=NULL;struct ssx3_ui_locale *locale=o->context.base.engine->locale;if(!locale||!ssx3_ui_locale_lookup(locale,ssx3_ui_name_id(key),&body,error)||!body){if(!*error)*error=ENODATA;return 0;}
 struct ssx3_autoload_popup_layout layout={.body={.kind=1,.value.wide=body},.choices={{.kind=3,.value.locale_key=ssx3_ui_name_id("kT_CMNYes")},{.kind=3,.value.locale_key=ssx3_ui_name_id("kT_CMNNo")}},.choice_count=2,.selected=1,.input_limit=63,.right_align_text=1,.background_style=*o->frontend->process->startup_flag?2u:1u};
 const struct ssx3_host_install *host=ssx3_host_install_current();
 if(host&&host->autosave&&!host->language&&(o->dialog==16||o->dialog==17)){
  layout.body.kind=2;layout.body.value.narrow="Create a manual save?";
 }
 if(!ssx3_autoload_popup_set_layout(*slot,&layout,error))return 0;return ssx3_autoload_popup_register(*slot,error);}
static int notice(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;if(!v||code!=5)return 1;struct ssx3_fe_lodge *o=(void *)b;unsigned command=v->command;
 /* 2FBC40 is sixteen initialized 1 bytes, with B4402 resetting byte 7. */
 if(command>=16||command==7)return 1;
 if(!o->saved&&(command==0||command==6)){o->dialog=command==0?16:6;o->accepted=0;return open_confirm(o,command==0?"kT_CMNSaveProgress":"kT_OVRCMNQuitTitlePrompt",error);}
 if(command==8){o->frontend->fe_delegate->return_context_identity=39;o->frontend->fe_delegate->return_context_identity_set=1;
  if(!o->profile){struct ssx3_fe_profile_context *old=o->frontend->profile_context;int okay=ssx3_fe_profile_context_construct_mode(&o->frontend->profile_context,o->frontend,3,UINT32_C(1)<<(b->current_controller&31u),error);if(o->frontend->profile_context!=old)o->profile=o->frontend->profile_context;if(!okay)return 0;}
  struct ssx3_ui_context *child=ssx3_fe_profile_context_ui(o->profile);enum ssx3_ui_engine_status status=ssx3_ui_engine_register_primary(b->engine,child);
  if(status!=SSX3_UI_ENGINE_OK){*error=b->engine->native_error?b->engine->native_error:EINVAL;return 0;}o->profile=NULL;return 1;}
 if(!o->transfer){if(!action(o,"TransitionOut",error))return 0;o->transfer=1;}
 if(!command)return ssx3_fe_delegate_return_from_lodge(o->frontend,&o->return_phase,error);
 if(o->transfer==1){if(!ssx3_fe_delegate_create_next(o->frontend,b,command,&o->successor,error))return 0;if(!o->successor){o->transfer=0;return 1;}o->transfer=2;}
 if(o->transfer==2){enum ssx3_ui_engine_status status=ssx3_ui_engine_register_primary(b->engine,o->successor);if(status!=SSX3_UI_ENGINE_OK){*error=b->engine->native_error?b->engine->native_error:EINVAL;return 0;}o->transfer=3;}return 1;
}
static int parent(struct ssx3_ui_context *b,struct ssx3_ui_context *child,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_fe_lodge *o=(void *)b;
 if(code==15||code==16){o->accepted=code==15;if(o->dialog==6||o->dialog==16||o->dialog==17){enum ssx3_ui_engine_status st=ssx3_ui_engine_request_close_primary(b->engine,1);
   if(st!=SSX3_UI_ENGINE_OK){*error=b->engine->native_error?b->engine->native_error:EINVAL;return 0;}}
  if(o->dialog==16||o->dialog==17)ssx3_autosave_request(o->frontend->process);
  if(code==16&&o->dialog==16){struct ssx3_ui_object *v=o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id("option_0")):NULL;o->saved=1;return notice(b,v,5,error);}
  if(code==16&&o->dialog==17){o->saved=1;if(!action(o,"TransitionOut",error))return 0;
   if(!o->successor&&!ssx3_fe_delegate_create_next(o->frontend,b,6,&o->successor,error))return 0;if(o->successor){enum ssx3_ui_engine_status st=ssx3_ui_engine_replace_primary(b->engine,o->successor);
    if(st!=SSX3_UI_ENGINE_OK){*error=b->engine->native_error?b->engine->native_error:EINVAL;return 0;}o->transfer=3;}return 1;}return 1;}
 if(code!=22||!child||child->identity!=0||!o->accepted)return 1;
 if(o->dialog==6||o->pending_second){o->dialog=17;o->pending_second=1;if(!open_confirm(o,"kT_CMNSaveBeforeQuit",error))return 0;o->pending_second=0;o->accepted=0;return 1;}
 if(o->dialog==16||o->dialog==17){unsigned continuation=o->dialog==16?1:2;
  if(!o->profile){struct ssx3_fe_profile_context *old=o->frontend->profile_context;int okay=ssx3_fe_profile_context_construct_mode(&o->frontend->profile_context,o->frontend,3,b->controller_mask,error);if(o->frontend->profile_context!=old)o->profile=o->frontend->profile_context;if(!okay)return 0;}
  if(!ssx3_fe_profile_context_set_continuation(o->profile,continuation,error))return 0;
  struct ssx3_ui_context *p=ssx3_fe_profile_context_ui(o->profile);p->state_flags=(uint16_t)((p->state_flags&0xc1ffu)|0x100u);
  enum ssx3_ui_engine_status st=ssx3_ui_engine_register_ordinary(b->engine,p,0,1);if(st!=SSX3_UI_ENGINE_OK){*error=b->engine->native_error?b->engine->native_error:EINVAL;return 0;}o->profile=NULL;return 1;}
 return 1;
}
static int query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)b;(void)v;(void)index;if(!answer||!error)return 0;*error=0;*answer=code>=7&&code<=9?0x100u:0x101u;return 1;}
static int input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *b)
{struct ssx3_fe_lodge *o=(void *)b;struct ssx3_native_first_state_process *p=o->frontend->process;int error=0;int32_t controller=-1;*p->selected_cursor=-1;
 if(!ssx3_game_services_active_controller(p->services,0,&controller,&error))goto fail;
 if(controller!=-1){if(controller<0||controller>=4||!p->actions||!p->actions->controller_slots[controller]||!p->actions->controller_slots[controller]->device){error=ENODEV;goto fail;}
  if(!ssx3_native_controller_has_handle(p->actions->controller_slots[controller]->device))*p->selected_cursor=controller;}
 if(!ssx3_native_ui_input_fe_update(input,b)){error=b->engine->native_error?b->engine->native_error:EIO;goto fail;}return 1;
fail:if(!b->engine->native_error)b->engine->native_error=error?error:EIO;return 0;}
static void draw(struct ssx3_ui_context *b,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{struct ssx3_fe_lodge *o=(void *)b;ssx3_fe_ui_context_draw_screens(b,r,banks);int32_t c=*o->frontend->process->selected_cursor;
 if(c!=-1){int error=0;if(c<0||c>=32||!ssx3_native_ui_controller_overlay_draw(o->frontend,r,banks,1u<<(unsigned)c,&error))if(!r->native_error)r->native_error=error?error:EIO;}}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *s,uint32_t value){(void)b;(void)s;(void)value;return 0;}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,.parent_notify=parent,.update_input=input,.draw=draw,.handle_command=command,.configure_node=configure,.menu_query=query,.menu_notify=notice};
