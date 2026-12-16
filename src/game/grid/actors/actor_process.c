#include "grid/actors/actor_draw.h"
#include "grid/actors/draw_history.h"
#include "grid/motion/path.h"
#include "physics/rails/owner.h"
#include "services/process/game_process_context.h"
#include "physics/rails/update.h"
#include "grid/actors/actor_process.h"
#include "grid/actors/actor_timing.h"
#include "replay/replay_timing.h"
#include "gameplay/session/owner.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "player/physics/step_time.h"
#include "services/process/actor.h"
#include "services/numeric/renderer_numeric.h"
#include "grid/objects/basic_owner.h"
#include "grid/objects/basic_variant.h"
#include "grid/objects/class15_owner.h"
#include "grid/objects/class14_owner.h"
#include "grid/objects/class0_owner.h"
#include "grid/actors/disabled_actor.h"
#include "grid/objects/class5_owner.h"
#include "grid/objects/class9_owner.h"
#include "grid/actors/actor_binding.h"
#include "grid/objects/object.h"
#include "grid/world/world.h"
#include "scene/lighting/region.h"
#include "grid/class4/owner.h"
#include "grid/class4/attachments.h"
#include "grid/class4/controller.h"
#include "grid/motion/roller_controller.h"
#include "grid/class4/activation.h"
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "grid/actors/actor_counters.h"
#include "rendering/effects/game_effect_buckets.h"
struct ssx3_grid_actor_cursor {
 struct ssx3_grid_actor_cursor *previous;
 struct ssx3_grid_actor *current,*next;
};
static int actor_traverse(struct ssx3_grid_actor_process *,unsigned,const struct ssx3_game_effect_frame_context *,struct ssx3_renderer *,struct ssx3_patch_source_world *,unsigned);
int ssx3_grid_actor_process_initialize(struct ssx3_grid_actor_process *p,struct ssx3_grid_actor_change_queue *changes)
{
 if(!p||!changes||p->changes)return EINVAL;
 p->timing_writer=NULL;p->danger_frame_borrowers=0;p->changes=changes;p->buckets[1].deferred=1;return 0;
}
/* Buckets 1 and 8 share the game process registry. Bucket 1 uses the
 * Source ordered merge; class 6 enters bucket 8 immediately. */
int ssx3_grid_actor_process_bind_counters(struct ssx3_grid_actor_process *p,struct ssx3_grid_actor_counters *c)
{
 if(!p||!p->changes||!c||p->source_counters)return EINVAL;
 if(p->registry&&p->registry->traversals)return EBUSY;
 for(unsigned i=0;i<9;i++)if(p->buckets[i].active.first||p->buckets[i].pending.first||p->buckets[i].retiring||p->buckets[i].merge_active||p->buckets[i].cursors)return EBUSY;
 p->source_counters=c;return 0;
}
int ssx3_grid_actor_process_bind_registry(struct ssx3_grid_actor_process *p,struct ssx3_game_effect_buckets *r)
{
 if(!p||!p->changes||p->registry||!r||!r->opened||r->count<9)return EINVAL;
 if(r->merge_active||r->retiring||r->merging||r->traversals)return EBUSY;
 for(unsigned i=0;i<9;i++)if(p->buckets[i].active.first||p->buckets[i].pending.first||p->buckets[i].retiring||p->buckets[i].merge_active||p->buckets[i].merge_running||p->buckets[i].merge_owner||p->buckets[i].retirement_kind||p->buckets[i].cursors)return EBUSY;
 for(unsigned i=0;i<9;i++)if(r->buckets[i].active.next!=&r->buckets[i].active||r->buckets[i].pending.next!=&r->buckets[i].pending){
  if(i==1||i==8)return EBUSY;
 }
 if(r->actor_owner[1]||r->actor_owner[8])return EBUSY;
 /* Bucket 8 is immediate, never the deferred 1D4840 list. */
 if((r->buckets[8].flags&1u)||p->buckets[8].deferred)return ENOTSUP;
 int e=ssx3_game_effect_bucket_enable_ordering(r,1);if(e)return e;
 p->registry=r;r->actor_owner[1]=p;r->actor_owner[8]=p;return 0;
}
int ssx3_grid_actor_process_close(struct ssx3_grid_actor_process *p)
{
 if(p&&p->danger_frame_borrowers)return EBUSY;
 if(!p||!p->changes)return EINVAL;
 if(p->physics_running||p->physics_rate)return EBUSY;
 if(p->registry&&p->registry->traversals)return EBUSY;
 if(p->retirement_owned_active)return EBUSY;
 for(unsigned i=0;i<9;i++)if(p->buckets[i].active.first||p->buckets[i].pending.first||p->buckets[i].retiring||p->buckets[i].merge_active||p->buckets[i].merge_running||p->buckets[i].retirement_kind||p->buckets[i].cursors)return EBUSY;
 for(unsigned i=0;i<23;i++)if(p->class_count[i])return EBUSY;
 if(p->registry){p->registry->actor_owner[1]=NULL;p->registry->actor_owner[8]=NULL;p->registry=NULL;}
 p->source_counters=NULL;p->source_actor=NULL;p->source_world=NULL;p->source_rail=NULL;p->changes=NULL;return 0;
}
static struct ssx3_grid_actor_list *list(struct ssx3_grid_actor *a)
{
 struct ssx3_grid_actor_bucket *b=&a->process->buckets[a->bucket];
 return a->pending?&b->pending:&b->active;
}
static void unlink_actor(struct ssx3_grid_actor *a)
{
 for(struct ssx3_grid_actor_cursor *c=a->process->buckets[a->bucket].cursors;c;c=c->previous){
  if(c->next==a)c->next=a->next;if(c->current==a)c->current=NULL;
 }
 struct ssx3_grid_actor_list *l=list(a);
 if(a->previous)a->previous->next=a->next;else l->first=a->next;
 if(a->next)a->next->previous=a->previous;else l->last=a->previous;
 a->previous=a->next=NULL;
}
static void prepend(struct ssx3_grid_actor_list *l,struct ssx3_grid_actor *a)
{
 a->previous=NULL;a->next=l->first;if(l->first)l->first->previous=a;else l->last=a;l->first=a;
}
static int registry_draw(struct ssx3_game_effect_node *,const struct ssx3_game_effect_draw_context *);
static int retire_actor_result(struct ssx3_grid_actor *,int *);
static struct ssx3_game_effect_result registry_destroy(struct ssx3_game_effect_node *n)
{
 struct ssx3_grid_actor *a=(struct ssx3_grid_actor *)((char *)n - offsetof(struct ssx3_grid_actor,registry_node));
 int consumed=0,e=ssx3_grid_actor_retire_admit(a);if(!e)e=retire_actor_result(a,&consumed);
 return (struct ssx3_game_effect_result){.native_error=e,.consumed=(unsigned char)consumed};
}
static struct ssx3_game_effect_result registry_before(struct ssx3_game_effect_node *n,const struct ssx3_game_effect_node *a)
{(void)n;(void)a;return (struct ssx3_game_effect_result){.native_error=ENOTSUP};}
static struct ssx3_game_effect_result registry_replace(struct ssx3_game_effect_node *n,struct ssx3_game_effect_node *a)
{return registry_before(n,a);}
static int registry_update(struct ssx3_game_effect_node *,const struct ssx3_game_effect_frame_context *);
static int registry_spatial(struct ssx3_game_effect_node *);
static const struct ssx3_game_effect_ops registry_ops={registry_destroy,registry_before,registry_replace,registry_draw,registry_update,registry_spatial};
int ssx3_grid_actor_registry_admit(const struct ssx3_game_effect_node *n)
{return n&&n->ops==&registry_ops;}
int ssx3_grid_actor_registry_acquire(struct ssx3_game_effect_node *node,struct ssx3_scene_spatial_lifetime **out)
{
 if(!out)return EINVAL;*out=NULL;if(!ssx3_grid_actor_registry_admit(node))return 0;
 struct ssx3_grid_actor *a=(void *)((char *)node - offsetof(struct ssx3_grid_actor,registry_node));
 if(!a->lifetime)return ENODATA;if(!ssx3_scene_spatial_lifetime_retain(a->lifetime))return EOVERFLOW;
 *out=a->lifetime;return 0;
}
/* Actor-only ordered bucket: Source head is native anchor.previous. */
static void registry_place(struct ssx3_grid_actor *a)
{
 if(!a->process->registry)return;
 struct ssx3_game_effect_node *n=&a->registry_node;
 ssx3_game_effect_node_remove(n);
 struct ssx3_game_effect_node *at=a->previous?&a->previous->registry_node:&a->process->registry->buckets[a->bucket].active;
 n->previous=at->previous;n->next=at;at->previous->next=n;at->previous=n;
}
static int attach(struct ssx3_grid_actor_process *p,struct ssx3_grid_actor *a,unsigned bucket,unsigned cls,uint32_t id)
{
 if(!p||!p->changes||!a||a->process||bucket>=9||cls>=23)return EINVAL;
 if(p->physics_aborting||p->physics_running)return EBUSY;
 if((p->buckets[bucket].retirement_kind&&!p->buckets[bucket].retirement_running)||(p->retirement_owned_active&&!p->buckets[1].retirement_running&&!p->buckets[8].retirement_running))return EBUSY;
 if(p->registry){
  if(bucket!=1&&(bucket!=8||cls!=6))return ENOTSUP;
  a->registry_node.ops=&registry_ops;
  int e=ssx3_game_effect_bucket_insert(p->registry,(int32_t)bucket,&a->registry_node);if(e)return e;
 }
 a->process=p;a->bucket=(unsigned short)bucket;a->source_class=(unsigned short)cls;a->source_id=id;
 if(cls==0||cls==1||cls==2||cls==3||cls==4||cls==13||cls==14||cls==17)a->draw_blend=1.0f;
 a->pending=p->buckets[bucket].deferred!=0;++p->class_count[cls];if(p->source_counters)++p->source_counters->class_count[cls];
 prepend(a->pending?&p->buckets[bucket].pending:&p->buckets[bucket].active,a);return 0;
}
int ssx3_grid_actor_process_construct(struct ssx3_grid_actor_process *p,struct ssx3_grid_actor *a,unsigned bucket,unsigned cls)
{
 if(p&&(p->danger_frame_borrowers||p->physics_running||p->physics_aborting))return EBUSY;
 if(!p||!p->changes||!a||a->process||bucket>=9||cls>=23)return EINVAL;
 uint32_t *counter=p->source_counters?(cls==6?&p->source_counters->next_class6_id:&p->source_counters->next_id):
  (cls==6?&p->next_class6_id:&p->next_id);
 return attach(p,a,bucket,cls,(*counter)++);
}
int ssx3_grid_actor_process_restore(struct ssx3_grid_actor_process *p,struct ssx3_grid_actor *a,unsigned bucket,unsigned cls,uint32_t id)
{
 if(p&&p->danger_frame_borrowers)return EBUSY;return attach(p,a,bucket,cls,id);}
