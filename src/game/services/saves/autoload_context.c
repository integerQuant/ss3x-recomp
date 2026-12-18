#include "services/saves/autosave.h"
#include <math.h>
#include "platform/common/install.h"
#include "services/saves/autoload_context.h"
#include "audio/process/sound_cancel_outcome.h"
#include "replay/replay_file.h"
#include "services/saves/save_context_base.h"
#include "gameplay/session/owner.h"
#include "services/process/process_callbacks.h"
#include "gameplay/views/viewport_effect.h"
#include "gameplay/hud/message_center.h"
#include "gameplay/ui/screen9.h"
#include "frontend/ui/context_lookup.h"
#include "frontend/ui/controller_overlay.h"
#include "frontend/startup/owner.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/menus/context_factory.h"
#include "frontend/ui/context_registration.h"
#include "services/saves/autoload_popup.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/text.h"
#include "frontend/ui/input.h"
#include "services/saves/save_manager.h"
#include "services/saves/autoload_restore.h"
#include "services/saves/autoload_state_stream.h"
#include "services/game/game_services.h"
#include "rendering/renderer/renderer.h"
#include "services/process/game_process_context.h"
#include "services/saves/game_save_restore.h"
#include <errno.h>
#include <limits.h>
#include <SDL.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

struct ssx3_native_save_manager;
struct ssx3_autoload_popup;
struct ssx3_autoload_context {
 struct ssx3_save_context_base base;
 struct ssx3_autoload_context **owner_slot;
 struct ssx3_ui_context *transfer_context;
 struct ssx3_autoload_dashboard_request dashboard_request;
 uint32_t scan_stage,selected_slot,missing_mask,required_blocks,saved_mask;
 uint32_t close_delay,scan_callback_phase,reset_phase;
 uint32_t record_start_phase,record_start_kind,record_slot;
 uint32_t capacity_phase,phase6_step,transfer_phase;
 int transfer_error;
 uint8_t capacity_checked,derived_constructed;
 unsigned transition_phase,transition_pending;
};

static int checking_text(struct ssx3_save_context_base *context,int *error);
static int blank_status_text(struct ssx3_save_context_base *context,int *error);
/* 783D3's first-update prefix and 78840 page 1. The authenticated
 * 06bAutoload asset has no "text box message" node; a different screen
 * that introduces it is explicitly refused pending that real text path. */
