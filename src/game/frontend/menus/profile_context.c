#include "frontend/menus/profile_context.h"
#include "frontend/menus/profile_screen.h"
#include "frontend/menus/context_factory.h"
#include "services/saves/save_context_base.h"
#include "frontend/startup/owner.h"
#include "services/process/game_process_context.h"
#include "services/game/game_services.h"
#include "services/saves/save_manager.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/object.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/text.h"
#include "frontend/ui/input.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include "rendering/renderer/internal.h"
#include "frontend/ui/controller_overlay.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/title_context.h"
#include <errno.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

struct ssx3_fe_profile_context {
 struct ssx3_save_context_base base;
 struct ssx3_fe_profile_context **owner_slot;
 struct ssx3_ui_context *return_context;
 unsigned player,port,continuation,return_phase,name_phase;
 struct ssx3_autoload_keyboard *keyboard;
 uint8_t visual_hidden;
};
static int visible(struct ssx3_save_context_base *b,const char *name,int active,int *error)
{
 if(!b->screen){*error=EINVAL;return 0;}
 struct ssx3_ui_object *o=ssx3_ui_graph_find(&b->screen->graph,ssx3_ui_name_id(name));
 if(!o){*error=EINVAL;return 0;}
 o->flags=(o->flags&~UINT32_C(0x40))|(active?UINT32_C(0x40):0);return 1;
}
static int menu_mode(const struct ssx3_save_context_base *b)
{return b->frontend->process->profile_menu_mode;}
static int visual_busy(struct ssx3_save_context_base *b,uint8_t value,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_fe_profile_context *p=(void *)b;
 if(p->visual_hidden==value)return 1;
 if(!visible(b,"xba",!value,error))return 0;
 if(menu_mode(b)==2){if(!visible(b,"btext3a",!value,error))return 0;}
 else if(!visible(b,"btext3",!value,error)||!visible(b,"btext5",!value,error)||!visible(b,"xby",!value,error))return 0;
 p->visual_hidden=value;return 1;
}
static int visual_actions(struct ssx3_save_context_base *b,uint8_t value,int *error)
{
 if(!error)return 0;*error=0;
 if(menu_mode(b)!=2&&(!visible(b,"btext5",!value,error)||!visible(b,"xby",!value,error)))return 0;
 b->flag_4ac=(uint8_t)!value;return 1;
}
static int visual_selection(struct ssx3_save_context_base *b,uint8_t first,uint8_t second,int *error)
{
 if(!error)return 0;*error=0;int active=menu_mode(b)==2?!first:!second;
 if(!visible(b,menu_mode(b)==2?"btext3a":"btext3",active,error))return 0;
 b->flag_4ad=(uint8_t)active;return visible(b,"xba",active,error);
}
static int status(struct ssx3_save_context_base *b,int *error)
{return ssx3_fe_profile_status(b,menu_mode(b),error);}
/* 92F00: +5C0 is initialized to zero for the admitted mode-2 caller.
 * It is separate from the shared save-mode value. */
