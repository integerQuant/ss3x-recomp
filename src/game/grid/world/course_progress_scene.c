#include "grid/world/course_progress_scene.h"
#include "grid/world/course_progress.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
int ssx3_course_scene_load(struct ssx3_course_load *op,struct ssx3_course_progress *owner,
 struct ssx3_world_resource_collection *collection,struct ssx3_world_resource_uses *uses,
 unsigned selector,const void *bytes,size_t size)
{
 if(!op||!owner||!collection||!uses||!bytes||!size)return 0;
 if(!op->pending.active){
  if(op->record||op->published)return 0;
  enum ssx3_world_claim_result claim=ssx3_world_resource_claim(collection,uses,&op->pending,21,selector);
  if(claim==SSX3_WORLD_CLAIM_EXISTING)return 1;
  if(claim!=SSX3_WORLD_CLAIM_NEW)return 0;
 }else if(op->pending.collection!=collection||op->pending.uses!=uses||op->pending.selector!=selector)return 0;
 if(!op->pending.recorded&&!ssx3_world_resource_begin_publish(&op->pending))return 0;
 if(op->native_error)return 0;
 if(!op->record){
  int e=ssx3_course_geometry_decode(&op->record,bytes,size);
  if(e){op->native_error=e;return 0;}
 }
 if(!op->published){ssx3_course_progress_publish(owner,op->record);op->published=1;}
 if(!ssx3_world_resource_finish_publish(&op->pending,op->record,0))return 0;
 op->record=NULL;op->published=0;op->native_error=0;return 1;
}
int ssx3_course_scene_load_close(struct ssx3_course_load *op,struct ssx3_course_progress *owner)
{
 if(!op||!owner)return 0;
 if(op->published){ssx3_course_progress_unpublish(owner);op->published=0;}
 ssx3_course_geometry_close(&op->record);
 if(op->pending.active){if(op->pending.recorded){if(!ssx3_world_resource_abandon_recorded(&op->pending))return 0;}
  else ssx3_world_resource_abort(&op->pending);}
 op->native_error=0;return 1;
}
int ssx3_course_scene_retire(struct ssx3_course_progress *owner,struct ssx3_world_resource_collection *collection,
 struct ssx3_world_resource_uses *uses,unsigned index)
{
 if(!owner||!collection||!uses)return 0;
 const struct ssx3_world_resource_use *last=ssx3_world_uses_last(uses);
 if(!last||last->kind!=21||last->index!=index)return 0;
 void *removed=NULL;int empty=0;
 if(!ssx3_world_resource_release(collection,21,index,&removed,&empty))return 0;
 if(removed){ssx3_course_progress_unpublish(owner);struct ssx3_course_geometry *g=removed;ssx3_course_geometry_close(&g);}
 return ssx3_world_uses_consume_last(uses);
}