void ssx3_grid_actor_process_detach(struct ssx3_grid_actor *a)
{
 if(!a||!a->process)return;
 struct ssx3_grid_actor_process *p=a->process;struct ssx3_grid_actor_bucket *b=&p->buckets[a->bucket];
 if(b->merge_active&&b->merge_next==a)b->merge_next=a->next;unlink_actor(a);if(p->registry)ssx3_game_effect_node_remove(&a->registry_node);--p->class_count[a->source_class];if(p->source_counters)--p->source_counters->class_count[a->source_class];
 ssx3_grid_draw_release(&a->draw_history);
 a->process=NULL;a->pending=0;
}
int ssx3_grid_actor_process_defer(struct ssx3_grid_actor_process *p,unsigned bucket)
{if(!p||bucket>=9)return EINVAL;if(p->buckets[bucket].retirement_kind)return EBUSY;if(p->registry&&bucket==8)return ENOTSUP;p->buckets[bucket].deferred=1;return 0;}
int ssx3_grid_class4_update_spatial(struct ssx3_grid_class4_actor *);
int ssx3_grid_controller_spatial(struct ssx3_grid_actor *,struct ssx3_grid_class4_controller *,const float [16]);
static int actor_spatial(struct ssx3_grid_actor *a)
{
  if(!a->bound)return EINVAL;
  if(a->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS)return 0;
  if(a->rail&&(a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||a->kind==SSX3_GRID_ACTOR_SPRING_RAIL))return 0;
  if(a->kind==SSX3_GRID_ACTOR_CLASS15&&a->class15)return 0;
  if(a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled)return 0;
  if(a->kind==SSX3_GRID_ACTOR_CLASS5&&a->class5)return 0;
  if(a->kind==SSX3_GRID_ACTOR_CLASS9&&a->class9)return 0;
  if(a->kind==SSX3_GRID_ACTOR_CLASS0&&a->class0){struct ssx3_grid_class0_actor *v=a->class0;
   if(v->retiring)return EBUSY;if(v->init_failure)return v->init_failure;if(v->controller_error)return v->controller_error;if(v->update_failure)return v->update_failure;
   struct ssx3_grid_class4_controller *c=v->attachments?v->attachments->controller:NULL;
   if(c){const float *root;int e=ssx3_grid_class0_root(v,&root);if(!e){v->spatial_restored=0;e=ssx3_grid_controller_spatial(a,c,root);}
    if(e){v->update_failure=e;return e;}v->spatial_restored=0;}return 0;}
  if(a->kind==SSX3_GRID_ACTOR_CLASS14&&a->class14){int e=ssx3_grid_class14_spatial(a->class14);if(e)return e;return 0;}
  struct ssx3_grid_class4_actor *base=a->kind==SSX3_GRID_ACTOR_CLASS4?a->class4:
   a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic?&a->basic->base:NULL;
  if(!base)return ENOTSUP;if(base->update_failure)return base->update_failure;
  int e=ssx3_grid_class4_update_spatial(base);if(e){base->update_failure=e;return e;}
 return 0;
}
static int registry_spatial(struct ssx3_game_effect_node *node)
{
 struct ssx3_grid_actor *a=(struct ssx3_grid_actor *)((char *)node - offsetof(struct ssx3_grid_actor,registry_node));
 if(!a->process||a->process->physics_aborting||a->process->physics_running||a->process->danger_frame_borrowers||a->process->buckets[a->bucket].retirement_kind||a->process->retirement_owned_active)return EBUSY;
 return actor_spatial(a);
}
int ssx3_grid_actor_process_update_spatial(struct ssx3_grid_actor_process *p,unsigned bucket)
{
 if(p&&(p->danger_frame_borrowers||p->physics_aborting||p->physics_running))return EBUSY;
 if(!p||bucket>=9)return EINVAL;
 if(p->buckets[bucket].retiring||p->buckets[bucket].retirement_kind||p->retirement_owned_active)return EBUSY;
 return actor_traverse(p,bucket,NULL,NULL,NULL,1);
}

/* 1D4400 calls the current actor's +0C before asking for its successor.
 * Admitted common animated and class10/11/22 bodies use their real typed
 * owners; other draw classes retain their own guards. */
static int actor_draw(struct ssx3_grid_actor *a,struct ssx3_renderer *r,struct ssx3_patch_source_world *world,const struct ssx3_grid_draw_time *time)
{
 if(!a->bound)return EINVAL;int e;
  if(a->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS)e=0; /* 1D45F0 */
  else if(a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled&&a->source_class==11)e=ssx3_grid_debris_actor_draw(a->disabled,r,world);
  else if(a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled&&a->source_class==22)e=ssx3_grid_fade_actor_draw(a->disabled,r,world);
  else if(a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled&&a->source_class==10)e=a->disabled->surface_failure; /* 1D7E70 */
  else if(a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled&&(a->source_class==6||a->source_class==7||a->source_class==8||a->source_class==16||a->source_class==19))e=0; /* 1D45F0 */
  else if(a->rail&&(a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||a->kind==SSX3_GRID_ACTOR_SPRING_RAIL))e=ssx3_player_rail_draw(a->rail,r);
  else if(a->kind==SSX3_GRID_ACTOR_CLASS5&&a->class5)e=ssx3_grid_class5_draw(a->class5,r,world);
  else if(a->kind==SSX3_GRID_ACTOR_CLASS15&&a->class15)e=ssx3_grid_class15_draw(a->class15,r,world);
  else if(a->kind==SSX3_GRID_ACTOR_CLASS9&&a->class9)e=ssx3_grid_class9_draw(a->class9,r,world);
  else if(a->kind==SSX3_GRID_ACTOR_CLASS0||a->kind==SSX3_GRID_ACTOR_CLASS4||a->kind==SSX3_GRID_ACTOR_BASIC||a->kind==SSX3_GRID_ACTOR_CLASS14)e=ssx3_grid_actor_draw_timed(a,r,world,time);
  else return ENOTSUP;
 return e;
}
static int registry_draw(struct ssx3_game_effect_node *node,const struct ssx3_game_effect_draw_context *c)
{
 struct ssx3_grid_actor *a=(struct ssx3_grid_actor *)((char *)node - offsetof(struct ssx3_grid_actor,registry_node));
 if(!c||!c->renderer||!c->world)return EINVAL;
 if(a->process->buckets[a->bucket].retiring||a->process->buckets[a->bucket].merge_active||a->process->buckets[a->bucket].retirement_kind||a->process->retirement_owned_active)return EBUSY;
 int e=actor_draw(a,c->renderer,c->world,c->grid_time);if(e)fprintf(stderr,"ACTOR_DRAW_FAILURE bucket=%u class=%u kind=%d id=%u error=%d object=%p bound=%u\n",a->bucket,a->source_class,(int)a->kind,a->source_id,e,(void *)a->object,a->bound);return e;
}
int ssx3_grid_actor_process_draw(struct ssx3_grid_actor_process *p,unsigned bucket,struct ssx3_renderer *r,struct ssx3_patch_source_world *world)
{
 if(!p||bucket>=9||!r||!world)return EINVAL;if(p->buckets[bucket].retiring||p->buckets[bucket].retirement_kind||p->retirement_owned_active)return EBUSY;
 return actor_traverse(p,bucket,NULL,r,world,2);
}
static int retire_actor(struct ssx3_grid_actor *);
static int finish_displaced(struct ssx3_grid_actor_bucket *b)
{
 if(!b->retiring)return 0;
 struct ssx3_grid_actor *old=b->retiring;
 struct ssx3_scene_spatial_lifetime *life=old->lifetime;
 int consumed=0,e=retire_actor_result(old,&consumed);
 if(old->retire_operation_error&&!b->merge_operation_error)b->merge_operation_error=old->retire_operation_error;
 if(old->retire_cleanup_error&&!b->merge_cleanup_error)b->merge_cleanup_error=old->retire_cleanup_error;
 if(!consumed)return e?e:EBUSY;
 b->retiring=NULL;ssx3_scene_spatial_lifetime_release(life);return e;
}
/* 1D4840. Other actor classes require their own real owners before admission;
 * the rail classes below have actual destruction and scene backing. */