int ssx3_autoload_context_begin_updates(struct ssx3_save_context_base *context,int *error)
{
 if(!error)return 0;*error=0;
 if(!context||!context->manager||!context->screen){*error=EINVAL;return 0;}
 int e;
 if(!context->first_update_phase){e=ssx3_native_save_manager_start(context->manager);
  if(e){*error=e;return 0;}context->status_page=1;context->first_update_phase=1;}
 if(context->first_update_phase==1){struct ssx3_ui_object *object=ssx3_ui_graph_find(&context->screen->graph,ssx3_ui_name_id("onmenu"));
  if(object&&!ssx3_ui_node_set_active(object,0,error))return 0;context->first_update_phase=2;}
 if(context->first_update_phase==2){struct ssx3_ui_object *object=ssx3_ui_graph_find(&context->screen->graph,ssx3_ui_name_id("offmenu"));
  if(object&&!ssx3_ui_node_set_active(object,1,error))return 0;context->first_update_phase=3;}
 if(context->first_update_phase==3){
  if(!checking_text(context,error))return 0;
  const struct ssx3_ui_action *action=ssx3_ui_action_by_id(&context->screen->actions,ssx3_ui_name_id("off"));
  if(action&&ssx3_ui_event_enqueue(&context->screen->events,action->number,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
  context->first_update_phase=4;}
 if(context->first_update_phase==4){e=ssx3_native_save_manager_dispatch(context->manager,0x31);
  if(e){*error=e;return 0;}context->first_update_phase=5;}
 return 1;
}

/* 78840 page 3: this is the mounted-device branch reached by 76750.
 * Each partial effect remains in the context until the real call resumes. */
static int show_mounted_page(struct ssx3_save_context_base *context,int *error)
{
 if(context->status_page==3&&!context->status_effect_phase)return 1;
 if(context->status_page!=3){context->status_page=3;context->status_effect_phase=1;}
 if(!context->screen){*error=EINVAL;return 0;}
 if(context->status_effect_phase==1){
  struct ssx3_ui_object *object=ssx3_ui_graph_find(&context->screen->graph,ssx3_ui_name_id("onmenu"));
  if(object&&!ssx3_ui_node_set_active(object,1,error))return 0;
  context->status_effect_phase=2;
 }
 if(context->status_effect_phase==2){
  struct ssx3_ui_object *object=ssx3_ui_graph_find(&context->screen->graph,ssx3_ui_name_id("offmenu"));
  if(object&&!ssx3_ui_node_set_active(object,0,error))return 0;
  context->status_effect_phase=3;
 }
 if(context->status_effect_phase==3){
  const struct ssx3_ui_action *action=ssx3_ui_action_by_id(&context->screen->actions,ssx3_ui_name_id("on"));
  if(action&&ssx3_ui_event_enqueue(&context->screen->events,action->number,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
  context->status_effect_phase=0;
 }
 return 1;
}

static int show_initial_page(struct ssx3_save_context_base *,int *error);
int ssx3_autoload_context_scan_complete(struct ssx3_autoload_context *context,int *error)
{
 if(!error)return 0;*error=0;
 if(!context||!context->base.manager){*error=EINVAL;return 0;}
 struct ssx3_native_save_manager *manager=context->base.manager;
 if(context->scan_callback_phase==0){
  context->base.dialog_phase=1;
  int e=ssx3_native_save_manager_dispatch(manager,2);if(e){*error=e;return 0;}
  context->scan_callback_phase=1;
 }
 if(context->scan_callback_phase==1){
  if(ssx3_native_save_device_mounted(manager->device,manager->selected_device)){
   if(!show_mounted_page(&context->base,error))return 0;
  }else{
   if(!show_initial_page(&context->base,error))return 0;
   /* 767E4 additionally writes a blank into this optional real text node. */
   if(!blank_status_text(&context->base,error))return 0;
  }
  context->scan_callback_phase=2;
 }
 if(context->scan_callback_phase==2){
  if(manager->device_error_flags&UINT32_C(0xfffffe1b))context->scan_stage=3;
  if(context->scan_stage==0&&manager->entry_count)context->missing_mask&=~2u;
  if(context->scan_stage==1){
   if(manager->entry_count)context->missing_mask&=~1u;
   if(manager->selected_device==0){int selected=ssx3_native_save_manager_latest_entry(manager);
    context->selected_slot=selected<0?0u:(unsigned)selected;}
  }
  if(context->scan_stage==2&&manager->entry_count)context->missing_mask&=~4u;
  context->scan_callback_phase=3;
 }
 if(context->scan_callback_phase==3){
  if(context->scan_stage<2){
   enum ssx3_save_manager_kind kind=context->scan_stage==0?SSX3_SAVE_MANAGER_PROFILE:SSX3_SAVE_MANAGER_REPLAY;
   int e=ssx3_native_save_manager_set_kind(manager,kind);if(e){*error=e;return 0;}
   context->scan_callback_phase=4;
  }else{
   if(context->scan_stage<=3){
    if(context->scan_stage==2)context->scan_stage++;
    if(manager->selected_device==0)context->saved_mask=context->missing_mask;
    context->capacity_checked=0;context->capacity_phase=0;
   }
   int e=ssx3_native_save_manager_set_mode(manager,0);if(e){*error=e;return 0;}
   context->scan_callback_phase=0;return 1;
  }
 }
 if(context->scan_callback_phase==4){
  int e=ssx3_native_save_manager_dispatch(manager,0x33);if(e){*error=e;return 0;}
  context->base.record_kind=context->scan_stage;context->scan_stage++;
  context->scan_callback_phase=0;
 }
 return 1;
}
int ssx3_autoload_context_restart_scan(struct ssx3_autoload_context *context,int *error)
{
 if(!error)return 0;*error=0;if(!context||!context->base.manager){*error=EINVAL;return 0;}
 context->scan_stage=0;context->missing_mask=UINT32_MAX;context->capacity_checked=0;context->capacity_phase=0;
 int e=ssx3_native_save_manager_set_kind(context->base.manager,SSX3_SAVE_MANAGER_SETTINGS);
 if(e){*error=e;return 0;}context->base.record_kind=2;return 1;
}
int ssx3_autoload_context_reset_scan(struct ssx3_autoload_context *context,int *error)
{
 if(!error)return 0;*error=0;if(!context||!context->base.manager){*error=EINVAL;return 0;}
 int e;
 if(context->reset_phase==0){e=ssx3_native_save_manager_select_device(context->base.manager,0);if(e){*error=e;return 0;}context->reset_phase=1;}
 if(context->reset_phase==1){e=ssx3_native_save_manager_apply_device(context->base.manager);if(e){*error=e;return 0;}context->reset_phase=2;}
 if(context->reset_phase==2){e=ssx3_native_save_manager_dispatch(context->base.manager,0x36);if(e){*error=e;return 0;}context->reset_phase=3;}
 if(context->reset_phase==3){context->scan_stage=0;context->missing_mask=UINT32_MAX;context->capacity_checked=0;context->capacity_phase=0;
  e=ssx3_native_save_manager_set_kind(context->base.manager,SSX3_SAVE_MANAGER_SETTINGS);if(e){*error=e;return 0;}
  context->base.record_kind=2;context->reset_phase=0;}
 return 1;
}
static void reset_device_dialog(struct ssx3_save_context_base *context)
{
 context->flag_46c=context->flag_46e=context->flag_491=context->flag_492=0;
 context->flag_494=context->flag_495=context->flag_496=context->flag_497=0;
 context->flag_493=1;context->device_name[0]=0;context->dialog_phase=2;
}
int ssx3_autoload_context_close_dialog(struct ssx3_autoload_context *context,int *error)
{
 if(!error)return 0;*error=0;if(!context){*error=EINVAL;return 0;}
 reset_device_dialog(&context->base);context->base.dialog_phase=6;return 1;
}
/* 78F70 with 8D460's constructor-fixed +49B=1: 787B0(0), then the
 * original +9C=768A0; the generic save-menu modal branch is not taken. */
int ssx3_autoload_context_read_complete(struct ssx3_autoload_context *context,int *error)
{
 if(!error)return 0;*error=0;if(!context){*error=EINVAL;return 0;}
 context->base.flag_497=0;context->base.device_name[0]=0;context->base.flag_46c=0;
 context->base.preserve_replay=1;context->base.dialog_phase=6;return 1;
}

/* 120DD0 supplies the selected save's display text, not the raw path name. */
static int selection_display_index(struct ssx3_save_context_base *context,unsigned index,uint16_t *out,size_t capacity,int *error)
{
 struct ssx3_native_save_manager *m=context->manager;
 if(index>=ssx3_save_manager_limit(m)||m->applied_device>=9){*error=EINVAL;return 0;}
 const struct ssx3_save_manager_entry *entry=&m->entries[index];
 const uint16_t *text=NULL;const char *key=NULL;
 if(entry->no_capacity)key="kT_MEMNoFreeSpace";
 else if(!ssx3_native_save_device_mounted(m->device,m->applied_device)||m->device_status[m->applied_device]==4)
  key="kT_MEMUnusableXBOX";
 else if(!entry->name[0])key="kT_MEMEmpty";
 else text=ssx3_save_profile_label(entry->name);
 if(key&&!ssx3_ui_locale_lookup(context->process->locale,ssx3_ui_name_id(key),&text,error))return 0;
 size_t i=0;while(text[i]){if(i+1>=capacity){*error=ENAMETOOLONG;return 0;}
  out[i]=text[i];++i;}
 out[i]=0;return 1;
}
static int selection_display_to(struct ssx3_save_context_base *base,uint16_t *out,size_t capacity,int *error)
{return selection_display_index(base,base->manager->selected,out,capacity,error);}
static int selection_display(struct ssx3_autoload_context *context,int *error)
{return selection_display_to(&context->base,context->base.device_name,sizeof context->base.device_name/sizeof *context->base.device_name,error);}
/* 8CA30 / 1AAB30. The factory retains any partially created next context. */
static int transfer_main_menu(struct ssx3_autoload_context *context,int *error)
{
 context->base.dialog_phase=6;
 if(context->base.flag_46d)return 1;
 if(context->transfer_error){*error=context->transfer_error;return 0;}
 if(!context->transfer_phase){
  if(!ssx3_fe_delegate_create_next(context->base.frontend,&context->base.fe.base,0,&context->transfer_context,error)){
   context->transfer_error=*error?*error:EIO;return 0;}
  context->transfer_phase=1;
 }
 if(context->transfer_phase==1&&context->transfer_context){
  enum ssx3_ui_engine_status status=ssx3_ui_engine_replace_primary(context->base.fe.base.engine,context->transfer_context);
  if(status!=SSX3_UI_ENGINE_OK){context->transfer_error=EINVAL;*error=EINVAL;return 0;}
 }
 context->transfer_phase=2;context->base.flag_46d=1;return 1;
}
static int status_message(struct ssx3_save_context_base *,uint16_t output[800],int *error);
/* 78B80 updates only its own layout fields. Message storage remains owned by
 * this context throughout the modal's real lifetime. */
static int show_message(struct ssx3_save_context_base *c,const uint16_t *message,
 unsigned count,int depth,int notify_parent,int *error)
{
 if(!c->modal_phase){
  unsigned buffer=c->modal_buffer^1u;size_t n=0;
  while(message[n]){if(n+1>=800){*error=EOVERFLOW;return 0;}
   c->modal_message[buffer][n]=message[n];++n;}
  c->modal_message[buffer][n]=0;c->modal_pending_buffer=buffer;
  c->modal_new=c->popup==NULL;c->modal_choice_count=count;
  if(c->modal_new){
   if(!c->process->startup_flag){*error=EINVAL;return 0;}
   memset(&c->modal_layout,0,sizeof c->modal_layout);
   c->modal_layout.input_limit=UINT32_MAX; /* 799C0 layout +B0 */
   c->modal_layout.background_style=*c->process->startup_flag?2u:1u;
  }
  c->modal_layout.body.kind=1;c->modal_layout.body.value.wide=c->modal_message[buffer];
  c->modal_layout.choices[0].kind=c->modal_layout.choices[1].kind=3;
  c->modal_layout.choices[0].value.locale_key=ssx3_ui_name_id("kT_CMNYes");
  c->modal_layout.choices[1].value.locale_key=ssx3_ui_name_id("kT_CMNNo");
  c->modal_layout.choice_count=(int32_t)count;c->modal_layout.selected=0;
  c->modal_layout.allow_cancel=0;c->modal_layout.right_align_text=1;
  c->modal_layout.notify_parent=(uint8_t)notify_parent;
  c->modal_layout.depth_shift=depth;c->modal_phase=1;
 }
 if(c->modal_phase==1){
  if(c->modal_new&&!(c->game?ssx3_autoload_popup_construct_gameplay(&c->popup,c->game,&c->fe.base,error):ssx3_autoload_popup_construct(&c->popup,c->frontend,&c->fe.base,error)))return 0;
  c->modal_phase=2;
 }
 if(c->modal_phase==2){if(!ssx3_autoload_popup_set_layout(c->popup,&c->modal_layout,error))return 0;c->modal_phase=3;}
 if(c->modal_phase==3){if(c->modal_new&&!ssx3_autoload_popup_register(c->popup,error))return 0;c->modal_phase=4;}
 c->modal_buffer=c->modal_pending_buffer;c->modal_phase=0;return 1;
}
/* The original locale formatter consumes a single wide argument or signed
 * decimal here. Retain the resulting text in the popup's owning context. */
static int format_dialog(struct ssx3_save_context_base *c,const char *key,
 const uint16_t *argument,int32_t number,int numeric,uint16_t out[800],int *error)
{
 const uint16_t *format=NULL;if(!ssx3_ui_locale_lookup(c->process->locale,
  ssx3_ui_name_id(key),&format,error))return 0;
 char decimal[32];if(numeric)snprintf(decimal,sizeof decimal,"%d",number);
 size_t used=0;
 for(size_t i=0;format[i];++i){uint16_t ch=format[i];
  if(ch=='%'&&format[i+1]){
   ch=format[++i];if(ch=='l'&&format[i+1]=='s')ch=format[++i];
   if(ch=='s'&&!numeric&&argument){for(size_t j=0;argument[j];++j){if(used+1>=800){*error=EOVERFLOW;return 0;}out[used++]=argument[j];}continue;}
   if((ch=='d'||ch=='i')&&numeric){for(size_t j=0;decimal[j];++j){if(used+1>=800){*error=EOVERFLOW;return 0;}out[used++]=(uint8_t)decimal[j];}continue;}
   if(ch!='%'){*error=ENOTSUP;return 0;}
  }
  if(used+1>=800){*error=EOVERFLOW;return 0;}out[used++]=ch;
 }
 out[used]=0;return 1;
}
static int write_status_text(struct ssx3_save_context_base *context,const uint16_t *value,int *error)
{
 struct ssx3_ui_object *object=ssx3_ui_graph_find(&context->screen->graph,ssx3_ui_name_id("text box message"));
 if(!object)return 1;
 if(!object->definition||object->definition->node_kind!=7||!context->process->text_globals){*error=EINVAL;return 0;}
 size_t n=0;while(value[n])++n;
 if(!ssx3_ui_text_set_wrapped((struct ssx3_ui_text *)object,value,n,&context->process->text_globals->separator,error))return 0;
 object->flags|=UINT32_C(0x40);return 1;
}
static int blank_status_text(struct ssx3_save_context_base *context,int *error)
{const uint16_t blank[]={' ',0};return write_status_text(context,blank,error);}
static int checking_text(struct ssx3_save_context_base *context,int *error)
{
 if(ssx3_native_save_device_local(context->manager->device))return blank_status_text(context,error);
 if(!ssx3_ui_graph_find(&context->screen->graph,ssx3_ui_name_id("text box message")))return 1;
 const uint16_t *value=NULL;uint16_t text[800];
 if(context->manager->selected_device==0){
  if(!ssx3_ui_locale_lookup(context->process->locale,ssx3_ui_name_id("kT_MEMOVCheckingCardXBOX"),&value,error))return 0;
 }else {
  const uint16_t empty[]={0};
  if(!format_dialog(context,"kT_MEMFECheckingCard",empty,0,0,text,error))return 0;value=text;
 }
 return write_status_text(context,value,error);
}
static int has_auto(const struct ssx3_save_context_base *b)
{return b->profile_loading&&b->manager->entries[SSX3_AUTOSAVE_SLOT].present;}
unsigned ssx3_profile_page_count(const struct ssx3_save_context_base *b)
{
 if(ssx3_save_manager_limit(b->manager)!=SSX3_PROFILE_SLOTS)return 1;
 unsigned count=b->manager->manual_slots+has_auto(b);
 return count?(count+SSX3_SAVE_ROWS-1)/SSX3_SAVE_ROWS:1;
}
unsigned ssx3_profile_slot(const struct ssx3_save_context_base *b,unsigned row)
{
 if(ssx3_save_manager_limit(b->manager)!=SSX3_PROFILE_SLOTS)return row;
 unsigned slot=b->profile_page*SSX3_SAVE_ROWS+row;
 if(has_auto(b)){
  if(!slot)return SSX3_AUTOSAVE_SLOT;
  --slot;
 }
 return slot<b->manager->manual_slots?slot:SSX3_PROFILE_SLOTS;
}
int ssx3_profile_page_input(struct ssx3_save_context_base *b,struct ssx3_native_ui_input *input,int *consumed,int *error)
{
 if(b->dialog_phase!=1||b->popup||b->nested_input_active)return 1;
 int left=0,right=0;
 if(!ssx3_native_ui_input_action(input,0x74,&left)||!ssx3_native_ui_input_action(input,0x75,&right)){*error=EIO;return 0;}
 if(!left&&!right)return 1;
 *consumed=1;
 unsigned pages=ssx3_profile_page_count(b);
 if(left&&b->profile_page)b->profile_page--;
 else if(right&&b->profile_page+1<pages)b->profile_page++;
 return 1;
}
int ssx3_profile_number(struct ssx3_save_context_base *b,unsigned row,unsigned slot,int *error)
{
 char name[8];snprintf(name,sizeof name,"%u",row+1);
 struct ssx3_ui_object *o=ssx3_ui_graph_find(&b->screen->graph,ssx3_ui_name_id(name));
 if(!o||!o->definition||o->definition->node_kind!=7||!b->fe.base.engine->text_globals){*error=EINVAL;return 0;}
 uint16_t label[3]={0};unsigned n=slot+1;
 if(slot==SSX3_AUTOSAVE_SLOT)label[0]='A';
 else if(slot<SSX3_MANUAL_SLOTS){if(n>=10)label[0]='0'+n/10;label[n>=10]='0'+n%10;}
 struct ssx3_ui_text *text=(void *)o;text->text_key=0;
 size_t length=label[1]?2:label[0]?1:0;
 if(text->text_buffer&&text->text_capacity==length+1&&!memcmp(text->text_buffer,label,(length+1)*sizeof *label))return 1;
 return ssx3_ui_text_set_wide(text,label,length,&b->fe.base.engine->text_globals->separator,error);
}
static int storage_text(uint16_t *out,size_t capacity,const char *text,int *error)
{
 size_t n=strlen(text);
 if(n>=capacity){*error=ENAMETOOLONG;return 0;}
 for(size_t i=0;i<=n;i++)out[i]=(unsigned char)text[i];
 return 1;
}
static int space_text(uint16_t *out,size_t capacity,uint64_t blocks,int needed,int *error)
{
 static const char *units[]={"KB","MB","GB","TB","PB","EB"};
 double size=(double)blocks*16.384;
 unsigned u=0;
 while(size>=1000.0&&u<5){size/=1000.0;u++;}
 char buffer[96];
 if(needed)snprintf(buffer,sizeof buffer,"Not enough space. Free %.1f %s and try again.",ceil(size*10.0)/10.0,units[u]);
 else snprintf(buffer,sizeof buffer,"%.1f %s free",size,units[u]);
 return storage_text(out,capacity,buffer,error);
}
int ssx3_save_context_entry_display(struct ssx3_save_context_base *base,unsigned index,uint16_t *out,size_t capacity,int *error)
{if(!error)return 0;*error=0;if(!base||!base->manager||!out||!capacity){*error=EINVAL;return 0;}return selection_display_index(base,index,out,capacity,error);}
int ssx3_save_context_device_display(struct ssx3_save_context_base *base,unsigned slot,uint16_t *out,size_t capacity,int *error)
{
 if(!error)return 0;*error=0;if(!base||!base->manager||!out||!capacity||slot>=9){*error=EINVAL;return 0;}
 unsigned status=base->manager->device_status[slot];const uint16_t *value=NULL;uint16_t text[800];
 if(status==1){text[0]=' ';text[1]=0;value=text;}
 else if(status==7){if(!ssx3_ui_locale_lookup(base->process->locale,ssx3_ui_name_id("kT_MEMUnusableXBOX"),&value,error))return 0;}
 else if(base->manager->capacity_error[slot])return storage_text(out,capacity,"Space unavailable",error);
 else return space_text(out,capacity,base->manager->free_blocks[slot],0,error);
 size_t n=0;do {if(n>=capacity){*error=ENAMETOOLONG;return 0;}out[n]=value[n];}while(value[n++]);return 1;
}
int ssx3_save_context_device_message(struct ssx3_save_context_base *base,unsigned slot,uint16_t *out,size_t capacity,int *error)
{
 if(!error)return 0;*error=0;if(!base||!base->manager||!out||!capacity||slot>=9){*error=EINVAL;return 0;}
 const uint16_t empty[]={0},*name=empty;uint16_t text[800],nested[800];
 if(!slot&&!ssx3_ui_locale_lookup(base->process->locale,ssx3_ui_name_id("kT_MEMHardDisk"),&name,error))return 0;
 unsigned status=base->manager->device_status[slot];
 if(!slot&&status==0&&ssx3_native_save_device_local(base->manager->device)){
  char label[48]="Local storage";
  unsigned pages=ssx3_profile_page_count(base);
  if(pages>1)snprintf(label,sizeof label,"Page %u / %u",base->profile_page+1,pages);
  return storage_text(out,capacity,label,error);
 }
 if(status==4){if(!format_dialog(base,"kT_MEMOVNotFormattedXBOX",name,0,0,nested,error))return 0;name=nested;}
 else if(status==0&&base->manager->free_blocks[slot]<(uint64_t)ssx3_native_save_new_blocks(base->manager->device,base->manager->payload_size)){
  if(!format_dialog(base,"kT_MEMFullMemoryUnit",name,0,0,text,error))return 0;
  if(!format_dialog(base,"kT_MEMOVNotFormattedXBOX",text,0,0,nested,error))return 0;name=nested;
 }
 if(status==1){if(!format_dialog(base,"kT_MEMInvalidCardXBOX",name,0,0,text,error))return 0;name=text;}
 else if(status==4||status==7){if(!format_dialog(base,"kT_MEMOVNotFormattedXBOX",name,0,0,text,error))return 0;name=text;}
 size_t n=0;do{if(n>=capacity){*error=ENAMETOOLONG;return 0;}out[n]=name[n];}while(name[n++]);return 1;
}
int ssx3_save_context_unmounted_page(struct ssx3_save_context_base *base,int *error)
{
 if(!error)return 0;*error=0;if(!base||!base->screen){*error=EINVAL;return 0;}
 base->dialog_phase=1;if(!show_initial_page(base,error))return 0;
 if(!blank_status_text(base,error))return 0;
 return 1;
}
int ssx3_save_context_is_ready(struct ssx3_save_context_base *base,int *ready,int *error)
{
 if(!error)return 0;*error=0;if(!base||!base->manager||!ready){*error=EINVAL;return 0;}
 struct ssx3_native_save_manager *m=base->manager;
 *ready=0;
 if(base->dialog_phase==0||base->dialog_phase==6||!m->started||m->navigation_busy)return 1;
 if(!m->device){*error=ENODEV;return 0;}
 if(m->creation_active||m->deletion_pending||ssx3_native_save_device_busy(m->device)||m->event==6||m->event==1)return 1;
 *ready=1;return 1; /* 121260 is the original device +128 true-return leaf. */
}
int ssx3_save_context_show_page(struct ssx3_save_context_base *base,unsigned page,int *error)
{
 if(!error)return 0;*error=0;if(!base||!base->screen){*error=EINVAL;return 0;}
 if(page==1)return show_initial_page(base,error);
 if(page==3)return show_mounted_page(base,error);
 *error=ENOTSUP;return 0;
}
int ssx3_save_context_sync_selection(struct ssx3_save_context_base *base,int *error)
{
 if(!error)return 0;*error=0;if(!base||!base->screen){*error=EINVAL;return 0;}
 struct ssx3_ui_object *object=ssx3_ui_graph_find(&base->screen->graph,ssx3_ui_name_id("onmenu"));
 if(!object)return 1;if(!object->definition||object->definition->node_kind!=3){*error=EINVAL;return 0;}
 struct ssx3_ui_menu *menu=(struct ssx3_ui_menu *)object;unsigned char index=menu->selected_index;
 if(!menu->selected||(menu->selected->flags&UINT32_C(0x20)))
  if(!ssx3_ui_menu_find_available(menu,0,&index,error))return 0;
 if(index==0xff)index=0;
 if(!ssx3_ui_menu_select_index(menu,index,error))return 0;base->selected_index=index;return 1;
}
/* The callbacks configure a real modal, then the original Continue label.
 * A retained phase prevents replaying registration if the label update fails. */
static int callback_message(struct ssx3_save_context_base *c,unsigned kind,unsigned code,
 const uint16_t *message,int choices,int depth,const char *button_key,int *error)
{
 if(c->dialog_callback_phase&&c->dialog_callback_kind!=kind){*error=EBUSY;return 0;}
 if(!c->dialog_callback_phase){c->dialog_callback_kind=kind;c->popup_code=code;c->dialog_callback_phase=1;}
 if(c->dialog_callback_phase==1){if(!show_message(c,message,(unsigned)choices,depth,0,error))return 0;c->dialog_callback_phase=2;}
 if(c->dialog_callback_phase==2&&button_key){
  c->modal_layout.choices[0].kind=3;
  c->modal_layout.choices[0].value.locale_key=ssx3_ui_name_id(button_key);
  if(!ssx3_autoload_popup_set_layout(c->popup,&c->modal_layout,error))return 0;
 }
 c->dialog_callback_phase=0;return 1;
}
int ssx3_autoload_context_load_failed(struct ssx3_save_context_base *c,int *error)
{
 if(!error)return 0;*error=0;if(!c||!c->manager){*error=EINVAL;return 0;}
 uint16_t text[800];if(!format_dialog(c,"kT_MEMOVLoadContentFailed",c->device_name,0,0,text,error))return 0;
 return callback_message(c,1,10,text,1,0,NULL,error);
}
int ssx3_autoload_context_write_failed(struct ssx3_save_context_base *c,int *error)
{
 if(!error)return 0;*error=0;if(!c||!c->manager){*error=EINVAL;return 0;}
 c->popup_code=11;const uint16_t *text=NULL;if(!ssx3_ui_locale_lookup(c->process->locale,
  ssx3_ui_name_id("kT_MEMOVSaveFailedNonPull"),&text,error))return 0;
 return callback_message(c,2,11,text,1,0,"kT_CMNContinue",error);
}
int ssx3_autoload_context_write_complete(struct ssx3_save_context_base *c,int *error)
{
 if(!error)return 0;*error=0;if(!c||!c->manager){*error=EINVAL;return 0;}
 c->flag_491=0;c->flag_46c=0;c->dialog_phase=1;c->flag_496=0;
 const uint16_t *text=NULL;
 if(!ssx3_ui_locale_lookup(c->process->locale,ssx3_ui_name_id("kT_MEMOVSaveDone"),&text,error))return 0;
 return callback_message(c,3,5,text,1,0,"kT_CMNContinue",error);
}
int ssx3_autoload_context_capacity_dialog(struct ssx3_autoload_context *c,int *error)
{
 if(!error)return 0;*error=0;if(!c||!c->base.manager){*error=EINVAL;return 0;}
 if(c->base.dialog_callback_phase&&c->base.dialog_callback_kind!=4){*error=EBUSY;return 0;}
 if(!c->base.dialog_callback_phase){
  struct ssx3_game_configuration *configuration=NULL;
  if(!ssx3_game_services_configuration(c->base.frontend->process->services,&configuration,error))return 0;
  if(!configuration){*error=EIO;return 0;}
  c->base.popup_code=20;c->base.dialog_callback_kind=4;c->base.dialog_callback_phase=1;
 }
 if(c->base.manager->selected_device!=0){*error=ENOTSUP;return 0;}
 if(c->base.dialog_callback_phase==1){uint16_t text[800];
  uint64_t free_blocks=c->base.manager->free_blocks[0];
  if(!space_text(text,800,c->required_blocks>free_blocks?c->required_blocks-free_blocks:c->required_blocks,1,error))return 0;
  if(!show_message(&c->base,text,2,0,0,error))return 0;c->base.dialog_callback_phase=2;}
 if(c->base.dialog_callback_phase==2){
  c->base.modal_layout.choices[0].kind=3;c->base.modal_layout.choices[0].value.locale_key=ssx3_ui_name_id("kT_MEMGenContinue");
  if(!ssx3_autoload_popup_set_layout(c->base.popup,&c->base.modal_layout,error))return 0;c->base.dialog_callback_phase=3;}
 if(c->base.dialog_callback_phase==3){
  c->base.modal_layout.choices[1].kind=2;c->base.modal_layout.choices[1].value.narrow="Open save folder";
  if(!ssx3_autoload_popup_set_layout(c->base.popup,&c->base.modal_layout,error))return 0;c->base.dialog_callback_phase=4;}
 c->base.modal_layout.context_value=(int32_t)c->required_blocks;
 if(!ssx3_autoload_popup_set_layout(c->base.popup,&c->base.modal_layout,error))return 0;
 c->base.dialog_callback_phase=0;return 1;
}
int ssx3_autoload_context_device_removed(struct ssx3_save_context_base *c,int *error)
{
 if(!error)return 0;*error=0;if(!c||!c->manager){*error=EINVAL;return 0;}
 unsigned slot=c->manager->selected_device;if(slot>=9){*error=EINVAL;return 0;}
 const uint16_t empty[]={0},*device=empty;
 /* 1201D0 zeroes all names; native removable slots have no mount producer. */
 if(!slot&&!ssx3_ui_locale_lookup(c->process->locale,
  ssx3_ui_name_id("kT_MEMHardDisk"),&device,error))return 0;
 uint16_t text[800];if(!format_dialog(c,"kT_MEMOVPulledOutXBOX",device,0,0,text,error))return 0;
 return callback_message(c,5,9,text,1,0,NULL,error);
}
int ssx3_autoload_context_corrupt(struct ssx3_save_context_base *c,int *error)
{
 if(!error)return 0;*error=0;if(!c||!c->manager){*error=EINVAL;return 0;}
 uint16_t name[260],text[800];if(!selection_display_to(c,name,260,error))return 0;
 if(!format_dialog(c,"kT_MEMOVGameCorruptXBOX",name,0,0,text,error))return 0;
 return callback_message(c,6,12,text,1,0,NULL,error);
}
int ssx3_autoload_context_already_exists(struct ssx3_save_context_base *c,int *error)
{
 if(!error)return 0;*error=0;if(!c||!c->manager){*error=EINVAL;return 0;}
 c->popup_code=23;const uint16_t *text=NULL;if(!ssx3_ui_locale_lookup(c->process->locale,
  ssx3_ui_name_id("kT_FENameAlreadyExists"),&text,error))return 0;
 if(!callback_message(c,7,23,text,1,0,"kT_MEMGenContinue",error))return 0;
 c->dialog_phase=1;return 1;
}
int ssx3_autoload_context_delete_failed(struct ssx3_save_context_base *c,int *error)
{
 if(!error)return 0;*error=0;if(!c||!c->manager){*error=EINVAL;return 0;}
 const uint16_t *text=NULL;if(!ssx3_ui_locale_lookup(c->process->locale,
  ssx3_ui_name_id("kT_MEMOVDeleteFailedErrorXBOX"),&text,error))return 0;
 return callback_message(c,11,8,text,1,0,"kT_CMNContinue",error);
}
int ssx3_autoload_context_delete_complete(struct ssx3_save_context_base *c,int *error)
{
 if(!error)return 0;*error=0;if(!c){*error=EINVAL;return 0;}
 /* 78130: autoload8D460 sets49B, while Profile/Device inherit79980's
  * zero. The latter must replace the progress popup with the real one-choice
  * deletion result before the shared phase4->1 tail. */
 if(!c->flag_49b){
  const uint16_t *text=NULL;
  if(!ssx3_ui_locale_lookup(c->process->locale,ssx3_ui_name_id("kT_MEMDeleteSuccess"),&text,error))return 0;
  if(!callback_message(c,15,7,text,1,0,"kT_CMNContinue",error))return 0;
 }
 if(c->dialog_phase==4)c->dialog_phase=1;return 1;
}
int ssx3_autoload_context_invalid_device(struct ssx3_save_context_base *c,int *error)
{
 if(!error)return 0;*error=0;if(!c||!c->manager){*error=EINVAL;return 0;}
 if(c->manager->selected_device!=0){*error=ENOTSUP;return 0;}
 if(c->dialog_callback_phase&&c->dialog_callback_kind!=10){*error=EBUSY;return 0;}
 if(!c->dialog_callback_phase){c->popup_code=18;c->dialog_callback_kind=10;c->dialog_callback_phase=1;}
 if(c->dialog_callback_phase==1){const uint16_t *name=NULL;uint16_t text[800],wrapped[800],outer[800];
  if(!ssx3_ui_locale_lookup(c->process->locale,ssx3_ui_name_id("kT_MEMHardDisk"),&name,error))return 0;
  unsigned status=c->manager->device_status[0];
  uint64_t required=ssx3_native_save_new_blocks(c->manager->device,c->manager->payload_size);
  if(status==0&&c->manager->free_blocks[0]<required){
   if(!format_dialog(c,"kT_MEMFullMemoryUnit",name,0,0,wrapped,error))return 0;name=wrapped;
   if(!format_dialog(c,"kT_MEMOVNotFormattedXBOX",name,0,0,outer,error))return 0;name=outer;
  }else if(status==4){
   if(!format_dialog(c,"kT_MEMOVNotFormattedXBOX",name,0,0,wrapped,error))return 0;name=wrapped;
  }
  if(!format_dialog(c,"kT_MEMInvalidCardXBOX",name,0,0,text,error))return 0;
  if(!show_message(c,text,2,0,0,error))return 0;c->dialog_callback_phase=2;}
 if(c->dialog_callback_phase==2){c->modal_layout.choices[0].kind=3;
  c->modal_layout.choices[0].value.locale_key=ssx3_ui_name_id("kT_MEMOVRetry");
  if(!ssx3_autoload_popup_set_layout(c->popup,&c->modal_layout,error))return 0;c->dialog_callback_phase=3;}
 c->modal_layout.choices[1].kind=3;c->modal_layout.choices[1].value.locale_key=ssx3_ui_name_id("kT_BTNCancel");
 if(!ssx3_autoload_popup_set_layout(c->popup,&c->modal_layout,error))return 0;
 c->dialog_callback_phase=0;return 1;
}
int ssx3_autoload_context_corrupt_save(struct ssx3_save_context_base *c,int *error)
{
 if(!error)return 0;*error=0;if(!c||!c->manager){*error=EINVAL;return 0;}
 if(c->manager->selected_device!=0){*error=ENOTSUP;return 0;}
 const uint16_t *text=NULL;
 if(!ssx3_ui_locale_lookup(c->process->locale,ssx3_ui_name_id("kT_MEMCorruptSaveXboxHD"),&text,error))return 0;
 return callback_message(c,14,13,text,0,0,NULL,error);
}
int ssx3_autoload_context_confirm_overwrite(struct ssx3_save_context_base *c,int *error)
{
 if(!error)return 0;*error=0;if(!c||!c->manager){*error=EINVAL;return 0;}
 uint16_t name[260],text[800];if(!selection_display_to(c,name,260,error))return 0;
 if(!format_dialog(c,"kT_MEMOVOverWriteFile",name,0,0,text,error))return 0;
 return callback_message(c,13,1,text,2,0,NULL,error);
}
int ssx3_autoload_context_confirm_delete(struct ssx3_save_context_base *c,int *error)
{
 if(!error)return 0;*error=0;if(!c||!c->manager){*error=EINVAL;return 0;}
 c->popup_code=3;uint16_t name[260],text[800];if(!selection_display_to(c,name,260,error))return 0;
 if(!format_dialog(c,"kT_MEMConfirmDeleteXBOX",name,0,0,text,error))return 0;
 return callback_message(c,8,3,text,2,0,NULL,error);
}
int ssx3_autoload_context_too_big(struct ssx3_save_context_base *c,int *error)
{
 if(!error)return 0;*error=0;if(!c||!c->manager){*error=EINVAL;return 0;}
 if(c->manager->selected_device!=0){*error=ENOTSUP;return 0;}
 c->popup_code=19;uint64_t available=c->manager->free_blocks[0];
 uint64_t required=ssx3_native_save_new_blocks(c->manager->device,c->manager->payload_size);
 uint64_t delta=c->manager->write_shortfall;
 if(!delta&&required>available)delta=required-available;
 uint16_t text[800];
 if(!space_text(text,800,delta,1,error))return 0;
 return callback_message(c,9,19,text,1,3,NULL,error);
}
int ssx3_save_context_create_edit_popup(struct ssx3_save_context_base *base,int *error)
{
 if(!error)return 0;*error=0;if(!base||!base->manager){*error=EINVAL;return 0;}
 if(base->dialog_callback_phase&&base->dialog_callback_kind!=12){*error=EBUSY;return 0;}
 if(!base->dialog_callback_phase){base->popup_code=2;base->dialog_callback_kind=12;base->dialog_callback_phase=1;}
 if(base->dialog_callback_phase==1){const uint16_t *message=NULL;
  if(!ssx3_ui_locale_lookup(base->process->locale,ssx3_ui_name_id("kT_POPUP200CreateEdit"),&message,error))return 0;
  if(!show_message(base,message,2,0,0,error))return 0;base->dialog_callback_phase=2;}
 base->modal_layout.selected=1;
 if(!ssx3_autoload_popup_set_layout(base->popup,&base->modal_layout,error))return 0;
 base->dialog_callback_phase=0;return 1;
}
int ssx3_save_context_progress_popup(struct ssx3_save_context_base *base,int *error)
{
 if(!error)return 0;*error=0;if(!base||!base->manager){*error=EINVAL;return 0;}
 base->popup_code=22;uint16_t message[800];if(!status_message(base,message,error))return 0;
 /* 7712F's third argument is one: 78C1C/25 publishes zero choices and
  * layout+9C=1. 7DFCE/7C7B0 then continues the real parent during I/O. */
 if(!show_message(base,message,0,0,1,error))return 0;base->popup_refresh=1;return 1;
}
/* 79090's choice effects. The two branches that open a further popup must
 * wait for that real modal owner; they are not successful completions. */
static int popup_choice(struct ssx3_save_context_base *c,unsigned choice,int *error)
{
 switch(c->popup_code){
 case 1:if(!choice){c->dialog_phase=3;c->flag_496=1;}else reset_device_dialog(c);break;
 case 2:
  if(choice)c->dialog_phase=1;
  else {
   if(!ssx3_native_save_device_mounted(c->manager->device,c->manager->applied_device)){
    int e=ssx3_native_save_manager_dispatch(c->manager,4);if(e){*error=e;return 0;}
   }else {
    c->flag_497=1;if(!selection_display_to(c,c->device_name,sizeof c->device_name/sizeof c->device_name[0],error))return 0;
    c->flag_46c=1;c->dialog_phase=5;
    if(!ssx3_save_context_progress_popup(c,error))return 0;
   }
  }
  break;
 case 3:c->flag_46e=0;if(!choice){c->flag_46c=1;c->flag_492=1;}else reset_device_dialog(c);break;
 case 4:case 5:case 6:c->dialog_phase=6;break;
 case 12:
  if(!choice){reset_device_dialog(c);c->dialog_phase=1;}
  else if(choice==1)c->flag_495=1;
  else {const uint16_t *message=NULL;c->popup_code=13;
   if(c->manager->selected_device!=0){*error=ENOTSUP;return 0;}
   if(!ssx3_ui_locale_lookup(c->process->locale,ssx3_ui_name_id("kT_MEMCorruptSaveXboxHD"),&message,error))return 0;
   if(!show_message(c,message,0,0,0,error))return 0;return 2;}
  break;
 case 7:
  c->flag_46c=c->flag_492=0;if(c->flag_497)reset_device_dialog(c);
  if(c->flag_491)c->flag_46c=1;break;
 case 8:case 23:case 24:reset_device_dialog(c);break;
 case 9:if(!choice)reset_device_dialog(c);else c->flag_495=1;break;
 case 10:if(!choice)reset_device_dialog(c);break;
 case 11:c->flag_496=0;reset_device_dialog(c);break;
 case 13:reset_device_dialog(c);c->dialog_phase=6;break;
 case 14:case 15:
  c->flag_46e=0;if(!choice){c->flag_46c=1;c->flag_494=1;}
  else if(choice==1){c->flag_494=0;reset_device_dialog(c);}break;
 case 16:c->flag_494=0;c->flag_497=0;c->device_name[0]=0;c->flag_46c=c->flag_491!=0;break;
 case 17:c->flag_494=0;reset_device_dialog(c);break;
 case 18:if(!choice)c->flag_495=1;else reset_device_dialog(c);break;
 case 19:if(!choice)c->flag_496=0;reset_device_dialog(c);break;
 default:break;
 }
 return 1;
}
int ssx3_save_context_parent_notify(struct ssx3_save_context_base *c,struct ssx3_ui_context *child,uint32_t event,int *error)
{
 (void)child;if(!error)return 0;*error=0;if(!c||!c->manager){*error=EINVAL;return 0;}
 if(c->notify_error){*error=c->notify_error;return 0;}
 if(c->notify_phase&&c->notify_event!=event){*error=EBUSY;return 0;}
 if(!c->notify_phase){
  c->notify_event=event;
  if(event==0x16){
   if(c->nested_input_active)c->nested_input_active=0;
   else {if(c->popup_code==22)c->popup_refresh=0;c->popup=NULL;}
  }else if(event>=0x0f&&event<=0x11){
   c->dialog_result=-1;
   int choice_result=popup_choice(c,event-0x0f,error);
   if(!choice_result){c->notify_error=*error?*error:EIO;return 0;}
   if(choice_result!=2&&c->popup_code!=22){struct ssx3_ui_context *head=c->fe.base.engine->first_primary_context;
    if(head)head->state_flags=(uint16_t)((head->state_flags&0xc6ffu)|0x680u);}
   if(choice_result!=2)c->popup_refresh=0;
  }
  c->notify_phase=1;
 }
 c->notify_phase=0;return 1;
}
int ssx3_autoload_context_parent_notify(struct ssx3_autoload_context *c,struct ssx3_ui_context *child,uint32_t event,int *error)
{
 if(!error)return 0;*error=0;
 if(!c||!c->base.manager){*error=EINVAL;return 0;}
 if(c->base.popup_code==20&&event==0x10){
  int32_t value=0;
  if(!child||child->parent!=&c->base.fe.base||child!=(struct ssx3_ui_context *)c->base.popup||
     !ssx3_autoload_popup_context_value(c->base.popup,&value)||value<=0||(uint32_t)value!=c->required_blocks){
   *error=EINVAL;return 0;
  }
  c->dashboard_request=(struct ssx3_autoload_dashboard_request){
   .kind=2,.reason=0x55,.source=child,.source_value_available=1,.source_value=(uint32_t)value};
  int e=ENAMETOOLONG;
  for(size_t capacity=1024;e==ENAMETOOLONG&&capacity<=524288;capacity*=2){
   char *url=malloc(capacity);
   if(!url){e=ENOMEM;break;}
   e=ssx3_native_save_device_folder_url(c->base.manager->device,url,capacity);
   if(!e&&SDL_OpenURL(url)!=0)e=EIO;
   free(url);
  }
  struct ssx3_autoload_popup_layout *layout=&c->base.modal_layout;
  layout->choice_count=3;layout->selected=2;
  layout->choices[2].kind=3;layout->choices[2].value.locale_key=ssx3_ui_name_id("kT_MEMOVRetry");
  if(e){
   fprintf(stderr,"Cannot open save folder (error %d)\n",e);
   layout->body.kind=2;layout->body.value.narrow="Could not open the save folder. Free disk space, then choose Retry.";
  }else{
   layout->body.kind=1;layout->body.value.wide=c->base.modal_message[c->base.modal_buffer];
  }
  return ssx3_autoload_popup_set_layout(c->base.popup,layout,error);
 }
 if(c->dashboard_request.source&&(event==0x16||event==0x0f||event==0x11))
  c->dashboard_request=(struct ssx3_autoload_dashboard_request){0};
 if(!ssx3_save_context_parent_notify(&c->base,child,event,error))return 0;
 c->base.notify_phase=1;
 if(c->base.popup_code==21){
  if(c->base.notify_phase==1){int e=ssx3_native_save_manager_select_device(c->base.manager,0);if(e){*error=e;return 0;}c->base.notify_phase=2;}
  if(c->base.notify_phase==2){int e=ssx3_native_save_manager_apply_device(c->base.manager);if(e){*error=e;return 0;}c->base.notify_phase=3;}
  if(c->saved_mask&1u){if(!transfer_main_menu(c,error))return 0;}
  else if(!ssx3_autoload_context_start_record(c,SSX3_SAVE_MANAGER_PROFILE,error))return 0;
 }else if(c->base.popup_code==10&&event==0x0f){if(!transfer_main_menu(c,error))return 0;}
 else if(c->base.popup_code==20&&event==0x0f){
  if(c->base.notify_phase==1){reset_device_dialog(&c->base);c->base.notify_phase=2;}
  if(c->base.notify_phase==2){int e=ssx3_native_save_manager_update(c->base.manager);if(e){*error=e;return 0;}c->base.notify_phase=3;}
  if(c->base.notify_phase==3){c->capacity_checked=1;c->capacity_phase=1;c->base.notify_phase=4;}
  if(!ssx3_autoload_context_check_capacity(c,error))return 0;
 }else if(c->base.popup_code==20&&event==0x11){
  c->base.flag_495=1;
 }
 c->base.notify_phase=0;return 1;
}
const struct ssx3_autoload_dashboard_request *ssx3_autoload_context_dashboard_request(const struct ssx3_autoload_context *c)
{return c&&c->dashboard_request.source?&c->dashboard_request:NULL;}
/* 76960. Slot zero has no removable-device hotplug producer; the first
 * selected-device change still performs the original filter scan. */
int ssx3_autoload_context_refresh_device(struct ssx3_save_context_base *context,int *error)
{
 if(!error)return 0;*error=0;
 if(!context||!context->manager){*error=EINVAL;return 0;}
 struct ssx3_native_save_manager *m=context->manager;unsigned slot=m->selected_device;
 if(!m->device){*error=ENODEV;return 0;}
 if(slot>=9){*error=EINVAL;return 0;}
 if(m->device_status[slot]==1||m->creation_active||m->deletion_pending||
    ssx3_native_save_device_busy(m->device)||!m->device_active||context->flag_46c)return 1;
 if(m->device_status[slot]==4||m->device_status[slot]==7||slot!=m->applied_device)return 1;
 if(context->dialog_result==(int32_t)slot)return 1;
 context->dialog_result=(int32_t)slot;
 int e=ssx3_native_save_manager_scan_filter(m,context->profile_name);if(e){*error=e;return 0;}
 return 1;
}
/* DE3A0: construct the current real slot-zero status message. */
static int status_message(struct ssx3_save_context_base *context,uint16_t output[800],int *error)
{
 struct ssx3_native_save_manager *m=context->manager;unsigned event=m->event;
 if(m->selected_device>=9){*error=EINVAL;return 0;}
 if(m->selected_device!=0&&event!=4){*error=ENOTSUP;return 0;}
 const uint16_t empty[]={0};
 const char *key=NULL;int formatted=0;uint16_t argument[260];const uint16_t *value=argument;
 if(event==0||event==2||event==3||event==6||event==7||event==0x0d||event==0x1d||(event>=0x31&&event<=0x36))
  key="kT_MEMOVCheckingCardXBOX";
 else if(event>=0x0f&&event<=0x12){
  int e=ssx3_native_save_manager_format_creation_name(m,argument,sizeof argument/sizeof *argument);if(e){*error=e;return 0;}
  if(m->kind==SSX3_SAVE_MANAGER_PROFILE)value=ssx3_save_profile_label(argument);
  key="kT_MEMOVSaveToHardDrive";formatted=1;
 }else if((event>=0x1f&&event<=0x22)||event==0x19||event==0x1a||event==0x2c){
  if(!selection_display_to(context,argument,sizeof argument/sizeof *argument,error))return 0;
  key=event>=0x1f&&event<=0x22?"kT_MEMOVLoadingFromHD":"kT_MEMDeletingXBOXHD";formatted=1;
 }else if(event==4){
  const uint16_t *device=empty;
  if(!m->selected_device&&!ssx3_ui_locale_lookup(context->process->locale,ssx3_ui_name_id("kT_MEMHardDisk"),&device,error))return 0;
  value=device;key="kT_MEMOVNoCardsErrorXBOX";formatted=2;
 }else {output[0]=0;return 1;}
 const uint16_t *format=NULL;
 const struct ssx3_host_install *host=ssx3_host_install_current();
 if(host&&!host->language&&ssx3_native_save_device_local(m->device)&&formatted!=2){
  if(!formatted)return storage_text(output,800,"Checking local storage...",error);
  const char *action=event==0x19||event==0x1a||event==0x2c?"Deleting ":event>=0x1f?"Loading ":"Saving ";
  size_t n=strlen(action);
  if(!storage_text(output,800,action,error))return 0;
  for(size_t j=0;value[j];j++){if(n>=796){*error=EOVERFLOW;return 0;}output[n++]=value[j];}
  return storage_text(output+n,800-n,"...",error);
 }
 if(!ssx3_ui_locale_lookup(context->process->locale,ssx3_ui_name_id(key),&format,error))return 0;
 size_t used=0;
 for(size_t i=0;format[i];++i){uint16_t c=format[i];
  if(formatted&&c=='%'&&format[i+1]){
   c=format[++i];if(c=='l'&&format[i+1]=='s')c=format[++i];
   if(c=='s'){for(size_t j=0;value[j];++j){if(used+1>=800){*error=EOVERFLOW;return 0;}output[used++]=value[j];}continue;}
   if(formatted==2&&c=='c'){if(used+1>=800){*error=EOVERFLOW;return 0;}output[used++]=m->selected_device?(uint16_t)('A'+((m->selected_device-1u)&1u)):'0';continue;}
   if(c!='%'){*error=ENOTSUP;return 0;}
  }
  if(used+1>=800){*error=EOVERFLOW;return 0;}output[used++]=c;
 }
 output[used]=0;return 1;
}
/* 8CC10 applies the status text only for these original live events. */
int ssx3_autoload_context_update_status(struct ssx3_autoload_context *context,int *error)
{
 if(!error)return 0;*error=0;
 if(!context||!context->base.manager||!context->base.screen){*error=EINVAL;return 0;}
 struct ssx3_ui_object *object=ssx3_ui_graph_find(&context->base.screen->graph,ssx3_ui_name_id("mc messages"));
 if(!object||!object->definition||object->definition->node_kind!=7){*error=EILSEQ;return 0;}
 unsigned event=context->base.manager->event;
 int scanning=event==2||event==3||event==6||(event>=0x31&&event<=0x36);
 int loading=event>=0x1f&&event<=0x22;
 if(!scanning&&!loading){object->flags&=~UINT32_C(0x40);return 1;}
 uint16_t output[800];if(!status_message(&context->base,output,error))return 0;
 size_t used=0;while(output[used])++used;
 struct ssx3_ui_text *text=(struct ssx3_ui_text *)object;
 if(!context->base.frontend->process->text_globals){*error=EINVAL;return 0;}
 if(!ssx3_ui_text_set_wrapped(text,output,used,&context->base.frontend->process->text_globals->separator,error))return 0;
 object->flags|=UINT32_C(0x40);return 1;
}
static int show_initial_page(struct ssx3_save_context_base *context,int *error)
{
 if(context->status_page==1&&!context->status_effect_phase)return 1;
 if(context->status_page!=1){context->status_page=1;context->status_effect_phase=1;}
 if(context->status_effect_phase==1){struct ssx3_ui_object *o=ssx3_ui_graph_find(&context->screen->graph,ssx3_ui_name_id("onmenu"));
  if(o&&!ssx3_ui_node_set_active(o,0,error))return 0;context->status_effect_phase=2;}
 if(context->status_effect_phase==2){struct ssx3_ui_object *o=ssx3_ui_graph_find(&context->screen->graph,ssx3_ui_name_id("offmenu"));
  if(o&&!ssx3_ui_node_set_active(o,1,error))return 0;context->status_effect_phase=3;}
 if(context->status_effect_phase==3){
  if(!checking_text(context,error))return 0;
  const struct ssx3_ui_action *a=ssx3_ui_action_by_id(&context->screen->actions,ssx3_ui_name_id("off"));
  if(a&&ssx3_ui_event_enqueue(&context->screen->events,a->number,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
  context->status_effect_phase=0;}
 return 1;
}
/* 76710 -> 78840 page 2: checking presentation. */
static int show_checking_page(struct ssx3_save_context_base *context,int *error)
{
 if(context->status_page==2&&!context->status_effect_phase)return 1;
 if(context->status_page!=2){context->status_page=2;context->status_effect_phase=1;}
 if(context->status_effect_phase==1){struct ssx3_ui_object *o=ssx3_ui_graph_find(&context->screen->graph,ssx3_ui_name_id("onmenu"));
  if(o&&!ssx3_ui_node_set_active(o,0,error))return 0;context->status_effect_phase=2;}
 if(context->status_effect_phase==2){struct ssx3_ui_object *o=ssx3_ui_graph_find(&context->screen->graph,ssx3_ui_name_id("offmenu"));
  if(o&&!ssx3_ui_node_set_active(o,1,error))return 0;context->status_effect_phase=3;}
 if(context->status_effect_phase==3){if(!checking_text(context,error))return 0;
  const struct ssx3_ui_action *a=ssx3_ui_action_by_id(&context->screen->actions,ssx3_ui_name_id("file display"));
  if(a&&ssx3_ui_event_enqueue(&context->screen->events,a->number,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
  context->status_effect_phase=0;}
 return 1;
}
/* 8C6E0 / 78390. Publication remains disabled until the concrete popup
 * and the MainMenu transfer are connected to their actual owners. */
static int refresh_progress_message(struct ssx3_save_context_base *base,int *error)
{
 if(!base->popup){*error=EIO;return 0;}
 unsigned buffer=base->modal_buffer^1u;uint16_t message[800];
 if(!status_message(base,message,error))return 0;
 size_t i=0;do{base->modal_message[buffer][i]=message[i];}while(message[i++]);
 base->modal_layout.body.kind=1;base->modal_layout.body.value.wide=base->modal_message[buffer];
 if(!ssx3_autoload_popup_set_layout(base->popup,&base->modal_layout,error))return 0;
 base->modal_buffer=buffer;return 1;
}
int ssx3_save_context_ensure_manager(struct ssx3_save_context_base *,int *);
/* 78390. The derived owner supplies the actual +64/+80/+94/+98 virtuals. */
int ssx3_save_context_base_resume_update(struct ssx3_save_context_base *base,int *error)
{
 if(!error)return 0;*error=0;
 if(!base||!base->process||!base->screen||!base->derived_ops||!base->ui_update_stage||base->ui_update_stage>8){*error=EINVAL;return 0;}
 if(base->ui_update_stage==1){
  if(!ssx3_save_context_ensure_manager(base,error)||!ssx3_autoload_context_begin_updates(base,error))return 0;
  base->ui_update_stage=2;
 }
 struct ssx3_native_save_manager *m=base->manager;if(!m){*error=ENODATA;return 0;}
 if(base->ui_update_stage==2){
  if(base->dialog_phase==6&&!base->flag_46e&&!m->device){*error=ENODEV;return 0;}
  int busy=m->creation_active||m->deletion_pending||ssx3_native_save_device_busy(m->device);
  if(base->dialog_phase!=6||(base->flag_46e?m->event!=1:busy)){
   int e=ssx3_native_save_manager_update(m);if(e){*error=e;return 0;}}
  if(base->dialog_phase!=1)base->dialog_result=-1;base->ui_update_stage=3;
 }
 if(base->ui_update_stage==3){
  switch(base->dialog_phase){
  case 0:if(!show_checking_page(base,error))return 0;break;
  case 1:if(!ssx3_autoload_context_refresh_device(base,error))return 0;break;
  case 2:base->dialog_phase=1;break;
  case 3:case 4:case 5:break;
  case 6:{
   int busy=m->creation_active||m->deletion_pending||ssx3_native_save_device_busy(m->device);
   if(base->flag_46e?m->event==1:!busy){
    if(!base->derived_ops->return_80){*error=ENOTSUP;return 0;}
    if(!base->derived_ops->return_80(base,error))return 0;}
   break;}
  default:break;
  }
  base->ui_update_stage=4;
 }
 if(base->ui_update_stage==4){
  if(!base->popup_refresh&&!base->flag_49c&&!base->flag_49b){
   unsigned event=m->event;
   if(event==0x28||event==0x0b||(event>=0x0f&&event<=0x12)||event==0x1f||
      (event>=0x20&&event<=0x22)||event==0x2c||event==0x19||event==0x1a)
    if(!ssx3_save_context_progress_popup(base,error))return 0;
  }
  base->ui_update_stage=5;
 }
 if(base->ui_update_stage==5){if(base->popup_refresh&&base->popup_code==22&&!refresh_progress_message(base,error))return 0;base->ui_update_stage=6;}
 if(base->ui_update_stage==6){
  if(!base->derived_ops->status_64){*error=ENOTSUP;return 0;}
  if(!base->derived_ops->status_64(base,error))return 0;base->ui_update_stage=7;
 }
 if(!base->popup){
  if(!m->device||m->applied_device>=9){*error=ENODEV;return 0;}
  unsigned index=base->selected_index;struct ssx3_ui_object *object=ssx3_ui_graph_find(&base->screen->graph,ssx3_ui_name_id("onmenu"));
  if(object){if(!object->definition||object->definition->node_kind!=3){*error=EINVAL;return 0;}index=((struct ssx3_ui_menu *)object)->selected_index;}
  if(index>=6){*error=EINVAL;return 0;}
  unsigned status=m->device_status[m->applied_device];int mounted=status!=1;
  index=ssx3_profile_slot(base,index);
  int present=index<SSX3_PROFILE_SLOTS&&m->entries[index].name[0]!=0;
  if(base->ui_update_stage==7){
   if(base->derived_ops->visual_94&&!base->derived_ops->visual_94(base,(uint8_t)!(present&&mounted),error))return 0;
   base->ui_update_stage=8;
  }
  int unavailable=!(present&&mounted&&!base->flag_498&&!base->flag_499);
  int no_space=!m->entry_count&&m->free_blocks[m->applied_device]<(uint64_t)ssx3_native_save_new_blocks(m->device,m->payload_size)&&
   status!=1&&status!=4&&status!=7;
  int disable=no_space||!mounted||base->flag_498||base->flag_499;
  if(base->derived_ops->visual_98&&!base->derived_ops->visual_98(base,(uint8_t)unavailable,(uint8_t)disable,error))return 0;
 }
 if(base->dialog_phase!=1)base->dialog_result=-1;base->ui_update_stage=0;return 1;
}
int ssx3_save_context_base_update(struct ssx3_save_context_base *base,struct ssx3_native_ui_input *input,int *error)
{
 if(!error)return 0;*error=0;
 if(!base||!input||!base->process||!base->screen||!base->derived_ops){*error=EINVAL;return 0;}
 if(!base->process->process_context){*error=EINVAL;return 0;}
 struct ssx3_native_gameplay_state *game=base->process->process_context->gameplay;
 if(game&&(base->game!=game||base->fe.base.engine!=game->ui)){*error=ENOTSUP;return 0;}
 if(!base->ui_update_stage){
  if(!base->popup&&!base->nested_input_active){
   if(game){int requested=0;int e=ssx3_gameplay_controller_request(game,1,&requested);if(e){*error=e;return 0;}}
   if((!game||!game->state_service.state_block_214)&&!ssx3_native_ui_input_fe_update(input,&base->fe.base)){
    *error=base->fe.base.engine->native_error?base->fe.base.engine->native_error:EIO;return 0;}
  }
  base->ui_update_stage=1;
 }
 if(base->fe.base.input_pending)return 1;
 return ssx3_save_context_base_resume_update(base,error);
}
/* 8C6E0 runs the inherited body before its own animation retirement. */
int ssx3_autoload_context_update(struct ssx3_autoload_context *context,struct ssx3_native_ui_input *input,int *error)
{
 if(!context){if(error)*error=EINVAL;return 0;}
 if(!ssx3_save_context_base_update(&context->base,input,error))return 0;
 struct ssx3_native_save_manager *m=context->base.manager;
 if(m->event==1||context->base.dialog_phase==6){
  struct ssx3_ui_object *o=ssx3_ui_graph_find(&context->base.screen->graph,ssx3_ui_name_id("exclam"));
  if(o)ssx3_ui_object_clear_animation(o);
  o=ssx3_ui_graph_find(&context->base.screen->graph,ssx3_ui_name_id("mc messages"));
  if(!o){*error=EILSEQ;return 0;}o->flags&=~UINT32_C(0x40);
 }
 return 1;
}
static int start_load_animation(struct ssx3_autoload_context *context,int *error)
{
 if(!context->base.screen){*error=EINVAL;return 0;}
 enum ssx3_ui_bind_result result=ssx3_ui_graph_bind_animation(&context->base.screen->graph,
  ssx3_ui_name_id("exclam"),ssx3_ui_name_id("@loadanim"),9,0);
 if(result==SSX3_UI_BIND_OK||result==SSX3_UI_BIND_NOT_FOUND)return 1;
 *error=result==SSX3_UI_BIND_NOMEM?ENOMEM:EINVAL;return 0;
}
/* 8CCF0 / 8CE40: real record selection, then event 35 and the live screen
 * animation. Retained phases preserve already committed manager operations. */
int ssx3_autoload_context_start_record(struct ssx3_autoload_context *context,unsigned kind,int *error)
{
 if(!error)return 0;*error=0;
 if(!context||!context->base.manager||(kind!=SSX3_SAVE_MANAGER_PROFILE&&kind!=SSX3_SAVE_MANAGER_SETTINGS)){*error=EINVAL;return 0;}
 if(context->record_start_phase&&context->record_start_kind!=kind){*error=EBUSY;return 0;}
 struct ssx3_native_save_manager *m=context->base.manager;int e;
 if(!context->record_start_phase){context->record_start_kind=kind;
  context->scan_stage=kind==SSX3_SAVE_MANAGER_PROFILE?5:4;context->base.dialog_phase=5;
  context->base.record_kind=kind==SSX3_SAVE_MANAGER_PROFILE?0:2;context->record_start_phase=1;}
 if(context->record_start_phase==1){e=ssx3_native_save_manager_set_total_size(m,kind==SSX3_SAVE_MANAGER_PROFILE?SSX3_GAME_SAVE_PROFILE_BYTES:SSX3_GAME_SAVE_SETTINGS_BYTES);
  if(e){*error=e;return 0;}context->record_start_phase=2;}
 if(context->record_start_phase==2){e=ssx3_native_save_manager_set_kind(m,(enum ssx3_save_manager_kind)kind);
  if(e){*error=e;return 0;}context->record_start_phase=3;}
 if(context->record_start_phase==3){if(kind==SSX3_SAVE_MANAGER_PROFILE){m->selected=context->selected_slot;context->record_slot=context->selected_slot;}
  else context->record_slot=0;
  context->record_start_phase=4;}
 if(context->record_start_phase==4){e=ssx3_native_save_manager_dispatch(m,0x35);if(e){*error=e;return 0;}
  context->record_start_phase=5;}
 if(context->record_start_phase==5){if(kind==SSX3_SAVE_MANAGER_PROFILE){
   e=ssx3_native_save_manager_refresh_write_name(m);if(e){*error=e;return 0;}size_t i=0;
   do {context->base.profile_name[i]=m->name[i];} while(m->name[i++]&&i<sizeof context->base.profile_name/sizeof *context->base.profile_name);
   if(i==sizeof context->base.profile_name/sizeof *context->base.profile_name&&context->base.profile_name[i-1]){*error=ENAMETOOLONG;return 0;}}
  context->record_start_phase=6;}
 if(context->record_start_phase==6){if(kind==SSX3_SAVE_MANAGER_PROFILE){context->base.flag_497=1;
   if(!selection_display(context,error))return 0;context->base.flag_46c=1;}
  context->record_start_phase=7;}
 if(context->record_start_phase==7){if(!start_load_animation(context,error))return 0;
  if(kind==SSX3_SAVE_MANAGER_SETTINGS)context->record_start_phase=8;else context->record_start_phase=0;}
 if(context->record_start_phase==8){context->base.flag_497=1;if(!selection_display(context,error))return 0;
  context->base.flag_46c=1;context->record_start_phase=0;}
 return 1;
}

/* 8D2B0: perform the real block comparison before selecting the next
 * context. The device reports an unlimited directory count for this title. */
int ssx3_autoload_context_check_capacity(struct ssx3_autoload_context *context,int *error)
{
 if(!error)return 0;*error=0;
 if(!context||!context->base.manager){*error=EINVAL;return 0;}
 struct ssx3_native_save_manager *m=context->base.manager;
 if(context->capacity_checked&&!context->capacity_phase){
  if(context->scan_stage>3)return selection_display(context,error);
  return 1;
 }
 if(!context->capacity_phase){
  if(!ssx3_native_save_manager_has_device_error(m)){
   uint64_t free_blocks=0;int e=ssx3_native_save_manager_free_blocks(m,m->selected_device,&free_blocks);
   if(e){*error=e;return 0;}
   uint32_t required=0;
   if(context->missing_mask&2u)required+=(uint32_t)ssx3_native_save_new_blocks(m->device,SSX3_GAME_SAVE_SETTINGS_BYTES);
   if(context->missing_mask&1u)required+=(uint32_t)ssx3_native_save_new_blocks(m->device,SSX3_GAME_SAVE_PROFILE_BYTES);
   if(context->missing_mask&4u)required+=(uint32_t)ssx3_native_save_new_blocks(m->device,SSX3_REPLAY_LEGACY_BYTES);
   context->required_blocks=required;
   if(required>free_blocks){
    context->capacity_checked=1;
    e=ssx3_native_save_manager_dispatch(m,0x17);if(e){*error=e;return 0;}return 1;
   }
  }
  context->capacity_checked=1;context->capacity_phase=1;
 }
 if(context->saved_mask&1u){if(!transfer_main_menu(context,error))return 0;context->capacity_phase=0;return 1;}
 if(context->capacity_phase==1){int e=ssx3_native_save_manager_select_device(m,0);if(e){*error=e;return 0;}context->capacity_phase=2;}
 if(context->capacity_phase==2){int e=ssx3_native_save_manager_apply_device(m);if(e){*error=e;return 0;}context->capacity_phase=3;}
 if(context->capacity_phase==3){if(!ssx3_autoload_context_start_record(context,SSX3_SAVE_MANAGER_PROFILE,error))return 0;context->capacity_phase=0;}
 return 1;
}

/* 8C9D0: the transition runs once when the base enters phase 6; the
 * subsequent 35 update admissions are the actual game delay. */
int ssx3_autoload_context_ready(struct ssx3_autoload_context *context,int *ready,int *error)
{
 if(!error)return 0;*error=0;
 if(!context||!ready){*error=EINVAL;return 0;}*ready=0;
 if(context->transition_pending){
  struct ssx3_native_first_state *frontend=context->base.frontend;
  struct ssx3_fe_ui_delegate *delegate=frontend->fe_delegate;
  if(frontend->ui_engine->delegate){
   if(!delegate||frontend->ui_engine->delegate!=&delegate->base){*error=ENOTSUP;return 0;}
   if(delegate->transition_context&&!ssx3_fe_transition_show(delegate->transition_context,
      frontend->process->audio,&context->transition_phase,error))return 0;
  }
  context->transition_pending=0;return 1;
 }
 if(context->close_delay){
  if(context->close_delay>=35){*ready=1;return 1;}
  context->close_delay++;return 1;
 }
 if(context->base.dialog_phase==6){context->close_delay=1;context->transition_pending=1;
  return ssx3_autoload_context_ready(context,ready,error);}
 return 1;
}

unsigned ssx3_autoload_context_flag_491(const struct ssx3_save_context_base *c){return c->flag_491;}
unsigned ssx3_autoload_context_flag_497(const struct ssx3_save_context_base *c){return c->flag_497;}
unsigned ssx3_autoload_context_flag_492(const struct ssx3_save_context_base *c){return c->flag_492;}
unsigned ssx3_autoload_context_take_493(struct ssx3_save_context_base *c){unsigned v=c->flag_493;c->flag_493=0;return v;}
unsigned ssx3_autoload_context_flag_496(const struct ssx3_save_context_base *c){return c->flag_496;}
unsigned ssx3_autoload_context_flag_46c(const struct ssx3_save_context_base *c){return c->flag_46c;}
unsigned ssx3_autoload_context_flag_494(const struct ssx3_save_context_base *c){return c->flag_494;}
unsigned ssx3_autoload_context_take_495(struct ssx3_save_context_base *c){unsigned v=c->flag_495;c->flag_495=0;return v;}
unsigned ssx3_autoload_context_take_498(struct ssx3_save_context_base *c){unsigned v=c->flag_498;c->flag_498=0;if(v)c->dialog_result=-1;return v;}
unsigned ssx3_autoload_context_take_499(struct ssx3_save_context_base *c){unsigned v=c->flag_499;c->flag_499=0;if(v)c->dialog_result=-1;return v;}

/* Inherited 794B0 manager callbacks for the 90EE0 save context. */
int ssx3_save_context_common_scan_complete(struct ssx3_save_context_base *c,int *error)
{
 if(!error)return 0;*error=0;if(!c||!c->manager){*error=EINVAL;return 0;}
 if(!c->common_callback_phase){c->dialog_phase=1;int e=ssx3_native_save_manager_dispatch(c->manager,2);if(e){*error=e;return 0;}c->common_callback_phase=1;}
 if(ssx3_native_save_device_mounted(c->manager->device,c->manager->selected_device)){
  if(!show_mounted_page(c,error))return 0;
 }else if(!ssx3_save_context_unmounted_page(c,error))return 0;
 c->common_callback_phase=0;return 1;
}
int ssx3_save_context_common_restart_scan(struct ssx3_save_context_base *c,int *error)
{if(!error)return 0;*error=0;if(!c){*error=EINVAL;return 0;}return 1;} /* 765A0 RET */
int ssx3_save_context_common_reset_scan(struct ssx3_save_context_base *c,int *error)
{
 if(!error)return 0;*error=0;if(!c||!c->manager){*error=EINVAL;return 0;}
 struct ssx3_native_save_manager *m=c->manager;int e;
 if(!c->common_callback_phase){unsigned next=ssx3_native_save_device_local(m->device)?9:m->selected_device+1;
  e=ssx3_native_save_manager_select_device(m,next<9?next:0);if(e){*error=e;return 0;}
  c->common_callback_phase=next<9?1:2;}
 if(c->common_callback_phase==1){e=ssx3_native_save_manager_dispatch(m,0x31);if(e){*error=e;return 0;}
  c->dialog_result=-1;c->common_callback_phase=0;return 1;}
 if(c->common_callback_phase==2&&!ssx3_native_save_device_mounted(m->device,0)&&c->flag_49c){
  c->dialog_phase=6;e=ssx3_native_save_manager_dispatch(m,2);if(e){*error=e;return 0;}c->common_callback_phase=0;return 1;}
 if(c->common_callback_phase==2){e=ssx3_native_save_manager_apply_device(m);if(e){*error=e;return 0;}c->common_callback_phase=3;}
 e=ssx3_native_save_manager_dispatch(m,0x36);if(e){*error=e;return 0;}c->dialog_result=-1;c->common_callback_phase=0;return 1;
}
int ssx3_save_context_common_check_capacity(struct ssx3_save_context_base *c,int *error)
{return ssx3_save_context_unmounted_page(c,error);}
int ssx3_save_context_common_close_dialog(struct ssx3_save_context_base *c,int *error)
{
 if(!error)return 0;*error=0;if(!c||!c->manager){*error=EINVAL;return 0;}
 if(!c->common_callback_phase){reset_device_dialog(c);c->flag_493=0;c->common_callback_phase=1;}
 if(c->common_callback_phase==1){int e=ssx3_native_save_manager_dispatch(c->manager,0x24);if(e){*error=e;return 0;}c->common_callback_phase=2;}
 int e=ssx3_native_save_manager_set_mode(c->manager,0);if(e){*error=e;return 0;}c->common_callback_phase=0;return 1;
}
int ssx3_save_context_common_capacity_dialog(struct ssx3_save_context_base *c,int *error)
{return ssx3_autoload_context_too_big(c,error);} /* 77F70 */
int ssx3_save_context_common_read_complete(struct ssx3_save_context_base *c,int *error)
{
 if(!error)return 0;*error=0;if(!c){*error=EINVAL;return 0;}
 c->flag_497=0;c->device_name[0]=0;c->flag_46c=0;c->preserve_replay=1;
 if(c->flag_49b){c->dialog_phase=6;return 1;}
 const uint16_t *text=NULL;if(!ssx3_ui_locale_lookup(c->process->locale,ssx3_ui_name_id("kT_MEMOVLoadDone"),&text,error))return 0;
 return callback_message(c,6,6,text,1,0,"kT_CMNContinue",error);
}

/* The 8D460 manager overrides receive its real embedded base. */
#define AUTO_DERIVED_ADAPTER(name) \
 static int auto_##name(struct ssx3_save_context_base *base,int *error) \
 {return ssx3_autoload_context_##name((struct ssx3_autoload_context *)base,error);}
AUTO_DERIVED_ADAPTER(scan_complete)
AUTO_DERIVED_ADAPTER(restart_scan)
AUTO_DERIVED_ADAPTER(reset_scan)
AUTO_DERIVED_ADAPTER(check_capacity)
AUTO_DERIVED_ADAPTER(capacity_dialog)
AUTO_DERIVED_ADAPTER(close_dialog)
AUTO_DERIVED_ADAPTER(read_complete)
#undef AUTO_DERIVED_ADAPTER
static int auto_status_64(struct ssx3_save_context_base *base,int *error)
{return ssx3_autoload_context_update_status((struct ssx3_autoload_context *)base,error);}
static int auto_return_80(struct ssx3_save_context_base *base,int *error)
{
 struct ssx3_autoload_context *context=(struct ssx3_autoload_context *)base;
 struct ssx3_native_save_manager *m=base->manager;
 if(base->flag_46d||(!m->status_byte&&m->device_error_flags))return 1;
 if(context->scan_stage==4&&!(context->saved_mask&1u)){
  if(!context->phase6_step){int e=ssx3_native_save_manager_reset(m);if(e){*error=e;return 0;}context->phase6_step=1;}
  if(!ssx3_autoload_context_start_record(context,SSX3_SAVE_MANAGER_PROFILE,error))return 0;
  context->phase6_step=0;return 1;
 }
 return transfer_main_menu(context,error);
}
static const struct ssx3_save_context_derived_ops autoload_derived_ops={
 .scan_complete=auto_scan_complete,.restart_scan=auto_restart_scan,.reset_scan=auto_reset_scan,
 .check_capacity=auto_check_capacity,.capacity_dialog=auto_capacity_dialog,.close_dialog=auto_close_dialog,
 .read_complete=auto_read_complete,.status_64=auto_status_64,.return_80=auto_return_80
};
static int destroy_context(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{
 if(!owner||!base)return 0;
 struct ssx3_autoload_context *context=(struct ssx3_autoload_context *)base;
 if(owner!=&context->base.allocation_owner||!context->base.frontend||base->engine!=context->base.frontend->ui_engine||
    !context->owner_slot||*context->owner_slot!=context)return 0;
 int error=0;
 if(context->base.manager&&!context->base.manager->cancel_requested&&(context->base.manager->creation_active||context->base.manager->io_owned||
    context->base.manager->deletion_pending||ssx3_native_save_device_busy(context->base.manager->device))&&
    !ssx3_autoload_context_cancel(&context->base,&error))return 0;
 return ssx3_autoload_context_close(context->owner_slot,&error);
}
int ssx3_autoload_context_construct(struct ssx3_autoload_context **out,
 struct ssx3_native_first_state *frontend,int *error)
{
 if(!error)return 0;*error=0;
 if(!out||*out||!frontend||out!=&frontend->autoload_context||!frontend->process||!frontend->ui_engine||
    !frontend->process->ui_object_initial){*error=EINVAL;return 0;}
 struct ssx3_autoload_context *context=calloc(1,sizeof *context);
 if(!context){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&context->base.fe,frontend->ui_engine);
 context->base.fe.base.ops=NULL;
 context->base.fe.base.allocation_owner=&context->base.allocation_owner;context->base.fe.base.destroy_allocation=destroy_context;
 context->base.frontend=frontend;context->base.derived_ops=&autoload_derived_ops;context->owner_slot=out;context->base.record_kind=2;context->missing_mask=UINT32_MAX;
 context->saved_mask=UINT32_MAX;context->base.dialog_result=-1;
 *out=context;
 if(!ssx3_autoload_context_admit_manager(context,error))return 0;
 context->base.fe.base.ops=ssx3_autoload_context_operations();return 1;
}

struct ssx3_ui_context *ssx3_autoload_context_ui(struct ssx3_autoload_context *context)
{return context?&context->base.fe.base:NULL;}
static int save_base_construct(struct ssx3_save_context_base *base,struct ssx3_native_first_state *frontend,
 struct ssx3_native_first_state_process *process,struct ssx3_ui_engine *engine,struct ssx3_native_gameplay_state *game,
 unsigned kind,unsigned save_mode,const struct ssx3_save_context_derived_ops *ops,int *error)
{
 if(!error)return 0;*error=0;
 if(!base||!process||!engine||!ops||kind>2){*error=EINVAL;return 0;}
 if(process->save_signature_key?process->save_signature_key_bytes!=16:process->save_signature_key_bytes!=0){*error=EINVAL;return 0;}
 if(!base->process){if(!base->fe.base.engine)ssx3_fe_ui_context_construct(&base->fe,engine);
  base->frontend=frontend;base->process=process;base->game=game;base->record_kind=kind;base->save_mode=(uint8_t)save_mode;base->dialog_result=-1;}
 if(process->save_context&&process->save_context!=base){*error=EBUSY;return 0;}
 if(base->frontend!=frontend||base->process!=process||base->game!=game||base->fe.base.engine!=engine||base->record_kind!=kind||(base->derived_ops&&base->derived_ops!=ops)){*error=EINVAL;return 0;}
 base->derived_ops=ops;process->save_context=base;
 if(!base->manager&&!process->save_device){int e=ssx3_native_save_device_open(&process->save_device,process->save_dir_fd);
  if(e){*error=e;return 0;}}
 if(!base->manager&&!process->save_manager){
  int e=0;
  if(process->save_signature_key){e=ssx3_native_save_device_set_signature_key(process->save_device,process->save_signature_key);if(e){*error=e;return 0;}}
  struct ssx3_native_save_manager *manager=calloc(1,sizeof *manager);if(!manager){*error=ENOMEM;return 0;}
  e=ssx3_native_save_manager_construct(manager,process,process->save_device,base);
  if(e){free(manager);*error=e;return 0;}process->save_manager=manager;
 }
 if(!base->manager){int e=ssx3_native_save_manager_rebind(process->save_manager,base);if(e){*error=e;return 0;}}
 if(!base->admission_phase){int e=ssx3_native_save_manager_install_context_callbacks(base->manager);if(e){*error=e;return 0;}base->manager->fade=1.0f;base->manager->fade_step=0.01667f;base->admission_phase=1;}
 if(base->admission_phase==1){struct ssx3_game_configuration *configuration=NULL;
  if(!ssx3_game_services_configuration(process->services,&configuration,error))return 0;
  if(!configuration){*error=EIO;return 0;}base->admission_phase=2;}
 /* 79717..79772: base kind 0 is profile and 1 is replay. The save-manager
  * enum reverses those two values; it is a separate typed contract. */
 if(base->admission_phase==2){uint32_t size=kind==0?SSX3_GAME_SAVE_PROFILE_BYTES:kind==1?SSX3_REPLAY_LEGACY_BYTES:SSX3_GAME_SAVE_SETTINGS_BYTES;
  int e=ssx3_native_save_manager_set_total_size(base->manager,size);if(e){*error=e;return 0;}base->admission_phase=3;}
 if(base->admission_phase==3){enum ssx3_save_manager_kind manager_kind=kind==0?SSX3_SAVE_MANAGER_PROFILE:
   kind==1?SSX3_SAVE_MANAGER_REPLAY:SSX3_SAVE_MANAGER_SETTINGS;
  int e=ssx3_native_save_manager_set_kind(base->manager,manager_kind);
  if(e){*error=e;return 0;}base->admission_phase=4;}
 if(base->admission_phase==4){size_t i=0;
  do {base->profile_name[i]=base->manager->name[i];} while(base->manager->name[i++]&&i<sizeof base->profile_name/sizeof *base->profile_name);
  if(i==sizeof base->profile_name/sizeof *base->profile_name&&base->profile_name[i-1]){*error=ENAMETOOLONG;return 0;}
  base->admission_phase=5;}
 return 1;
}
int ssx3_save_context_base_construct(struct ssx3_save_context_base *base,struct ssx3_native_first_state *frontend,
 unsigned kind,unsigned save_mode,const struct ssx3_save_context_derived_ops *ops,int *error)
{
 if(!frontend){if(error)*error=EINVAL;return 0;}
 return save_base_construct(base,frontend,frontend->process,frontend->ui_engine,NULL,kind,save_mode,ops,error);
}
int ssx3_save_context_base_construct_gameplay(struct ssx3_save_context_base *base,struct ssx3_native_gameplay_state *g,
 unsigned kind,unsigned save_mode,const struct ssx3_save_context_derived_ops *ops,int *error)
{
 if(!g||!g->constructed||!g->process||!g->process->frontend||!g->ui){if(error)*error=EINVAL;return 0;}
 if(!g->process->callbacks||!ssx3_process_callbacks_is_actor(g->process->callbacks)){if(error)*error=EPERM;return 0;}
 return save_base_construct(base,NULL,g->process->frontend,g->ui,g,kind,save_mode,ops,error);
}
/* E19C0 lazily recreates the process singleton if a surviving context has
 * had its screen closed. The context's first-update byte is not reset. */
int ssx3_save_context_ensure_manager(struct ssx3_save_context_base *base,int *error)
{
 if(!error)return 0;*error=0;
 if(!base||!base->process){*error=EINVAL;return 0;}
 if(base->manager)return 1;
 struct ssx3_native_first_state_process *process=base->process;
 if(process->save_context&&process->save_context!=base){*error=EBUSY;return 0;}
 process->save_context=base;base->close_phase=0;base->close_retirement=(struct ssx3_native_save_retirement){0};
 if(process->save_manager){int e=ssx3_native_save_manager_rebind(process->save_manager,base);if(e){*error=e;return 0;}return 1;}
 struct ssx3_native_save_manager *manager=calloc(1,sizeof *manager);if(!manager){*error=ENOMEM;return 0;}
 int e=ssx3_native_save_manager_construct(manager,process,NULL,base);
 if(e){free(manager);*error=e;return 0;}process->save_manager=manager;return 1;
}
int ssx3_autoload_context_admit_manager(struct ssx3_autoload_context *context,int *error)
{
 if(!context){if(error)*error=EINVAL;return 0;}
 if(!ssx3_save_context_base_construct(&context->base,context->base.frontend,2,0,&autoload_derived_ops,error))return 0;
 if(!context->derived_constructed){context->base.flag_49b=1;context->base.popup_code=26;
  context->base.fe.base.identity=1;context->derived_constructed=1;}return 1;
}
static void process_save_child(struct ssx3_native_first_state_process *process,const struct ssx3_native_save_retirement *child)
{
 if(child->operation_error&&!process->save_close_operation_error)process->save_close_operation_error=child->operation_error;
 if(child->cleanup_error&&!process->save_close_cleanup_error)process->save_close_cleanup_error=child->cleanup_error;
 if(!process->save_close_error)process->save_close_error=child->operation_error?child->operation_error:child->cleanup_error;
}
int ssx3_autoload_process_close_continue(struct ssx3_native_first_state_process *process,struct ssx3_native_save_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_save_retirement){0};if(!process)return EINVAL;
 if(process->save_manager&&process->save_manager->context)return EBUSY;
 process->save_close_active=1;
 int drain=ssx3_autosave_drain(process);if(drain)return drain;
 if(process->save_device){struct ssx3_native_save_retirement child={0};int e=ssx3_native_save_device_close_continue(&process->save_device,&child);
  process_save_child(process,&child);
  if(child.completed&&process->save_manager)process->save_manager->device=NULL;
  if(!child.completed){out->operation_error=process->save_close_operation_error;out->cleanup_error=process->save_close_cleanup_error;return e?e:EBUSY;}
 }
 if(process->save_manager){struct ssx3_native_save_retirement child={0};int e=ssx3_native_save_manager_close_continue(process->save_manager,&child);
  process_save_child(process,&child);
  if(!child.completed){out->operation_error=process->save_close_operation_error;out->cleanup_error=process->save_close_cleanup_error;return e?e:EBUSY;}
  free(process->save_manager);process->save_manager=NULL;
 }
 out->completed=1;out->operation_error=process->save_close_operation_error;out->cleanup_error=process->save_close_cleanup_error;
 process->save_close_active=0;process->save_close_operation_error=process->save_close_cleanup_error=0;return out->cleanup_error;
}
int ssx3_autoload_process_close(struct ssx3_native_first_state_process *process,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_native_save_retirement out={0};int e=ssx3_autoload_process_close_continue(process,&out);
 if(!out.completed){*error=e?e:EBUSY;return 0;}return 1;
}
int ssx3_autoload_context_attach_manager(struct ssx3_save_context_base *context,
 struct ssx3_native_save_manager *manager,int *error)
{
 if(!error)return 0;*error=0;
 if(!context||!manager||manager->context!=context||
    manager->process!=context->process){*error=EINVAL;return 0;}
 if(context->manager){*error=EBUSY;return 0;}context->manager=manager;return 1;
}
int ssx3_autoload_context_detach_manager(struct ssx3_save_context_base *context,
 struct ssx3_native_save_manager *manager,int *error)
{
 if(!error)return 0;*error=0;
 if(!context||context->manager!=manager){*error=EINVAL;return 0;}
 if(context->io_active){*error=EBUSY;return 0;}context->manager=NULL;return 1;
}
int ssx3_autoload_context_begin_read(struct ssx3_save_context_base *context,unsigned kind,
 const uint16_t *name,unsigned profile,int *error)
{
 if(!error)return 0;*error=0;
 if(!context||!context->manager||!name||kind>2||(kind==1&&profile>=3)){*error=EINVAL;return 0;}
 if(context->io_active){*error=EBUSY;return 0;}
 /* 771D0 commits these before selecting the actual record reader. */
 context->flag_46e=1;context->preserve_replay=0;
 context->io_kind=kind;context->io_profile=profile;context->io_write=0;
 context->io_retirement=(struct ssx3_native_save_retirement){0};context->io_cancel_stage=0;
 context->io_retired=context->io_cancelled=context->restore_started=0;
 /* 54B40 can replace real replay storage. Admit the signing capability
  * before that owner is touched, while leaving the original flag prefix and
  * the unmounted-device path in their existing order. */
 if(ssx3_native_save_device_mounted(context->manager->device,0)){
  int e=ssx3_native_save_device_require_integrity(context->manager->device);
  if(e){*error=ssx3_native_save_device_busy(context->manager->device)?EBUSY:e;return 0;}
 }
 if(kind==SSX3_SAVE_MANAGER_REPLAY){
  int okay=ssx3_autoload_state_stream_begin(&context->stream,context->process,
   context->manager->device,name,context->manager->payload_size,error);
  if(context->stream.branch_admitted)context->replay_session=1;
  if(context->stream.active)context->io_active=1;
  return okay;
 }
 context->record_size=kind==SSX3_SAVE_MANAGER_PROFILE?SSX3_GAME_SAVE_PROFILE_BYTES:SSX3_GAME_SAVE_SETTINGS_BYTES;
 context->record=malloc(context->record_size);if(!context->record){*error=ENOMEM;return 0;}
 int e=ssx3_native_save_device_set_read_progress(context->manager->device,NULL,NULL);
 if(!e)e=ssx3_native_save_device_begin_data(context->manager->device,name,SSX3_SAVE_LOAD_DATA,
  context->signature,context->record,context->record_size,NULL,NULL);
 if(e){free(context->record);context->record=NULL;context->record_size=0;*error=e;return 0;}
 context->io_active=1;
 e=ssx3_native_save_device_admit_read(context->manager->device,context->record_size);
 if(e&&e!=EPIPE){*error=e;return 0;}
 return 1;
}
static void capture_retire_child(struct ssx3_save_context_base *context,int operation,int cleanup)
{
 if(operation&&!context->capture_retirement.operation_error)context->capture_retirement.operation_error=operation;
 if(cleanup&&!context->capture_retirement.cleanup_error)context->capture_retirement.cleanup_error=cleanup;
 if(!context->replay_retire_error)context->replay_retire_error=operation?operation:cleanup;
}
int ssx3_autoload_context_prepare_replay(struct ssx3_save_context_base *context,unsigned profile,int *rejection)
{
 if(rejection)*rejection=0;
 if(!context||!context->manager||context->manager->kind!=SSX3_SAVE_MANAGER_REPLAY)return EINVAL;
 if(context->io_active)return EBUSY;
 if(!context->game||!context->game->replay)return ENODATA;
 if(context->prepared_write){
  if(context->prepared_write_kind!=SSX3_SAVE_MANAGER_REPLAY||context->prepared_write_profile!=profile)return EBUSY;
  if(!ssx3_replay_payload_valid(context->prepared_write_size))return EILSEQ;
 }else {
  int e=ssx3_native_save_device_require_integrity(context->manager->device);if(e)return e;
  if(!context->replay_session){context->replay_retire_error=0;context->capture_retirement=(struct ssx3_native_save_retirement){0};}
  context->replay_session=1;
  void *copy=NULL;size_t size=0;
  e=ssx3_native_replay_file_encode(context->game->replay,context->game,&copy,&size);
  if(e){
   if(!rejection||!context->save_mode||context->record_kind!=1)return e;
   if(e!=ENOSPC&&e!=ENOTSUP&&e!=ENODATA&&e!=EILSEQ&&e!=EBADMSG&&e!=ESTALE&&e!=ENOMEM)return e;
   capture_retire_child(context,e,0);
   struct ssx3_native_save_retirement out={0};
   int closed=ssx3_autoload_context_replay_capture_retire_continue(context,&out);
   if(closed||!out.completed||out.cleanup_error)return closed?closed:out.cleanup_error?out.cleanup_error:EBUSY;
   *rejection=out.operation_error;return 0;
  }
  if(!copy||!ssx3_replay_payload_valid(size)){free(copy);return EILSEQ;}
  context->prepared_write=copy;context->prepared_write_size=size;
  context->prepared_write_kind=SSX3_SAVE_MANAGER_REPLAY;context->prepared_write_profile=profile;
 }
 return ssx3_native_save_manager_set_total_size(context->manager,(uint32_t)context->prepared_write_size);
}
int ssx3_autoload_context_begin_write(struct ssx3_save_context_base *context,unsigned kind,
 unsigned profile,int *error)
{
 if(!error)return 0;*error=0;
 if(!context||!context->manager||kind>2||context->manager->kind!=kind||(kind==1&&profile>=3)){*error=EINVAL;return 0;}
 if(context->io_active){*error=EBUSY;return 0;}
 if(context->prepared_write&&(context->prepared_write_kind!=kind||context->prepared_write_profile!=profile)){
  *error=EBUSY;return 0;}
 /* Admit signing before Source snapshot capture or payload allocation. */
 if(ssx3_native_save_device_mounted(context->manager->device,0)){
  int e=ssx3_native_save_device_require_integrity(context->manager->device);
  if(e){*error=ssx3_native_save_device_busy(context->manager->device)?EBUSY:e;return 0;}
 }
 if(kind==SSX3_SAVE_MANAGER_REPLAY){
  int e=ssx3_autoload_context_prepare_replay(context,profile,NULL);if(e){*error=e;return 0;}
 }else if(!context->prepared_write){
  const void *bytes=NULL;size_t size=0;
  size_t expected=kind==SSX3_SAVE_MANAGER_PROFILE?SSX3_GAME_SAVE_PROFILE_BYTES:SSX3_GAME_SAVE_SETTINGS_BYTES;
  void *copy=malloc(expected);if(!copy){*error=ENOMEM;return 0;}
  struct ssx3_game_services_owner *services=context->process->services;
  int okay=kind==SSX3_SAVE_MANAGER_PROFILE?
   ssx3_game_services_encode_profile(services,profile,&bytes,&size,error):
   ssx3_game_services_encode_settings(services,&bytes,&size,error);
  if(!okay){free(copy);return 0;}
  if(!bytes||size!=expected){free(copy);*error=EILSEQ;return 0;}memcpy(copy,bytes,size);
  context->prepared_write=copy;context->prepared_write_size=size;
  context->prepared_write_kind=kind;context->prepared_write_profile=profile;
 }
 int e=ssx3_native_save_manager_submit_payload(context->manager,(void *)context->prepared_write,context->prepared_write_size);
 if(e){*error=e;return 0;}
 context->io_kind=kind;context->io_profile=profile;context->io_write=1;
 context->io_active=1;context->io_retirement=(struct ssx3_native_save_retirement){0};context->io_cancel_stage=0;
 context->io_retired=context->io_cancelled=context->restore_started=0;return 1;
}
int ssx3_autoload_context_poll_io(struct ssx3_save_context_base *context,int *done,
 struct ssx3_native_save_result *result,int *error)
{
 if(!error)return 0;*error=0;
 if(!context||!context->io_active||context->io_retired||!done||!result){*error=EINVAL;return 0;}
 if(!context->io_write&&context->io_kind==SSX3_SAVE_MANAGER_REPLAY)
  return ssx3_autoload_state_stream_poll(&context->stream,done,result,error);
 int e=ssx3_native_save_device_poll(context->manager->device,done,result);
 if(e){*error=e;return 0;}return 1;
}
static void context_io_child(struct ssx3_save_context_base *context,const struct ssx3_native_save_retirement *child)
{
 if(child->operation_error&&!context->io_retirement.operation_error)context->io_retirement.operation_error=child->operation_error;
 if(child->cleanup_error&&!context->io_retirement.cleanup_error)context->io_retirement.cleanup_error=child->cleanup_error;
}
int ssx3_autoload_context_cancel_io_continue(struct ssx3_save_context_base *context,int *accepted,struct ssx3_native_save_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_save_retirement){0};
 if(!context||!context->io_active||context->io_retired||!context->manager||!accepted)return EINVAL;*accepted=0;
 struct ssx3_native_save_retirement child={0};int e=0;
 if(!context->io_write&&context->io_kind==SSX3_SAVE_MANAGER_REPLAY)e=ssx3_autoload_state_stream_cancel_continue(&context->stream,accepted,&child);
 else e=ssx3_native_save_device_cancel_continue(context->manager->device,accepted,&child);
 context_io_child(context,&child);
 if(*accepted)context->io_cancelled=1;
 if(child.completed)context->io_cancel_stage=1;
 *out=context->io_retirement;out->completed=child.completed;return out->completed?out->cleanup_error:e?e:EBUSY;
}
int ssx3_autoload_context_cancel_io(struct ssx3_save_context_base *context,int *accepted,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_native_save_retirement out={0};
 int e=ssx3_autoload_context_cancel_io_continue(context,accepted,&out);*error=e;return out.completed&&!e;
}
int ssx3_autoload_context_poll_write_stage(struct ssx3_save_context_base *context,int *ready,int *terminal,
 struct ssx3_native_save_result *result,int *error)
{
 if(!error)return 0;*error=0;
 if(!context||!context->io_active||!context->io_write||context->io_retired||!ready||!terminal||!result){*error=EINVAL;return 0;}
 int e=ssx3_native_save_device_poll_write_stage(context->manager->device,ready,terminal,result);
 if(e){*error=e;return 0;}return 1;
}
int ssx3_autoload_context_finish_write(struct ssx3_save_context_base *context,int *error)
{
 if(!error)return 0;*error=0;
 if(!context||!context->io_active||!context->io_write||context->io_retired){*error=EINVAL;return 0;}
 int e=ssx3_native_save_device_finish_write(context->manager->device);
 if(e){*error=e;return 0;}return 1;
}
/* Fatal cleanup suppresses callbacks and joins actual admitted work. It must
 * not begin or resume a game restore merely to release its borrowed record. */
int ssx3_autoload_context_abandon_io_continue(struct ssx3_save_context_base *context,
 struct ssx3_native_save_result *result,struct ssx3_native_save_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_save_retirement){0};
 if(!context||!context->io_active||!context->manager||!result)return EINVAL;
 if(!context->io_retired){
  if(!context->io_write&&context->io_kind==SSX3_SAVE_MANAGER_REPLAY){
   if(context->stream.active==1&&!context->io_cancel_stage){int accepted=0;struct ssx3_native_save_retirement child={0};
    int e=ssx3_autoload_context_cancel_io_continue(context,&accepted,&child);if(!child.completed){*out=context->io_retirement;return e?e:EBUSY;}}
   struct ssx3_native_save_retirement child={0};int e=ssx3_autoload_state_stream_retire_continue(&context->stream,!context->preserve_replay,&context->io_result,&child);
   context_io_child(context,&child);if(!child.completed){*out=context->io_retirement;return e?e:EBUSY;}
  }else {
   if(!context->io_cancel_stage){int accepted=0;struct ssx3_native_save_retirement child={0};
    int e=ssx3_autoload_context_cancel_io_continue(context,&accepted,&child);if(!child.completed){*out=context->io_retirement;return e?e:EBUSY;}}
   struct ssx3_native_save_retirement child={0};int e=ssx3_native_save_device_retire_continue(context->manager->device,&context->io_result,&child);
   context_io_child(context,&child);if(!child.completed){*out=context->io_retirement;return e?e:EBUSY;}
  }
  context->io_retired=1;
 }
 *result=context->io_result;
 if(!context->io_retirement.operation_error)context->io_retirement.operation_error=result->native_error?result->native_error:result->progress_error;
 context->restore=(struct ssx3_autoload_restore){0};
 free(context->record);context->record=NULL;context->record_size=0;
 free(context->prepared_write);context->prepared_write=NULL;context->prepared_write_size=0;
 context->io_active=context->io_retired=context->restore_started=context->io_cancel_stage=0;
 *out=context->io_retirement;out->completed=1;context->io_retirement=(struct ssx3_native_save_retirement){0};return out->cleanup_error;
}
int ssx3_autoload_context_abandon_io(struct ssx3_save_context_base *context,struct ssx3_native_save_result *result,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_native_save_retirement out={0};
 int e=ssx3_autoload_context_abandon_io_continue(context,result,&out);*error=e;return out.completed&&!e;
}
int ssx3_autoload_context_retire_io(struct ssx3_save_context_base *context,
 struct ssx3_native_save_result *result,int *accepted,int *error)
{
 if(!error||!accepted)return 0;*error=0;*accepted=0;
 if(!context||!context->io_active||!result){*error=EINVAL;return 0;}
 if(!context->io_retired){
  struct ssx3_native_save_retirement child={0};int e=0;
  if(!context->io_write&&context->io_kind==SSX3_SAVE_MANAGER_REPLAY)e=ssx3_autoload_state_stream_retire_continue(&context->stream,
      context->io_cancelled&&!context->preserve_replay,&context->io_result,&child);
  else e=ssx3_native_save_device_retire_continue(context->manager->device,&context->io_result,&child);
  context_io_child(context,&child);
  if(!child.completed){*error=e?e:EBUSY;return 0;}
  context->io_retired=1;
 }
 if(context->io_retirement.cleanup_error){*error=context->io_retirement.cleanup_error;return 0;}
 *result=context->io_result;
 int valid=!result->native_error&&!result->progress_error&&!result->short_io&&
  !result->consumer_cancelled&&result->signature_checked&&result->signature_valid;
 if(valid&&!context->io_write&&context->io_kind==SSX3_SAVE_MANAGER_REPLAY&&!context->stream.committed){*error=EIO;return 0;}
 if(valid&&!context->io_write&&context->io_kind!=SSX3_SAVE_MANAGER_REPLAY){
  if(!context->restore_started){
   enum ssx3_autoload_record_kind kind=context->io_kind==SSX3_SAVE_MANAGER_PROFILE?
    SSX3_AUTOLOAD_PROFILE:SSX3_AUTOLOAD_SETTINGS;
   if(!ssx3_autoload_restore_begin(&context->restore,context->process,kind,
      context->io_profile,context->record,context->record_size,result,error))return 0;
   context->restore_started=1;
  }
  if(!ssx3_autoload_restore_run(&context->restore,error))return 0;
  *accepted=context->restore.result==SSX3_AUTOLOAD_RESTORE_APPLIED;
  int e=ssx3_autoload_restore_release(&context->restore);if(e){*error=e;return 0;}
 }else if(valid)*accepted=1;
 free(context->record);context->record=NULL;context->record_size=0;
 if(context->io_write){free(context->prepared_write);context->prepared_write=NULL;context->prepared_write_size=0;}
 context->io_active=context->io_retired=context->restore_started=0;return 1;
}
int ssx3_autoload_context_cancel(struct ssx3_save_context_base *context,int *error)
{
 if(!error)return 0;*error=0;if(!context){*error=EINVAL;return 0;}
 if(!context->manager)return 1;
 int e=ssx3_native_save_manager_cancel(context->manager);if(e){*error=e;return 0;}return 1;
}
static void context_close_child(struct ssx3_save_context_base *context,const struct ssx3_native_save_retirement *child)
{
 if(child->operation_error&&!context->close_retirement.operation_error)context->close_retirement.operation_error=child->operation_error;
 if(child->cleanup_error&&!context->close_retirement.cleanup_error)context->close_retirement.cleanup_error=child->cleanup_error;
 if(context->process&&!context->process->save_close_error)context->process->save_close_error=child->operation_error?child->operation_error:child->cleanup_error;
}
static int context_close_wait(struct ssx3_save_context_base *context,struct ssx3_native_save_retirement *out,int error,int cleanup)
{
 if(cleanup&&error!=EBUSY&&error!=EAGAIN&&error){struct ssx3_native_save_retirement child={.cleanup_error=error};context_close_child(context,&child);}
 *out=context->close_retirement;return error?error:EBUSY;
}
int ssx3_autoload_context_close_screens_continue(struct ssx3_save_context_base *context,struct ssx3_native_save_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_save_retirement){0};if(!context)return EINVAL;
 if(context->close_phase==3){*out=context->close_retirement;out->completed=1;return out->cleanup_error;}
 if(!context->process)return EINVAL;
 if(context->screen_error&&!context->close_retirement.operation_error)context->close_retirement.operation_error=(int)context->screen_error;
 int error=0;
 if(context->process->save_context!=context){
  if(context->manager)return context_close_wait(context,out,EBUSY,0);
  if(context->popup&&!ssx3_autoload_popup_close(&context->popup,&error))return context_close_wait(context,out,error,1);
  ssx3_ui_context_close_screens(&context->fe.base);context->screen=NULL;
  context->screen_phase=0;context->ui_update_stage=0;context->close_phase=3;*out=context->close_retirement;out->completed=1;return out->cleanup_error;
 }
 if(context->popup&&!ssx3_autoload_popup_close(&context->popup,&error))return context_close_wait(context,out,error,1);
 if(context->close_phase==0&&context->manager&&!context->manager->cancel_requested&&
    (context->manager->io_owned||context->manager->creation_active||context->manager->deletion_pending||ssx3_native_save_device_busy(context->manager->device))){
  struct ssx3_native_save_retirement child={0};int e=ssx3_native_save_manager_cancel_continue(context->manager,&child);
  context_close_child(context,&child);if(!child.completed)return context_close_wait(context,out,e,0);
 }
 if(context->close_phase==0&&context->manager&&context->manager->cancel_requested){
  struct ssx3_native_save_retirement child={0};int e=ssx3_native_save_manager_retire_context_continue(context->manager,&child);
  context_close_child(context,&child);if(!child.completed)return context_close_wait(context,out,e,0);
 }
 if(context->close_phase==0){
  if(context->admission_phase>=2&&context->process->services&&!ssx3_game_services_save_context_close(context->process->services,
     context->record_kind==1&&context->replay_session&&!context->preserve_replay,&error))return context_close_wait(context,out,error,1);
  context->close_phase=1;
 }
 if(context->close_phase==1&&context->manager){
  if(context->manager->cancel_requested){struct ssx3_native_save_retirement child={0};int e=ssx3_native_save_manager_retire_context_continue(context->manager,&child);
   context_close_child(context,&child);if(!child.completed)return context_close_wait(context,out,e,0);
  }else {int e=ssx3_native_save_manager_detach(context->manager);if(e)return context_close_wait(context,out,e,1);}
 }
 context->close_phase=2;
 {struct ssx3_native_save_retirement child={0};int e=ssx3_autoload_process_close_continue(context->process,&child);
  context_close_child(context,&child);if(!child.completed)return context_close_wait(context,out,e,0);}
 struct ssx3_ui_engine *engine=context->fe.base.engine;uint32_t hud=ssx3_ui_name_id("hud");
 if(context->process->process_context&&context->process->process_context->gameplay){
  if(!context->game||context->game!=context->process->process_context->gameplay||engine!=context->game->ui)return context_close_wait(context,out,ENOTSUP,1);
  if(context->game_viewport_resume){int e=ssx3_native_gameplay_viewport_enable(context->game);if(e)return context_close_wait(context,out,e,1);context->game_viewport_resume=0;}
  if(context->game_hud_inhibited){struct ssx3_ui_context *c=ssx3_ui_context_find_identity(engine,(int32_t)hud);if(c){int32_t result=0;
   if(!c->ops||!c->ops->context_event)return context_close_wait(context,out,ENOTSUP,1);
   if(!c->ops->context_event(c,4,0,&result,&error))return context_close_wait(context,out,error,1);}context->game_hud_inhibited=0;}
  if(context->game_pda_close){int e=ssx3_gameplay_pda_close(context->game);if(e)return context_close_wait(context,out,e,1);context->game_pda_close=0;}
 }else {
  for(struct ssx3_ui_context *c=engine->first_primary_context;c;c=c->next)if((uint32_t)c->identity==hud)return context_close_wait(context,out,ENOTSUP,1);
  for(struct ssx3_ui_context *c=engine->first_context;c;c=c->next)if((uint32_t)c->identity==hud)return context_close_wait(context,out,ENOTSUP,1);
 }
 ssx3_ui_context_close_screens(&context->fe.base);context->screen=NULL;
 context->screen_phase=0;context->screen_error=0;context->ui_update_stage=0;context->close_phase=3;
 *out=context->close_retirement;out->completed=1;return out->cleanup_error;
}
int ssx3_autoload_context_close_screens(struct ssx3_save_context_base *context,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_native_save_retirement out={0};int e=ssx3_autoload_context_close_screens_continue(context,&out);
 if(!out.completed){*error=e?e:EBUSY;return 0;}return 1;
}
int ssx3_autoload_context_close(struct ssx3_autoload_context **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}
 struct ssx3_autoload_context *context=*slot;if(!context)return 1;
 if(!ssx3_autoload_context_close_screens(&context->base,error))return 0;
 if(context->base.frontend->process->save_context==&context->base)context->base.frontend->process->save_context=NULL;
 ssx3_ui_context_close(&context->base.fe.base);free(context->base.prepared_write);free(context);*slot=NULL;return 1;
}

int ssx3_autoload_context_open_screen(struct ssx3_autoload_context *context,int *error)
{
 if(!error)return 0;*error=0;
 if(!context||!context->base.frontend||!context->base.frontend->process){*error=EINVAL;return 0;}
 if(context->base.screen_error){*error=(int)context->base.screen_error;return 0;}
 if(context->base.screen_phase==0){
  enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(context->base.fe.base.engine,
   &context->base.screen,&context->base.fe.base,ssx3_ui_name_id("06bAutoload"),
   context->base.frontend->process->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK){context->base.screen_error=(unsigned)(status==SSX3_UI_ENGINE_NOMEM?ENOMEM:ENOTSUP);
   *error=(int)context->base.screen_error;return 0;}
  context->base.screen_phase=1;
 }
 if(context->base.screen_phase==1){
  if(ssx3_ui_event_enqueue(&context->base.screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
  context->base.screen_phase=2;
 }
 if(context->base.screen_phase==2){
  struct ssx3_ui_object *object=ssx3_ui_graph_find(&context->base.screen->graph,ssx3_ui_name_id("Menu0000"));
  if(!object||!object->definition||object->definition->node_kind!=3){*error=EILSEQ;return 0;}
  ((struct ssx3_ui_menu *)object)->menu_flags|=8u;context->base.screen_phase=3;
 }
 if(context->base.screen_phase==3){
  struct ssx3_ui_object *object=ssx3_ui_graph_find(&context->base.screen->graph,ssx3_ui_name_id("mc messages"));
  /* The authenticated node is text; its +20 is B9D00 (flag 0x40). */
  if(!object||!object->definition||object->definition->node_kind!=7){*error=EILSEQ;return 0;}
  object->flags&=~UINT32_C(0x40);
  context->base.screen_phase=4;
 }
 return 1;
}

int ssx3_save_context_ui_transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{(void)base;(void)requested;(void)error;*complete=0;return 1;}
int ssx3_save_context_ui_apply(struct ssx3_ui_context *ui,int active,int *error)
{
 (void)active;if(ui->first_screen&&!ssx3_ui_screen_set_active(ui->first_screen,1,error))return 0;
 struct ssx3_save_context_base *base=(struct ssx3_save_context_base *)ui;
 if(base->screen){struct ssx3_ui_object *object=ssx3_ui_graph_find(&base->screen->graph,ssx3_ui_name_id("text box message"));
  if(object)object->flags&=~UINT32_C(0x40);}return 1;
}
int ssx3_save_context_ui_poll(struct ssx3_ui_context *ui,int *complete,int *error)
{(void)error;*complete=((struct ssx3_save_context_base *)ui)->dialog_phase==6;return 1;}
void ssx3_save_context_ui_deactivate(struct ssx3_ui_context *ui,int argument)
{(void)ui;(void)argument;}
int ssx3_save_context_ui_close(struct ssx3_ui_context *ui,int *error)
{return ssx3_save_context_base_close_screens((struct ssx3_save_context_base *)ui,error);}
int ssx3_save_context_ui_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *ui)
{int error=0;if(ssx3_save_context_base_update((struct ssx3_save_context_base *)ui,input,&error))return 1;
 if(ui->engine&&!ui->engine->native_error)ui->engine->native_error=error?error:EIO;return 0;}
int ssx3_save_context_ui_command(struct ssx3_ui_context *ui,struct ssx3_ui_screen *screen,uint32_t command)
{(void)ui;(void)screen;(void)command;return 0;}
void ssx3_save_context_ui_draw(struct ssx3_ui_context *ui,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{ssx3_fe_ui_context_draw_screens(ui,renderer,banks);struct ssx3_save_context_base *base=(struct ssx3_save_context_base *)ui;
 struct ssx3_native_gameplay_state *g=base->process&&base->process->process_context?base->process->process_context->gameplay:NULL;
 if(!g)return;if(base->game!=g){ssx3_renderer_native_fail(renderer);return;}
 if(g->state_service.state_block_214&&!ssx3_renderer_has_error(renderer)){int error=0;
  if(!ssx3_native_ui_controller_overlay_draw_engine(g->process,ui->engine,renderer,banks,(uint32_t)g->state_service.state_block_214,&error)){
   if(!ui->engine->native_error)ui->engine->native_error=error?error:EIO;if(!renderer->native_error)renderer->native_error=error?error:EIO;}}}

/* Concrete 2851B8 vtable, retained separately until the connected save and
 * modal owners have been reviewed for publication. */
static int autoload_activate(struct ssx3_ui_context *base,int *error)
{return ssx3_autoload_context_open_screen((struct ssx3_autoload_context *)base,error);}
static int autoload_transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{(void)base;(void)requested;(void)error;*complete=0;return 1;} /* 76D70 */
static int autoload_apply(struct ssx3_ui_context *base,int active,int *error)
{return ssx3_save_context_ui_apply(base,active,error);}
static int autoload_poll_close(struct ssx3_ui_context *base,int *complete,int *error)
{return ssx3_autoload_context_ready((struct ssx3_autoload_context *)base,complete,error);}
static void autoload_deactivate(struct ssx3_ui_context *base,int argument)
{(void)base;(void)argument;} /* 78B70 */
static int autoload_close_screens(struct ssx3_ui_context *base,int *error)
{return ssx3_autoload_context_close_screens((struct ssx3_save_context_base *)base,error);}
static int autoload_parent_notify(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{return ssx3_autoload_context_parent_notify((struct ssx3_autoload_context *)base,child,event,error);}
static int autoload_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 int error=0;if(ssx3_autoload_context_update((struct ssx3_autoload_context *)base,input,&error))return 1;
 if(base->engine&&!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
static int autoload_query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,
 uint32_t code,uint32_t argument,uint32_t *result,int *error)
{(void)base;(void)object;(void)code;(void)argument;(void)error;*result=0x100;return 1;}
static int autoload_notify(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{(void)base;(void)object;(void)code;(void)error;return 1;}
static void autoload_draw(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{ssx3_save_context_ui_draw(base,renderer,banks);}
static int autoload_command(struct ssx3_ui_context *base,struct ssx3_ui_screen *screen,uint32_t command)
{(void)base;(void)screen;(void)command;return 0;} /* 735B0 */
static int autoload_pair(struct ssx3_ui_context *base,struct ssx3_ui_object *object,
 uint32_t choice,uint32_t *result,int *error)
{(void)base;(void)object;(void)choice;(void)error;*result=0x101;return 1;} /* 73610 */
static const struct ssx3_ui_context_ops autoload_ops={
 .activate=autoload_activate,.transition=autoload_transition,.apply_activation=autoload_apply,
 .poll_deactivation=autoload_poll_close,.deactivate=autoload_deactivate,.close_screens=autoload_close_screens,
 .parent_notify=autoload_parent_notify,.update_input=autoload_input,.handle_command=autoload_command,.draw=autoload_draw,
 .menu_query=autoload_query,.menu_notify=autoload_notify,.pair_query=autoload_pair
};
const struct ssx3_ui_context_ops *ssx3_autoload_context_operations(void){return &autoload_ops;}

int ssx3_save_context_base_close_screens_continue(struct ssx3_save_context_base *base,struct ssx3_native_save_retirement *out)
{return ssx3_autoload_context_close_screens_continue(base,out);}
int ssx3_save_context_base_close_screens(struct ssx3_save_context_base *base,int *error)
{return ssx3_autoload_context_close_screens(base,error);}

int ssx3_autoload_context_replay_capture_retire_continue(struct ssx3_save_context_base *context,struct ssx3_native_save_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_save_retirement){0};if(!context)return EINVAL;
 if(!context->replay_session){out->completed=1;return 0;}
 if(!context->game||!context->game->replay||context->record_kind!=1||!context->save_mode)return EINVAL;
 if(context->io_active){if(!context->io_write||context->io_kind!=SSX3_SAVE_MANAGER_REPLAY)return EBUSY;
  struct ssx3_native_save_retirement child={0};int e=ssx3_native_save_manager_retire_replay_write_continue(context->manager,&child);
  capture_retire_child(context,child.operation_error,child.cleanup_error);
  if(!child.completed){*out=context->capture_retirement;return e?e:EBUSY;}
 }
 if(context->prepared_write&&context->prepared_write_kind==SSX3_SAVE_MANAGER_REPLAY){free(context->prepared_write);context->prepared_write=NULL;context->prepared_write_size=0;}
 struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_replay_file_capture_close_continue(context->game->replay,&child);
 capture_retire_child(context,child.operation_error,child.cleanup_error);
 if(!child.completed){*out=context->capture_retirement;return e?e:EBUSY;}
 context->replay_session=0;*out=context->capture_retirement;out->completed=1;return out->cleanup_error;
}
int ssx3_autoload_context_replay_capture_retire(struct ssx3_save_context_base *context,int *done,int *error)
{
 if(!done||!error)return 0;*done=0;*error=0;struct ssx3_native_save_retirement out={0};
 int e=ssx3_autoload_context_replay_capture_retire_continue(context,&out);*done=out.completed;
 *error=out.completed?(out.operation_error?out.operation_error:out.cleanup_error):e;return out.completed&&!*error;
}
int ssx3_autoload_context_replay_capture_pending(const struct ssx3_save_context_base *context)
{
 if(!context||!context->replay_session||context->replay_retire_error||!context->game||!context->game->replay)return 0;
 if(context->io_active){const struct ssx3_native_save_manager *m=context->manager;
  return m&&m->context==context&&!m->native_error&&!m->creation_active&&!m->deletion_pending&&m->kind==SSX3_SAVE_MANAGER_REPLAY&&m->io_owned&&m->io_write&&context->io_write&&context->io_kind==SSX3_SAVE_MANAGER_REPLAY&&ssx3_native_save_device_busy(m->device);}
 return ssx3_native_replay_file_capture_pending(context->game->replay);
}
