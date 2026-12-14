#include "rendering/effects/game_effect_buckets.h"
#include "grid/actors/actor_process.h"
#include "services/process/game_process_context.h"
#include "gameplay/session/owner.h"
#include "scene/spatial/spatial_query.h"
#include <stdio.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
static struct ssx3_game_effect_bucket *bucket(struct ssx3_game_effect_buckets *owner,int32_t index)
{return owner&&owner->opened&&index>=0&&index<owner->count?&owner->buckets[index]:NULL;}
struct ssx3_game_effect_cursor {
 struct ssx3_game_effect_cursor *previous,*next;
 struct ssx3_game_effect_node *node,*stop;
 unsigned advance;
};
static void cursor_move(struct ssx3_game_effect_cursor *c,struct ssx3_game_effect_node *node)
{
 if(c->node){
  if(c->previous)c->previous->next=c->next;else c->node->cursors=c->next;
  if(c->next)c->next->previous=c->previous;
 }
 c->node=node==c->stop?NULL:node;c->previous=c->next=NULL;
 if(c->node){c->next=c->node->cursors;if(c->next)c->next->previous=c;c->node->cursors=c;}
}
static void anchor(struct ssx3_game_effect_node *node)
{node->ops=NULL;node->previous=node->next=node;node->cursors=NULL;}
static void insert_before(struct ssx3_game_effect_node *at,struct ssx3_game_effect_node *node)
{node->previous=at->previous;node->previous->next=node;node->next=at;at->previous=node;}
void ssx3_game_effect_node_detach(struct ssx3_game_effect_node *node)
{
 if(node)while(node->cursors){struct ssx3_game_effect_cursor *c=node->cursors;
  struct ssx3_game_effect_node *next=c->advance?node->previous:NULL;if(next==node)next=NULL;cursor_move(c,next);
 }
 if(node&&node->previous&&node->next){
  node->next->previous=node->previous;node->previous->next=node->next;
 }
}
void ssx3_game_effect_node_remove(struct ssx3_game_effect_node *node)
{if(node){ssx3_game_effect_node_detach(node);node->previous=node->next=NULL;}}
/* 1D4990 allocates the bucket array and establishes both empty lists. */
int ssx3_game_effect_buckets_open(struct ssx3_game_effect_buckets *owner,int32_t count)
{
 if(!owner||owner->opened||count<0)return EINVAL;
 if((size_t)count>SIZE_MAX/sizeof *owner->buckets)return EOVERFLOW;
 struct ssx3_game_effect_bucket *items=count?calloc((size_t)count,sizeof *items):NULL;
 if(count&&!items)return ENOMEM;
 for(int32_t i=0;i<count;i++){anchor(&items[i].active);anchor(&items[i].pending);}
 owner->buckets=items;owner->count=count;owner->opened=1;return 0;
}
int ssx3_game_effect_bucket_enable_ordering(struct ssx3_game_effect_buckets *owner,int32_t index)
{struct ssx3_game_effect_bucket *b=bucket(owner,index);if(!b)return EINVAL;
 if(index==8&&owner->actor_owner[8])return ENOTSUP;b->flags|=1u;return 0;}