static int actor_process_flush(struct ssx3_grid_actor_process *p,unsigned bucket)
{
 if(p&&p->danger_frame_borrowers)return EBUSY;
 if(!p||bucket>=9)return EINVAL;
 struct ssx3_grid_actor_bucket *b=&p->buckets[bucket];
 if(b->retirement_kind||(p->retirement_owned_active&&!p->retirement_owned_running)||b->merge_running)return EBUSY;
 b->merge_running=1;int error=finish_displaced(b);b->merge_running=0;if(error)return error;
 if(!b->merge_active){b->merge_active=1;b->merge_next=b->pending.first;}
 for(struct ssx3_grid_actor *a=b->merge_next;a;){
  /* 1D485A snapshots the next pending node before callbacks. */
  struct ssx3_grid_actor *next_pending=a->next,*old=b->active.last;
  b->merge_next=a;
  while(old&&old->source_id<a->source_id)old=old->previous;
  if(old&&a->source_id==old->source_id){
   if(!old->lifetime)return EINVAL;
   struct ssx3_scene_spatial_lifetime *life=old->lifetime;
   if(!ssx3_scene_spatial_lifetime_retain(life))return EBUSY;
   struct ssx3_grid_actor *prev=old->previous,*next=old->next;
   unlink_actor(a);unlink_actor(old);if(p->registry)ssx3_game_effect_node_remove(&old->registry_node);a->pending=0;a->previous=prev;a->next=next;
   if(prev)prev->next=a;else b->active.first=a;
   if(next)next->previous=a;else b->active.last=a;
   registry_place(a);--p->class_count[old->source_class];if(p->source_counters)--p->source_counters->class_count[old->source_class];old->process=NULL;
   /* Retirement may already have detached some of the old actor's real
    * children when a native borrower delays it. Never put that partial
    * owner back in the live list; retain and finish it on the next flush. */
   b->retiring=old;b->merge_next=next_pending;b->merge_running=1;
   error=finish_displaced(b);b->merge_running=0;if(error)return error;
  }else{
   unlink_actor(a);a->pending=0;
   if(old){a->previous=old;a->next=old->next;if(old->next)old->next->previous=a;else b->active.last=a;old->next=a;}
   else prepend(&b->active,a);
   registry_place(a);
  }
  b->merge_next=next_pending;a=next_pending;
 }
 b->merge_active=0;b->merge_next=NULL;return 0;
}

int ssx3_grid_actor_process_flush_continue(struct ssx3_grid_actor_process *p,unsigned bucket,const void *owner,int *pending)
{
 if(!pending)return EINVAL;*pending=0;if(!p||bucket>=9||!owner)return EINVAL;
 if(p->physics_running||(p->physics_aborting&&!p->physics_abort_running))return EBUSY;
 struct ssx3_grid_actor_bucket *b=&p->buckets[bucket];if(b->merge_owner&&b->merge_owner!=owner)return EBUSY;
 if(!b->merge_owner&&(b->merge_active||b->retiring))return EBUSY;b->merge_owner=owner;if(b->retiring)b->retiring->retire_pending=0;
 int e=actor_process_flush(p,bucket);if(e&&b->retiring&&b->retiring->retire_pending)*pending=1;
 if(!b->merge_active&&!b->retiring)b->merge_owner=NULL;return e;
}
int ssx3_grid_actor_process_flush_outcome(struct ssx3_grid_actor_process *p,unsigned bucket,const void *owner,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!p||bucket>=9||!owner)return EINVAL;
 struct ssx3_grid_actor_bucket *b=&p->buckets[bucket];
 if(!b->merge_owner&&(b->merge_active||b->retiring||b->merge_operation_error||b->merge_cleanup_error))return EBUSY;
 int pending=0,e=ssx3_grid_actor_process_flush_continue(p,bucket,owner,&pending);
 if(b->merge_owner&&b->merge_owner!=owner)return e?e:EBUSY;
 out->operation_error=b->merge_operation_error;out->cleanup_error=b->merge_cleanup_error;
 out->pending=pending&&!out->operation_error&&!out->cleanup_error;
 out->completed=!e&&!b->merge_active&&!b->retiring&&!b->merge_owner;
 if(out->completed)b->merge_operation_error=b->merge_cleanup_error=0;
 return e;
}
int ssx3_grid_actor_process_flush_handoff(struct ssx3_grid_actor_process *p,unsigned bucket,const void *owner)
{
 if(!p||bucket>=9||!owner)return EINVAL;struct ssx3_grid_actor_bucket *b=&p->buckets[bucket];
 if(b->merge_running)return EBUSY;if(!b->merge_owner||b->merge_owner==p)return 0;if(b->merge_owner!=owner)return EBUSY;b->merge_owner=p;return 0;
}
int ssx3_grid_actor_process_flush(struct ssx3_grid_actor_process *p,unsigned bucket)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_grid_actor_process_flush_outcome(p,bucket,p,&out);return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):e?e:EBUSY;}

static int actor_update(struct ssx3_grid_actor *a,const struct ssx3_game_effect_frame_context *c)
{
 struct ssx3_grid_world *world=c->world;struct ssx3_scene_spatial_owner *scene=c->scene;
 const struct ssx3_player_rail_process *coeff=c->rail;const struct ssx3_render_world *render=c->render;int e;
  if(!a->bound)return EINVAL;
  if(a->process&&(a->process->physics_aborting||a->process->physics_running))return EBUSY;
  if(a->process&&a->process->physics_rate){
   if(a->process->physics_error)return a->process->physics_error;
   if(a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic)return ssx3_grid_basic_frame_effects(a->basic);
   if(a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4)return ssx3_grid_class4_frame_effects(a->class4);
   if(a->kind==SSX3_GRID_ACTOR_CLASS14&&a->class14)return ssx3_grid_class14_frame_effects(a->class14);
   if(a->kind==SSX3_GRID_ACTOR_CLASS5||a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||a->kind==SSX3_GRID_ACTOR_SPRING_RAIL)return 0;
  }
  if(a->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS)e=0;
  else if(a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4)e=ssx3_grid_class4_frame(a->class4);
  else if(a->kind==SSX3_GRID_ACTOR_CLASS15&&a->class15)e=ssx3_grid_class15_frame(a->class15);
  else if(a->kind==SSX3_GRID_ACTOR_CLASS14&&a->class14)e=ssx3_grid_class14_frame(a->class14);
  else if(a->kind==SSX3_GRID_ACTOR_CLASS0&&a->class0)e=ssx3_grid_class0_frame(a->class0);
  else if(a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled)e=a->source_class==7?ssx3_grid_counter_actor_frame(a->disabled):a->source_class==8?ssx3_grid_boost_actor_frame(a->disabled):a->source_class==22?ssx3_grid_fade_actor_frame(a->disabled):a->source_class==11?ssx3_grid_debris_actor_frame(a->disabled):a->source_class==10?a->disabled->surface_failure:0;
  else if(a->kind==SSX3_GRID_ACTOR_CLASS5&&a->class5)e=ssx3_grid_class5_frame(a->class5);
  else if(a->kind==SSX3_GRID_ACTOR_CLASS9&&a->class9){
   if(a->class9->retiring){struct ssx3_grid_class9_actor *owner=a->class9;e=ssx3_grid_class9_close(&owner);}
   else {int finished=0;e=ssx3_grid_class9_frame(a->class9,&finished);if(!e&&finished)e=ssx3_grid_class9_finish(a->class9);}}
  else if(a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic)e=ssx3_grid_basic_frame(a->basic);
  else if(a->rail&&(a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||a->kind==SSX3_GRID_ACTOR_SPRING_RAIL)){
   float step;e=ssx3_native_game_process_step(ssx3_native_game_process_current(),&step);
   if(!e)e=a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL?
    ssx3_player_float_rail_update(a->rail,world,scene,coeff,render,step):
    ssx3_player_spring_rail_update(a->rail,scene,coeff,render,step);
  }
  else return ENOTSUP;
 return e;
}
static int actor_traverse(struct ssx3_grid_actor_process *p,unsigned bucket,
 const struct ssx3_game_effect_frame_context *frame,struct ssx3_renderer *renderer,
 struct ssx3_patch_source_world *world,unsigned operation)
{
 struct ssx3_grid_actor_bucket *b=&p->buckets[bucket];
 struct ssx3_grid_actor_cursor cursor={.previous=b->cursors};b->cursors=&cursor;int e=0;
 for(struct ssx3_grid_actor *a=b->active.first;a;){
  cursor.current=a;cursor.next=a->next;struct ssx3_scene_spatial_lifetime *life=a->lifetime;
  if(!life)e=ENODATA;
  else if(!ssx3_scene_spatial_lifetime_retain(life)){e=EOVERFLOW;life=NULL;}
  else {
   e=operation==0?actor_update(a,frame):operation==1?actor_spatial(a):actor_draw(a,renderer,world,NULL);
   if(!e&&operation&&cursor.current==a)cursor.next=a->next;
  }
  cursor.current=NULL;if(life)ssx3_scene_spatial_lifetime_release(life);
  if(e)break;a=cursor.next;
 }
 b->cursors=cursor.previous;return e;
}
static int registry_update(struct ssx3_game_effect_node *node,const struct ssx3_game_effect_frame_context *c)
{
 struct ssx3_grid_actor *a=(struct ssx3_grid_actor *)((char *)node - offsetof(struct ssx3_grid_actor,registry_node));
 if(!a->process||a->process->danger_frame_borrowers||a->process->buckets[a->bucket].retirement_kind||a->process->retirement_owned_active)return EBUSY;
 if(!c||!c->world||!c->scene||!c->render)return EINVAL;
 return actor_update(a,c);
}
int ssx3_grid_actor_process_update(struct ssx3_grid_actor_process *p,unsigned bucket,
 struct ssx3_grid_world *world,struct ssx3_scene_spatial_owner *scene,
 const struct ssx3_player_rail_process *coeff,const struct ssx3_render_world *render,float delta)
{
 if(p&&p->danger_frame_borrowers)return EBUSY;
 if(!p||bucket>=9||!world||!scene||!render)return EINVAL;
 if(p->buckets[bucket].retiring||p->buckets[bucket].retirement_kind||p->retirement_owned_active)return EBUSY;
 if(p->physics_rate){int e=ssx3_grid_actor_physics_legacy_admit(p,p->physics_owner);if(e)return e;}
 struct ssx3_game_effect_frame_context c={.world=world,.scene=scene,.rail=coeff,.render=render,.delta=delta};
 int e=actor_traverse(p,bucket,&c,NULL,NULL,0);if(e&&p->physics_rate&&!p->physics_error)p->physics_error=e;return e;
}