static int return_back(struct ssx3_save_context_base *b,int *error)
{
 if(!error)return 0;*error=0;if(b->flag_46d)return 1;
 struct ssx3_fe_profile_context *p=(void *)b;
 struct ssx3_native_first_state *f=b->frontend;
 if(p->continuation==1){
  if(!ssx3_fe_delegate_return_from_lodge(f,&p->return_phase,error))return 0;
  b->flag_46d=1;return 1;
 }
 if(p->continuation==2){
  if(!p->return_context){struct ssx3_ui_title_context *title=NULL;f->process->special_frontend=0;
   enum ssx3_ui_engine_status st=ssx3_native_first_state_title_context_construct(f,f->process->ui_object_initial,&title);
   if(title)p->return_context=&title->base;if(st!=SSX3_UI_ENGINE_OK){*error=st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;}}
  if(!p->return_context->registered){enum ssx3_ui_engine_status st=ssx3_ui_engine_register_primary(f->ui_engine,p->return_context);
   if(st!=SSX3_UI_ENGINE_OK){*error=f->ui_engine->native_error?f->ui_engine->native_error:EINVAL;return 0;}}
  p->return_context=NULL;b->flag_46d=1;return 1;
 }
 if(!p->return_context){
  if(!ssx3_fe_delegate_create_back(f,&b->fe.base,(uint32_t)b->dialog_result,&p->return_context,error))return 0;
  if(!p->return_context){b->flag_46d=1;return 1;}
 }
 if(!p->return_context->ops){*error=EINVAL;return 0;}
 if(!p->return_context->registered){
  enum ssx3_ui_engine_status status=ssx3_ui_engine_replace_primary(f->ui_engine,p->return_context);
  if(status!=SSX3_UI_ENGINE_OK){*error=f->ui_engine->native_error?f->ui_engine->native_error:EINVAL;return 0;}
 }
 p->return_context=NULL;b->flag_46d=1;return 1;
}
static const struct ssx3_save_context_derived_ops derived={
 .scan_complete=ssx3_save_context_common_scan_complete,.restart_scan=ssx3_save_context_common_restart_scan,
 .reset_scan=ssx3_save_context_common_reset_scan,.check_capacity=ssx3_save_context_common_check_capacity,
 .capacity_dialog=ssx3_save_context_common_capacity_dialog,.close_dialog=ssx3_save_context_common_close_dialog,
 .read_complete=ssx3_save_context_common_read_complete,.status_64=status,
 .return_80=return_back,.visual_90=visual_busy,.visual_94=visual_actions,
 .visual_98=visual_selection,.context_ac=ssx3_save_context_create_edit_popup
};
static int activate(struct ssx3_ui_context *u,int *e){struct ssx3_save_context_base *b=(void *)u;return ssx3_fe_profile_activate(b,menu_mode(b),e);}
static int parent(struct ssx3_ui_context *u,struct ssx3_ui_context *c,uint32_t event,int *e)
{
 struct ssx3_fe_profile_context *p=(void *)u;
 if(!ssx3_save_context_parent_notify(&p->base,c,event,e))return 0;
 if(event==0x16&&p->keyboard&&c==ssx3_ui_keyboard_context(p->keyboard))p->name_phase=0;
 return 1;
}
static int query(struct ssx3_ui_context *u,struct ssx3_ui_object *o,uint32_t code,uint32_t index,uint32_t *answer,int *e)
{(void)o;(void)index;return ssx3_fe_profile_query((void *)u,menu_mode((void *)u),code,answer,e);}
static int begin_profile_save(struct ssx3_fe_profile_context *p,int *error)
{
 struct ssx3_save_context_base *b=&p->base;if(!b->flag_4ad)return 1;
 int e=ssx3_native_save_manager_set_save_kind(b->manager,SSX3_SAVE_MANAGER_PROFILE,(int32_t)p->player);
 if(e){*error=e;return 0;}
 b->flag_46c=b->flag_491=1;b->dialog_phase=3;
 if(!b->popup_refresh&&!b->flag_49b)return ssx3_save_context_progress_popup(b,error);
 return 1;
}
static int open_name(struct ssx3_fe_profile_context *p,int *error)
{
 struct ssx3_save_context_base *b=&p->base;
 if(!p->name_phase){
  if(!ssx3_ui_keyboard_construct(&p->keyboard,b->frontend,&b->fe.base,error))return 0;
  p->name_phase=1;
 }
 if(p->name_phase==1){
  if(!ssx3_ui_keyboard_configure_profile_name(p->keyboard,b->fe.base.controller_mask,error))return 0;
  p->name_phase=2;
 }
 if(p->name_phase==2){const uint16_t *caption=NULL;
  if(!b->fe.base.engine->locale||!ssx3_ui_locale_lookup(b->fe.base.engine->locale,
    ssx3_ui_name_id("kT_KEYUserName"),&caption,error)){if(!*error)*error=EINVAL;return 0;}
  if(!caption){*error=EINVAL;return 0;}
  if(!ssx3_ui_keyboard_set_caption_wide(p->keyboard,caption,error))return 0;
  p->name_phase=3;
 }
 if(p->name_phase==3){const char *name=NULL;
  if(!ssx3_game_services_profile_name(b->frontend->process->services,b->fe.base.engine->locale,p->player,&name,error)||
     !ssx3_ui_keyboard_set_text(p->keyboard,name,error))return 0;
  p->name_phase=4;
 }
 if(p->name_phase==4){
  if(!ssx3_ui_keyboard_register(p->keyboard,error))return 0;
  p->name_phase=5;
 }else {*error=EBUSY;return 0;}
 b->dialog_result=0;b->nested_input_active=1;return 1;
}
/*93040's callback consumes only real keyboard and save-manager owners. */
static int notice(struct ssx3_ui_context *u,struct ssx3_ui_object *o,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_fe_profile_context *p=(void *)u;struct ssx3_save_context_base *b=&p->base;
 if(!ssx3_save_context_ensure_manager(b,error))return 0;
 struct ssx3_native_save_manager *m=b->manager;int mode=menu_mode(b);
 if(code==13){
  if(!p->keyboard){*error=ENOTSUP;return 0;}
  const char *name=ssx3_ui_keyboard_text(p->keyboard);
  if(!name){*error=EINVAL;return 0;}
  char generated[100];
  if(!name[0]){if(!ssx3_game_services_default_profile_name(b->frontend->process->services,u->engine->locale,
    p->player,generated,sizeof generated,error))return 0;name=generated;}
  if(!ssx3_game_services_rider_name(b->frontend->process->services,p->player,name,error))return 0;
  int e=ssx3_native_save_manager_set_input_name(m,name);if(e){*error=e;return 0;}
  return begin_profile_save(p,error);
 }
 if(code==6||mode==2)return ssx3_fe_profile_mode2_notice(b,o,code,p->player,error);
 if(code==5){
  if(!o||b->flag_46c)return 1;
  if(!m->device||m->selected_device>=9||m->applied_device>=9){*error=EINVAL;return 0;}
  unsigned device=m->device_status[m->selected_device];if(device==1||device==4||device==7)return 1;
  if(o->command>=6){*error=EINVAL;return 0;}b->selected_index=o->command;m->selected=ssx3_profile_slot(b,o->command);
  if(m->selected>=SSX3_MANUAL_SLOTS)return 1;m->profile=p->player;
  if((mode==1||mode==3)&&b->dialog_phase==1&&b->flag_4ad&&m->device_status[m->applied_device]!=7)
   return open_name(p,error);
 }else if(code==7){
  if(b->flag_46c==1||b->dialog_phase==6||!b->flag_4ac)return 1;
  if(!m->device||m->selected_device>=9){*error=EINVAL;return 0;}
  unsigned device=m->device_status[m->selected_device];if(device==1||device==4||device==7)return 1;
  if(!o||o->command>=6){*error=EINVAL;return 0;}b->selected_index=o->command;m->selected=ssx3_profile_slot(b,o->command);
  if(m->selected>=SSX3_MANUAL_SLOTS)return 1;
  if(b->dialog_phase==1&&m->entries[m->selected].name[0]){
   b->dialog_phase=4;b->flag_46c=1;int e=ssx3_native_save_manager_set_mode(m,0);
   if(!e)e=ssx3_native_save_manager_dispatch(m,0x18);if(e){*error=e;return 0;}
  }
 }
 return 1;
}

