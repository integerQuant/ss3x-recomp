#include "services/saves/save_settings_context.h"
#include "services/saves/save_context_base.h"
#include "frontend/startup/owner.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/text.h"
#include "frontend/ui/locale.h"
#include "frontend/menus/context_factory.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/input.h"
#include "services/saves/save_manager.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* 90EE0 embeds the real 79980 owner; the latter owns its screen, popup,
 * manager loan and any retained I/O, including partial admission. */
struct ssx3_save_settings_context {
 struct ssx3_save_context_base base;
 struct ssx3_save_settings_context **owner_slot;
 uint8_t save_mode,return_override,confirmation,visual_hidden;
 unsigned displayed_device;
};

static struct ssx3_ui_object *settings_node(struct ssx3_save_context_base *base,const char *name,int *error)
{
 struct ssx3_ui_object *object=ssx3_ui_graph_find(&base->screen->graph,ssx3_ui_name_id(name));
 if(!object)*error=EINVAL;
 return object;
}
static int settings_visible(struct ssx3_save_context_base *base,const char *name,int active,int *error)
{
 struct ssx3_ui_object *object=settings_node(base,name,error);
 if(!object)return 0;
 /* Concrete text/sprite virtual+20 is inheritedB9D00 visibility. */
 object->flags=(object->flags&~UINT32_C(0x40))|(active?UINT32_C(0x40):0);return 1;
}
static int settings_text(struct ssx3_save_context_base *base,const char *name,const uint16_t *value,int *error)
{
 struct ssx3_ui_object *object=settings_node(base,name,error);
 if(!object)return 0;
 if(!object->definition||object->definition->node_kind!=7||!base->fe.base.engine->text_globals){*error=EINVAL;return 0;}
 struct ssx3_ui_text *text=(struct ssx3_ui_text *)object;size_t length=0;
 while(value[length])++length;text->text_key=0;
 return ssx3_ui_text_set_wide(text,value,length,&base->fe.base.engine->text_globals->separator,error);
}
static int settings_localized(struct ssx3_save_context_base *base,const char *name,const char *key,int *error)
{
 struct ssx3_ui_locale *locale=base->fe.base.engine->locale;const uint16_t *value=NULL;
 if(!locale){*error=EINVAL;return 0;}
 if(!ssx3_ui_locale_lookup(locale,ssx3_ui_name_id(key),&value,error))return 0;
 if(!value){*error=EINVAL;return 0;}
 return settings_text(base,name,value,error);
}
static int settings_wrapped(struct ssx3_save_context_base *base,const char *name,const uint16_t *value,int *error)
{
 struct ssx3_ui_object *object=settings_node(base,name,error);
 if(!object)return 0;
 if(!object->definition||object->definition->node_kind!=7||!base->fe.base.engine->text_globals){*error=EINVAL;return 0;}
 struct ssx3_ui_text *text=(struct ssx3_ui_text *)object;size_t length=0;
 while(value[length])++length;text->text_key=0;
 return ssx3_ui_text_set_wrapped(text,value,length,&base->fe.base.engine->text_globals->separator,error);
}
/*90F70: source settings-save, settings-load and replay-load variants. */
int ssx3_save_settings_activate_screen(struct ssx3_save_context_base *base,int *error)
{
 if(!error)return 0;*error=0;if(!base||!base->frontend||!base->frontend->process||!base->frontend->process->text_globals){*error=EINVAL;return 0;}
 struct ssx3_ui_context *context=&base->fe.base;struct ssx3_ui_engine *engine=context->engine;
 if(!base->screen_phase){
  enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(engine,&base->screen,context,
   ssx3_ui_name_id("120MCselect"),base->frontend->process->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK){*error=engine->native_error?engine->native_error:status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;}
  base->screen_phase=1;
 }
 if(base->screen_phase!=1)return 1;
 if(ssx3_ui_event_enqueue(&base->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
 struct ssx3_save_settings_context *owner=(void *)base;
 if(!settings_visible(base,"btext3",0,error)||!settings_visible(base,"btext3a",0,error))return 0;
 const char *title;
 if(base->record_kind==1){
  title="kT_TITLELoadReplay";
  if(!settings_visible(base,"btext3a",1,error)||!settings_visible(base,"xby",0,error)||
     !settings_visible(base,"helprelay xbox",1,error)||!settings_visible(base,"btext5",0,error))return 0;
 }else if(!owner->save_mode){
  title="kT_TITLELoadOptions";
  if(!settings_visible(base,"btext3a",1,error)||!settings_visible(base,"xby",0,error)||
     !settings_visible(base,"helpload xbox",1,error)||!settings_visible(base,"btext5",0,error))return 0;
 }else {
  title="kT_TITLESaveOptions";
  if(!settings_visible(base,"btext3",1,error)||!settings_visible(base,"helpsave xbox",1,error))return 0;
 }
 if(!settings_localized(base,"title_Save Load",title,error))return 0;
 static const uint16_t empty[]={0};
 if(!settings_text(base,"1percentage",empty,error)||!settings_text(base,"Memory card text",empty,error))return 0;
 const uint16_t *empty_card=NULL;
 if(!engine->locale||!ssx3_ui_locale_lookup(engine->locale,ssx3_ui_name_id("kT_MEMEmpty"),&empty_card,error)||!empty_card){
  if(!*error)*error=EINVAL;return 0;
 }
 for(unsigned i=1;i<=4;i++){
  char name[32];(void)snprintf(name,sizeof name,"%umemory card",i);
  if(!settings_text(base,name,empty_card,error))return 0;
  struct ssx3_ui_object *object=settings_node(base,name,error);if(!object)return 0;
  object->command=i-1;struct ssx3_ui_text *text=(struct ssx3_ui_text *)object;
  memcpy(text->default_first,base->frontend->process->text_globals->default_vector,sizeof text->default_first);
  text->text_flags|=0x10u;
  if(base->record_kind!=1&&i>1){object->flags|=0x20u;object->flags&=~UINT32_C(0x40);
   (void)snprintf(name,sizeof name,"%u",i);
   uint16_t digit[2]={(uint16_t)('0'+i),0};
   if(!settings_visible(base,name,0,error)||!settings_text(base,name,digit,error))return 0;}
 }
 base->screen_phase=2;return 1;
}

/* 8DAD0: the stored byte is the original argument; graph activation uses
 * its inverse, in the actual source order. */
int ssx3_save_settings_show_busy(struct ssx3_save_context_base *base,uint8_t value,int *error)
{
 if(!error)return 0;*error=0;if(!base||!base->screen){*error=EINVAL;return 0;}
 struct ssx3_save_settings_context *owner=(struct ssx3_save_settings_context *)base;
 uint8_t incoming=(uint8_t)value;if(owner->visual_hidden==incoming)return 1;
 int active=!incoming;
 if(!settings_visible(base,"xba",active,error))return 0;
 if(owner->save_mode){
  if(!settings_visible(base,"btext3",active,error)||!settings_visible(base,"btext5",active,error)||
     !settings_visible(base,"xby",active,error))return 0;
 }else if(!settings_visible(base,"btext3a",active,error))return 0;
 owner->visual_hidden=incoming;return 1;
}
/* 8DB90 exposes the inverse as +4AC after the real controls change. */
int ssx3_save_settings_show_actions(struct ssx3_save_context_base *base,uint8_t value,int *error)
{
 if(!error)return 0;*error=0;if(!base||!base->screen){*error=EINVAL;return 0;}
 struct ssx3_save_settings_context *owner=(struct ssx3_save_settings_context *)base;
 int active=!value;
 if(owner->save_mode&&(!settings_visible(base,"btext5",active,error)||
                       !settings_visible(base,"xby",active,error)))return 0;
 base->flag_4ac=(uint8_t)active;return 1;
}
/* 8DC00: save mode selects the second actual argument. */
int ssx3_save_settings_show_selection(struct ssx3_save_context_base *base,uint8_t first,uint8_t second,int *error)
{
 if(!error)return 0;*error=0;if(!base||!base->screen){*error=EINVAL;return 0;}
 struct ssx3_save_settings_context *owner=(struct ssx3_save_settings_context *)base;
 int active=!(uint8_t)(owner->save_mode?second:first);
 if(!settings_visible(base,owner->save_mode?"btext3":"btext3a",active,error))return 0;
 base->flag_4ad=(uint8_t)active;
 return settings_visible(base,"xba",active,error);
}
/* 91570 returns through the actual delegate and commits dirty-bit clearing
 * only when that factory has produced a real successor. */
int ssx3_save_settings_finish(struct ssx3_save_context_base *base,int *error)
{
 if(!error)return 0;*error=0;if(!base||!base->frontend||!base->frontend->process){*error=EINVAL;return 0;}
 if(base->flag_46d)return 1;
 struct ssx3_save_settings_context *owner=(struct ssx3_save_settings_context *)base;
 uint32_t choice=(base->record_kind==1&&!base->flag_493&&base->preserve_replay)?1u:0u;
 if(owner->return_override)choice=2;
 struct ssx3_ui_context *next=NULL;
 if(!ssx3_fe_delegate_create_back(base->frontend,&base->fe.base,choice,&next,error))return 0;
 if(next){
  if(owner->save_mode&&owner->confirmation)memset(base->frontend->process->settings_dirty,0,4);
  enum ssx3_ui_engine_status status=ssx3_ui_engine_replace_primary(base->fe.base.engine,next);
  if(status!=SSX3_UI_ENGINE_OK){*error=base->fe.base.engine->native_error?base->fe.base.engine->native_error:
   status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;}
 }
 base->flag_46d=1;return 1;
}
static int settings_device_available(const struct ssx3_native_save_manager *manager,int *available,int *error)
{
 if(!manager||manager->selected_device>=9){*error=EINVAL;return 0;}
 if(!manager->device){*error=ENODEV;return 0;}
 unsigned status=manager->device_status[manager->selected_device];
 *available=status!=1&&status!=4&&status!=7;return 1;
}
/* 912A0 uses the current device status, including its original 2/3 cases. */
int ssx3_save_settings_query(struct ssx3_save_context_base *base,uint32_t code,uint32_t *answer,int *error)
{
 if(!error||!answer)return 0;*error=0;if(!base){*error=EINVAL;return 0;}
 if(!ssx3_save_context_ensure_manager(base,error))return 0;
 if(code==6||code==8){int available;
  if(!settings_device_available(base->manager,&available,error))return 0;
  *answer=available?0x101u:0x100u;
 }else *answer=code==9?0x100u:0x101u;
 return 1;
}
/* 91320 publishes the selected slot before asking the manager to act. */
int ssx3_save_settings_notice(struct ssx3_save_context_base *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;if(!base){*error=EINVAL;return 0;}
 if(!ssx3_save_context_ensure_manager(base,error))return 0;
 struct ssx3_save_settings_context *owner=(struct ssx3_save_settings_context *)base;
 struct ssx3_native_save_manager *manager=base->manager;int e,available;
 if(code==6){
  owner->confirmation=0;
  if(base->flag_46c==1||base->dialog_phase==6)return 1;
  base->flag_493=1;
  if(base->dialog_phase<=2){e=ssx3_native_save_manager_dispatch(manager,0);if(e){*error=e;return 0;}}
  base->dialog_phase=6;return 1;
 }
 if(code!=5&&code!=7)return 1;
 if(code==5&&!object)return 1;
 if(code==5){if(base->flag_46c)return 1;owner->confirmation=1;}
 else if(base->flag_46c==1||base->dialog_phase==6||!owner->save_mode)return 1;
 if(!settings_device_available(manager,&available,error))return 0;
 if(!available||(code==5&&!base->flag_4ad))return 1;
 if(!object||object->command>=6){*error=EINVAL;return 0;}
 base->selected_index=object->command;manager->selected=object->command;
 if(code==7){
  if(base->dialog_phase!=1||!manager->entries[base->selected_index].name[0])return 1;
  base->dialog_phase=4;base->flag_46c=1;
  e=ssx3_native_save_manager_set_mode(manager,0);if(e){*error=e;return 0;}
  e=ssx3_native_save_manager_dispatch(manager,0x18);if(e){*error=e;return 0;}return 1;
 }
 if(base->record_kind==2&&owner->save_mode){
  e=ssx3_native_save_manager_set_save_kind(manager,SSX3_SAVE_MANAGER_SETTINGS,-1);if(e){*error=e;return 0;}
  base->flag_491=1;base->flag_46c=1;base->dialog_phase=3;
  return ssx3_save_context_progress_popup(base,error);
 }
 if(!manager->entries[base->selected_index].name[0])return ssx3_save_context_progress_popup(base,error);
 e=ssx3_native_save_manager_set_kind(manager,base->record_kind==1?SSX3_SAVE_MANAGER_REPLAY:SSX3_SAVE_MANAGER_SETTINGS);
 if(e){*error=e;return 0;}
 return ssx3_save_context_create_edit_popup(base,error);
}
/*8DC80: kind1 visits four actual replay rows; kind2 visits only row1. */
int ssx3_save_settings_status(struct ssx3_save_context_base *base,int *error)
{
 if(!error)return 0;*error=0;if(!base||!base->manager||!base->screen){*error=EINVAL;return 0;}
 struct ssx3_save_settings_context *owner=(struct ssx3_save_settings_context *)base;
 struct ssx3_native_save_manager *manager=base->manager;
 int ready=0;
 if(!ssx3_save_context_is_ready(base,&ready,error))return 0;
 if(ready){
  if(!manager->device){*error=ENODEV;return 0;}
  if(manager->selected_device>=9||manager->applied_device>=9){*error=EINVAL;return 0;}
  if(manager->device_status[manager->applied_device]==1){
   if(!ssx3_save_context_unmounted_page(base,error))return 0;
  }else if(base->status_page!=3&&!ssx3_save_context_show_page(base,3,error))return 0;
 }
 if(!ssx3_save_context_is_ready(base,&ready,error))return 0;
 if(ready){
  if(!manager->device){*error=ENODEV;return 0;}
  if(manager->selected_device>=9||manager->applied_device>=9){*error=EINVAL;return 0;}
  uint16_t value[800];unsigned device=manager->selected_device;
  if(!ssx3_save_context_sync_selection(base,error)||
     !ssx3_save_context_device_message(base,device,value,800,error)||
     !settings_wrapped(base,"Memory card text",value,error))return 0;
  owner->displayed_device=device;
  if(!ssx3_save_context_device_display(base,manager->applied_device,value,800,error)||
     !settings_text(base,"1percentage",value,error)||!settings_visible(base,"1percentage",1,error))return 0;
  unsigned rows=base->record_kind==1?4u:1u;
  for(unsigned i=0;i<rows;i++){
   char name[32];snprintf(name,sizeof name,"%umemory card",i+1);
   if(!ssx3_save_context_entry_display(base,i,value,800,error)||!settings_text(base,name,value,error))return 0;
   struct ssx3_ui_object *row=settings_node(base,name,error);if(!row)return 0;
   struct ssx3_ui_text *text=(void *)row;struct ssx3_save_manager_entry *entry=&manager->entries[i];
   int disabled;
   if(!entry->name[0]&&!entry->no_capacity&&manager->device_status[manager->applied_device]!=7)
    disabled=base->record_kind==1||!owner->save_mode;
   else {int available;if(!settings_device_available(manager,&available,error))return 0;
    disabled=!available||entry->no_capacity;}
   if(disabled){row->flags|=0x20u;text->text_flags|=0x10u;}
   else {row->flags&=~UINT32_C(0x20);text->text_flags&=(uint8_t)~0x10u;}
  }
  if(!settings_visible(base,"arrow left",device>0,error)||
     !settings_visible(base,"arrow right",device<8,error))return 0;
 }
 if(base->status_page!=3){
  unsigned rows=base->record_kind==1?4u:1u;
  for(unsigned i=0;i<rows;i++){
   char name[32];snprintf(name,sizeof name,"%umemory card",i+1);
   struct ssx3_ui_object *row=settings_node(base,name,error);if(!row)return 0;
   ((struct ssx3_ui_text *)row)->text_flags&=(uint8_t)~0x10u;row->flags|=0x20u;
  }
 }
 return 1;
}

/* The actual 79980 manager callbacks precede these 90EE0 overrides. */
static const struct ssx3_save_context_derived_ops settings_derived_ops={
 .scan_complete=ssx3_save_context_common_scan_complete,
 .restart_scan=ssx3_save_context_common_restart_scan,
 .reset_scan=ssx3_save_context_common_reset_scan,
 .check_capacity=ssx3_save_context_common_check_capacity,
 .capacity_dialog=ssx3_save_context_common_capacity_dialog,
 .close_dialog=ssx3_save_context_common_close_dialog,
 .read_complete=ssx3_save_context_common_read_complete,
 .status_64=ssx3_save_settings_status,.return_80=ssx3_save_settings_finish,
 .visual_90=ssx3_save_settings_show_busy,.visual_94=ssx3_save_settings_show_actions,
 .visual_98=ssx3_save_settings_show_selection,.context_ac=ssx3_save_context_create_edit_popup
};
static int settings_ui_activate(struct ssx3_ui_context *ui,int *error)
{return ssx3_save_settings_activate_screen((struct ssx3_save_context_base *)ui,error);}
static int settings_ui_parent(struct ssx3_ui_context *ui,struct ssx3_ui_context *child,uint32_t event,int *error)
{return ssx3_save_context_parent_notify((struct ssx3_save_context_base *)ui,child,event,error);}
static int settings_ui_query(struct ssx3_ui_context *ui,struct ssx3_ui_object *object,
 uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)object;(void)index;return ssx3_save_settings_query((struct ssx3_save_context_base *)ui,code,answer,error);}
static int settings_ui_notice(struct ssx3_ui_context *ui,struct ssx3_ui_object *object,uint32_t code,int *error)
{return ssx3_save_settings_notice((struct ssx3_save_context_base *)ui,object,code,error);}
static int settings_ui_pair(struct ssx3_ui_context *ui,struct ssx3_ui_object *object,
 uint32_t code,uint32_t *answer,int *error)
{(void)ui;(void)object;(void)code;if(!error||!answer)return 0;*error=0;*answer=0x101;return 1;}
/* 78300: input virtuals +48/+4C are 75AB0/75AC0, actions 74/75.
 * The committed flag precedes the real optional screen action. */
static int settings_pre_screen_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *ui,
 int *consumed,int *error)
{
 if(!error||!consumed)return 0;*error=0;*consumed=0;
 if(!input||!ui){*error=EINVAL;return 0;}
 struct ssx3_save_context_base *base=(struct ssx3_save_context_base *)ui;
 if(base->flag_46c==1)return 1;
 int pressed=0;
 if(!ssx3_native_ui_input_action(input,0x74,&pressed)){*error=EIO;return 0;}
 const char *name;
 if(pressed){base->flag_499=1;name="left arr";}
 else {
  if(!ssx3_native_ui_input_action(input,0x75,&pressed)){*error=EIO;return 0;}
  if(!pressed)return 1;
  base->flag_498=1;name="right arr";
 }
 *consumed=1;
 if(base->screen){
  const struct ssx3_ui_action *action=ssx3_ui_action_by_id(&base->screen->actions,ssx3_ui_name_id(name));
  if(action&&action->number!=UINT16_MAX&&
     ssx3_ui_event_enqueue(&base->screen->events,action->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
 }
 return 1;
}
static const struct ssx3_ui_context_ops settings_ui_ops={
 .activate=settings_ui_activate,.transition=ssx3_save_context_ui_transition,
 .apply_activation=ssx3_save_context_ui_apply,.poll_deactivation=ssx3_save_context_ui_poll,
 .deactivate=ssx3_save_context_ui_deactivate,.close_screens=ssx3_save_context_ui_close,
 .parent_notify=settings_ui_parent,.update_input=ssx3_save_context_ui_input,
 .handle_command=ssx3_save_context_ui_command,.draw=ssx3_save_context_ui_draw,
 .menu_query=settings_ui_query,.menu_notify=settings_ui_notice,.pair_query=settings_ui_pair,
 .pre_screen_input=settings_pre_screen_input
};
const struct ssx3_ui_context_ops *ssx3_save_settings_context_operations(void)
{return &settings_ui_ops;}
static int settings_destroy(struct ssx3_ui_context_owner *allocation,struct ssx3_ui_context *context)
{
 struct ssx3_save_settings_context *owner=(struct ssx3_save_settings_context *)context;
 if(!owner||allocation!=&owner->base.allocation_owner||!owner->owner_slot||*owner->owner_slot!=owner)return 0;
 int error=0;return ssx3_save_settings_context_close(owner->owner_slot,&error);
}
int ssx3_save_settings_context_construct_mode(struct ssx3_save_settings_context **slot,
 struct ssx3_native_first_state *frontend,unsigned kind,uint8_t save_mode,uint8_t return_override,int *error)
{
 if(!error)return 0;*error=0;
 if(!slot||*slot||!frontend||(kind!=1&&kind!=2)||slot!=&frontend->save_settings_context||!frontend->process||
    !frontend->ui_engine||!frontend->process->ui_object_initial){*error=EINVAL;return 0;}
 struct ssx3_save_settings_context *owner=calloc(1,sizeof *owner);if(!owner){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&owner->base.fe,frontend->ui_engine);
 owner->base.fe.base.ops=NULL;owner->base.fe.base.allocation_owner=&owner->base.allocation_owner;
 owner->base.fe.base.destroy_allocation=settings_destroy;owner->base.frontend=frontend;
 owner->base.record_kind=kind;owner->base.save_mode=save_mode;owner->base.dialog_result=-1;
 owner->base.derived_ops=&settings_derived_ops;owner->owner_slot=slot;*slot=owner;
 if(!ssx3_save_context_base_construct(&owner->base,frontend,kind,save_mode,&settings_derived_ops,error))return 0;
 owner->save_mode=save_mode;owner->return_override=return_override;owner->base.fe.base.identity=33;
 /*90F25..32 clears MCManager+101, the real delete/dialog-operation byte. */
 if(!save_mode)owner->base.manager->dialog_operation=0;
 owner->base.fe.base.ops=&settings_ui_ops;return 1;
}
struct ssx3_ui_context *ssx3_save_settings_context_ui(struct ssx3_save_settings_context *owner)
{return owner?&owner->base.fe.base:NULL;}
int ssx3_save_settings_context_close(struct ssx3_save_settings_context **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}
 struct ssx3_save_settings_context *owner=*slot;if(!owner)return 1;
 if(owner->base.fe.base.registered){*error=EBUSY;return 0;}
 if(owner->base.frontend->process->save_context==&owner->base||owner->base.manager){
  if(!ssx3_save_context_base_close_screens(&owner->base,error))return 0;
 }
 if(owner->base.frontend->process->save_context==&owner->base)
  owner->base.frontend->process->save_context=NULL;
 ssx3_ui_context_close(&owner->base.fe.base);free(owner->base.prepared_write);
 free(owner);*slot=NULL;return 1;
}

int ssx3_save_settings_context_construct(struct ssx3_save_settings_context **slot,
 struct ssx3_native_first_state *frontend,int *error)
{return ssx3_save_settings_context_construct_mode(slot,frontend,2,1,0,error);}