static int retire_actor_result(struct ssx3_grid_actor *a,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;
 if(!a)return EINVAL;a->retire_pending=0;
 if(a->process&&a->process->danger_frame_borrowers)return EBUSY;
 if(a->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS&&a->hidden_paths){struct ssx3_grid_hidden_paths **slot=a->hidden_paths->owner;int e=ssx3_grid_hidden_paths_close(a->hidden_paths);*consumed=slot&&!*slot;return e;}
 if(a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4){struct ssx3_grid_class4_actor *owner=a->class4;int e=ssx3_grid_class4_close(&owner);*consumed=owner==NULL;return e;}
 if(a->kind==SSX3_GRID_ACTOR_CLASS15&&a->class15){struct ssx3_grid_class15_actor *owner=a->class15;int e=ssx3_grid_class15_close(&owner);*consumed=owner==NULL;return e;}
 if(a->kind==SSX3_GRID_ACTOR_CLASS14&&a->class14){struct ssx3_grid_class14_actor *owner=a->class14;int e=ssx3_grid_class14_close(&owner);*consumed=owner==NULL;return e;}
 if(a->kind==SSX3_GRID_ACTOR_CLASS0&&a->class0){struct ssx3_grid_class0_actor *owner=a->class0;int e=ssx3_grid_class0_close(&owner);*consumed=owner==NULL;return e;}
 if(a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled){struct ssx3_grid_disabled_actor *owner=a->disabled;int e=ssx3_grid_disabled_actor_close(&owner);*consumed=owner==NULL;return e;}
 if(a->kind==SSX3_GRID_ACTOR_CLASS5&&a->class5){struct ssx3_grid_class5_actor *owner=a->class5;int e=ssx3_grid_class5_close(&owner);*consumed=owner==NULL;return e;}
 if(a->kind==SSX3_GRID_ACTOR_CLASS9&&a->class9){struct ssx3_grid_class9_actor *owner=a->class9;int e=ssx3_grid_class9_close(&owner);*consumed=owner==NULL;return e;}
 if(a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic){struct ssx3_grid_class4_actor *owner=&a->basic->base;int e=ssx3_grid_class4_close(&owner);*consumed=owner==NULL;return e;}
 if(a->rail&&(a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||a->kind==SSX3_GRID_ACTOR_SPRING_RAIL)){struct ssx3_player_rail *owner=a->rail;int e=ssx3_player_rail_close(&owner,owner->scene);*consumed=owner==NULL;return e;}
 return ENOTSUP;
}
static int retire_actor(struct ssx3_grid_actor *a)
{int consumed=0;return retire_actor_result(a,&consumed);}
int ssx3_grid_actor_retire_admit(const struct ssx3_grid_actor *a)
{
 if(!a||!a->process)return 0;
 if(a->process->physics_running||(a->process->physics_aborting&&!a->process->physics_abort_running))return EBUSY;
 if(a->process->danger_frame_borrowers)return EBUSY;
 const struct ssx3_grid_actor_bucket *b=&a->process->buckets[a->bucket];
 return b->merge_active&&b->merge_next==a&&!b->retirement_running?EBUSY:0;
}
int ssx3_grid_actor_retire_continue(struct ssx3_grid_actor *a,int *done)
{if(!done)return EINVAL;*done=0;int e=ssx3_grid_actor_retire_admit(a);if(e)return e;if(a)a->retire_pending=0;return retire_actor_result(a,done);}
int ssx3_grid_actor_retire(struct ssx3_grid_actor *a)
{int done=0;return ssx3_grid_actor_retire_continue(a,&done);}
struct retirement_member {struct ssx3_grid_actor *actor;struct ssx3_scene_spatial_lifetime *lifetime;};
static int retirement_matches(const struct ssx3_grid_actor *a,unsigned kind,unsigned category,int *matches)
{
 *matches=kind==1;if(kind==1)return 0;
 if(a->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS){*matches=0;return 0;}
 if(!a->object)return EINVAL;*matches=(a->object->draw.lighting_subject.handle&255u)==category;return 0;
}
static int retirement_members(struct ssx3_grid_actor_bucket *b,struct retirement_member **out,size_t *count)
{
 size_t n=b->retiring?1u:0u;
 struct ssx3_grid_actor_list *lists[2]={&b->active,&b->pending};
 for(unsigned i=0;i<2;i++)for(struct ssx3_grid_actor *a=lists[i]->first;a;a=a->next){if(n==SIZE_MAX)return EOVERFLOW;++n;}
 if(n>SIZE_MAX/sizeof **out)return EOVERFLOW;
 struct retirement_member *members=n?malloc(n*sizeof *members):NULL;if(n&&!members)return ENOMEM;
 size_t at=0;int error=0;
 for(unsigned i=0;i<3&&!error;i++)for(struct ssx3_grid_actor *a=i<2?lists[i]->first:b->retiring;a;a=i<2?a->next:NULL){
  if(!a->lifetime||!a->lifetime->references){error=ENODATA;break;}
  if(!ssx3_scene_spatial_lifetime_retain(a->lifetime)){error=EOVERFLOW;break;}
  members[at++]=(struct retirement_member){a,a->lifetime};
 }
 if(error){while(at)ssx3_scene_spatial_lifetime_release(members[--at].lifetime);free(members);return error;}
 *out=members;*count=at;return 0;
}
static int retirement_sweep(struct ssx3_grid_actor_process *p,unsigned bucket,unsigned kind,unsigned category,const void *caller,int *changed,int *admitted)
{
 if(admitted)*admitted=0;if(p&&(p->danger_frame_borrowers||p->physics_running))return EBUSY;if(!p||bucket>=9||!p->changes||!caller)return EINVAL;
 struct ssx3_grid_actor_bucket *b=&p->buckets[bucket];
 if(b->merge_owner&&b->merge_owner!=p)return EBUSY;
 if(b->cursors||(p->registry&&p->registry->traversals))return EBUSY;
 if((p->retirement_owned_active&&!p->retirement_owned_running)||b->merge_running||b->retirement_running)return EBUSY;
 if(b->retirement_kind&&(b->retirement_owner!=caller||b->retirement_kind!=kind||b->retirement_category!=category))return EBUSY;
 if(!b->retirement_kind&&kind==1&&bucket==1&&(b->pending.first||b->retiring||b->merge_active)){
  struct ssx3_sound_cancel_outcome child={0};int e=ssx3_grid_actor_process_flush_outcome(p,bucket,p,&child);
  if(child.operation_error&&!b->retirement_operation_error)b->retirement_operation_error=child.operation_error;
  if(child.cleanup_error&&!b->retirement_cleanup_error)b->retirement_cleanup_error=child.cleanup_error;
  if(!child.completed&&!b->merge_owner)return e?e:EBUSY;
  if(e&&e!=EBUSY&&e!=EAGAIN&&!b->retirement_error)b->retirement_error=e;
 }
 b->retirement_kind=kind;b->retirement_owner=caller;b->retirement_category=category;b->retirement_waiting=0;if(admitted)*admitted=1;
 for(;;){
  struct retirement_member *members=NULL;size_t count=0;int e=retirement_members(b,&members,&count);if(e){if(e!=EBUSY&&e!=EAGAIN&&!b->retirement_error)b->retirement_error=e;return e;}
  size_t consumed_count=0,matching=0;int waiting=0,healthy=1;b->retirement_running=1;
  for(size_t i=0;i<count;i++){
   struct ssx3_grid_actor *a=members[i].actor;int displaced=b->retiring==a;
   if(!displaced&&(a->process!=p||a->bucket!=bucket))continue;
   int matches=0;e=retirement_matches(a,kind,category,&matches);
   if(e){healthy=0;if(!waiting)waiting=e;if(!b->retirement_error)b->retirement_error=e;continue;}
   if(!matches)continue;++matching;int consumed=0;
   if(displaced){e=finish_displaced(b);consumed=b->retiring!=a;}
   else e=retire_actor_result(a,&consumed);
   if(a->retire_operation_error&&!b->retirement_operation_error)b->retirement_operation_error=a->retire_operation_error;
   if(a->retire_cleanup_error&&!b->retirement_cleanup_error)b->retirement_cleanup_error=a->retire_cleanup_error;
   if(consumed)++consumed_count;else {if(!a->retire_pending)healthy=0;if(!waiting||((waiting==EBUSY||waiting==EAGAIN)&&e!=EBUSY&&e!=EAGAIN))waiting=e?e:EBUSY;}
   if(e&&(consumed||(e!=EBUSY&&e!=EAGAIN))&&!b->retirement_error)b->retirement_error=e;
  }
  b->retirement_running=0;
  for(size_t i=0;i<count;i++)ssx3_scene_spatial_lifetime_release(members[i].lifetime);free(members);
  if(consumed_count){if(changed)*changed=1;continue;}
  if(matching||waiting){int error=waiting?waiting:EBUSY;b->retirement_waiting=healthy&&!b->retirement_error&&!b->retirement_operation_error&&!b->retirement_cleanup_error&&(error==EBUSY||error==EAGAIN);return error;}
  if(kind==1){if(b->active.first||b->pending.first||b->retiring)return EBUSY;
   if(b->merge_operation_error&&!b->retirement_operation_error)b->retirement_operation_error=b->merge_operation_error;
   if(b->merge_cleanup_error&&!b->retirement_cleanup_error)b->retirement_cleanup_error=b->merge_cleanup_error;
   b->merge_operation_error=b->merge_cleanup_error=0;b->merge_active=0;b->merge_next=NULL;b->merge_owner=NULL;}
  int first=b->retirement_error;b->retirement_error=0;b->retirement_kind=b->retirement_category=0;b->retirement_owner=NULL;return first;
 }
}
static int retire_bucket_continue(struct ssx3_grid_actor_process *p,unsigned bucket,unsigned kind,unsigned category,const void *caller,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!p||bucket>=9||(kind==2&&category>255))return EINVAL;
 if(p->physics_aborting&&!p->physics_abort_running)return EBUSY;
 int admitted=0,e=retirement_sweep(p,bucket,kind,category,caller,NULL,&admitted);struct ssx3_grid_actor_bucket *b=&p->buckets[bucket];
 if(admitted){out->operation_error=b->retirement_operation_error;out->cleanup_error=b->retirement_cleanup_error;}
 out->completed=admitted&&!b->retirement_kind;out->pending=admitted&&b->retirement_waiting&&!out->operation_error&&!out->cleanup_error;
 if(out->completed){if(e&&!out->operation_error&&!out->cleanup_error)out->cleanup_error=e;b->retirement_operation_error=b->retirement_cleanup_error=0;}
 return e;
}
int ssx3_grid_actor_process_retire_category_continue(struct ssx3_grid_actor_process *p,unsigned bucket,unsigned category,struct ssx3_sound_cancel_outcome *out)
{return retire_bucket_continue(p,bucket,2,category,p,out);}
int ssx3_grid_actor_process_retire_all_continue(struct ssx3_grid_actor_process *p,unsigned bucket,struct ssx3_sound_cancel_outcome *out)
{return retire_bucket_continue(p,bucket,1,0,p,out);}
int ssx3_grid_actor_process_retire_all_owned_continue(struct ssx3_grid_actor_process *p,unsigned bucket,const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!retained||!out)return EINVAL;*retained=0;*out=(struct ssx3_sound_cancel_outcome){0};if(!p||bucket>=9||!caller)return EINVAL;
 int e=retire_bucket_continue(p,bucket,1,0,caller,out);*retained=p->buckets[bucket].retirement_kind&&p->buckets[bucket].retirement_owner==caller;return e;
}
int ssx3_grid_actor_process_retire_category(struct ssx3_grid_actor_process *p,unsigned bucket,unsigned category)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_grid_actor_process_retire_category_continue(p,bucket,category,&out);return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):e;}
int ssx3_grid_actor_process_retire_all(struct ssx3_grid_actor_process *p,unsigned bucket)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_grid_actor_process_retire_all_continue(p,bucket,&out);return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):e;}
int ssx3_grid_actor_process_retirement_pending(const struct ssx3_grid_actor_process *p,unsigned bucket,int error)
{return p&&bucket<9&&p->buckets[bucket].retirement_kind==1&&p->buckets[bucket].retirement_waiting&&(error==EBUSY||error==EAGAIN);}
int ssx3_grid_actor_process_retired(const struct ssx3_grid_actor_process *p,unsigned bucket)
{
 if(!p||bucket>=9)return 0;const struct ssx3_grid_actor_bucket *b=&p->buckets[bucket];
 return !b->active.first&&!b->pending.first&&!b->retiring&&!b->merge_active&&!b->merge_running&&!b->merge_owner&&!b->retirement_kind&&!b->cursors&&(!p->registry||!p->registry->traversals);
}
int ssx3_grid_actor_process_owned_retired(const struct ssx3_grid_actor_process *p)
{return p&&!p->retirement_owned_active&&ssx3_grid_actor_process_retired(p,1)&&ssx3_grid_actor_process_retired(p,8);}
static int retire_owned_continue(struct ssx3_grid_actor_process *p,int *completed,struct ssx3_sound_cancel_outcome *out)
{
 *completed=0;if(!p||!p->changes)return EINVAL;if(p->physics_aborting||p->danger_frame_borrowers)return EBUSY;
 if((p->buckets[1].merge_owner&&p->buckets[1].merge_owner!=p)||(p->buckets[8].merge_owner&&p->buckets[8].merge_owner!=p))return EBUSY;
 if(p->buckets[1].cursors||p->buckets[8].cursors||(p->registry&&p->registry->traversals))return EBUSY;
 if(p->buckets[1].retirement_running||p->buckets[8].retirement_running)return EBUSY;
 if((p->buckets[1].retirement_kind&&(p->buckets[1].retirement_kind!=1||p->buckets[1].retirement_owner!=p))||(p->buckets[8].retirement_kind&&(p->buckets[8].retirement_kind!=1||p->buckets[8].retirement_owner!=p)))return EBUSY;
 p->retirement_owned_active=1;p->retirement_owned_waiting=0;p->retirement_owned_running=1;
 for(;;){int changed=0,waiting=0,healthy=1;const unsigned buckets[2]={1,8};
  for(unsigned i=0;i<2;i++){unsigned index=buckets[i];int e=retirement_sweep(p,index,1,0,p,&changed,NULL);
   int complete=ssx3_grid_actor_process_retired(p,index),first=p->buckets[index].retirement_error;
   if(p->buckets[index].retirement_operation_error&&!p->retirement_owned_operation_error)p->retirement_owned_operation_error=p->buckets[index].retirement_operation_error;
   if(p->buckets[index].retirement_cleanup_error&&!p->retirement_owned_cleanup_error)p->retirement_owned_cleanup_error=p->buckets[index].retirement_cleanup_error;
   if(!first&&e&&(complete||(e!=EBUSY&&e!=EAGAIN)))first=e;if(first&&!p->retirement_owned_error)p->retirement_owned_error=first;
   if(!complete){if(!ssx3_grid_actor_process_retirement_pending(p,index,e))healthy=0;
    if(!waiting||((waiting==EBUSY||waiting==EAGAIN)&&e!=EBUSY&&e!=EAGAIN))waiting=e?e:EBUSY;}
  }
  if(ssx3_grid_actor_process_retired(p,1)&&ssx3_grid_actor_process_retired(p,8)){
   int first=p->retirement_owned_error;if(out){out->operation_error=p->retirement_owned_operation_error;out->cleanup_error=p->retirement_owned_cleanup_error;if(!out->operation_error&&!out->cleanup_error)out->cleanup_error=first;}
   p->retirement_owned_active=p->retirement_owned_waiting=p->retirement_owned_running=0;p->retirement_owned_error=p->retirement_owned_operation_error=p->retirement_owned_cleanup_error=0;
   p->buckets[1].retirement_operation_error=p->buckets[1].retirement_cleanup_error=p->buckets[8].retirement_operation_error=p->buckets[8].retirement_cleanup_error=0;*completed=1;return first;}
  if(changed)continue;p->retirement_owned_running=0;if(out){out->operation_error=p->retirement_owned_operation_error;out->cleanup_error=p->retirement_owned_cleanup_error;}p->retirement_owned_waiting=healthy&&!p->retirement_owned_error&&!p->retirement_owned_operation_error&&!p->retirement_owned_cleanup_error&&(waiting==EBUSY||waiting==EAGAIN);if(out)out->pending=p->retirement_owned_waiting;return p->retirement_owned_error?p->retirement_owned_error:waiting?waiting:EBUSY;
 }
}
int ssx3_grid_actor_process_retire_owned(struct ssx3_grid_actor_process *p)
{int completed=0;struct ssx3_sound_cancel_outcome out={0};int e=retire_owned_continue(p,&completed,&out);return completed?(out.operation_error?out.operation_error:out.cleanup_error):e;}
int ssx3_grid_actor_process_retirement_owned_pending(const struct ssx3_grid_actor_process *p,int error)
{return p&&p->retirement_owned_active&&p->retirement_owned_waiting&&(error==EBUSY||error==EAGAIN);}