static int pair(struct ssx3_ui_context *u,struct ssx3_ui_object *o,uint32_t code,uint32_t *answer,int *e)
{(void)u;(void)o;(void)code;if(!answer||!e)return 0;*e=0;*answer=0x101;return 1;}
static int pre_screen_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *ui,
 int *consumed,int *error)
{
 if(!error||!consumed)return 0;*error=0;*consumed=0;
 if(!input||!ui){*error=EINVAL;return 0;}
 struct ssx3_save_context_base *b=(void *)ui;if(b->flag_46c==1)return 1;
 if(b->manager&&ssx3_native_save_device_local(b->manager->device))return ssx3_profile_page_input(b,input,consumed,error);
 int pressed=0;const char *name;
 if(!ssx3_native_ui_input_action(input,0x74,&pressed)){*error=EIO;return 0;}
 if(pressed){b->flag_499=1;name="left arr";}
 else {if(!ssx3_native_ui_input_action(input,0x75,&pressed)){*error=EIO;return 0;}
  if(!pressed)return 1;b->flag_498=1;name="right arr";}
 *consumed=1;
 if(b->screen){const struct ssx3_ui_action *a=ssx3_ui_action_by_id(&b->screen->actions,ssx3_ui_name_id(name));
  if(a&&a->number!=UINT16_MAX&&ssx3_ui_event_enqueue(&b->screen->events,a->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}}
 return 1;
}
static void draw(struct ssx3_ui_context *u,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 struct ssx3_fe_profile_context *p=(void *)u;
 struct ssx3_ui_object *digits[SSX3_SAVE_ROWS]={0};
 float x[SSX3_SAVE_ROWS],width[SSX3_SAVE_ROWS];
 if(p->base.screen&&p->base.manager&&ssx3_native_save_device_local(p->base.manager->device)){
  for(unsigned i=0;i<SSX3_SAVE_ROWS;i++){
   char name[2]={(char)('1'+i),0};
   struct ssx3_ui_object *o=ssx3_ui_graph_find(&p->base.screen->graph,ssx3_ui_name_id(name));
   if(!o||!ssx3_ui_text_is(o))continue;
   struct ssx3_ui_text *text=(void *)o;
   if(!text->text_buffer||!text->text_buffer[0]||!text->text_buffer[1])continue;
   digits[i]=o;x[i]=o->position[0];width[i]=o->scale[0];
   o->position[0]=64.0f;o->scale[0]*=0.78f;
  }
 }
 ssx3_fe_ui_context_draw_screens(u,r,banks);
 for(unsigned i=0;i<SSX3_SAVE_ROWS;i++)if(digits[i]){
  digits[i]->position[0]=x[i];digits[i]->scale[0]=width[i];
 }
 struct ssx3_native_game_action_owner *actions=p->base.frontend->process->actions;
 if(p->port>=4){if(!r->native_error)r->native_error=EINVAL;return;}
 if(!actions||!actions->attached){if(!r->native_error)r->native_error=ENODEV;return;}
 struct ssx3_native_ui_controller *controller=actions->controller_slots[p->port];
 if(!controller||!ssx3_native_controller_has_handle(controller->device)){
  int error=0;
  if(!ssx3_native_ui_controller_overlay_draw(p->base.frontend,r,banks,UINT32_C(1)<<(p->port&31),&error)){
   if(!r->native_error&&error)r->native_error=error;else ssx3_renderer_native_fail(r);
  }
 }
}
static int close_screens(struct ssx3_ui_context *u,int *error)
{
 if(!error)return 0;*error=0;if(!u){*error=EINVAL;return 0;}
 struct ssx3_fe_profile_context *p=(void *)u;
 if(!ssx3_ui_keyboard_close(&p->keyboard,error)||
    !ssx3_save_context_base_close_screens(&p->base,error))return 0;
 p->base.nested_input_active=0;p->visual_hidden=0;p->name_phase=0;return 1;
}
static const struct ssx3_ui_context_ops ops={
 .activate=activate,.transition=ssx3_save_context_ui_transition,.apply_activation=ssx3_save_context_ui_apply,
 .poll_deactivation=ssx3_save_context_ui_poll,.deactivate=ssx3_save_context_ui_deactivate,
 .close_screens=close_screens,.parent_notify=parent,.update_input=ssx3_save_context_ui_input,
 .handle_command=ssx3_save_context_ui_command,.draw=draw,
 .menu_query=query,.menu_notify=notice,.pair_query=pair,.pre_screen_input=pre_screen_input
};
static int destroy(struct ssx3_ui_context_owner *allocation,struct ssx3_ui_context *u)
{
 struct ssx3_fe_profile_context *p=(void *)u;
 if(!p||allocation!=&p->base.allocation_owner||!p->owner_slot)return 0;
 int error=0;struct ssx3_fe_profile_context *local=p;
 return ssx3_fe_profile_context_close(&local,&error);
}
int ssx3_fe_profile_context_construct_mode(struct ssx3_fe_profile_context **slot,
 struct ssx3_native_first_state *f,int32_t mode,uint32_t command,int *error)
{
 uint8_t mask=(uint8_t)command;
 if(!error)return 0;*error=0;
 if(!slot||!f||!f->process||!f->ui_engine||!f->process->services||!f->process->process_context){*error=EINVAL;return 0;}
 if(*slot&&!(*slot)->base.fe.base.registered){*error=EBUSY;return 0;}
 struct ssx3_fe_profile_context *p=calloc(1,sizeof *p);if(!p){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&p->base.fe,f->ui_engine);p->base.fe.base.ops=NULL;
 p->base.fe.base.allocation_owner=&p->base.allocation_owner;p->base.fe.base.destroy_allocation=destroy;
 p->owner_slot=slot;p->base.frontend=f;p->base.record_kind=0;p->base.dialog_result=-1;p->base.derived_ops=&derived;
 *slot=p;
 if(!ssx3_save_context_base_construct(&p->base,f,0,0,&derived,error))return 0;
 p->base.profile_loading=mode==2;p->base.fe.base.identity=35;f->process->profile_menu_mode=mode;
 p->base.fe.base.controller_mask=mask;
 uint8_t bits=mask;while(!(bits&1)&&p->port<5){bits>>=1;p->port++;}
 struct ssx3_character_process *characters=NULL;
 /*927F0 obtains kind1 then kind0; it never calls4BBD0. The latter
  * borrow is already the native process mode owner. */
 if(!ssx3_game_services_characters(f->process->services,&characters,error)||
    !ssx3_game_services_ensure(f->process->services,error))return 0;
 unsigned count=f->process->process_context->game_mode.selection.session==2?2:1;
 for(unsigned i=0;i<count;i++){int32_t identity;
  if(!ssx3_game_services_selection_controller(f->process->services,i,&identity,error))return 0;
  if(identity==(int32_t)p->port){p->player=i;break;}}
 p->base.fe.base.equipment_category=(int8_t)p->player;
 p->base.manager->profile=p->player;
 p->base.fe.base.ops=&ops;return 1;
}
struct ssx3_ui_context *ssx3_fe_profile_context_ui(struct ssx3_fe_profile_context *p)
{return p?&p->base.fe.base:NULL;}
int ssx3_fe_profile_context_close(struct ssx3_fe_profile_context **slot,int *error)
{
 if(!slot||!error)return 0;*error=0;struct ssx3_fe_profile_context *p=*slot;if(!p)return 1;
 if(p->base.fe.base.registered){*error=EBUSY;return 0;}
 if(p->return_context&&!p->return_context->registered){if(!ssx3_ui_context_retire(p->return_context)){*error=EBUSY;return 0;}p->return_context=NULL;}
 if(!ssx3_ui_keyboard_close(&p->keyboard,error))return 0;
 if(p->base.frontend->process->save_context==&p->base||p->base.manager)
  if(!close_screens(&p->base.fe.base,error))return 0;
 if(p->base.frontend->process->save_context==&p->base)p->base.frontend->process->save_context=NULL;
 ssx3_ui_context_close(&p->base.fe.base);free(p->base.prepared_write);
 if(p->owner_slot&&*p->owner_slot==p)*p->owner_slot=NULL;
 free(p);*slot=NULL;return 1;
}

int ssx3_fe_profile_context_construct(struct ssx3_fe_profile_context **slot,
 struct ssx3_native_first_state *f,uint8_t mask,int *error)
{return ssx3_fe_profile_context_construct_mode(slot,f,2,mask,error);}

int ssx3_fe_profile_context_set_continuation(struct ssx3_fe_profile_context *p,unsigned value,int *error)
{if(!error)return 0;*error=0;if(!p||value>2){*error=EINVAL;return 0;}
 if(p->return_phase||p->base.flag_46d||p->return_context){*error=EBUSY;return 0;}
 p->continuation=value;return 1;}
