#include "grid/objects/object_set_update.h"
#include "grid/actors/actor_change_queue.h"
#include "grid/objects/object.h"
#include "grid/resources/metadata_parent.h"
#include "player/state/focus.h"
#include "grid/objects/object_set_query.h"
#include "scene/lighting/region.h"
#include "grid/objects/wscript_object_activation.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
static void flags(struct ssx3_grid_object *o,uint32_t value)
{o->draw.lighting_subject.flags=value;o->spatial.kind=value;}
static int moved(const struct ssx3_player_focus_entry *p)
{
 float previous[4],current[4];memcpy(previous,p->registered_position,16);memcpy(current,p->box->position,16);
 __m128 d=_mm_sub_ps(_mm_loadu_ps(previous),_mm_loadu_ps(current));
 d=_mm_mul_ps(d,d);d=_mm_add_ps(d,_mm_shuffle_ps(d,d,0xb1));
 d=_mm_add_ps(d,_mm_shuffle_ps(d,d,0x4e));d=_mm_sqrt_ps(d);
 return _mm_cvtss_f32(d)>=2000.0f;
}
/* 1B2B0 merges by unsigned Source object handle and takes the right item
 * first on equality. */
static void sort(struct ssx3_grid_object **items,struct ssx3_grid_object **tmp,size_t n)
{
 if(n<2)return;
 size_t left=(n+1)/2;sort(items,tmp,left);sort(items+left,tmp+left,n-left);
 size_t i=0,j=left,k=0;
 while(i<left&&j<n){
  if(items[i]->draw.lighting_subject.handle<items[j]->draw.lighting_subject.handle)tmp[k++]=items[i++];
  else tmp[k++]=items[j++];
 }
 while(i<left)tmp[k++]=items[i++];
 while(j<n)tmp[k++]=items[j++];
 memcpy(items,tmp,n*sizeof *items);
}
static void release_old(struct ssx3_grid_focus_operation *op)
{
 for(size_t i=0;i<op->old_count;i++)ssx3_grid_object_query_release(op->old[i]);
 op->old_count=0;
 for(size_t i=0;i<op->selected_count;i++)ssx3_grid_object_query_release(op->selected[i]);
 op->selected_count=0;
}
int ssx3_grid_object_set_abort_continue(struct ssx3_grid_focus_operation *op,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!op)return EINVAL;
 struct ssx3_runtime_cancel *c=&op->cancel;ssx3_runtime_cancel_begin(c,op->error);
 if(op->error&&((op->stage==1&&op->index<op->removed_count)||(op->stage==2&&op->index<op->added_count))){
  struct ssx3_grid_object *scope=op->stage==1?op->removed[op->index]:op->added[op->index];
  struct ssx3_sound_cancel_outcome child={0};int e=ssx3_wscript_object_abort_enter_continue(op->scripts,scope,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);
 }
 release_old(op);int e=ssx3_runtime_cancel_complete(c,out);memset(op,0,sizeof *op);return e;
}
int ssx3_grid_object_set_abort(struct ssx3_grid_focus_operation *op)
{
 if(!op||!op->stage)return EINVAL;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_grid_object_set_abort_continue(op,&out);return out.operation_error?out.operation_error:e;
}
int ssx3_grid_object_set_update(struct ssx3_grid_focus_operation *op,
 struct ssx3_grid_actor_change_queue *q,struct ssx3_scene_spatial_owner *scene,
 struct ssx3_grid_metadata_parent *metadata,struct ssx3_wscript_process *scripts,
 const float reach[4],int32_t tick,int *completed)
{
 if(!op||!q||!scene||!metadata||!scripts||!reach||!completed||!q->focus||q->focus->count>6)return EINVAL;
 *completed=0;if(op->cancel.active||q->focus->snapshot_active)return EBUSY;
 if(op->error)return op->error;
 if(q->update_failure)return q->update_failure;
 if(op->stage&&(op->queue!=q||op->scene!=scene||op->metadata!=metadata||op->scripts!=scripts))return EBUSY;
 if(!op->stage){
  if(q->focus->state>512)return EOVERFLOW;
  if(q->focus->state>q->capacity||(!q->objects&&q->focus->state))return ENODATA;
  if(metadata->count&&!metadata->slots)return ENODATA;
  for(size_t i=0;i<q->focus->state;i++)if(!q->objects[i])return ENODATA;
  struct ssx3_scene_spatial_box boxes[6];int refresh=0;
  for(size_t i=0;i<q->focus->count;i++){
   if(!q->focus->entries[i].box)return ENODATA;
   /* The current box feeds the real query even on first refresh. Source
    * evaluates movement first, but when current<0 its movement result cannot
    * change the forced refresh. Do not interpret an unpublished old snapshot;
    * the real refresh below will publish it. No movement status from these
    * unknown bytes is consumed by 1B7E0. */
   if(!q->focus->entries[i].box->position_published)return ENODATA;
   if(!q->focus->entries[i].registered_published&&q->focus->current>=0)return ENODATA;
   float position[4];memcpy(position,q->focus->entries[i].box->position,16);
   __m128 p=_mm_loadu_ps(position),r=_mm_loadu_ps(reach);
   _mm_storeu_ps(boxes[i].minimum,_mm_sub_ps(p,r));_mm_storeu_ps(boxes[i].maximum,_mm_add_ps(p,r));
   if(q->focus->entries[i].registered_published&&moved(&q->focus->entries[i]))refresh=1;
  }
  uint32_t delta=(uint32_t)tick-(uint32_t)q->focus->current;int32_t signed_delta;memcpy(&signed_delta,&delta,4);
  if(!refresh&&q->focus->current>=0&&signed_delta<20){*completed=1;return 0;}
  struct ssx3_grid_object *found[512],*tmp[256];size_t count=0,na=0,nr=0;
  int e=ssx3_grid_object_set_query(scene->roots,boxes,q->focus->count,metadata,found,512,&count);if(e)return e;
  size_t additions=0,removals=0;unsigned next_phase=!q->focus->enabled;
  for(size_t i=0;i<count;i++)if(!(found[i]->draw.lighting_subject.flags&0x100u))++additions;
  for(size_t i=0;i<q->focus->state;i++){
   struct ssx3_grid_object *o=q->objects[i];size_t j=0;while(j<count&&found[j]!=o)++j;
   if(j==count&&((~o->draw.lighting_subject.flags>>9)&1u)!=next_phase)++removals;
  }
  if(additions>256||removals>256)return EOVERFLOW;
  if(count>q->capacity){void *p=realloc(q->objects,count*sizeof *q->objects);if(!p)return ENOMEM;q->objects=p;q->capacity=count;}
  size_t retained=0;for(;retained<count;retained++)if(!ssx3_grid_object_query_retain(found[retained]))break;
  if(retained!=count){while(retained)ssx3_grid_object_query_release(found[--retained]);return EBUSY;}
  /* An independent loan protects each callback target if a preceding script
   * changes the published queue. The first loan belongs to the new queue. */
  size_t pinned=0;
  for(;pinned<count;pinned++)if(!ssx3_grid_object_query_retain(found[pinned]))break;
  if(pinned!=count){while(pinned)ssx3_grid_object_query_release(found[--pinned]);
   for(size_t i=0;i<count;i++)ssx3_grid_object_query_release(found[i]);return EBUSY;}
  op->selected_count=count;if(count)memcpy(op->selected,found,count*sizeof *found);
  op->queue=q;op->scene=scene;op->metadata=metadata;op->scripts=scripts;
  op->old_count=q->focus->state;if(op->old_count)memcpy(op->old,q->objects,op->old_count*sizeof *op->old);
  q->focus->current=tick;
  for(size_t i=0;i<q->focus->count;i++){
   memcpy(q->focus->entries[i].registered_position,q->focus->entries[i].box->position,16);
   q->focus->entries[i].registered_published=1;
  }
  q->focus->enabled=next_phase;
  for(size_t i=0;i<count;i++){
   struct ssx3_grid_object *o=found[i];uint32_t f=o->draw.lighting_subject.flags;
   if(!(f&0x100u)){op->added[na++]=o;f|=0x100u;}
   f=next_phase?(f&~0x200u):(f|0x200u);flags(o,f);
  }
  for(size_t i=0;i<op->old_count;i++){
   struct ssx3_grid_object *o=op->old[i];uint32_t f=o->draw.lighting_subject.flags;
   if(((~f>>9)&1u)!=next_phase){op->removed[nr++]=o;flags(o,f&~0x100u);}
  }
  if(count)memcpy(q->objects,found,count*sizeof *found);q->focus->state=count;
  op->added_count=na;op->removed_count=nr;
  sort(op->removed,tmp,nr);sort(op->added,tmp,na);op->stage=1;
 }
 while(op->stage==1&&op->index<op->removed_count){
  int e=ssx3_wscript_object_leave(scripts,metadata,op->removed[op->index]);
  if(e){op->error=q->update_failure=e;return e;}++op->index;
 }
 if(op->stage==1){op->stage=2;op->index=0;}
 while(op->stage==2&&op->index<op->added_count){
  int e=ssx3_wscript_object_enter(scripts,metadata,op->added[op->index]);
  if(e){op->error=q->update_failure=e;return e;}++op->index;
 }
 release_old(op);memset(op,0,sizeof *op);*completed=1;return 0;
}
