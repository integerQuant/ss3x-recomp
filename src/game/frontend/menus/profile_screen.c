#include "frontend/menus/profile_screen.h"
#include "services/saves/save_context_base.h"
#include "frontend/startup/owner.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/text.h"
#include "services/saves/save_manager.h"
#include "services/process/game_process_context.h"
#include "services/process/system_timezone.h"
#include "frontend/ui/locale.h"
#include <errno.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

static struct ssx3_ui_object *profile_node(struct ssx3_save_context_base *b,
 const char *name,int *error)
{
 struct ssx3_ui_object *o=ssx3_ui_graph_find(&b->screen->graph,ssx3_ui_name_id(name));
 if(!o)*error=EINVAL;
 return o;
}
static int profile_visible(struct ssx3_save_context_base *b,const char *name,int visible,int *error)
{
 struct ssx3_ui_object *o=profile_node(b,name,error);
 if(!o)return 0;
 o->flags=(o->flags&~UINT32_C(0x40))|(visible?UINT32_C(0x40):0);
 return 1;
}
/*93790/93530 with actual mode1/2/3 screen configuration. */
int ssx3_fe_profile_activate(struct ssx3_save_context_base *b,int32_t mode,int *error)
{
 if(!error)return 0;*error=0;
 if(!b||!b->frontend||!b->frontend->process||!b->fe.base.engine){*error=EINVAL;return 0;}
 if(b->screen_error){*error=(int)b->screen_error;return 0;}
 if(!b->screen_phase){
  enum ssx3_ui_engine_status s=ssx3_ui_engine_open_screen(b->fe.base.engine,&b->screen,
   &b->fe.base,ssx3_ui_name_id("93profile_load"),b->frontend->process->ui_object_initial);
  if(s!=SSX3_UI_ENGINE_OK){b->screen_error=b->fe.base.engine->native_error?b->fe.base.engine->native_error:
   s==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;*error=(int)b->screen_error;return 0;}
  b->screen_phase=1;
 }
 if(b->screen_phase==1){
  if(ssx3_ui_event_enqueue(&b->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
  b->screen_phase=2;
 }
 if(b->screen_phase!=2)return 1;
 static const char *const hidden[]={"Title_SaveProfile","Title_LoadProfile","helptext_save",
  "helptext_load","btext3","btext3a","btext5"};
 for(unsigned i=0;i<sizeof hidden/sizeof hidden[0];i++)
  if(!profile_visible(b,hidden[i],0,error))return 0;
 for(unsigned i=1;i<=6;i++){
  char name[24];snprintf(name,sizeof name,"player%u",i);
  struct ssx3_ui_object *o=profile_node(b,name,error);if(!o)return 0;
  o->command=i-1;
  snprintf(name,sizeof name,"%u",i);
  o=profile_node(b,name,error);if(!o)return 0;
  if(!o->definition||o->definition->node_kind!=7||!b->fe.base.engine->text_globals){*error=EINVAL;return 0;}
  struct ssx3_ui_text *text=(struct ssx3_ui_text *)o;
  uint16_t digit[2]={(uint16_t)('0'+i),0};text->text_key=0;
  if(!ssx3_ui_text_set_wide(text,digit,1,&b->fe.base.engine->text_globals->separator,error))return 0;
 }
 struct ssx3_ui_object *on=profile_node(b,"onmenu",error);
 struct ssx3_ui_object *off=profile_node(b,"offmenu",error);
 if(!on||!off||!ssx3_ui_node_set_active(on,0,error)||!ssx3_ui_node_set_active(off,1,error))return 0;
 if(mode==1||mode==3){
  if(!profile_visible(b,"Title_SaveProfile",1,error))return 0;
  if(mode==1){
   struct ssx3_ui_object *v=profile_node(b,"Title_SaveProfile",error);
   if(!v||!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}
   ((struct ssx3_ui_text *)v)->text_key=ssx3_ui_name_id("kT_FEProfileNew");v->flags&=~UINT32_C(4);
  }
  if(!profile_visible(b,"helptext_save",1,error))return 0;
  if(mode==1){
   struct ssx3_ui_object *v=profile_node(b,"helptext_save",error);
   if(!v||!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}
   ((struct ssx3_ui_text *)v)->text_key=ssx3_ui_name_id("kT_HELPCreateSaveNewFile");v->flags&=~UINT32_C(4);
  }
  if(!profile_visible(b,"btext3",1,error)||!profile_visible(b,"btext5",1,error))return 0;
  b->flag_4ac=b->flag_4ad=1;
 }else if(mode==2){
  if(!profile_visible(b,"Title_LoadProfile",1,error)||!profile_visible(b,"helptext_load",1,error)||
     !profile_visible(b,"btext3a",1,error)||!profile_visible(b,"xby",0,error))return 0;
  if(!ssx3_save_context_ensure_manager(b,error))return 0;
  b->flag_4ac=0;b->flag_4ad=1;b->manager->dialog_operation=0;
 }
 b->screen_phase=3;return 1;
}

/* 92970: mode 2 declines actions 8 and 9, while action 6 reflects
 * the selected native device's real status. */
int ssx3_fe_profile_query(struct ssx3_save_context_base *b,int32_t mode,uint32_t code,
 uint32_t *answer,int *error)
{
 if(!answer||!error)return 0;*error=0;
 if(!b||!ssx3_save_context_ensure_manager(b,error))return 0;
 if(code==6){
  struct ssx3_native_save_manager *m=b->manager;
  if(!m->device){*error=ENODEV;return 0;}
  if(m->selected_device>=9){*error=EINVAL;return 0;}
  unsigned s=m->device_status[m->selected_device];
  *answer=(s==1||s==4||s==7)?0x100:0x101;
 }else *answer=code==9||(code==8&&(mode==2||!b->flag_4ac))?0x100:0x101;
 return 1;
}
/* 93040's mode-2 paths. The actual manager owns the selected row and
 * popup transaction, and retained callback state lives in the base owner. */
int ssx3_fe_profile_mode2_notice(struct ssx3_save_context_base *b,
 struct ssx3_ui_object *object,uint32_t code,unsigned player,int *error)
{
 if(!error)return 0;*error=0;
 if(!b||player>=2){*error=EINVAL;return 0;}
 if(!ssx3_save_context_ensure_manager(b,error))return 0;
 struct ssx3_native_save_manager *m=b->manager;
 if(code==6){
  if(b->flag_46c==1||b->dialog_phase==6)return 1;
  b->flag_493=1;
  if(b->dialog_phase<=2){int e=ssx3_native_save_manager_dispatch(m,0);if(e){*error=e;return 0;}}
  b->dialog_phase=6;return 1;
 }
 if(code!=5||!object||b->flag_46c)return 1;
 if(!m->device){*error=ENODEV;return 0;}
 if(m->selected_device>=9){*error=EINVAL;return 0;}
 unsigned s=m->device_status[m->selected_device];
 if(s==1||s==4||s==7)return 1;
 if(object->command>=6){*error=EINVAL;return 0;}
 b->selected_index=object->command;m->selected=ssx3_profile_slot(b,object->command);m->profile=player;
 if(m->selected>=SSX3_PROFILE_SLOTS||!m->entries[m->selected].present)return 1;
 if(!b->flag_4ad)return 1;
 if(!b->dialog_callback_phase){
  int e=ssx3_native_save_manager_set_kind(m,SSX3_SAVE_MANAGER_PROFILE);
  if(e){*error=e;return 0;}
 }
 return ssx3_save_context_create_edit_popup(b,error);
}

static int profile_text(struct ssx3_save_context_base *b,const char *name,
 const uint16_t *value,int wrapped,int *error)
{
 struct ssx3_ui_object *o=profile_node(b,name,error);if(!o)return 0;
 if(!o->definition||o->definition->node_kind!=7||!b->fe.base.engine->text_globals){*error=EINVAL;return 0;}
 struct ssx3_ui_text *text=(struct ssx3_ui_text *)o;size_t n=0;
 while(value[n])++n;text->text_key=0;
 return wrapped?ssx3_ui_text_set_wrapped(text,value,n,&b->fe.base.engine->text_globals->separator,error):
  ssx3_ui_text_set_wide(text,value,n,&b->fe.base.engine->text_globals->separator,error);
}
/* 92E40: disabled profile rows when the manager isn't ready. */
static int profile_not_ready(struct ssx3_save_context_base *b,int *error)
{
 for(unsigned i=1;i<=6;i++){
  char name[24];snprintf(name,sizeof name,"player%u",i);
  struct ssx3_ui_object *o=profile_node(b,name,error);if(!o)return 0;
  if(!o->definition||o->definition->node_kind!=7){*error=EINVAL;return 0;}
  o->flags|=UINT32_C(0x20);((struct ssx3_ui_text *)o)->text_flags&=(uint8_t)~0x10u;
 }
 return 1;
}
/* 929E0. The real process calendar converts each retained entry FILETIME;
 * an absent calendar refuses an occupied entry instead of inventing a date. */
int ssx3_fe_profile_status(struct ssx3_save_context_base *b,int32_t mode,int *error)
{
 if(!error)return 0;*error=0;
 if(!b||!b->manager||!b->screen){*error=EINVAL;return 0;}
 struct ssx3_native_save_manager *m=b->manager;int ready=0;
 if(!ssx3_save_context_is_ready(b,&ready,error))return 0;
 if(ready){
  if(!m->device){*error=ENODEV;return 0;}
  if(m->selected_device>=9||m->applied_device>=9){*error=EINVAL;return 0;}
  if(m->device_status[m->applied_device]==1){
   if(!ssx3_save_context_unmounted_page(b,error))return 0;
   return profile_not_ready(b,error);
  }
  if(b->status_page!=3&&!ssx3_save_context_show_page(b,3,error))return 0;
 }
 if(!ssx3_save_context_is_ready(b,&ready,error))return 0;
 if(!ready)return profile_not_ready(b,error);
 unsigned pages=ssx3_profile_page_count(b);
 if(b->profile_page>=pages)b->profile_page=pages-1;
 uint16_t value[800];unsigned device=m->selected_device;
 if(!ssx3_save_context_device_message(b,device,value,800,error)||
    !profile_text(b,"Memory card text",value,1,error)||
    !ssx3_save_context_device_display(b,m->applied_device,value,800,error)||
    !profile_text(b,"1percentage",value,0,error))return 0;
 int available=m->device_status[device]!=1&&m->device_status[device]!=4&&m->device_status[device]!=7;
 int empty_enabled=0;
 for(unsigned i=0;i<6;i++){
  char player[24],date[24],time_name[24];
  snprintf(player,sizeof player,"player%u",i+1);
  snprintf(date,sizeof date,"date%u",i+1);
  snprintf(time_name,sizeof time_name,"time%u",i+1);
  struct ssx3_ui_object *o=profile_node(b,player,error);if(!o)return 0;
  if(!o->definition||o->definition->node_kind!=7||!b->fe.base.engine->text_globals){*error=EINVAL;return 0;}
  struct ssx3_ui_text *text=(struct ssx3_ui_text *)o;
  memcpy(text->default_first,b->fe.base.engine->text_globals->default_vector,sizeof text->default_first);
  unsigned slot=ssx3_profile_slot(b,i);
  if(!ssx3_profile_number(b,i,slot,error))return 0;
  if(slot>=SSX3_PROFILE_SLOTS){
   o->flags|=0x20u;
   value[0]=' ';value[1]=0;
   if(!profile_text(b,player,value,0,error)||!profile_visible(b,date,0,error)||!profile_visible(b,time_name,0,error))return 0;
   continue;
  }
  if(!ssx3_save_context_entry_display(b,slot,value,800,error)||!profile_text(b,player,value,0,error))return 0;
  int occupied=m->entries[slot].name[0]!=0;
  int disabled;
  if(!occupied&&!m->entries[slot].no_capacity&&m->device_status[m->applied_device]!=7){
   disabled=mode==2||(empty_enabled&&!ssx3_native_save_device_local(m->device));if(!disabled)empty_enabled=1;
  }else disabled=!available||m->entries[slot].no_capacity;
  if(disabled){o->flags|=UINT32_C(0x20);text->text_flags|=0x10u;}
  else {o->flags&=~UINT32_C(0x20);text->text_flags&=(uint8_t)~0x10u;}
  int show=occupied&&!m->entries[slot].no_capacity&&m->device_status[m->applied_device]!=7&&available;
  if(show){
   struct ssx3_native_game_process_context *process=b->frontend->process->process_context;
   if(!process||!process->system_preferences){*error=ENOTSUP;return 0;}
   struct ssx3_system_calendar fields;char buffer[64];uint16_t wide[64];
   int e=ssx3_native_system_file_calendar(&process->system_preferences->timezone,
    m->entries[slot].files.last_write_time,&fields);
   if(e){*error=e;return 0;}
   int n=snprintf(buffer,sizeof buffer,"%u/%u/%u",fields.day,fields.month,fields.year);
   if(n<0||(size_t)n>=sizeof buffer){*error=EOVERFLOW;return 0;}
   for(int j=0;j<=n;j++)wide[j]=(uint8_t)buffer[j];
   if(!profile_text(b,date,wide,0,error)||!profile_visible(b,date,1,error))return 0;
   e=ssx3_native_system_file_calendar(&process->system_preferences->timezone,
    m->entries[slot].files.last_write_time,&fields);
   if(e){*error=e;return 0;}
   n=snprintf(buffer,sizeof buffer,"%02u:%02u",fields.hour,fields.minute);
   if(n<0||(size_t)n>=sizeof buffer){*error=EOVERFLOW;return 0;}
   for(int j=0;j<=n;j++)wide[j]=(uint8_t)buffer[j];
   if(!profile_text(b,time_name,wide,0,error))return 0;
  }
  if(!profile_visible(b,date,show,error)||!profile_visible(b,time_name,show,error))return 0;
 }
 int local=ssx3_native_save_device_local(m->device);
 return profile_visible(b,"arrw_left",local?b->profile_page>0:device>0,error)&&
  profile_visible(b,"arrw_right",local?b->profile_page+1<pages:device<8,error)&&ssx3_save_context_sync_selection(b,error);
}
