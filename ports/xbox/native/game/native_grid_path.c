#include "native_grid_path.h"
#include "native_grid_actor_process.h"
#include "native_grid_world.h"
#include <stdint.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float f32(const unsigned char *p)
{uint32_t bits=u32(p);float v;memcpy(&v,&bits,sizeof v);return v;}
static void destroy_path(void *owner)
{struct ssx3_grid_path *p=owner;free(p->nodes);free(p);}
void ssx3_grid_path_initialize_owned(struct ssx3_grid_path *p)
{p->lifetime.references=1;p->lifetime.destroy=destroy_path;p->lifetime.owner=p;}
int ssx3_grid_path_open(struct ssx3_grid_path *p,const void *data,size_t size,struct ssx3_scene_spatial_owner *scene)
{
 if(!p||!data||!scene||p->nodes||p->registered||size<0x30)return 0;
 const unsigned char *b=data;int32_t signed_count;uint32_t raw=u32(b+0x20);memcpy(&signed_count,&raw,4);
 size_t count=signed_count>0?(size_t)signed_count:0;
 if(count>(size-0x30)/0x90)return 0;
 memcpy(p->header,b,0x30);p->count=count;
 uint32_t field=u32(b+0x28);memcpy(&p->metadata_high,&field,4);
 field=u32(b+0x1c);memcpy(&p->metadata_packed,&field,4);
 if(count){p->nodes=calloc(count,sizeof *p->nodes);if(!p->nodes)return 0;}
 for(size_t i=0;i<count;i++){
  struct ssx3_grid_path_node *n=&p->nodes[i];const unsigned char *r=b+0x30+i*0x90;
  memcpy(n->serialized,r,0x90);n->spatial.kind=1;n->spatial.lifetime=&p->lifetime;
  for(unsigned k=0;k<16;k++)n->coefficients[k]=f32(r+0x10+4*k);
  for(unsigned k=0;k<4;k++)n->parameter_coefficients[k]=f32(r+0x50+4*k);
  n->distance_start=f32(r+0x84);n->distance_length=f32(r+0x0c);
  /* 1A7030 tests the original count before LEA; every positive count,
   * including one, relocates both links and publishes the owning path. */
  n->owner=p;n->previous=u32(r+0x60)==UINT32_MAX?NULL:&p->nodes[(i+count-1)%count];
  n->next=u32(r+0x64)==UINT32_MAX?NULL:&p->nodes[(i+1)%count];
  for(unsigned k=0;k<3;k++){n->box.minimum[k]=f32(r+0x6c+k*4);n->box.maximum[k]=f32(r+0x78+k*4);}
  n->box.minimum[3]=n->box.maximum[3]=1.0f;
 }
 /* Original traversal follows next for count entries, so a missing interior
  * link cannot be admitted as a complete native path. */
 if(count>1)for(size_t i=0;i+1<count;i++)if(!p->nodes[i].next)return 0;
 for(size_t i=0;i<count;i++){
  if(!ssx3_scene_spatial_insert(scene->roots,&p->nodes[i].spatial,2,&p->nodes[i].box))return 0;
  p->nodes[i].registered=1;++p->registered;
 }
 p->ready=1;return 1;
}
int ssx3_grid_path_close(struct ssx3_grid_path **slot,struct ssx3_scene_spatial_owner *scene)
{
 if(!slot||!*slot||!scene)return 0;struct ssx3_grid_path *p=*slot;
 if(p->dynamic_borrowers||p->hidden_borrowers)return 0;
 while(p->retired<p->registered){struct ssx3_grid_path_node *n=&p->nodes[p->retired];
  if(n->registered){if(!p->removal_started){++scene->revision;p->removal_started=1;}
   if(!ssx3_scene_spatial_remove(scene->roots,&n->spatial,2,&n->box))return 0;
   n->registered=0;p->removal_started=0;}
  ++p->retired;
 }
 *slot=NULL;ssx3_scene_spatial_lifetime_release(&p->lifetime);return 1;
}

/* 1D7810 / 1D78B0: remove/reinsert the real path nodes, preserving
 * successful prefix when the native scene cannot complete an operation. */
