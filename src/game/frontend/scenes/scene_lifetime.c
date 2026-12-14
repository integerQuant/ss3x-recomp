#include "services/process/runtime_cancel.h"
#include "frontend/scenes/scene_lifetime.h"
#include "rendering/textures/texture_table.h"
#include "rendering/renderer/owner.h"
#include <stdio.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_menu_scene_lifetime {
 _Atomic size_t references;
 struct ssx3_menu_mesh_scene *scene;
 struct ssx3_renderer *renderer;
 struct ssx3_scene_backing **backings;
 size_t backing_count,texture_position;
 _Atomic int actor_stopped,actor_retiring;
 struct ssx3_runtime_cancel actor_stop;
};
int ssx3_menu_scene_lifetime_adopt(struct ssx3_menu_scene_lifetime **out,
 struct ssx3_menu_mesh_scene *scene,struct ssx3_renderer *renderer,
 struct ssx3_scene_backing *const *backings,size_t count)
{
 if(!out||*out||!scene||!scene->ready||!renderer||(count&&!backings)||
    count>SIZE_MAX/sizeof *backings)return 0;
 for(size_t g=0;g<scene->group_count;g++) {
  struct ssx3_menu_mesh_scene_group *group=&scene->groups[g];
  int found=0;
  for(size_t i=0;i<count;i++)if(ssx3_scene_backing_data(backings[i])==group->hierarchy->source_base){found=1;break;}
  if(!found)for(size_t i=0;i<scene->mesh_backing_count;i++) {
   const unsigned char *base=ssx3_scene_backing_data(scene->mesh_backings[i]);
   if(base&&base+0x1c0==group->hierarchy->source_base){found=1;break;}
  }
  if(!found)return 0;
  for(size_t p=0;p<4;p++)for(size_t j=0;j<group->pass_count[p];j++) {
   struct ssx3_menu_mesh_call *call=&group->passes[p][j];
   if(call->backing) {
    found=0;for(size_t i=0;i<scene->mesh_backing_count;i++)if(scene->mesh_backings[i]==call->backing){found=1;break;}
    if(!found||call->mesh.mesh.lifetime)return 0;
    continue;
   }
   if(!call->asset)continue;
   if(!call->asset->backing||ssx3_scene_backing_data(call->asset->backing)!=call->asset->bytes)return 0;
   found=0;for(size_t i=0;i<count;i++)if(backings[i]==call->asset->backing){found=1;break;}
   if(!found||call->mesh.mesh.lifetime)return 0;
  }
 }
 struct ssx3_menu_scene_lifetime *owner=calloc(1,sizeof *owner);
 if(!owner)return 0;
 owner->backings=count?calloc(count,sizeof *owner->backings):NULL;
 if(count&&!owner->backings){free(owner);return 0;}
 for(size_t i=0;i<count;i++) {
  if(!ssx3_scene_backing_retain(backings[i])) {
   while(i)ssx3_scene_backing_release(&owner->backings[--i]);
   free(owner->backings);free(owner);return 0;
  }
  owner->backings[i]=backings[i];
 }
 atomic_init(&owner->references,1);atomic_init(&owner->actor_stopped,0);atomic_init(&owner->actor_retiring,0);owner->backing_count=count;owner->scene=scene;owner->renderer=renderer;
 for(size_t g=0;g<scene->group_count;g++)for(size_t p=0;p<4;p++)
  for(size_t j=0;j<scene->groups[g].pass_count[p];j++) {
   struct ssx3_menu_mesh_call *call=&scene->groups[g].passes[p][j];
   if(call->asset||call->backing) {
    call->mesh.mesh.lifetime=owner;
    /* Once real backing loans are held, never dereference a scene entry that
     * 81550/71A90 can evict or reuse. Queued execution uses native objects. */
    call->asset=NULL;call->mesh.asset=NULL;
   }
  }
 *out=owner;return 1;
}
struct ssx3_menu_mesh_scene *ssx3_menu_scene_lifetime_scene(struct ssx3_menu_scene_lifetime *owner)
{return owner?owner->scene:NULL;}
int ssx3_menu_scene_lifetime_retain_existing(struct ssx3_menu_scene_lifetime *owner)
{
 if(!owner)return 0;
 size_t n=atomic_load_explicit(&owner->references,memory_order_relaxed);
 do {if(!n||n==SIZE_MAX)return 0;}
 while(!atomic_compare_exchange_weak_explicit(&owner->references,&n,n+1,
       memory_order_relaxed,memory_order_relaxed));
 return 1;
}
int ssx3_menu_scene_lifetime_retain(struct ssx3_menu_scene_lifetime *owner)
{
 if(!owner||atomic_load_explicit(&owner->actor_retiring,memory_order_acquire))return 0;
 if(!ssx3_menu_scene_lifetime_retain_existing(owner))return 0;
 if(atomic_load_explicit(&owner->actor_retiring,memory_order_acquire)) {
  struct ssx3_menu_scene_lifetime *borrow=owner;
  ssx3_menu_scene_lifetime_release(&borrow);return 0;
 }
 return 1;
}
static void destroy_scene_storage(struct ssx3_menu_mesh_scene *scene)
{
 ssx3_menu_mesh_scene_close(scene);
 for(size_t g=0;g<scene->group_count;g++) {
  struct ssx3_mesh_hierarchy_asset *h=scene->groups[g].hierarchy;int first=1;
  for(size_t j=0;j<g;j++)if(scene->groups[j].hierarchy==h){first=0;break;}
  if(first && h){ssx3_mesh_hierarchy_close(h);free(h);}
  for(size_t p=0;p<4;p++) {
   void *v=scene->groups[g].passes[p];int unique=v!=NULL;
   for(size_t a=0;a<=g && unique;a++) {
    size_t end=a==g?p:4;
    for(size_t b=0;b<end;b++)if(scene->groups[a].passes[b]==v){unique=0;break;}
   }
   if(unique)free(v);
  }
 }
 for(size_t i=0;i<scene->mesh_backing_count;i++)ssx3_scene_backing_release(&scene->mesh_backings[i]);
 free(scene->mesh_backings);free(scene->groups);free(scene);
}
static void close_scene(struct ssx3_menu_scene_lifetime *owner)
{
 destroy_scene_storage(owner->scene);
 for(size_t i=0;i<owner->backing_count;i++)ssx3_scene_backing_release(&owner->backings[i]);
 free(owner->backings);free(owner);
}
void ssx3_menu_scene_lifetime_release(struct ssx3_menu_scene_lifetime **slot)
{
 if(!slot||!*slot)return;
 struct ssx3_menu_scene_lifetime *owner=*slot;*slot=NULL;
 if(atomic_fetch_sub_explicit(&owner->references,1,memory_order_acq_rel)==1)close_scene(owner);
}
int ssx3_menu_scene_lifetime_actor_stop(struct ssx3_menu_scene_lifetime **slot)
{
 if(!slot||!*slot)return 0;
 struct ssx3_menu_scene_lifetime *owner=*slot;
 if(atomic_load_explicit(&owner->actor_stopped,memory_order_acquire))return 0;
 atomic_store_explicit(&owner->actor_retiring,1,memory_order_release);
 while(owner->texture_position<owner->scene->saved_texture_count) {
  int32_t id=owner->scene->saved_texture_cache[owner->texture_position].selector;
  if(id>=0 && !ssx3_renderer_texture_remove(owner->renderer,(unsigned)id)){
   static const struct ssx3_menu_scene_lifetime *reported;
   if(owner->renderer->owner&&owner->renderer->owner->fatal_quiesced&&reported!=owner){reported=owner;
    fprintf(stderr,"FATAL_SCENE_RETIRE selector=%d position=%zu/%zu references=%zu\n",id,owner->texture_position,owner->scene->saved_texture_count,atomic_load_explicit(&owner->references,memory_order_relaxed));}
   return 0;
  }
  ++owner->texture_position;
 }
 atomic_store_explicit(&owner->actor_stopped,1,memory_order_release);
 ssx3_menu_scene_lifetime_release(slot);return 1;
}

