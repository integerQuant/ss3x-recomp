#include "native_grid_actor_draw.h"
#include "native_grid_path.h"
#include "native_player_rail_owner.h"
#include "native_game_process_context.h"
#include "native_player_rail_update.h"
#include "native_grid_actor_process.h"
#include "native_grid_basic_owner.h"
#include "native_grid_class15_owner.h"
#include "native_grid_class14_owner.h"
#include "native_grid_class0_owner.h"
#include "native_grid_disabled_actor.h"
#include "native_grid_class5_owner.h"
#include "native_grid_class9_owner.h"
#include "native_grid_actor_binding.h"
#include "native_grid_object.h"
#include "native_grid_class4_owner.h"
#include "native_grid_class4_attachments.h"
#include "native_grid_class4_controller.h"
#include "native_grid_class4_activation.h"
#include <errno.h>
#include <stdio.h>
#include <stddef.h>
#include "native_grid_actor_counters.h"
#include "native_game_effect_buckets.h"
int ssx3_grid_actor_process_initialize(struct ssx3_grid_actor_process *p,struct ssx3_grid_actor_change_queue *changes)
{
 if(!p||!changes||p->changes)return EINVAL;
 p->danger_frame_borrowers=0;p->changes=changes;p->buckets[1].deferred=1;return 0;
}
/* Buckets 1 and 8 share the game process registry. Bucket 1 uses the
 * Source ordered merge; class 6 enters bucket 8 immediately. */
int ssx3_grid_actor_process_bind_counters(struct ssx3_grid_actor_process *p,struct ssx3_grid_actor_counters *c)
{
 if(!p||!p->changes||!c||p->source_counters)return EINVAL;
 for(unsigned i=0;i<9;i++)if(p->buckets[i].active.first||p->buckets[i].pending.first||p->buckets[i].retiring||p->buckets[i].merge_active)return EBUSY;
 p->source_counters=c;return 0;
}
int ssx3_grid_actor_process_bind_registry(struct ssx3_grid_actor_process *p,struct ssx3_game_effect_buckets *r)
{
 if(!p||!p->changes||p->registry||!r||!r->opened||r->count<9)return EINVAL;
 if(r->merge_active||r->retiring||r->merging)return EBUSY;
 for(unsigned i=0;i<9;i++)if(p->buckets[i].active.first||p->buckets[i].pending.first||p->buckets[i].retiring||p->buckets[i].merge_active||p->buckets[i].merge_running)return EBUSY;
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
 for(unsigned i=0;i<9;i++)if(p->buckets[i].active.first||p->buckets[i].pending.first||p->buckets[i].retiring||p->buckets[i].merge_active||p->buckets[i].merge_running)return EBUSY;
 for(unsigned i=0;i<23;i++)if(p->class_count[i])return EBUSY;
 if(p->registry){p->registry->actor_owner[1]=NULL;p->registry->actor_owner[8]=NULL;p->registry=NULL;}
 p->source_counters=NULL;p->changes=NULL;return 0;
}
static struct ssx3_grid_actor_list *list(struct ssx3_grid_actor *a)
{
 struct ssx3_grid_actor_bucket *b=&a->process->buckets[a->bucket];
 return a->pending?&b->pending:&b->active;
}
static void unlink_actor(struct ssx3_grid_actor *a)
{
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
static struct ssx3_game_effect_result registry_destroy(struct ssx3_game_effect_node *n)
{
 struct ssx3_grid_actor *a=(struct ssx3_grid_actor *)((char *)n - offsetof(struct ssx3_grid_actor,registry_node));
 int e=ssx3_grid_actor_retire(a);
 return (struct ssx3_game_effect_result){.native_error=e,.consumed=e==0};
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
 if(p&&p->danger_frame_borrowers)return EBUSY;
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
 struct ssx3_grid_actor_process *p=a->process;unlink_actor(a);if(p->registry)ssx3_game_effect_node_remove(&a->registry_node);--p->class_count[a->source_class];if(p->source_counters)--p->source_counters->class_count[a->source_class];
 a->process=NULL;a->pending=0;
}
int ssx3_grid_actor_process_defer(struct ssx3_grid_actor_process *p,unsigned bucket)
{if(!p||bucket>=9)return EINVAL;if(p->registry&&bucket==8)return ENOTSUP;p->buckets[bucket].deferred=1;return 0;}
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
 if(!a->process||a->process->danger_frame_borrowers)return EBUSY;
 return actor_spatial(a);
}
int ssx3_grid_actor_process_update_spatial(struct ssx3_grid_actor_process *p,unsigned bucket)
{
 if(p&&p->danger_frame_borrowers)return EBUSY;
 if(!p||bucket>=9)return EINVAL;
 if(p->buckets[bucket].retiring)return EBUSY;
 for(struct ssx3_grid_actor *a=p->buckets[bucket].active.first;a;a=a->next){int e=actor_spatial(a);if(e)return e;}
 return 0;
}

