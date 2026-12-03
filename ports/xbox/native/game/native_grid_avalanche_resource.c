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
  if(op->owner)return 0;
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
  op->error=ssx3_avalanche_install_borrowed(owner,op->owner->bytes,size);if(op->error)return 0;
 }
 if(!ssx3_world_resource_finish_publish(&op->pending,op->owner,0))return 0;
 op->owner=NULL;return 1;
}
int ssx3_grid_avalanche_resource_load_close(struct ssx3_grid_avalanche_load *op,struct ssx3_avalanche_owner *owner)
{
 if(!op||!owner)return 0;
 if(op->owner){
  if(owner->resource==op->owner->bytes)return 0;
  free(op->owner->bytes);free(op->owner);op->owner=NULL;
 }
 if(op->pending.active){if(op->pending.recorded){if(!ssx3_world_resource_abandon_recorded(&op->pending))return 0;}
  else ssx3_world_resource_abort(&op->pending);}
 op->error=0;return 1;
}
int ssx3_grid_avalanche_resource_retire(struct ssx3_avalanche_owner *owner,struct ssx3_world_resource_collection *c,
 struct ssx3_world_resource_uses *uses,uint32_t index)
{
 if(!owner||!c||!uses||index>=c->count[22]||!c->slots[22])return 0;
 const struct ssx3_world_resource_use *last=ssx3_world_uses_last(uses);
 if(!last||last->kind!=22||last->index!=index)return 0;
 struct ssx3_world_resource_slot *slot=&c->slots[22][index];
 struct ssx3_grid_avalanche_resource *resource=slot->object;
 if(slot->references==1&&resource){
  /* 1A674E unconditionally calls 138A60 for the final record reference,
   * even when a newer kind22 record supplies the current wire. */
  int retires_current=owner->resource==resource->bytes;
  if(ssx3_avalanche_clear_definitions(owner))return 0;
  /* Retain an unsupported stale-borrow state instead of exposing freed
   * bytes only when this record actually supplied the current wire. */
  if(retires_current){owner->resource=NULL;owner->resource_size=0;owner->borrowed_retired=1;}
 }
 void *removed=NULL;int empty=0;
 if(!ssx3_world_resource_release(c,22,index,&removed,&empty))return 0;
 if(removed){resource=removed;free(resource->bytes);free(resource);}
 return ssx3_world_uses_consume_last(uses);
}
