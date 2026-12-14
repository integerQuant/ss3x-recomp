#include "grid/resources/trigger_resource.h"
#include "physics/triggers/course_trigger.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
/* 1A6C5A retains the real wire payload as the group resource while 6C830
 * independently reconstructs the process-global camera-trigger records. */
int ssx3_grid_trigger_resource_load(struct ssx3_grid_trigger_load *op,struct ssx3_player_course_trigger *trigger,
 struct ssx3_gameplay_world *world,struct ssx3_world_resource_collection *collection,struct ssx3_world_resource_uses *uses,
 uint32_t selector,const void *bytes,size_t size)
{
 if(!op||!trigger||!world||!collection||!uses)return 0;
 if(!op->pending.active){
  if(op->owner)return 0;
  enum ssx3_world_claim_result claim=ssx3_world_resource_claim(collection,uses,&op->pending,17,selector);
  if(claim==SSX3_WORLD_CLAIM_EXISTING)return 1;
  if(claim!=SSX3_WORLD_CLAIM_NEW)return 0;
 }else if(op->pending.collection!=collection||op->pending.uses!=uses||op->pending.selector!=selector)return 0;
 if(!op->pending.recorded&&!ssx3_world_resource_begin_publish(&op->pending))return 0;
 if(op->error)return 0;
 if(!bytes||!size){op->error=EINVAL;return 0;}
 if(!op->owner){
  op->owner=calloc(1,sizeof *op->owner);if(!op->owner){op->error=ENOMEM;return 0;}
  op->owner->bytes=malloc(size);if(!op->owner->bytes){op->error=ENOMEM;return 0;}
  memcpy(op->owner->bytes,bytes,size);op->owner->size=size;
  op->error=ssx3_player_course_trigger_load(trigger,world,op->owner->bytes,size);if(op->error)return 0;
 }
 if(!ssx3_world_resource_finish_publish(&op->pending,op->owner,0))return 0;
 op->owner=NULL;return 1;
}
int ssx3_grid_trigger_resource_load_close(struct ssx3_grid_trigger_load *op)
{
 if(!op)return 0;
 if(op->owner){free(op->owner->bytes);free(op->owner);op->owner=NULL;}
 if(op->pending.active){if(op->pending.recorded){if(!ssx3_world_resource_abandon_recorded(&op->pending))return 0;}else ssx3_world_resource_abort(&op->pending);}
 op->error=0;return 1;
}
int ssx3_grid_trigger_resource_retire(struct ssx3_world_resource_collection *collection,struct ssx3_world_resource_uses *uses,uint32_t index)
{
 if(!collection||!uses)return 0;void *removed=NULL;int empty=0;
 if(!ssx3_world_resource_release(collection,17,index,&removed,&empty))return 0;
 if(removed){struct ssx3_grid_trigger_resource *r=removed;free(r->bytes);free(r);}
 return ssx3_world_uses_consume_last(uses);
}