static int hidden_path_advance(struct ssx3_grid_hidden_path_entry *e)
{
 struct ssx3_grid_path_node *n=e->path->count?e->path->nodes:NULL;
 for(size_t i=0;i<e->cursor;i++)n=n->next;
 while(e->cursor<e->path->count){
  if(!n)return ENODATA;
  if(e->operation==1){
   if(n->registered){if(!e->revision_started){++e->scene->revision;e->revision_started=1;}
    if(!ssx3_scene_spatial_remove(e->scene->roots,&n->spatial,2,&n->box))return EIO;n->registered=0;e->revision_started=0;}
  }else if(!n->registered){if(!ssx3_scene_spatial_insert(e->scene->roots,&n->spatial,2,&n->box))return ENOMEM;n->registered=1;}
  ++e->cursor;n=n->next;
 }
 e->cursor=0;
 if(e->operation==2){--e->path->hidden_borrowers;ssx3_scene_spatial_lifetime_release(&e->path->lifetime);memset(e,0,sizeof *e);}
 else e->operation=0;
 return 0;
}
int ssx3_grid_hidden_path_set(struct ssx3_grid_hidden_paths *owner,uint32_t handle,struct ssx3_grid_path *path,struct ssx3_scene_spatial_owner *scene,unsigned mode)
{
 if(!owner||mode>1)return EINVAL;
 if(owner->restoring)return EBUSY;
 struct ssx3_grid_hidden_path_entry *free_slot=NULL,*found=NULL;
 for(unsigned i=0;i<128;i++){struct ssx3_grid_hidden_path_entry *e=&owner->entries[i];
  if(e->path&&e->handle==handle){found=e;break;}if(!e->path&&!free_slot)free_slot=e;}
 if(found){
  if(found->operation){if((mode==0&&found->operation!=1)||(mode==1&&found->operation!=2))return EBUSY;return hidden_path_advance(found);}
  if(!mode)return 0;found->operation=2;return hidden_path_advance(found);
 }
 if(mode||!free_slot)return 0;
 if(!path||!scene||!path->ready||path->removal_started||path->retired)return ENODATA;
 /* Two logical handles for the same live path would make Source unlink an
  * already-unlinked intrusive node. Native lifetime cannot represent that. */
 if(path->hidden_borrowers)return ENOTSUP;
 struct ssx3_grid_path_node *node=path->count?path->nodes:NULL;
 for(size_t i=0;i<path->count;i++){if(!node||!node->registered)return ENOTSUP;node=node->next;}
 if(path->hidden_borrowers==SIZE_MAX||!ssx3_scene_spatial_lifetime_retain(&path->lifetime))return EOVERFLOW;
 ++path->hidden_borrowers;*free_slot=(struct ssx3_grid_hidden_path_entry){.handle=handle,.path=path,.scene=scene,.operation=1};
 return hidden_path_advance(free_slot);
}
int ssx3_grid_hidden_paths_retire_category(struct ssx3_grid_hidden_paths *owner,uint32_t category)
{
 if(!owner)return 0;if(owner->restoring)return EBUSY;
 for(unsigned i=0;i<128;i++){struct ssx3_grid_hidden_path_entry *e=&owner->entries[i];
  if(!e->path||(e->handle&255u)!=category)continue;
  if(e->operation==1){int error=hidden_path_advance(e);if(error)return error;}
  if(!e->operation)e->operation=2;
  int error=hidden_path_advance(e);if(error)return error;
 }
 return 0;
}
int ssx3_grid_hidden_paths_busy(const struct ssx3_grid_hidden_paths *owner)
{if(owner)for(unsigned i=0;i<128;i++)if(owner->entries[i].path)return 1;return 0;}

static void hidden_paths_destroy(void *owner){free(owner);}
int ssx3_grid_hidden_paths_open(struct ssx3_grid_hidden_paths **out,struct ssx3_grid_actor_process *actors)
{
 if(!out||!actors)return EINVAL;if(*out)return 0;
 struct ssx3_grid_hidden_paths *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 o->owner=out;o->lifetime=(struct ssx3_scene_spatial_lifetime){1,hidden_paths_destroy,o};
 o->actor.kind=SSX3_GRID_ACTOR_HIDDEN_PATHS;o->actor.hidden_paths=o;o->actor.lifetime=&o->lifetime;o->actor.bound=1;
 int e=ssx3_grid_actor_process_construct(actors,&o->actor,1,18);if(e){free(o);return e;}
 *out=o;return 0;
}
/* 1D7A80 is the actual class-18 actor destructor: restore every outstanding
 * path before unlinking the actor and clearing its process singleton. */
int ssx3_grid_hidden_paths_close(struct ssx3_grid_hidden_paths *o)
{
 if(!o||!o->owner||*o->owner!=o)return EINVAL;
 for(unsigned i=0;i<128;i++){struct ssx3_grid_hidden_path_entry *e=&o->entries[i];if(!e->path)continue;
  if(e->operation==1){int error=hidden_path_advance(e);if(error)return error;}
  if(!e->operation)e->operation=2;
  int error=hidden_path_advance(e);if(error)return error;
 }
 ssx3_grid_actor_process_detach(&o->actor);*o->owner=NULL;
 ssx3_scene_spatial_lifetime_release(&o->lifetime);return 0;
}

/* 1D77D0 writes the base type/flags and id followed by all slots, not
 * a compacted list. Reject an in-flight spatial operation: it has no Source
 * serializable equivalent. */