/* 1D4400 calls the current actor's +0C before asking for its successor.
 * Admitted common animated and class10/11/22 bodies use their real typed
 * owners; other draw classes retain their own guards. */
static int actor_draw(struct ssx3_grid_actor *a,struct ssx3_renderer *r,struct ssx3_patch_source_world *world)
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
  else if(a->kind==SSX3_GRID_ACTOR_CLASS0||a->kind==SSX3_GRID_ACTOR_CLASS4||a->kind==SSX3_GRID_ACTOR_BASIC||a->kind==SSX3_GRID_ACTOR_CLASS14)e=ssx3_grid_actor_draw_common(a,r,world);
  else return ENOTSUP;
 return e;
}
static int registry_draw(struct ssx3_game_effect_node *node,const struct ssx3_game_effect_draw_context *c)
{
 struct ssx3_grid_actor *a=(struct ssx3_grid_actor *)((char *)node - offsetof(struct ssx3_grid_actor,registry_node));
 if(!c||!c->renderer||!c->world)return EINVAL;
 if(a->process->buckets[a->bucket].retiring||a->process->buckets[a->bucket].merge_active)return EBUSY;
 int e=actor_draw(a,c->renderer,c->world);if(e)fprintf(stderr,"ACTOR_DRAW_FAILURE bucket=%u class=%u kind=%d id=%u error=%d object=%p bound=%u\n",a->bucket,a->source_class,(int)a->kind,a->source_id,e,(void *)a->object,a->bound);return e;
}
int ssx3_grid_actor_process_draw(struct ssx3_grid_actor_process *p,unsigned bucket,struct ssx3_renderer *r,struct ssx3_patch_source_world *world)
{
 if(!p||bucket>=9||!r||!world)return EINVAL;if(p->buckets[bucket].retiring)return EBUSY;
 for(struct ssx3_grid_actor *a=p->buckets[bucket].active.first;a;){
  int e=actor_draw(a,r,world);if(e)return e;a=a->next;
 }
 return 0;
}
static int retire_actor(struct ssx3_grid_actor *);
static int finish_displaced(struct ssx3_grid_actor_bucket *b)
{
 if(!b->retiring)return 0;
 struct ssx3_grid_actor *old=b->retiring;
 struct ssx3_scene_spatial_lifetime *life=old->lifetime;
 int e=retire_actor(old);if(e)return e;
 b->retiring=NULL;ssx3_scene_spatial_lifetime_release(life);return 0;
}
/* 1D4840. Other actor classes require their own real owners before admission;
 * the rail classes below have actual destruction and scene backing. */
