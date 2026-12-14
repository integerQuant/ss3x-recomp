#include "services/process/process_exit_callbacks.h"
#include <errno.h>
#include <stddef.h>

int ssx3_process_exit_register(struct ssx3_process_exit_callbacks *owner,ssx3_process_exit_callback callback,void *context,int *installed)
{
 if(!owner||!callback||!installed)return EINVAL;
 *installed=0;
 for(unsigned i=0;i<64;i++)if(owner->slots[i].callback==callback){
  if(owner->slots[i].context!=context)return EBUSY;
  *installed=1;return 0;
 }
 for(unsigned i=0;i<64;i++)if(!owner->slots[i].callback){
  owner->slots[i].callback=callback;owner->slots[i].context=context;*installed=1;return 0;
 }
 return 0;
}

int ssx3_process_exit_dispatch(struct ssx3_process_exit_callbacks *owner)
{
 if(!owner)return EINVAL;
 for(unsigned i=64;i;i--){
  struct ssx3_process_exit_slot *slot=&owner->slots[i-1];
  if(slot->callback){int error=slot->callback(slot->context);if(error)return error;}
  slot->callback=NULL;slot->context=NULL;
 }
 return 0;
}