int ssx3_grid_actor_process_retire_owned_continue(struct ssx3_grid_actor_process *p,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 int completed=0,error=retire_owned_continue(p,&completed,out);if(!p)return error;
 out->completed=completed;
 if(!out->operation_error&&!out->cleanup_error)out->cleanup_error=out->completed?error:p->retirement_owned_error;
 return out->completed?out->cleanup_error:error;
}
int ssx3_grid_actor_process_retirement_owned_handoff_error(struct ssx3_grid_actor_process *p,int *diagnostic)
{
 if(!diagnostic)return EINVAL;*diagnostic=0;if(!p||!p->changes)return EINVAL;
 if(p->retirement_owned_running||p->buckets[1].retirement_running||p->buckets[8].retirement_running||
    p->buckets[1].merge_running||p->buckets[8].merge_running||p->buckets[1].cursors||p->buckets[8].cursors||
    (p->registry&&p->registry->traversals))return EBUSY;
 if(!p->retirement_owned_active)return 0;
 const unsigned buckets[2]={1,8};int first=p->retirement_owned_error;
 for(unsigned i=0;i<2;i++){struct ssx3_grid_actor_bucket *b=&p->buckets[buckets[i]];
  if(b->retirement_kind&&b->retirement_kind!=1)return EBUSY;}
 for(unsigned i=0;i<2;i++){struct ssx3_grid_actor_bucket *b=&p->buckets[buckets[i]];
  if(!first)first=b->retirement_error;b->retirement_error=0;}
 p->retirement_owned_error=0;*diagnostic=first;return 0;
}