/* 1D41A0 appends to the pending list only for the authored ordered bit. */
int ssx3_game_effect_bucket_insert(struct ssx3_game_effect_buckets *owner,int32_t index,struct ssx3_game_effect_node *node)
{
 struct ssx3_game_effect_bucket *b=bucket(owner,index);
 if(!b||!node||!node->ops||!node->ops->destroy||!node->ops->before||!node->ops->replace)return EINVAL;
 if(node->previous||node->next)return EBUSY;
 if(index<9&&owner->actor_owner[index]&&!ssx3_grid_actor_registry_admit(node))return ENOTSUP;
 insert_before((b->flags&1u)?&b->pending:&b->active,node);return 0;
}
static struct ssx3_game_effect_result base_destroy(struct ssx3_game_effect_node *node)
{ssx3_game_effect_node_detach(node);free(node);return (struct ssx3_game_effect_result){.consumed=1};}
static struct ssx3_game_effect_result base_before(struct ssx3_game_effect_node *node,const struct ssx3_game_effect_node *other)
{(void)node;(void)other;return (struct ssx3_game_effect_result){.consumed=1};}
static struct ssx3_game_effect_result base_replace(struct ssx3_game_effect_node *node,struct ssx3_game_effect_node *other)
{return base_before(node,other);}
static int base_draw(struct ssx3_game_effect_node *n,const struct ssx3_game_effect_draw_context *c)
{(void)n;(void)c;return 0;} /* 140580 */
static int base_update(struct ssx3_game_effect_node *n,const struct ssx3_game_effect_frame_context *c)
{(void)n;(void)c;return 0;}
static int base_spatial(struct ssx3_game_effect_node *n)
{(void)n;return 0;}
static const struct ssx3_game_effect_ops base_ops={base_destroy,base_before,base_replace,base_draw,base_update,base_spatial};
int ssx3_game_effect_node_create(struct ssx3_game_effect_buckets *owner,int32_t index,struct ssx3_game_effect_node **out)
{
 if(!out||*out||!bucket(owner,index))return EINVAL;
 struct ssx3_game_effect_node *node=calloc(1,sizeof *node);if(!node)return ENOMEM;
 node->ops=&base_ops;int error=ssx3_game_effect_bucket_insert(owner,index,node);
 if(error){free(node);return error;}*out=node;return 0;
}
struct ssx3_game_effect_node *ssx3_game_effect_bucket_first(struct ssx3_game_effect_buckets *owner,int32_t index)
{struct ssx3_game_effect_bucket *b=bucket(owner,index);return b&&b->active.next!=&b->active?b->active.next:NULL;}
struct ssx3_game_effect_node *ssx3_game_effect_bucket_last(struct ssx3_game_effect_buckets *owner,int32_t index)
{struct ssx3_game_effect_bucket *b=bucket(owner,index);return b&&b->active.previous!=&b->active?b->active.previous:NULL;}
struct ssx3_game_effect_node *ssx3_game_effect_bucket_next(struct ssx3_game_effect_buckets *owner,int32_t index,struct ssx3_game_effect_node *node)
{struct ssx3_game_effect_bucket *b=bucket(owner,index);return b&&node&&node->next!=&b->active?node->next:NULL;}
struct ssx3_game_effect_node *ssx3_game_effect_bucket_previous(struct ssx3_game_effect_buckets *owner,int32_t index,struct ssx3_game_effect_node *node)
{struct ssx3_game_effect_bucket *b=bucket(owner,index);return b&&node&&node->previous!=&b->active?node->previous:NULL;}
int ssx3_game_effect_bucket_update(struct ssx3_game_effect_buckets *owner,int32_t index,const struct ssx3_game_effect_frame_context *context)
{
 struct ssx3_game_effect_bucket *b=bucket(owner,index);if(!b||!context)return EINVAL;
 if(owner->merge_active||owner->retiring)return EBUSY;
 if(index<9&&owner->actor_owner[index]){struct ssx3_grid_actor_bucket *a=&owner->actor_owner[index]->buckets[index];
  if(a->retiring||a->merge_active||a->merge_running||a->retirement_kind||owner->actor_owner[index]->retirement_owned_active)return EBUSY;}
 struct ssx3_grid_actor_process *actor=index<9?owner->actor_owner[index]:NULL;
 if(actor&&actor->physics_rate){int e=ssx3_grid_actor_physics_legacy_admit(actor,actor->physics_owner);if(e)return e;}
 if(owner->traversals==UINT_MAX)return EOVERFLOW;++owner->traversals;
 struct ssx3_game_effect_cursor current={.stop=&b->active},next={.stop=&b->active,.advance=1};int e=0;
 for(struct ssx3_game_effect_node *n=b->active.previous;n&&n!=&b->active;){
  cursor_move(&current,n);cursor_move(&next,n->previous);
  struct ssx3_scene_spatial_lifetime *life=NULL;
  if(!n->ops||!n->ops->update)e=ENOTSUP;
  else {e=ssx3_grid_actor_registry_acquire(n,&life);if(!e)e=n->ops->update(n,context);}
  if(e){
   const struct ssx3_native_gameplay_state *g=context->process?context->process->gameplay:NULL;
   const char *kind=g&&n==(const void *)g->snowfall?"snowfall":g&&n==(const void *)g->surface_effects?"surface":
    g&&n==(const void *)g->splash.splash[0]?"splash0":g&&n==(const void *)g->splash.splash[1]?"splash1":"other";
   fprintf(stderr,"EFFECT_UPDATE_FAILURE bucket=%d kind=%s error=%d\n",index,kind,e);
  }
  cursor_move(&current,NULL);if(life)ssx3_scene_spatial_lifetime_release(life);
  if(e)break;n=next.node;
 }
 cursor_move(&current,NULL);cursor_move(&next,NULL);--owner->traversals;
 if(e&&actor&&actor->physics_rate&&!actor->physics_error)actor->physics_error=e;return e;
}
int ssx3_game_effect_bucket_spatial(struct ssx3_game_effect_buckets *owner,int32_t index)
{
 struct ssx3_game_effect_bucket *b=bucket(owner,index);if(!b)return EINVAL;
 if(owner->merge_active||owner->retiring)return EBUSY;
 if(index<9&&owner->actor_owner[index]){struct ssx3_grid_actor_bucket *a=&owner->actor_owner[index]->buckets[index];
  if(a->retiring||a->merge_active||a->merge_running||a->retirement_kind||owner->actor_owner[index]->retirement_owned_active)return EBUSY;}
 if(owner->traversals==UINT_MAX)return EOVERFLOW;++owner->traversals;
 struct ssx3_game_effect_cursor current={.stop=&b->active},next={.stop=&b->active,.advance=1};int e=0;
 for(struct ssx3_game_effect_node *n=b->active.previous;n&&n!=&b->active;){
  cursor_move(&current,n);cursor_move(&next,n->previous);
  struct ssx3_scene_spatial_lifetime *life=NULL;
  if(!n->ops||!n->ops->spatial)e=ENOTSUP;
  else {e=ssx3_grid_actor_registry_acquire(n,&life);if(!e)e=n->ops->spatial(n);}
  if(!e&&current.node==n)cursor_move(&next,n->previous);
  cursor_move(&current,NULL);if(life)ssx3_scene_spatial_lifetime_release(life);
  if(e)break;n=next.node;
 }
 cursor_move(&current,NULL);cursor_move(&next,NULL);--owner->traversals;return e;
}
int ssx3_game_effect_bucket_draw(struct ssx3_game_effect_buckets *owner,int32_t index,
 const struct ssx3_game_effect_draw_context *context)
{
 struct ssx3_game_effect_bucket *b=bucket(owner,index);if(!b||!context)return EINVAL;
 if(owner->merge_active||owner->retiring)return EBUSY;
 if(index<9&&owner->actor_owner[index]){
  struct ssx3_grid_actor_bucket *a=&owner->actor_owner[index]->buckets[index];
  if(a->retiring||a->merge_active||a->merge_running||a->retirement_kind||owner->actor_owner[index]->retirement_owned_active)return EBUSY;
 }
 if(owner->traversals==UINT_MAX)return EOVERFLOW;++owner->traversals;
 struct ssx3_game_effect_cursor current={.stop=&b->active},next={.stop=&b->active,.advance=1};int e=0;
 unsigned ordinal=0;for(struct ssx3_game_effect_node *n=b->active.previous;n&&n!=&b->active;){
  cursor_move(&current,n);cursor_move(&next,n->previous);
  struct ssx3_scene_spatial_lifetime *life=NULL;
  if(!n->ops||!n->ops->draw)e=ENOTSUP;
  else {e=ssx3_grid_actor_registry_acquire(n,&life);if(!e)e=n->ops->draw(n,context);}
  if(e)fprintf(stderr,"EFFECT_DRAW_FAILURE bucket=%d ordinal=%u node=%p error=%d\n",index,ordinal,(void *)n,e);
  if(!e&&current.node==n)cursor_move(&next,n->previous);
  cursor_move(&current,NULL);if(life)ssx3_scene_spatial_lifetime_release(life);
  if(e)break;++ordinal;n=next.node;
 }
 cursor_move(&current,NULL);cursor_move(&next,NULL);--owner->traversals;return e;
}
static int retire_owned(struct ssx3_game_effect_buckets *owner)
{
 if(!owner->retiring)return 0;
 struct ssx3_game_effect_result r=owner->retiring->ops->destroy(owner->retiring);
 if(!r.consumed)return r.native_error?r.native_error:EBUSY;
 owner->retiring=NULL;
 if(r.native_error&&!owner->first_error)owner->first_error=r.native_error;
 return r.native_error;
}
/* 1D4840 consumes pending objects newest first, scanning active oldest first.
 * Comparison and replacement are actual derived native calls, not a sort key
 * guessed by the container. A replacement's original links clear before its
 * real destruction; failed native destruction retains that precise owner. */
