#include "services/startup/startup_script_index.h"
#include <stdint.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
/* 176430 selects worker zero and reloads the live 307A40 request priority
 * at each load. The native channel performs the real scoped file operation. */
int ssx3_native_startup_script_index_open(struct ssx3_native_startup_script_index *o,struct ssx3_native_file_channel *channel,const int *live_priority)
{
 if(!o||!channel||!live_priority||o->master.bytes||o->debug.bytes||o->entries||o->slots)return 0;
 if(!ssx3_ui_raw_file_load(&o->master,channel,"data/scripts/scdat.big|data/scripts/scmaster.dat",*live_priority))return 0;
 if(!ssx3_ui_raw_file_load(&o->debug,channel,"data/scripts/scdat.big|data/scripts/scmasterdbg.dat",*live_priority)){
  if(o->debug.file||o->debug.result.status!=SSX3_NATIVE_FILE_NOT_FOUND||o->debug.result.native_error)return 0;
 }
 if(o->master.size<4)return 0;
 int32_t count;uint32_t bits=u32(o->master.bytes);memcpy(&count,&bits,4);
 if(count<0||(size_t)count>(o->master.size-4)/12)return 0;
 if(count){o->entries=calloc((size_t)count,sizeof *o->entries);if(!o->entries)return 0;}
 o->count=(size_t)count;
 for(size_t i=0;i<o->count;i++){
  const unsigned char *record=o->master.bytes+4+i*12;
  o->entries[i].key=u32(record);o->entries[i].value=u32(record+4);
  if(o->debug.bytes){uint32_t offset=u32(record+8);if(offset>=o->debug.size)return 0;o->entries[i].debug=o->debug.bytes+offset;}
 }
 return 1;
}
int ssx3_native_script_slots_open(struct ssx3_native_startup_script_index *o,int *error)
{
 if(!o||!error||o->slots)return 0;*error=0;
 /* F2EB0 allocates the count-sized table after constructing its pool. */
 o->slots=calloc(o->count?o->count:1,sizeof *o->slots);
 if(!o->slots){*error=ENOMEM;return 0;}return 1;
}
int ssx3_native_script_slots_close(struct ssx3_native_startup_script_index *o)
{
 if(!o)return 0;
 if(o->slots)for(size_t i=0;i<o->count;i++)if(o->slots[i].object)return 0;
 free(o->slots);o->slots=NULL;return 1;
}
int ssx3_native_script_slot_publish(struct ssx3_native_startup_script_index *o,size_t index,struct ssx3_native_script_object *object)
{
 struct ssx3_native_script_slot *slot=&o->slots[index];
 if(slot->object)return 0;slot->object=object;return 1;
}
struct ssx3_native_script_object *ssx3_native_script_slot_take(struct ssx3_native_startup_script_index *o,size_t index)
{
 struct ssx3_native_script_slot *slot=&o->slots[index];struct ssx3_native_script_object *object=slot->object;
 slot->object=NULL;return object;
}
int ssx3_native_startup_script_index_close(struct ssx3_native_startup_script_index *o,struct ssx3_native_file_channel *channel)
{
 if(!o||!channel)return 0;
 /* F3950 must first join all running script contexts and transfer their
  * borrowed objects. Never destroy a slot that still holds a real object. */
 if(!ssx3_native_script_slots_close(o))return 0;
 free(o->entries);o->entries=NULL;o->count=0;
 /* F7680 frees the master before its optional debug backing. */
 if(!ssx3_ui_file_close(&o->master,channel,0))return 0;
 if(!ssx3_ui_file_close(&o->debug,channel,0))return 0;
 return 1;
}