int ssx3_grid_actor_process_flush(struct ssx3_grid_actor_process *p,unsigned bucket)
{
 if(p&&p->danger_frame_borrowers)return EBUSY;
 if(!p||bucket>=9)return EINVAL;
 struct ssx3_grid_actor_bucket *b=&p->buckets[bucket];
 if(b->merge_running)return EBUSY;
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

static int actor_update(struct ssx3_grid_actor *a,const struct ssx3_game_effect_frame_context *c)
{
 struct ssx3_grid_world *world=c->world;struct ssx3_scene_spatial_owner *scene=c->scene;
 const struct ssx3_player_rail_process *coeff=c->rail;const struct ssx3_render_world *render=c->render;int e;
  if(!a->bound)return EINVAL;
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
static int registry_update(struct ssx3_game_effect_node *node,const struct ssx3_game_effect_frame_context *c)
{
 struct ssx3_grid_actor *a=(struct ssx3_grid_actor *)((char *)node - offsetof(struct ssx3_grid_actor,registry_node));
 if(!a->process||a->process->danger_frame_borrowers)return EBUSY;
 if(!c||!c->world||!c->scene||!c->render)return EINVAL;
 return actor_update(a,c);
}
int ssx3_grid_actor_process_update(struct ssx3_grid_actor_process *p,unsigned bucket,
 struct ssx3_grid_world *world,struct ssx3_scene_spatial_owner *scene,
 const struct ssx3_player_rail_process *coeff,const struct ssx3_render_world *render,float delta)
{
 if(p&&p->danger_frame_borrowers)return EBUSY;
 if(!p||bucket>=9||!world||!scene||!render)return EINVAL;
 if(p->buckets[bucket].retiring)return EBUSY;
 struct ssx3_game_effect_frame_context c={.world=world,.scene=scene,.rail=coeff,.render=render,.delta=delta};
 for(struct ssx3_grid_actor *a=p->buckets[bucket].active.first;a;){struct ssx3_grid_actor *next=a->next;
  int e=actor_update(a,&c);if(e)return e;a=next;}
 return 0;
}

static int retire_actor(struct ssx3_grid_actor *a)
{
 if(a&&a->process&&a->process->danger_frame_borrowers)return EBUSY;
 if(!a)return EINVAL;
 if(a->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS&&a->hidden_paths)return ssx3_grid_hidden_paths_close(a->hidden_paths);
 if(a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4){struct ssx3_grid_class4_actor *owner=a->class4;return ssx3_grid_class4_close(&owner);}
 if(a->kind==SSX3_GRID_ACTOR_CLASS15&&a->class15){struct ssx3_grid_class15_actor *owner=a->class15;return ssx3_grid_class15_close(&owner);}
 if(a->kind==SSX3_GRID_ACTOR_CLASS14&&a->class14){struct ssx3_grid_class14_actor *owner=a->class14;return ssx3_grid_class14_close(&owner);}
 if(a->kind==SSX3_GRID_ACTOR_CLASS0&&a->class0){struct ssx3_grid_class0_actor *owner=a->class0;return ssx3_grid_class0_close(&owner);}
 if(a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled){struct ssx3_grid_disabled_actor *owner=a->disabled;return ssx3_grid_disabled_actor_close(&owner);}
 if(a->kind==SSX3_GRID_ACTOR_CLASS5&&a->class5){struct ssx3_grid_class5_actor *owner=a->class5;return ssx3_grid_class5_close(&owner);}
 if(a->kind==SSX3_GRID_ACTOR_CLASS9&&a->class9){struct ssx3_grid_class9_actor *owner=a->class9;return ssx3_grid_class9_close(&owner);}
 if(a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic){struct ssx3_grid_class4_actor *owner=&a->basic->base;return ssx3_grid_class4_close(&owner);}
 if(a->rail&&(a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||a->kind==SSX3_GRID_ACTOR_SPRING_RAIL)){struct ssx3_player_rail *owner=a->rail;return ssx3_player_rail_close(&owner,owner->scene);}
 return ENOTSUP;
}
int ssx3_grid_actor_retire_admit(const struct ssx3_grid_actor *a)
{
 if(!a||!a->process)return 0;
 if(a->process->danger_frame_borrowers)return EBUSY;
 const struct ssx3_grid_actor_bucket *b=&a->process->buckets[a->bucket];
 return b->merge_active&&b->merge_next==a?EBUSY:0;
}
int ssx3_grid_actor_retire(struct ssx3_grid_actor *a)
{int e=ssx3_grid_actor_retire_admit(a);return e?e:retire_actor(a);}
int ssx3_grid_actor_process_retire_category(struct ssx3_grid_actor_process *p,unsigned bucket,unsigned category)
{
 if(p&&p->danger_frame_borrowers)return EBUSY;
 if(!p||bucket>=9||category>255)return EINVAL;
 int e=finish_displaced(&p->buckets[bucket]);if(e)return e;
 for(struct ssx3_grid_actor *a=p->buckets[bucket].active.first;a;){
  struct ssx3_grid_actor *next=a->next;
  if(a->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS){a=next;continue;} /* 1D7A00 returns -1 */
  if(!a->object)return EINVAL;
  if((a->object->draw.lighting_subject.handle&255u)==category){e=retire_actor(a);if(e)return e;}
  a=next;
 }
 return 0;
}
int ssx3_grid_actor_process_retire_all(struct ssx3_grid_actor_process *p,unsigned bucket)
{
 if(p&&p->danger_frame_borrowers)return EBUSY;
 if(!p||bucket>=9)return EINVAL;
 int e=finish_displaced(&p->buckets[bucket]);if(e)return e;
 while(p->buckets[bucket].active.first){e=retire_actor(p->buckets[bucket].active.first);if(e)return e;}
 return 0;
}