static int effect_bucket_merge(struct ssx3_game_effect_buckets *owner,int32_t index)
{
 struct ssx3_game_effect_bucket *b=bucket(owner,index);if(!b)return EINVAL;
 if(index<9&&owner->actor_owner[index]){
  if(owner->merge_active||owner->retiring)return EBUSY;
  return ssx3_grid_actor_process_flush(owner->actor_owner[index],(unsigned)index);
 }
 if(owner->merge_active&&owner->merging_bucket!=index)return EBUSY;
 int error=retire_owned(owner);if(error)return error;
 if(!owner->merge_active){
  owner->merge_active=1;owner->merging_bucket=index;
  owner->merge_next=b->pending.previous;
  if(owner->merge_next==&b->pending)owner->merge_next=NULL;
 }
 for(;;){
  struct ssx3_game_effect_node *node=owner->merging;
  if(!node){
   node=owner->merge_next;if(!node){owner->merge_active=0;return 0;}
   /* 1D485F snapshots the previous pending object before any derived call.
    * New pending insertions during callbacks wait for the next real pass. */
   owner->merge_next=node->previous;
   if(owner->merge_next==&b->pending)owner->merge_next=NULL;
   owner->merging=node;owner->merging_against=b->active.next;owner->merge_phase=0;
   ssx3_game_effect_node_detach(node);
  }
  struct ssx3_game_effect_node *at=owner->merging_against;
  while(at!=&b->active){
   if(owner->merge_phase==0){
    struct ssx3_game_effect_result r=node->ops->before(node,at);
    if(r.consumed){owner->before_value=r.value;owner->merge_phase=1;}
    if(r.native_error){if(r.consumed&&!owner->first_error)owner->first_error=r.native_error;return r.native_error;}
    if(!r.consumed)return EBUSY;
   }
   if(owner->before_value){
    if(owner->merge_phase==1){
     struct ssx3_game_effect_result r=node->ops->replace(node,at);
     if(r.consumed){owner->replace_value=r.value;owner->merge_phase=2;}
     if(r.native_error){if(r.consumed&&!owner->first_error)owner->first_error=r.native_error;return r.native_error;}
     if(!r.consumed)return EBUSY;
    }
    if(!owner->replace_value)insert_before(at,node);
    else {
     struct ssx3_game_effect_node *previous=at->previous,*next=at->next;
     ssx3_game_effect_node_detach(at);node->previous=previous;previous->next=node;
     node->next=next;next->previous=node;
     at->previous=at->next=NULL;owner->retiring=at;
    }
    owner->merging=NULL;owner->merging_against=NULL;owner->merge_phase=0;
    error=retire_owned(owner);if(error)return error;
    break;
   }
   at=at->next;owner->merging_against=at;owner->merge_phase=0;
  }
  if(owner->merging){insert_before(&b->active,node);owner->merging=NULL;owner->merging_against=NULL;owner->merge_phase=0;}
 }
}
int ssx3_game_effect_bucket_merge_continue(struct ssx3_game_effect_buckets *owner,int32_t index,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};struct ssx3_game_effect_bucket *b=bucket(owner,index);if(!b)return EINVAL;
 if(index<9&&owner->actor_owner[index]){
  if(owner->merge_active||owner->retiring)return EBUSY;
  return ssx3_grid_actor_process_flush_outcome(owner->actor_owner[index],(unsigned)index,owner,out);
 }
 int e=effect_bucket_merge(owner,index);out->completed=!e&&!owner->merge_active&&!owner->retiring;
 if(e&&owner->first_error)out->cleanup_error=owner->first_error;return e;
}
int ssx3_game_effect_bucket_merge(struct ssx3_game_effect_buckets *owner,int32_t index)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_game_effect_bucket_merge_continue(owner,index,&out);return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):e?e:EBUSY;}
/* 1D4440 snapshots the preceding active object before invoking its actual
 * destructor. The callback owns its unlink and must retain a failed owner. */