int ssx3_menu_scene_lifetime_dispose_unpublished(struct ssx3_menu_mesh_scene **slot,
                                                  struct ssx3_renderer *renderer)
{
 if(!slot||!*slot||!renderer)return 0;
 struct ssx3_menu_mesh_scene *scene=*slot;
 /* Clear each completed real removal, so a failed native cleanup is retryable
  * without releasing any selector twice. */
 for(size_t i=0;i<scene->saved_texture_count;i++) {
  int32_t id=scene->saved_texture_cache[i].selector;
  if(id>=0) {
   if(!ssx3_renderer_texture_remove(renderer,(unsigned)id))return 0;
   scene->saved_texture_cache[i].selector=-1;
  }
 }
 destroy_scene_storage(scene);*slot=NULL;return 1;
}

int ssx3_menu_scene_lifetime_actor_stop_continue(struct ssx3_menu_scene_lifetime **slot,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!slot)return EINVAL;
 if(!*slot){out->completed=1;return 0;}
 struct ssx3_menu_scene_lifetime *owner=*slot;struct ssx3_runtime_cancel *c=&owner->actor_stop;ssx3_runtime_cancel_begin(c,0);
 if(atomic_load_explicit(&owner->actor_stopped,memory_order_acquire))return ssx3_runtime_cancel_pending(c,out,EINVAL);
 atomic_store_explicit(&owner->actor_retiring,1,memory_order_release);
 while(owner->texture_position<owner->scene->saved_texture_count){
  int32_t id=owner->scene->saved_texture_cache[owner->texture_position].selector;
  if(id>=0){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_renderer_texture_remove_on_source_continue(owner->renderer,(unsigned)id,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);}
  ++owner->texture_position;
 }
 int e=ssx3_runtime_cancel_complete(c,out);atomic_store_explicit(&owner->actor_stopped,1,memory_order_release);
 ssx3_menu_scene_lifetime_release(slot);return e;
}
int ssx3_menu_scene_lifetime_dispose_unpublished_continue(struct ssx3_menu_mesh_scene **slot,struct ssx3_renderer *renderer,int *cleanup_error,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!slot||!renderer||!cleanup_error)return EINVAL;out->cleanup_error=*cleanup_error;
 if(!*slot){out->completed=1;return out->cleanup_error;}
 struct ssx3_menu_mesh_scene *scene=*slot;
 for(size_t i=0;i<scene->saved_texture_count;i++){int32_t id=scene->saved_texture_cache[i].selector;
  if(id>=0){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_renderer_texture_remove_on_source_continue(renderer,(unsigned)id,&child);
   if(child.cleanup_error&&!*cleanup_error)*cleanup_error=child.cleanup_error;out->cleanup_error=*cleanup_error;
   if(!child.completed)return e?e:EBUSY;scene->saved_texture_cache[i].selector=-1;}
 }
 destroy_scene_storage(scene);*slot=NULL;out->completed=1;return out->cleanup_error;
}
