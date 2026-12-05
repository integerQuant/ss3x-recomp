#include "native_grid_avalanche_resource.h"
#include "native_avalanche_owner.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
int ssx3_grid_avalanche_resource_load(struct ssx3_grid_avalanche_load *op,struct ssx3_avalanche_owner *owner,
 struct ssx3_world_resource_collection *c,struct ssx3_world_resource_uses *uses,uint32_t selector,const void *bytes,size_t size)
{
 if(!op||!owner||!c||!uses)return 0;
 if(!op->pending.active){
  if(op->owner||op->install.phase)return 0;
  op->error=op->retire_error=0;op->installed=0;
  enum ssx3_world_claim_result claim=ssx3_world_resource_claim(c,uses,&op->pending,22,selector);
  if(claim==SSX3_WORLD_CLAIM_EXISTING)return 1;
  if(claim!=SSX3_WORLD_CLAIM_NEW)return 0;
 }else if(op->pending.collection!=c||op->pending.uses!=uses||op->pending.selector!=selector)return 0;
 if(!op->pending.recorded&&!ssx3_world_resource_begin_publish(&op->pending))return 0;
 if(op->error)return 0;
 /* The zero-length caller's real allocation/content is not yet backed. */
 if(!bytes||size<4){op->error=ENODATA;return 0;}
 if(!op->owner){
  op->owner=calloc(1,sizeof *op->owner);if(!op->owner){op->error=ENOMEM;return 0;}
  op->owner->bytes=malloc(size);if(!op->owner->bytes){op->error=ENOMEM;return 0;}
  memcpy(op->owner->bytes,bytes,size);op->owner->size=size;
 }
 if(!op->installed){int done=0,error=ssx3_avalanche_install_borrowed_continue(&op->install,owner,op->owner->bytes,op->owner->size,&done);
  if(op->install.error&&!op->error)op->error=op->install.error;
  if(!done){if(error!=EBUSY&&error!=EAGAIN&&!op->error)op->error=error;return 0;}
  if(error){op->error=error;return 0;}op->installed=1;
 }
 if(!ssx3_world_resource_finish_publish(&op->pending,op->owner,0))return 0;
 op->owner=NULL;op->installed=0;op->install=(struct ssx3_avalanche_install){0};return 1;
}
int ssx3_grid_avalanche_resource_load_close(struct ssx3_grid_avalanche_load *op,struct ssx3_avalanche_owner *owner)
{
 if(!op||!owner)return 0;
 if(op->install.phase){if(op->install.owner!=owner)return 0;int done=0,error=ssx3_avalanche_install_borrowed_cancel(&op->install,&done);
  if(op->install.retire_error&&!op->retire_error)op->retire_error=op->install.retire_error;
  if(!done)return 0;if(error&&!op->retire_error)op->retire_error=error;
 }
 if(op->owner){
  free(op->owner->bytes);free(op->owner);op->owner=NULL;
 }
 op->installed=0;
 if(op->pending.active){if(op->pending.recorded){if(!ssx3_world_resource_abandon_recorded(&op->pending))return 0;}
  else ssx3_world_resource_abort(&op->pending);}
 return 1;
}
int ssx3_grid_avalanche_resource_retire_continue(struct ssx3_avalanche_owner *owner,struct ssx3_world_resource_collection *c,
 struct ssx3_world_resource_uses *uses,uint32_t index,int *done)
{
 if(!done)return EINVAL;*done=0;
 if(!owner||!c||!uses||index>=c->count[22]||!c->slots[22])return EINVAL;
 const struct ssx3_world_resource_use *last=ssx3_world_uses_last(uses);
 if(!last||last->kind!=22||last->index!=index)return EINVAL;
 struct ssx3_world_resource_slot *slot=&c->slots[22][index];
 struct ssx3_grid_avalanche_resource *resource=slot->object;
 int error=0;
 if(slot->references==1&&resource){
  if(!resource->clear_done){int ready=0,e=ssx3_avalanche_clear_definitions_continue(owner,&ready);
   if(owner->clear_error&&!resource->retire_error)resource->retire_error=owner->clear_error;
   if(!ready)return e?e:EBUSY;resource->clear_done=1;if(e&&!resource->retire_error)resource->retire_error=e;}
  error=resource->retire_error;
  if(owner->resource==resource->bytes){owner->resource=NULL;owner->resource_size=0;owner->borrowed_retired=1;}
 }
 void *removed=NULL;int empty=0;
 if(!ssx3_world_resource_release(c,22,index,&removed,&empty))return EBUSY;
 if(removed){resource=removed;free(resource->bytes);free(resource);}
 if(!ssx3_world_uses_consume_last(uses))return EINVAL;
 *done=1;return error;
}
