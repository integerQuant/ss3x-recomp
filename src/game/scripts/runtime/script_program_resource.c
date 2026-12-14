#include "scripts/runtime/script_program_resource.h"
#include <errno.h>
#include <stdlib.h>
static uint16_t u16(const unsigned char *p){return (uint16_t)((uint16_t)p[0]|(uint16_t)p[1]<<8);}
static uint32_t u32(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
int ssx3_native_script_object_retain(struct ssx3_native_script_object *object)
{if(!object||!object->references||object->references==SIZE_MAX)return 0;++object->references;return 1;}
int ssx3_native_script_object_release(struct ssx3_native_script_object **owner)
{
 if(!owner||!*owner||!(*owner)->references)return 0;struct ssx3_native_script_object *object=*owner;
 if(object->references>1){--object->references;*owner=NULL;return 1;}
 if(!ssx3_script_program_asset_close(&object->asset))return 0;
 object->references=0;free(object);*owner=NULL;return 1;
}
int ssx3_native_script_object_task_retain(struct ssx3_native_script_object *object)
{
 if(!ssx3_native_script_object_retain(object))return 0;
 if(!ssx3_script_program_asset_task_retain(&object->asset)){--object->references;return 0;}
 return 1;
}
int ssx3_native_script_object_task_release(struct ssx3_native_script_object **owner)
{
 if(!owner||!*owner||!ssx3_script_program_asset_task_release(&(*owner)->asset))return 0;
 if(ssx3_native_script_object_release(owner))return 1;
 ++(*owner)->asset.task_uses;return 0;
}
int ssx3_script_program_publish(struct ssx3_native_startup_script_index *index,struct ssx3_native_owned_archive *archive,const struct ssx3_native_archive_node *node,uint32_t source_key,int *error)
{
 if(!index||!index->slots||!archive||!node||!error)return 0;*error=0;
 /* F7760 reads the native resource ID and F2F90 checks the live slot before
  * any program executes. A duplicate must not decode unused commands. */
 if(node->size<44||u16(node->bytes+2)<=12){*error=EINVAL;return 0;}
 size_t id=u32(node->bytes+36);if(id>=index->count){*error=ERANGE;return 0;}
 if(index->slots[id].object)return 1;
 struct ssx3_native_script_object *object=calloc(1,sizeof *object);if(!object){*error=ENOMEM;return 0;}
 if(!ssx3_script_program_asset_open(&object->asset,archive,node,source_key,error)){free(object);return 0;}
 object->references=1;
 if(!ssx3_native_script_slot_publish(index,id,object)){
  /* Original F2F90 leaves a duplicate unchanged and its return is ignored. */
  if(!index->slots[id].object){*error=EINVAL;ssx3_native_script_object_release(&object);return 0;}
  ssx3_native_script_object_release(&object);
 }
 return 1;
}
int ssx3_script_program_unpublish(struct ssx3_native_startup_script_index *index,const struct ssx3_native_archive_node *node,struct ssx3_native_script_object **pending,int *error)
{
 if(!index||!index->slots||!node||!pending||!error)return 0;*error=0;
 if(!*pending){
  if(node->size<40||u16(node->bytes+2)<=12){*error=EINVAL;return 0;}
  size_t id=u32(node->bytes+36);if(id>=index->count){*error=ERANGE;return 0;}
  *pending=ssx3_native_script_slot_take(index,id);
 }
 if(*pending&&!ssx3_native_script_object_release(pending)){*error=EBUSY;return 0;}
 return 1;
}