struct ssx3_grid_class4_controller *ssx3_grid_actor_physics_controller(const struct ssx3_grid_actor *a)
{
 struct ssx3_grid_class4_attachments *v=NULL;
 if(a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4)v=a->class4->attachments;
 else if(a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic)v=a->basic->base.attachments;
 else if(a->kind==SSX3_GRID_ACTOR_CLASS14&&a->class14)v=a->class14->attachments;
 else if(a->kind==SSX3_GRID_ACTOR_CLASS0&&a->class0)v=a->class0->attachments;
 return v?v->controller:NULL;
}
static int physics_supported(const struct ssx3_grid_actor *a)
{
 if(a->kind==SSX3_GRID_ACTOR_BASIC&&(!a->basic||a->source_class<1||a->source_class>3))return 0;
 const struct ssx3_grid_class4_controller *c=ssx3_grid_actor_physics_controller(a);
 return !c||c->kind==SSX3_GRID_CLASS4_CONTROLLER_FIXED||c->kind==SSX3_GRID_CLASS4_CONTROLLER_FOLLOW||c->kind==SSX3_GRID_CLASS4_CONTROLLER_CUSTOM||c->kind==SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT||c->kind==SSX3_GRID_CLASS4_CONTROLLER_ROLLER||c->kind==SSX3_GRID_CLASS4_CONTROLLER_TYPE2||c->kind==SSX3_GRID_CLASS4_CONTROLLER_PATH1;
}
static int physics_values_clear(const struct ssx3_grid_actor *a)
{
 if(a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4)return a->class4->force_4c==0.0f;
 if(a->kind==SSX3_GRID_ACTOR_CLASS14&&a->class14){const struct ssx3_grid_class14_motion *m=&a->class14->motion;return m->force_40==0.0f&&m->torque_5c==0.0f&&m->torque_6c==0.0f;}
 if(a->kind==SSX3_GRID_ACTOR_CLASS5&&a->class5){const struct ssx3_grid_deform_segments *s=&a->class5->segments;if(s->count<0||(!s->nodes&&s->count))return 0;for(int32_t i=0;i<s->count;i++){if(s->nodes[i].value_40!=0.0f)return 0;for(unsigned k=0;k<4;k++)if(s->nodes[i].force[k]!=0.0f)return 0;}return 1;}
 if(a->rail&&(a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||a->kind==SSX3_GRID_ACTOR_SPRING_RAIL)){const struct ssx3_player_rail *r=a->rail;if(!r->nodes&&r->count)return 0;unsigned v=a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL?0:3;for(size_t i=0;i<r->count;i++)for(unsigned k=0;k<4;k++)if(r->nodes[i].other_vectors[v][k]!=0.0f)return 0;}
 return 1;
}
static int physics_clear(const struct ssx3_grid_actor *a)
{return !a->contact_rate&&physics_values_clear(a);}
int ssx3_grid_actor_physics_clean_actor(const struct ssx3_grid_actor *a)
{return a&&physics_values_clear(a);}
int ssx3_grid_actor_physics_world_admit(const struct ssx3_grid_actor_process *p)
{
 if(!p)return EINVAL;
 const struct ssx3_grid_world *w=p->source_world;
 if(!w||!p->source_rail)return ENODATA;if(w->closing)return EBUSY;if(w->source_error)return w->source_error;
 if(!w->world||!w->spatial_owner)return ENODATA;
 if(w->world->grid_scene!=&w->scene||w->world->scene_spatial!=w->spatial_owner||!w->spatial_owner->world_owners)return ESTALE;
 return 0;
}
int ssx3_grid_actor_physics_legacy_admit(struct ssx3_grid_actor_process *p,const void *owner)
{
 if(!p||!p->changes||!owner||!p->physics_rate)return EINVAL;
 if(!p->source_actor)return ENODATA;if(!ssx3_native_actor_is_current(p->source_actor))return EPERM;
 if(p->physics_owner!=owner||p->physics_running||p->physics_aborting)return EBUSY;if(p->physics_error)return p->physics_error;
 for(unsigned i=0;i<9;i++)for(struct ssx3_grid_actor *a=p->buckets[i].active.first;a;a=a->next){
  if(!physics_supported(a))return ENOTSUP;
  if(a->kind==SSX3_GRID_ACTOR_BASIC){int e=ssx3_grid_basic_effects_admit(a->basic);if(e)return e;}
 }
 return 0;
}
static int transfer_values(float *values,unsigned n,unsigned from,int commit)
{
 for(unsigned i=0;i<n;i++){
  float v;int e=ssx3_grid_contact_retime(values[i],from,from==60?90:60,&v);if(e)return e;
  if(commit)values[i]=v;
 }
 return 0;
}
static int transfer_contact(struct ssx3_grid_actor *a,unsigned from,int commit)
{
 if(!a->contact_rate)return physics_values_clear(a)?0:EBUSY;
 if(a->contact_rate!=from)return EBUSY;
 int e=0;
 if(a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4&&a==&a->class4->actor)
  e=transfer_values(&a->class4->force_4c,1,from,commit);
 else if(a->kind==SSX3_GRID_ACTOR_CLASS14&&a->class14&&a==&a->class14->actor){
  struct ssx3_grid_class14_motion *m=&a->class14->motion;
  e=transfer_values(&m->force_40,1,from,commit);
  if(!e)e=transfer_values(&m->torque_5c,1,from,commit);
  if(!e)e=transfer_values(&m->torque_6c,1,from,commit);
 }else if(a->kind==SSX3_GRID_ACTOR_CLASS5&&a->class5&&a==&a->class5->actor){
  struct ssx3_grid_deform_segments *s=&a->class5->segments;if(!s->nodes||s->count<=0)return ESTALE;
  for(int32_t i=0;i<s->count&&!e;i++){
   e=transfer_values(s->nodes[i].force,4,from,commit);
   if(!e)e=transfer_values(&s->nodes[i].value_40,1,from,commit);
  }
 }else if((a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||a->kind==SSX3_GRID_ACTOR_SPRING_RAIL)&&a->rail&&a==&a->rail->actor){
  struct ssx3_player_rail *r=a->rail;if(!r->nodes||!r->count)return ESTALE;
  unsigned v=a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL?0:3;
  for(size_t i=0;i<r->count&&!e;i++)e=transfer_values(r->nodes[i].other_vectors[v],4,from,commit);
 }else return ESTALE;
 if(!e&&commit)a->contact_rate=from==60?90:60;
 return e;
}
static int physics_begin(struct ssx3_grid_actor_process *p,const void *owner,unsigned rate,
 const struct ssx3_replay_timing_step *step,const struct ssx3_grid_timing_image *image)
{
 if(!p||!p->changes||!owner)return EINVAL;if(rate!=90)return ENOTSUP;
 if(!p->source_actor||!p->source_world||!p->source_rail)return ENODATA;if(!ssx3_native_actor_is_current(p->source_actor))return EPERM;
 int e=ssx3_grid_actor_physics_world_admit(p);if(e)return e;
 if(p->physics_rate||p->physics_running||p->danger_frame_borrowers||p->retirement_owned_active||(p->registry&&p->registry->traversals))return EBUSY;
 for(unsigned i=0;i<9;i++){struct ssx3_grid_actor_bucket *b=&p->buckets[i];if(b->pending.first||b->retiring||b->merge_active||b->retirement_kind||b->cursors)return EBUSY;
  for(struct ssx3_grid_actor *a=b->active.first;a;a=a->next){if(!physics_supported(a))return ENOTSUP;if(!image){e=transfer_contact(a,60,0);if(e)return e;}
   struct ssx3_grid_class4_controller *c=ssx3_grid_actor_physics_controller(a);if(c&&c->kind==SSX3_GRID_CLASS4_CONTROLLER_ROLLER){int e=ssx3_grid_roller_admit(c);if(e)return e;}}}
 if(image){
  if(!step||!step->world_step||p->physics_owner)return EINVAL;
  uint64_t previous=p->physics_completed;
  p->physics_owner=owner;p->physics_rate=rate;p->physics_completed=step->world_step;
  e=ssx3_grid_timing_restore(p,owner,step,image,1);
  if(e){p->physics_owner=NULL;p->physics_rate=0;p->physics_completed=previous;return e;}
 }else for(unsigned i=0;i<9;i++)for(struct ssx3_grid_actor *a=p->buckets[i].active.first;a;a=a->next){
  e=transfer_contact(a,60,1);if(e)return e;
 }
 p->physics_error=0;p->physics_completed=image?step->world_step:0;p->physics_stage=0;p->physics_advanced=p->physics_resolved=0;p->physics_failed_index=SIZE_MAX;
 p->physics_owner=owner;p->physics_rate=rate;return 0;
}
int ssx3_grid_actor_physics_begin(struct ssx3_grid_actor_process *p,const void *owner,unsigned rate)
{return physics_begin(p,owner,rate,NULL,NULL);}
int ssx3_grid_actor_physics_rejoin(struct ssx3_grid_actor_process *p,const void *owner,
 const struct ssx3_replay_timing_step *step,const struct ssx3_grid_timing_image *image)
{
 if(!step||!image||!image->bodies)return EINVAL;
 return physics_begin(p,owner,90,step,image);
}
int ssx3_grid_actor_physics_end_admit(struct ssx3_grid_actor_process *p,const void *owner)
{
 if(!p||!p->changes||!owner||!p->physics_rate)return EINVAL;
 if(p->physics_aborting||p->danger_frame_borrowers||p->retirement_owned_active)return EBUSY;
 if(p->physics_rate!=90)return ENOTSUP;
 if(!p->source_actor)return ENODATA;if(!ssx3_native_actor_is_current(p->source_actor))return EPERM;if(p->physics_owner!=owner)return EBUSY;
 if(p->physics_error||p->physics_stage)return EBUSY;
 if(p->physics_running||(p->registry&&p->registry->traversals))return EBUSY;
 for(unsigned i=0;i<9;i++){struct ssx3_grid_actor_bucket *b=&p->buckets[i];if(b->pending.first||b->retiring||b->merge_active||b->retirement_kind||b->cursors)return EBUSY;
  for(struct ssx3_grid_actor *a=b->active.first;a;a=a->next){
   int pending=transfer_contact(a,90,0);if(pending)return pending;
   if(a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4&&a->class4->motion_rate==90){
    float velocity=ssx3_native_original_mul_f32(a->class4->velocity_50,1.5f);if(!isfinite(velocity))return ERANGE;
   }
   struct ssx3_grid_class4_controller *c=ssx3_grid_actor_physics_controller(a);
   if(c&&c->kind==SSX3_GRID_CLASS4_CONTROLLER_ROLLER&&c->roller&&(c->roller->physics_pending||c->roller->physics_prepared))return EBUSY;
   if(a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic){
    int e=ssx3_grid_basic_handback(a->basic,0);if(e)return e;
   }}}
 return 0;
}
int ssx3_grid_actor_physics_end(struct ssx3_grid_actor_process *p,const void *owner,int *completed)
{
 if(!completed)return EINVAL;*completed=0;
 int admission=ssx3_grid_actor_physics_end_admit(p,owner);if(admission)return admission;
 for(unsigned i=0;i<9;i++)for(struct ssx3_grid_actor *a=p->buckets[i].active.first;a;a=a->next){
  int pending=transfer_contact(a,90,1);if(pending)return pending;
  if(a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4&&a->class4->motion_rate==90){
   a->class4->velocity_50=ssx3_native_original_mul_f32(a->class4->velocity_50,1.5f);
   a->class4->motion_rate=0;a->class4->changed=1;
  }
 }
 for(unsigned i=0;i<9;i++)for(struct ssx3_grid_actor *a=p->buckets[i].active.first;a;a=a->next)
  if(a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic&&a->basic->physics_segments_active){
   int e=ssx3_grid_basic_handback(a->basic,1);if(e)return e;
  }
 int error=p->physics_error;p->physics_rate=0;p->physics_error=0;p->physics_owner=NULL;
 p->physics_stage=0;p->physics_advanced=p->physics_resolved=0;p->physics_failed_index=SIZE_MAX;*completed=1;return error;
}
int ssx3_grid_actor_physics_step(struct ssx3_grid_actor_process *p,const void *owner,struct ssx3_grid_world *world,struct ssx3_scene_spatial_owner *scene,const struct ssx3_player_rail_process *rail,const struct ssx3_render_world *render,const struct ssx3_player_step_time *time,int *completed)
{
 if(!completed)return EINVAL;*completed=0;int e=ssx3_player_step_time_validate(time);if(e)return e;
 if(!p||!p->changes||!owner||!world||!scene||!rail||!render)return EINVAL;
 if(p->physics_aborting)return EBUSY;
 if(!p->source_actor)return ENODATA;if(!ssx3_native_actor_is_current(p->source_actor))return EPERM;if(p->physics_owner!=owner)return EBUSY;
 e=ssx3_grid_actor_physics_world_admit(p);if(e)return e;
 if(world!=p->source_world||rail!=p->source_rail||world->spatial_owner!=scene||world->world!=render)return EINVAL;
 if(!p->physics_rate||p->physics_rate!=time->rate)return EINVAL;if(p->physics_error)return p->physics_error;
 if(p->physics_completed==UINT64_MAX)return EOVERFLOW;
 if(p->physics_running||p->danger_frame_borrowers||p->retirement_owned_active||(p->registry&&p->registry->traversals))return EBUSY;
 size_t count=0;
 for(unsigned i=0;i<9;i++){struct ssx3_grid_actor_bucket *b=&p->buckets[i];p->physics_failed_index=SIZE_MAX;
  if(b->pending.first||b->retiring||b->merge_active||b->retirement_kind||b->cursors){
   fprintf(stderr,"WORLD_STEP_BUCKET bucket=%u pending=%d retiring=%d merging=%u retirement=%u cursors=%d\n",
    i,!!b->pending.first,!!b->retiring,b->merge_active,b->retirement_kind,!!b->cursors);return EBUSY;}
  for(struct ssx3_grid_actor *a=b->active.first;a;a=a->next){
   if(count==SIZE_MAX)return EOVERFLOW;
   p->physics_failed_index=count++;
   if(!physics_supported(a))return ENOTSUP;
   if(a->kind==SSX3_GRID_ACTOR_BASIC){
    e=ssx3_grid_basic_physics_admit(a->basic);if(e)return e;
   }
   struct ssx3_grid_class4_controller *controller=ssx3_grid_actor_physics_controller(a);
   if(controller&&(controller->scene!=scene||(controller->render&&controller->render!=render)))return EINVAL;
   if(controller&&controller->kind==SSX3_GRID_CLASS4_CONTROLLER_ROLLER){int e=ssx3_grid_roller_admit(controller);if(e)return e;}
   if(controller&&controller->kind==SSX3_GRID_CLASS4_CONTROLLER_CUSTOM&&controller->custom_player>=0){
    if(!controller->process||!controller->process->gameplay||!controller->process->gameplay->players)return ENODATA;
    struct ssx3_player_manager *m=controller->process->gameplay->players;
    if(!m->constructed)return ENODATA;if(m->state3_pose_frame.stage||m->state3_pose_frame.executing||m->contact_dispatching)return EBUSY;
    for(unsigned j=0;j<6;j++)if(m->players[j]&&m->players[j]->nearby.functional_active)return EBUSY;
   }
   if(controller&&(controller->kind==SSX3_GRID_CLASS4_CONTROLLER_TYPE2||controller->kind==SSX3_GRID_CLASS4_CONTROLLER_PATH1||controller->kind==SSX3_GRID_CLASS4_CONTROLLER_ROLLER)&&!controller->render)return ENODATA;
   if(controller&&controller->kind==SSX3_GRID_CLASS4_CONTROLLER_TYPE2){e=ssx3_grid_type2_motion_admit(a,controller);if(e)return e;}
   if(a->contact_rate&&a->contact_rate!=time->rate)return EBUSY;
   if(!a->contact_rate&&!physics_clear(a))return EBUSY;
   if(a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic&&(a->basic->base.scene!=scene||a->basic->base.render!=render))return EINVAL;
   if(a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4&&(a->class4->scene!=scene||a->class4->render!=render))return EINVAL;
   if(a->kind==SSX3_GRID_ACTOR_CLASS14&&a->class14&&(a->class14->scene!=scene||a->class14->render!=render))return EINVAL;
   if(a->kind==SSX3_GRID_ACTOR_CLASS5&&a->class5&&(a->class5->scene!=scene||a->class5->render!=render))return EINVAL;
   if(a->rail&&(a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||a->kind==SSX3_GRID_ACTOR_SPRING_RAIL)&&(a->rail->scene!=scene||a->rail->world!=world))return EINVAL;
  }}
 p->physics_failed_index=SIZE_MAX;
 struct physics_entry {struct ssx3_grid_actor *actor;struct ssx3_scene_spatial_lifetime *life;size_t dependency;unsigned ordered,contact_due;};
 if(count>SIZE_MAX/sizeof(struct physics_entry)||count>SIZE_MAX/sizeof(size_t))return EOVERFLOW;
 enum { local_count=64 };
 struct physics_entry local[local_count],*entries=count<=local_count?local:malloc(count*sizeof *entries);
 size_t local_order[local_count],*order=count<=local_count?local_order:malloc(count*sizeof *order);
 if(count>local_count&&(!entries||!order)){free(entries);free(order);return ENOMEM;}
 size_t n=0;
 for(unsigned i=0;i<9&&!e;i++)for(struct ssx3_grid_actor *a=p->buckets[i].active.first;a;a=a->next){
  if(!a->lifetime||!ssx3_scene_spatial_lifetime_retain(a->lifetime)){p->physics_failed_index=n;e=EBUSY;break;}
  entries[n++]=(struct physics_entry){.actor=a,.life=a->lifetime,.dependency=SIZE_MAX};
 }
 for(size_t i=0;i<n&&!e;i++){
  struct ssx3_grid_class4_controller *c=ssx3_grid_actor_physics_controller(entries[i].actor);
  if(!c||c->kind!=SSX3_GRID_CLASS4_CONTROLLER_FOLLOW||!c->follow_object||!c->follow_object->actor)continue;
  struct ssx3_grid_actor *target=c->follow_object->actor;size_t j=0;
  while(j<n&&entries[j].actor!=target)++j;
  if(j==n||target->process!=p||target->pending||!target->bound){e=ENOTSUP;break;}
  entries[i].dependency=j;
 }
 for(size_t i=0;i<n&&!e;i++){size_t at=i,depth=0;while(entries[at].dependency!=SIZE_MAX){at=entries[at].dependency;if(++depth>n){e=ELOOP;break;}}}
 size_t dependencies=0;for(size_t i=0;i<n;i++)if(entries[i].dependency!=SIZE_MAX)++dependencies;
 if(!e&&!dependencies)for(size_t i=0;i<n;i++)order[i]=i;
 for(size_t at=0;dependencies&&at<n&&!e;at++){
  size_t i=0;for(;i<n;i++)if(!entries[i].ordered&&(entries[i].dependency==SIZE_MAX||entries[entries[i].dependency].ordered))break;
  if(i==n){e=ELOOP;break;}entries[i].ordered=1;order[at]=i;
 }
 if(e){while(n)ssx3_scene_spatial_lifetime_release(entries[--n].life);if(count>local_count){free(entries);free(order);}return e;}
 p->physics_running=1;p->physics_stage=1;p->physics_advanced=p->physics_resolved=0;p->physics_failed_index=SIZE_MAX;
 for(size_t at=0;at<n&&!e;at++){
  size_t index=order[at];p->physics_failed_index=index;struct ssx3_grid_actor *a=entries[index].actor;
  if(a->process!=p||!a->bound||a->pending){e=EBUSY;break;}
  struct ssx3_grid_class4_controller *controller=ssx3_grid_actor_physics_controller(a);
  if(controller&&controller->kind==SSX3_GRID_CLASS4_CONTROLLER_FOLLOW){controller->pose_dirty=1;a->source_flags|=1u;}
  if(controller&&controller->kind==SSX3_GRID_CLASS4_CONTROLLER_ROLLER){int due=0;e=ssx3_grid_roller_prepare_time(controller,time,&due);entries[index].contact_due=due!=0;if(!e)a->source_flags|=1u;}
  else if(controller&&(controller->kind==SSX3_GRID_CLASS4_CONTROLLER_TYPE2||controller->kind==SSX3_GRID_CLASS4_CONTROLLER_PATH1||controller->kind==SSX3_GRID_CLASS4_CONTROLLER_CUSTOM||controller->kind==SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT)){int changed=0;e=ssx3_grid_class4_controller_update_time(controller,time,&changed);if(!e&&(changed||controller->kind==SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT))a->source_flags|=1u;}
  if(!e&&a->kind==SSX3_GRID_ACTOR_CLASS0&&controller)e=actor_spatial(a);
  if(!e&&a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4){e=ssx3_grid_class4_integrate_time(a->class4,time);if(!e)e=actor_spatial(a);}
  else if(!e&&a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic){e=ssx3_grid_basic_physics_step(a->basic,time);if(!e)e=actor_spatial(a);}
  else if(!e&&a->kind==SSX3_GRID_ACTOR_CLASS14&&a->class14)e=ssx3_grid_class14_frame_time(a->class14,time);
  else if(!e&&a->kind==SSX3_GRID_ACTOR_CLASS5&&a->class5)e=ssx3_grid_class5_frame_time(a->class5,time);
  else if(!e&&a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL&&a->rail)e=ssx3_player_float_rail_update_time(a->rail,world,scene,rail,render,time);
  else if(!e&&a->kind==SSX3_GRID_ACTOR_SPRING_RAIL&&a->rail)e=ssx3_player_spring_rail_update_time(a->rail,scene,rail,render,time);
  if(!e)++p->physics_advanced;
 }
 if(!e){p->physics_stage=2;p->physics_failed_index=SIZE_MAX;}
 for(size_t i=0;i<n&&!e;i++)if(entries[i].contact_due){
  struct ssx3_grid_actor *a=entries[i].actor;struct ssx3_grid_class4_controller *c=ssx3_grid_actor_physics_controller(a);p->physics_failed_index=i;
  if(a->process!=p||!a->bound||!c||c->kind!=SSX3_GRID_CLASS4_CONTROLLER_ROLLER){e=EBUSY;break;}
  e=ssx3_grid_roller_resolve_time(c,time);if(e)break;a->source_flags|=1u;e=actor_spatial(a);if(e)break;
  for(size_t at=0;at<n&&!e;at++){
   size_t j=order[at],dep=entries[j].dependency;while(dep!=SIZE_MAX&&dep!=i)dep=entries[dep].dependency;
   if(dep!=i)continue;p->physics_stage=3;p->physics_failed_index=j;struct ssx3_grid_actor *follower=entries[j].actor;struct ssx3_grid_class4_controller *f=ssx3_grid_actor_physics_controller(follower);
   if(follower->process!=p||!follower->bound||!f||f->kind!=SSX3_GRID_CLASS4_CONTROLLER_FOLLOW){e=EBUSY;break;}
   f->pose_dirty=1;follower->source_flags|=1u;e=actor_spatial(follower);
  }
  if(!e){++p->physics_resolved;p->physics_stage=2;p->physics_failed_index=SIZE_MAX;}
 }
 if(!e)for(size_t i=0;i<n;i++){struct ssx3_grid_class4_controller *c=ssx3_grid_actor_physics_controller(entries[i].actor);if(c&&c->kind==SSX3_GRID_CLASS4_CONTROLLER_ROLLER&&c->roller)c->roller->physics_prepared=0;}
 while(n)ssx3_scene_spatial_lifetime_release(entries[--n].life);
 if(count>local_count){free(entries);free(order);}
 p->physics_running=0;if(e){p->physics_error=e;return e;}p->physics_stage=0;p->physics_failed_index=SIZE_MAX;++p->physics_completed;*completed=1;return 0;
}