static void hidden_write32(unsigned char *p,uint32_t v)
{p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);p[2]=(unsigned char)(v>>16);p[3]=(unsigned char)(v>>24);}
int ssx3_grid_hidden_paths_write_stream(const struct ssx3_grid_hidden_paths *o,void *data,size_t size,size_t *written)
{
 if(!o||!data||!written||!o->actor.process||o->actor.source_class!=18)return EINVAL;
 *written=0;if(size<520)return EINVAL;if(o->restoring)return EBUSY;
 for(unsigned i=0;i<128;i++)if(o->entries[i].operation)return EBUSY;
 unsigned char *b=data;hidden_write32(b,18u|((uint32_t)o->actor.source_flags<<16));
 hidden_write32(b+4,o->actor.source_id);
 for(unsigned i=0;i<128;i++)hidden_write32(b+8+4*i,o->entries[i].path?o->entries[i].handle:UINT32_MAX);
 *written=520;return 0;
}
static struct ssx3_grid_path *hidden_resolve(struct ssx3_grid_world *w,uint32_t handle)
{
 unsigned category=(uint8_t)handle;size_t index=handle>>8;
 struct ssx3_world_resource_collection *c=category==255?w->shared:
  category<w->category_count?w->categories[category]:NULL;
 return c&&c->slots[8]&&index<c->count[8]?c->slots[8][index].object:NULL;
}
int ssx3_grid_hidden_paths_restore_continue(struct ssx3_grid_hidden_paths *o,struct ssx3_grid_world *w)
{
 if(!o||!w||!w->spatial_owner||!o->restoring||o->restore_world!=w)return EINVAL;
 while(o->restore_cursor<128){size_t i=o->restore_cursor;uint32_t h=o->restore_handles[i];
  if(h!=UINT32_MAX){struct ssx3_grid_path *p=hidden_resolve(w,h);if(!p)return ENODATA;
   struct ssx3_grid_hidden_path_entry *entry=&o->entries[i];
   if(!entry->path){
    /* Use the real hide operation, then retain Source's exact slot position. */
    o->restoring=0;int e=ssx3_grid_hidden_path_set(o,h,p,w->spatial_owner,0);o->restoring=1;
    for(size_t j=0;j<128;j++)if(o->entries[j].path&&o->entries[j].handle==h){
     if(j!=i){o->entries[i]=o->entries[j];memset(&o->entries[j],0,sizeof o->entries[j]);}break;}
    if(e)return e;
   }else if(entry->operation){int e=hidden_path_advance(entry);if(e)return e;}
  }
  ++o->restore_cursor;
 }
 o->restoring=0;o->restore_world=NULL;return 0;
}
int ssx3_grid_hidden_paths_restore_stream(struct ssx3_grid_hidden_paths **out,struct ssx3_grid_actor_process *actors,
 struct ssx3_grid_world *world,unsigned bucket,const void *data,size_t size,size_t *consumed)
{
 if(!out||*out||!actors||!world||!world->spatial_owner||!data||!consumed)return EINVAL;
 if(world->closing)return EBUSY;
 *consumed=0;if(size<520)return EINVAL;const unsigned char *b=data;uint32_t type=u32(b),id=u32(b+4);
 if((type&0xffffu)!=18)return EINVAL;
 /* Original dereferences handles directly. Refuse missing/aliased paths before
  * admission rather than manufacturing a path or unlinking it twice. */
 for(unsigned i=0;i<128;i++){uint32_t h=u32(b+8+4*i);if(h==UINT32_MAX)continue;
  struct ssx3_grid_path *p=hidden_resolve(world,h);if(!p||!p->ready||p->retired||p->removal_started)return ENODATA;
  if(p->hidden_borrowers)return ENOTSUP;
  for(unsigned j=0;j<i;j++){uint32_t prior=u32(b+8+4*j);if(prior!=UINT32_MAX&&hidden_resolve(world,prior)==p)return ENOTSUP;}
  struct ssx3_grid_path_node *n=p->count?p->nodes:NULL;
  for(size_t j=0;j<p->count;j++){if(!n||!n->registered)return ENOTSUP;n=n->next;}
 }
 struct ssx3_grid_hidden_paths *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 o->owner=out;o->lifetime=(struct ssx3_scene_spatial_lifetime){1,hidden_paths_destroy,o};
 o->actor.kind=SSX3_GRID_ACTOR_HIDDEN_PATHS;o->actor.hidden_paths=o;o->actor.lifetime=&o->lifetime;o->actor.bound=1;
 int e=ssx3_grid_actor_process_restore(actors,&o->actor,bucket,18,id);if(e){free(o);return e;}
 o->actor.source_flags=(unsigned short)(type>>16);
 for(unsigned i=0;i<128;i++)o->restore_handles[i]=u32(b+8+4*i);
 o->restoring=1;o->restore_world=world;*out=o;*consumed=520;
 return ssx3_grid_hidden_paths_restore_continue(o,world);
}
