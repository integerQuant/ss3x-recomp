#include "gameplay/ui/profile_screen.h"
#include "services/saves/save_context_base.h"
#include "services/saves/save_manager.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/text.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

static struct ssx3_ui_object *node(struct ssx3_save_context_base *b,const char *name,int *error)
{
 struct ssx3_ui_object *o=ssx3_ui_graph_find(&b->screen->graph,ssx3_ui_name_id(name));
 if(!o)*error=EINVAL;return o;
}
static int text(struct ssx3_save_context_base *b,const char *name,const uint16_t *value,int wrapped,int *error)
{
 struct ssx3_ui_object *o=node(b,name,error);if(!o)return 0;
 if(!o->definition||o->definition->node_kind!=7||!b->fe.base.engine->text_globals){*error=EINVAL;return 0;}
 struct ssx3_ui_text *t=(void *)o;size_t n=0;while(value[n])++n;t->text_key=0;
 return wrapped?ssx3_ui_text_set_wrapped(t,value,n,&b->fe.base.engine->text_globals->separator,error):
  ssx3_ui_text_set_wide(t,value,n,&b->fe.base.engine->text_globals->separator,error);
}
static int visible(struct ssx3_save_context_base *b,const char *name,int active,int *error)
{
 struct ssx3_ui_object *o=node(b,name,error);if(!o)return 0;
 o->flags=(o->flags&~UINT32_C(0x40))|(active?UINT32_C(0x40):0);return 1;
}
int ssx3_gameplay_profile_screen_setup(struct ssx3_save_context_base *b,int *error)
{
 if(!error)return 0;*error=0;if(!b||!b->screen||!b->fe.base.engine->text_globals){*error=EINVAL;return 0;}
 for(unsigned i=1;i<=6;i++){
  char name[24];snprintf(name,sizeof name,"player%u",i);struct ssx3_ui_object *o=node(b,name,error);if(!o)return 0;o->command=i-1;
  snprintf(name,sizeof name,"%u",i);uint16_t digit[2]={(uint16_t)('0'+i),0};if(!text(b,name,digit,0,error))return 0;
 }
 return 1;
}
static int unready(struct ssx3_save_context_base *b,int *error)
{
 for(unsigned i=1;i<=6;i++){char name[24];snprintf(name,sizeof name,"player%u",i);struct ssx3_ui_object *o=node(b,name,error);
  if(!o)return 0;if(!o->definition||o->definition->node_kind!=7){*error=EINVAL;return 0;}
  o->flags|=0x20u;((struct ssx3_ui_text *)o)->text_flags&=(uint8_t)~0x10u;}
 return 1;
}
int ssx3_gameplay_profile_screen_status(struct ssx3_save_context_base *b,int *error)
{
 if(!error)return 0;*error=0;if(!b||!b->manager||!b->screen){*error=EINVAL;return 0;}
 struct ssx3_native_save_manager *m=b->manager;int ready=0;if(!ssx3_save_context_is_ready(b,&ready,error))return 0;
 if(ready){if(!m->device){*error=ENODEV;return 0;}if(m->selected_device>=9||m->applied_device>=9){*error=EINVAL;return 0;}
  if(m->device_status[m->applied_device]==1){if(!ssx3_save_context_unmounted_page(b,error))return 0;return unready(b,error);}
  if(b->status_page!=3&&!ssx3_save_context_show_page(b,3,error))return 0;}
 if(!ssx3_save_context_is_ready(b,&ready,error))return 0;if(!ready)return 1;
 unsigned pages=ssx3_profile_page_count(b);
 if(b->profile_page>=pages)b->profile_page=pages-1;
 uint16_t value[800];unsigned device=m->selected_device;
 if(!ssx3_save_context_device_message(b,device,value,800,error)||!text(b,"Memory card text",value,1,error)||
    !ssx3_save_context_device_display(b,m->applied_device,value,800,error))return 0;
 struct ssx3_ui_object *percentage=node(b,"1percentage",error);if(!percentage)return 0;
 if(!percentage->definition||percentage->definition->node_kind!=7||!b->fe.base.engine->text_globals){*error=EINVAL;return 0;}
 memcpy(((struct ssx3_ui_text *)percentage)->default_first,b->fe.base.engine->text_globals->default_vector,sizeof ((struct ssx3_ui_text *)percentage)->default_first);
 if(!text(b,"1percentage",value,0,error))return 0;
 int available=m->device_status[device]!=1&&m->device_status[device]!=4&&m->device_status[device]!=7,empty_enabled=0;
 for(unsigned i=0;i<6;i++){
  char name[24];snprintf(name,sizeof name,"player%u",i+1);struct ssx3_ui_object *o=node(b,name,error);if(!o)return 0;
  if(!o->definition||o->definition->node_kind!=7||!b->fe.base.engine->text_globals){*error=EINVAL;return 0;}
  struct ssx3_ui_text *t=(void *)o;
  unsigned slot=ssx3_profile_slot(b,i);
  if(!ssx3_profile_number(b,i,slot,error))return 0;
  if(slot>=SSX3_PROFILE_SLOTS){
   o->flags|=0x20u;
   value[0]=' ';value[1]=0;
   if(!text(b,name,value,0,error))return 0;
   continue;
  }
  if(!ssx3_save_context_entry_display(b,slot,value,800,error)||!text(b,name,value,0,error))return 0;
  int occupied=m->entries[slot].name[0]!=0,disabled;
  if(!occupied&&!m->entries[slot].no_capacity&&m->device_status[m->applied_device]!=7){disabled=empty_enabled&&!ssx3_native_save_device_local(m->device);if(!disabled)empty_enabled=1;}
  else disabled=!available||m->entries[slot].no_capacity;
  if(disabled){o->flags|=0x20u;t->text_flags|=0x10u;}else{o->flags&=~UINT32_C(0x20);t->text_flags&=(uint8_t)~0x10u;}
 }
 int local=ssx3_native_save_device_local(m->device);
 return visible(b,"arrowleft",local?b->profile_page>0:device>0,error)&&
  visible(b,"arrowright",local?b->profile_page+1<pages:device<8,error)&&ssx3_save_context_sync_selection(b,error);
}

int ssx3_gameplay_profile_screen_not_ready(struct ssx3_save_context_base *b,int *error)
{
 if(!error)return 0;*error=0;if(!b||!b->manager||!b->screen){*error=EINVAL;return 0;}int ready=0;
 if(!ssx3_save_context_is_ready(b,&ready,error))return 0;
 if(ready){struct ssx3_native_save_manager *m=b->manager;if(!m->device||m->applied_device>=9){*error=EINVAL;return 0;}
  if(m->device_status[m->applied_device]!=1){if(!ssx3_save_context_show_page(b,3,error))return 0;return ssx3_gameplay_profile_screen_status(b,error);}}
 return unready(b,error);
}