int ssx3_grid_actor_physics_abort_continue(struct ssx3_grid_actor_process *p,const void *owner,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!p||!p->changes||!owner||!p->physics_rate)return EINVAL;
 if(!p->source_actor)return ENODATA;if(!ssx3_native_actor_is_current(p->source_actor))return EPERM;
 if(p->physics_owner!=owner)return EBUSY;
 if(p->physics_running||p->physics_abort_running||p->danger_frame_borrowers||(p->registry&&p->registry->traversals)||p->retirement_owned_active)return EBUSY;
 p->physics_aborting=1;p->physics_abort_running=1;
 int waiting=0,pending=0;
 for(;;){int changed=0;
  for(unsigned i=0;i<9;i++){
   unsigned bit=1u<<i;if(p->physics_abort_done&bit)continue;
   int admitted=0,e=retirement_sweep(p,i,1,0,p,&changed,&admitted);
   struct ssx3_grid_actor_bucket *b=&p->buckets[i];
   int child=b->retirement_operation_error?b->retirement_operation_error:b->retirement_cleanup_error;
   if(!child&&b->retirement_error)child=b->retirement_error;
   if(!child&&e&&e!=EBUSY&&e!=EAGAIN)child=e;
   if(child&&!p->physics_abort_cleanup_error)p->physics_abort_cleanup_error=child;
   if(admitted&&!b->retirement_kind&&ssx3_grid_actor_process_retired(p,i)){
    p->physics_abort_done|=bit;b->retirement_operation_error=b->retirement_cleanup_error=0;continue;
   }
   if(!waiting||((waiting==EBUSY||waiting==EAGAIN)&&e&&e!=EBUSY&&e!=EAGAIN))waiting=e?e:EBUSY;
   if(b->retirement_waiting)pending=1;
  }
  if(p->physics_abort_done==0x1ffu)break;
  if(!changed){p->physics_abort_running=0;out->operation_error=p->physics_error;out->cleanup_error=p->physics_abort_cleanup_error;out->pending=pending!=0;return waiting?waiting:EBUSY;}
  waiting=0;pending=0;
 }
 out->completed=1;out->operation_error=p->physics_error;out->cleanup_error=p->physics_abort_cleanup_error;
 p->physics_abort_running=p->physics_aborting=p->physics_abort_done=0;
 p->physics_rate=0;p->physics_owner=NULL;p->physics_error=p->physics_abort_cleanup_error=0;
 p->physics_stage=0;p->physics_advanced=p->physics_resolved=0;p->physics_failed_index=SIZE_MAX;
 return out->cleanup_error;
}