int ssx3_game_effect_bucket_clear(struct ssx3_game_effect_buckets *owner,int32_t index)
{
 struct ssx3_game_effect_bucket *b=bucket(owner,index);if(!b)return EINVAL;
 int error=0,first_error=0;
 error=retire_owned(owner);if(error)return error;
 if(index<9&&owner->actor_owner[index]){
  if(owner->merge_active||owner->merging)return EBUSY;
  int handoff=ssx3_grid_actor_process_flush_handoff(owner->actor_owner[index],(unsigned)index,owner);if(handoff)return handoff;
  struct ssx3_sound_cancel_outcome child={0};error=ssx3_grid_actor_process_retire_all_continue(owner->actor_owner[index],(unsigned)index,&child);
  if(child.operation_error&&!owner->retire_operation_error)owner->retire_operation_error=child.operation_error;
  if(child.cleanup_error&&!owner->retire_cleanup_error)owner->retire_cleanup_error=child.cleanup_error;
  if(child.completed&&!owner->first_error)owner->first_error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:error;
  return error?error:child.completed?(child.operation_error?child.operation_error:child.cleanup_error):EBUSY;
 }
 if(owner->merging&&owner->merging_bucket==index){
  struct ssx3_game_effect_node *node=owner->merging;
  /* Already detached by merge. Its retained old links must not unlink a
   * second time after a failed derived call or a reentrant insertion. */
  node->previous=node->next=NULL;owner->merging=NULL;owner->retiring=node;
  error=retire_owned(owner);if(error)return error;
 }
 if(owner->merging_bucket==index){owner->merge_next=NULL;owner->merging_against=NULL;owner->merge_active=0;owner->merge_phase=0;}
 struct ssx3_game_effect_node *node=b->active.previous;
 while(node!=&b->active){
  struct ssx3_game_effect_node *previous=node->previous;
  owner->retiring=node;error=retire_owned(owner);
  if(owner->retiring)return error?error:EBUSY;
  if(error&&!first_error)first_error=error;
  node=previous;
 }
 return first_error;
}
int ssx3_game_effect_buckets_retire_nodes(struct ssx3_game_effect_buckets *owner)
{
 if(!owner)return EINVAL;if(!owner->opened)return 0;if(owner->traversals)return EBUSY;
 if(owner->merge_active||owner->merging)return EBUSY;
 for(int32_t i=0;i<owner->count;i++){
  if(i==1&&owner->actor_owner[1]){int handoff=ssx3_grid_actor_process_flush_handoff(owner->actor_owner[1],1,owner);if(handoff)return handoff;struct ssx3_sound_cancel_outcome child={0};int e=ssx3_grid_actor_process_retire_owned_continue(owner->actor_owner[1],&child);
   if(child.operation_error&&!owner->retire_operation_error)owner->retire_operation_error=child.operation_error;
   if(child.cleanup_error&&!owner->retire_cleanup_error)owner->retire_cleanup_error=child.cleanup_error;
   if(!child.completed)return e?e:EBUSY;if(!owner->first_error)owner->first_error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;}
  int e=ssx3_game_effect_bucket_clear(owner,i);
  if(e&&(owner->buckets[i].active.next!=&owner->buckets[i].active||owner->merging||owner->retiring))return e;
 }
 for(int32_t i=0;i<owner->count;i++){
  struct ssx3_game_effect_bucket *b=&owner->buckets[i];
  if(b->active.next!=&b->active||b->pending.next!=&b->pending)return EBUSY;
 }
 return owner->first_error;
}
int ssx3_game_effect_buckets_close(struct ssx3_game_effect_buckets *owner)
{
 if(!owner)return EINVAL;if(!owner->opened)return 0;if(owner->traversals)return EBUSY;
 /* A suspended merge retains detached nodes and callback continuation state.
  * Ordinary close must not consume any bucket before that caller joins.
  * abort deliberately has different semantics. A suspended destructor from
  * an earlier close is still resumed by bucket_clear below. */
 if(owner->merge_active||owner->merging)return EBUSY;
 for(unsigned i=0;i<9;i++)if(owner->actor_owner[i])return EBUSY;
 for(int32_t i=0;i<owner->count;i++){
  int error=ssx3_game_effect_bucket_clear(owner,i);
  if(error&&(owner->buckets[i].active.next!=&owner->buckets[i].active||owner->merging||owner->retiring))return error;
 }
 for(int32_t i=0;i<owner->count;i++){
  struct ssx3_game_effect_bucket *b=&owner->buckets[i];
  if(b->active.next!=&b->active||b->pending.next!=&b->pending)return EBUSY;
 }
 int error=owner->first_error;free(owner->buckets);memset(owner,0,sizeof *owner);return error;
}
int ssx3_game_effect_buckets_abort(struct ssx3_game_effect_buckets *owner)
{
 if(!owner)return EINVAL;if(!owner->opened)return 0;if(owner->traversals)return EBUSY;
 for(unsigned i=0;i<9;i++)if(owner->actor_owner[i])return EBUSY;
 int error=retire_owned(owner);if(error&&owner->retiring)return error;
 if(owner->merging){
  struct ssx3_game_effect_node *node=owner->merging;
  node->previous=node->next=NULL;owner->retiring=node;owner->merging=NULL;
  error=retire_owned(owner);if(error&&owner->retiring)return error;
 }
 owner->merge_next=NULL;owner->merging_against=NULL;owner->merge_active=0;owner->merge_phase=0;
 for(int32_t i=0;i<owner->count;i++){
  struct ssx3_game_effect_bucket *b=&owner->buckets[i];
  error=ssx3_game_effect_bucket_clear(owner,i);
  if(error&&b->active.next!=&b->active)return error;
  struct ssx3_game_effect_node *node=b->pending.previous;
  while(node!=&b->pending){
   struct ssx3_game_effect_node *previous=node->previous;
   owner->retiring=node;error=retire_owned(owner);
   if(owner->retiring)return error?error:EBUSY;
   node=previous;
  }
 }
 return ssx3_game_effect_buckets_close(owner);
}
