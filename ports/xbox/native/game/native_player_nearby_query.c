#include "native_player_nearby_query.h"
#include "native_scene_light_region.h"
#include "native_grid_object.h"
#include "native_grid_dynamic_object_pool.h"
#include "native_grid_actor_binding.h"
#include "native_grid_class4_owner.h"
#include "native_grid_class14_owner.h"
#include "native_grid_class0_owner.h"
#include "native_grid_class5_owner.h"
#include "native_grid_class9_owner.h"
#include "native_grid_basic_owner.h"
#include "native_grid_class4_attachments.h"
#include "native_grid_class4_controller.h"
int ssx3_grid_class4_controller_bounds(struct ssx3_grid_class4_controller *,const struct ssx3_scene_spatial_box **);
#include "native_renderer_grid_cache.h"
#include "native_renderer_numeric.h"
#include "native_scene_light_weight.h"
#include <errno.h>
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
struct temporary {struct ssx3_grid_object *objects[64];struct ssx3_renderer_grid_patch *patches[64];
 struct ssx3_scene_spatial_item *other[512];size_t count[3];const struct ssx3_scene_spatial_box *bounds;};
static int add_size(size_t *value,size_t amount)
{if(SIZE_MAX-*value<amount)return EOVERFLOW;*value+=amount;return 0;}
static int count_node(const struct ssx3_scene_spatial_node *node,size_t sizes[3])
{
 for(unsigned k=0;k<3;k++)for(const struct ssx3_scene_spatial_item *p=node->items[k];p;p=p->next)
  if(add_size(&sizes[k],1))return EOVERFLOW;
 for(unsigned k=0;k<8;k++)if(node->children[k]){int e=count_node(node->children[k],sizes);if(e)return e;}
 return 0;
}
static int add_object(struct temporary *out,struct ssx3_grid_object *object)
{
 size_t at=out->count[0];int e=add_size(&out->count[0],1);if(e)return e;
 if(at<64)out->objects[at]=object;return 0;
}
static int add_patch(struct temporary *out,struct ssx3_renderer_grid_patch *patch)
{
 size_t at=out->count[1];int e=add_size(&out->count[1],1);if(e)return e;
 if(at<64)out->patches[at]=patch;return 0;
}
static int add_other(struct temporary *out,struct ssx3_scene_spatial_item *item)
{
 size_t at=out->count[2];int e=add_size(&out->count[2],1);if(e)return e;
 if(at<512)out->other[at]=item;return 0;
}
static int intersects(const struct ssx3_scene_spatial_box *q,const float *lo,const float *hi)
{
 for(unsigned i=0;i<3;i++){
  enum ssx3_numeric_order a=ssx3_native_original_compare_f32(q->minimum[i],hi[i]);
  if(a==SSX3_NUM_GREATER||a==SSX3_NUM_UNORDERED)return 0;
  enum ssx3_numeric_order b=ssx3_native_original_compare_f32(q->maximum[i],lo[i]);
  if(b==SSX3_NUM_LESS||b==SSX3_NUM_UNORDERED)return 0;
 }
 return 1;
}
static int contents(struct temporary *out,const struct ssx3_scene_spatial_node *node)
{
 int error=0;
 /* 1F3F00 executes lists 0, 1 and 2 in that order. */
 for(struct ssx3_scene_spatial_item *p=node->items[0];p;p=p->next){
  struct ssx3_grid_object *o=(void *)((char *)p - offsetof(struct ssx3_grid_object,spatial));
  if(p->kind&0x20u){if(intersects(out->bounds,o->box.minimum,o->box.maximum)){error=add_object(out,o);if(error)return error;}}
  else if(p->kind&0x40u){
   /* 1F3CC0: virtual +AC and +B0 use the live attachment controller. */
   struct ssx3_grid_actor *actor=o->actor;
   if(!actor)continue;if(!actor->bound)return EINVAL;
   if(actor->kind==SSX3_GRID_ACTOR_CLASS15&&actor->class15)continue; /* 1D69A0 */
   if(actor->kind==SSX3_GRID_ACTOR_DISABLED&&actor->disabled)continue;
   if(actor->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS&&actor->hidden_paths)continue;
   if(actor->kind==SSX3_GRID_ACTOR_CLASS9&&actor->class9){
    if(actor->class9->retiring)return EBUSY;if(actor->class9->failure)return actor->class9->failure;continue;}
   if(actor->kind==SSX3_GRID_ACTOR_CLASS5&&actor->class5){struct ssx3_grid_class5_actor *a=actor->class5;
    if(a->retiring)return EBUSY;if(a->failure)return a->failure;
    if(intersects(out->bounds,a->box.minimum,a->box.maximum)){error=add_object(out,o);if(error)return error;}continue;}
   if(actor->kind==SSX3_GRID_ACTOR_CLASS0&&actor->class0){struct ssx3_grid_class0_actor *a=actor->class0;
    if(a->retiring)return EBUSY;if(a->init_failure)return a->init_failure;if(a->controller_error)return a->controller_error;if(a->update_failure)return a->update_failure;
    if(!a->attachments||!a->attachments->controller)continue;
    const struct ssx3_scene_spatial_box *box=NULL;int e=ssx3_grid_class4_controller_bounds(a->attachments->controller,&box);if(e)return e;
    if(box&&intersects(out->bounds,box->minimum,box->maximum)){error=add_object(out,o);if(error)return error;}continue;}
   if(actor->kind==SSX3_GRID_ACTOR_CLASS14&&actor->class14){const struct ssx3_scene_spatial_box *box=NULL;
    int e=ssx3_grid_class14_bounds(actor->class14,&box);if(e)return e;if(!box)return ENODATA;
    if(intersects(out->bounds,box->minimum,box->maximum)){error=add_object(out,o);if(error)return error;}continue;}
   /* Rail virtual +AC is 1D69A0 false. */
   if(actor->rail&&(actor->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||actor->kind==SSX3_GRID_ACTOR_SPRING_RAIL))continue;
   struct ssx3_grid_class4_actor *base=actor->kind==SSX3_GRID_ACTOR_CLASS4?actor->class4:
    actor->kind==SSX3_GRID_ACTOR_BASIC&&actor->basic?&actor->basic->base:NULL;
   if(!base){fprintf(stderr,"PLAYER_NEARBY_ACTOR_UNBACKED handle=%08x kind=%d class=%u spatial=%08x\n",o->draw.lighting_subject.handle,(int)actor->kind,actor->source_class,p->kind);return ENOTSUP;}
   if(base->controller_error)return base->controller_error;
   if(base->update_failure)return base->update_failure;
   struct ssx3_grid_class4_attachments *attachments=base->attachments;
   if(attachments&&attachments->controller){
    const struct ssx3_scene_spatial_box *box=NULL;
    int e=ssx3_grid_class4_controller_bounds(attachments->controller,&box);if(e)return e;
    if(box&&intersects(out->bounds,box->minimum,box->maximum)){error=add_object(out,o);if(error)return error;}
   }
  }
 }
 for(struct ssx3_scene_spatial_item *p=node->items[1];p;p=p->next){
  struct ssx3_renderer_grid_patch *o=(void *)((char *)p - offsetof(struct ssx3_renderer_grid_patch,spatial));
  if(intersects(out->bounds,o->geometry.minimum,o->geometry.maximum)){error=add_patch(out,o);if(error)return error;}
 }
 for(struct ssx3_scene_spatial_item *p=node->items[2];p;p=p->next){error=add_other(out,p);if(error)return error;}
 return 0;
}
static int full(struct temporary *out,const struct ssx3_scene_spatial_node *node)
{
 int e=contents(out,node);if(e)return e;
 for(unsigned i=0;i<8;i++)if(node->children[i]&&(e=full(out,node->children[i])))return e;
 return 0;
}
static int32_t wrap(int32_t v,uint32_t mul,uint32_t add)
{uint32_t x;int32_t result;memcpy(&x,&v,4);x=x*mul+add;memcpy(&result,&x,4);return result;}
static int partial(struct temporary *out,const struct ssx3_scene_spatial_node *node,
 const struct ssx3_scene_spatial_cell *cell)
{
 int e=contents(out,node);if(e||cell->level==11)return e;
 struct ssx3_scene_spatial_cell child={wrap(cell->level,1,UINT32_MAX),wrap(cell->x,2,0),wrap(cell->y,2,0),wrap(cell->z,2,0)};
 uint32_t bits=((uint32_t)child.level+127u)<<23;float scale;memcpy(&scale,&bits,4);
 float lo[3][2],hi[3][2];int overlap[3][2],inside[3][2];int32_t origin[3]={child.x,child.y,child.z};
 for(unsigned a=0;a<3;a++){
  float c0=ssx3_native_original_i32_f32(origin[a]);
  lo[a][0]=ssx3_native_original_sub_mul_f32(c0,0x1.99999ap-3f,scale);
  float c1=ssx3_native_original_i32_f32(wrap(origin[a],1,1));
  hi[a][0]=ssx3_native_original_add_mul_f32(c1,0x1.99999ap-3f,scale);
  overlap[a][0]=ssx3_native_original_compare_f32(out->bounds->minimum[a],hi[a][0])==SSX3_NUM_LESS&&
   ssx3_native_original_compare_f32(lo[a][0],out->bounds->maximum[a])==SSX3_NUM_LESS;
  lo[a][1]=ssx3_native_original_sub_mul_f32(c1,0x1.99999ap-3f,scale);
  float c2=ssx3_native_original_i32_f32(wrap(origin[a],1,2));
  hi[a][1]=ssx3_native_original_add_mul_f32(c2,0x1.99999ap-3f,scale);
  overlap[a][1]=ssx3_native_original_compare_f32(out->bounds->minimum[a],hi[a][1])==SSX3_NUM_LESS&&
   ssx3_native_original_compare_f32(lo[a][1],out->bounds->maximum[a])==SSX3_NUM_LESS;
  if(!overlap[a][0]&&!overlap[a][1])return 0;
 }
 for(unsigned a=0;a<3;a++)for(unsigned b=0;b<2;b++)inside[a][b]=
  ssx3_native_original_compare_f32(out->bounds->minimum[a],lo[a][b])==SSX3_NUM_LESS&&
  ssx3_native_original_compare_f32(hi[a][b],out->bounds->maximum[a])==SSX3_NUM_LESS;
 static const unsigned order[8]={0,1,3,2,6,7,5,4};
 for(unsigned i=0;i<8;i++){
  unsigned n=order[i],x=(n>>2)&1,y=(n>>1)&1,z=n&1;const struct ssx3_scene_spatial_node *next=node->children[n];
  if(!next||!overlap[0][x]||!overlap[1][y]||!overlap[2][z])continue;
  if(inside[0][x]&&inside[1][y]&&inside[2][z])e=full(out,next);
  else {struct ssx3_scene_spatial_cell c={child.level,wrap(child.x,1,x),wrap(child.y,1,y),wrap(child.z,1,z)};e=partial(out,next,&c);}
  if(e)return e;
 }
 return 0;
}
static void release_owned(struct ssx3_player_nearby_query *q)
{
 for(int32_t i=0;i<q->object_count;i++){
  if(q->object_query_owned[i])ssx3_grid_object_query_release(q->objects[i]);
  if(q->object_lifetimes[i])ssx3_scene_spatial_lifetime_release(q->object_lifetimes[i]);
  if(q->actor_lifetimes[i])ssx3_scene_spatial_lifetime_release(q->actor_lifetimes[i]);
  q->object_query_owned[i]=0;q->object_lifetimes[i]=q->actor_lifetimes[i]=NULL;
 }
 for(int32_t i=0;i<q->patch_count;i++){
  struct ssx3_renderer_grid_patch *patch=q->patches[i];ssx3_renderer_grid_patch_release(&patch);
 }
 for(int32_t i=0;i<q->other_count;i++)ssx3_scene_spatial_lifetime_release(q->other[i]->lifetime);
 q->object_count=q->patch_count=q->other_count=0;
}
static int valid_counts(const struct ssx3_player_nearby_query *q)
{
 if(!q||!q->scene)return EINVAL;
 if(q->object_count<0||q->patch_count<0||q->other_count<0)return ENODATA;
 if(q->object_count>64||q->patch_count>64||q->other_count>512)return EOVERFLOW;
 return 0;
}
int ssx3_player_nearby_functional(const struct ssx3_player_nearby_query *q)
{
 int e=valid_counts(q);if(e)return e;if(!q->functional_active)return EBUSY;
 if(q->fresh_active&&q->revision!=q->scene->revision)return ESTALE;
 for(int32_t i=0;i<q->object_count;i++)if(!q->objects[i]||!q->object_query_owned[i])return ENODATA;
 return 0;
}
int ssx3_player_nearby_begin_fresh(struct ssx3_player_nearby_query *q,struct ssx3_grid_dynamic_object_pool *pool,const struct ssx3_scene_spatial_box *bounds)
{
 if(!q||!q->scene||!bounds)return EINVAL;
 if(q->functional_active)return EBUSY;
 for(unsigned i=0;i<3;i++)if(!isfinite(bounds->minimum[i])||!isfinite(bounds->maximum[i])||bounds->minimum[i]>bounds->maximum[i])return EINVAL;
 int e=ssx3_player_nearby_refresh(q,bounds);if(e)return e;
 int rebuilt=0;e=ssx3_player_nearby_begin(q,pool,bounds,&rebuilt);if(e)return e;
 q->fresh_active=1;
 if(q->revision!=q->scene->revision){e=ssx3_player_nearby_complete(q,pool);return e?e:ESTALE;}
 return 0;
}
int ssx3_player_nearby_functional_member(const struct ssx3_player_nearby_query *q,const struct ssx3_grid_object *object)
{
 if(!q||!object||!q->functional_active||q->object_count<0||q->object_count>64)return 0;
 for(int32_t i=0;i<q->object_count;i++)if(q->object_query_owned[i]&&q->objects[i]==object)return 1;
 return 0;
}
int ssx3_player_nearby_begin(struct ssx3_player_nearby_query *q,struct ssx3_grid_dynamic_object_pool *pool,const struct ssx3_scene_spatial_box *bounds,int *refreshed)
{
 if(!refreshed)return EINVAL;*refreshed=0;
 int e=valid_counts(q);if(e)return e;if(q->functional_active)return ssx3_player_nearby_functional(q);
 if(!bounds)return EINVAL;
 int refresh=q->revision!=q->scene->revision;
 for(int32_t i=0;!refresh&&i<q->object_count;i++){
  struct ssx3_grid_object *object=q->objects[i];if(!object)return ENODATA;
  if(!object->registered)refresh=1;
  else if(!q->object_query_owned[i]){
   if(!pool||!pool->slots)return ENODATA;
   if(!q->object_lifetimes[i]||q->object_lifetimes[i]!=object->spatial.lifetime||
      (object->actor&&q->actor_lifetimes[i]!=object->actor->lifetime)||
      ssx3_grid_dynamic_object_find(pool,object->draw.lighting_subject.handle)!=object)refresh=1;
  }
 }
 if(refresh){e=ssx3_player_nearby_refresh(q,bounds);if(e)return e;*refreshed=1;}
 uint8_t acquired[64]={0};
 for(int32_t i=0;i<q->object_count;i++){
  struct ssx3_grid_object *object=q->objects[i];if(!object){e=ENODATA;goto fail;}
  if(!object->registered){e=ESTALE;goto fail;}
  if(q->object_query_owned[i])continue;
  if(!pool||!pool->slots){e=ENODATA;goto fail;}
  if(!q->object_lifetimes[i]||q->object_lifetimes[i]!=object->spatial.lifetime||
     (object->actor&&q->actor_lifetimes[i]!=object->actor->lifetime)||
     ssx3_grid_dynamic_object_find(pool,object->draw.lighting_subject.handle)!=object||!object->registered){e=ESTALE;goto fail;}
  if(!ssx3_grid_object_query_retain(object)){e=EBUSY;goto fail;}acquired[i]=1;
 }
 for(int32_t i=0;i<q->object_count;i++)if(acquired[i]){
  q->object_query_owned[i]=1;
  struct ssx3_scene_spatial_lifetime *object=q->object_lifetimes[i],*actor=q->actor_lifetimes[i];
  q->object_lifetimes[i]=q->actor_lifetimes[i]=NULL;
  ssx3_scene_spatial_lifetime_release(object);if(actor)ssx3_scene_spatial_lifetime_release(actor);
 }
 q->functional_active=1;return 0;
fail:
 for(int32_t i=0;i<q->object_count;i++)if(acquired[i])ssx3_grid_object_query_release(q->objects[i]);
 return e;
}
int ssx3_player_nearby_complete(struct ssx3_player_nearby_query *q,struct ssx3_grid_dynamic_object_pool *pool)
{
 int e=valid_counts(q);if(e)return e;
 if(!pool||!pool->slots){
  for(int32_t i=0;i<q->object_count;i++)if(!q->objects[i]||(!q->object_query_owned[i]&&!q->object_lifetimes[i]))return ENODATA;
  q->functional_active=0;q->fresh_active=0;return 0;
 }
 struct ssx3_scene_spatial_lifetime *objects[64]={0},*actors[64]={0};
 for(int32_t i=0;i<q->object_count;i++){
  struct ssx3_grid_object *object=q->objects[i];if(!object){e=ENODATA;goto fail;}
  if(!q->object_query_owned[i]||ssx3_grid_dynamic_object_find(pool,object->draw.lighting_subject.handle)!=object)continue;
  struct ssx3_scene_spatial_lifetime *life=object->spatial.lifetime,*actor=object->actor?object->actor->lifetime:NULL;
  if(!life||(object->actor&&!actor)){e=ENODATA;goto fail;}
  if(!ssx3_scene_spatial_lifetime_retain(life)){e=EOVERFLOW;goto fail;}objects[i]=life;
  if(actor){if(!ssx3_scene_spatial_lifetime_retain(actor)){e=EOVERFLOW;goto fail;}actors[i]=actor;}
 }
 for(int32_t i=0;i<q->object_count;i++)if(objects[i]){
  struct ssx3_scene_spatial_lifetime *old_object=q->object_lifetimes[i],*old_actor=q->actor_lifetimes[i];
  q->object_lifetimes[i]=objects[i];q->actor_lifetimes[i]=actors[i];q->object_query_owned[i]=0;
  ssx3_grid_object_query_release(q->objects[i]);
  if(old_object)ssx3_scene_spatial_lifetime_release(old_object);if(old_actor)ssx3_scene_spatial_lifetime_release(old_actor);
 }
 q->functional_active=0;q->fresh_active=0;return 0;
fail:
 for(int32_t i=0;i<q->object_count;i++){
  if(objects[i])ssx3_scene_spatial_lifetime_release(objects[i]);if(actors[i])ssx3_scene_spatial_lifetime_release(actors[i]);
 }
 return e;
}
int ssx3_player_nearby_open(struct ssx3_player_nearby_query *q,struct ssx3_scene_spatial_owner *scene)
{
 if(!q||!scene)return EINVAL;
 if(q->scene)return EBUSY;
 if(scene->query_owners==SIZE_MAX)return EOVERFLOW;
 memset(q,0,sizeof *q);q->scene=scene;
 q->object_count=q->patch_count=q->other_count=-1;
 ++scene->query_owners;return 0;
}
void ssx3_player_nearby_close(struct ssx3_player_nearby_query *q)
{
 if(!q||!q->scene)return;
 release_owned(q);--q->scene->query_owners;q->scene=NULL;q->functional_active=0;q->fresh_active=0;
}
int ssx3_player_nearby_refresh(struct ssx3_player_nearby_query *q,const struct ssx3_scene_spatial_box *bounds)
{
 if(!q||!q->scene||!bounds)return EINVAL;
 struct ssx3_scene_spatial_owner *scene=q->scene;uint32_t revision=scene->revision;
 int error=0;struct temporary t={0};t.bounds=bounds;
 for(unsigned i=0;!error&&i<8;i++)if(scene->roots[i].node){
  const struct ssx3_scene_spatial_root *root=&scene->roots[i];
  enum ssx3_scene_spatial_relation relation=ssx3_scene_spatial_classify(&root->cell,bounds);
  if(relation==SSX3_SCENE_SPATIAL_INSIDE)error=full(&t,root->node);
  else if(relation==SSX3_SCENE_SPATIAL_PARTIAL)error=partial(&t,root->node,&root->cell);
 }
 if(!error&&(t.count[0]>64||t.count[1]>64||t.count[2]>512)){
  size_t sizes[3]={0,0,0};
  for(unsigned i=0;i<8;i++)if(scene->roots[i].node){error=count_node(scene->roots[i].node,sizes);if(error)return error;}
  fprintf(stderr,"PLAYER_NEARBY_OVERFLOW selected=%zu/%zu/%zu total=%zu/%zu/%zu revision=%u bounds=%g,%g,%g:%g,%g,%g\n",t.count[0],t.count[1],t.count[2],sizes[0],sizes[1],sizes[2],revision,bounds->minimum[0],bounds->minimum[1],bounds->minimum[2],bounds->maximum[0],bounds->maximum[1],bounds->maximum[2]);error=EOVERFLOW;
 }
 size_t held[3]={0,0,0};
 for(;!error&&held[0]<t.count[0];held[0]++)if(!ssx3_grid_object_query_retain(t.objects[held[0]])){error=EBUSY;break;}
 for(;!error&&held[1]<t.count[1];held[1]++)if(!ssx3_renderer_grid_patch_retain_new(t.patches[held[1]])){error=EBUSY;break;}
 for(;!error&&held[2]<t.count[2];held[2]++)if(!ssx3_scene_spatial_lifetime_retain(t.other[held[2]]->lifetime)){error=EBUSY;break;}
 if(!error&&q->fresh_active&&revision!=scene->revision)error=ESTALE;
 if(!error){
  release_owned(q);q->revision=revision;
  if(t.count[0]){memcpy(q->objects,t.objects,t.count[0]*sizeof *t.objects);memset(q->object_query_owned,1,t.count[0]);}
  if(t.count[1])memcpy(q->patches,t.patches,t.count[1]*sizeof *t.patches);
  if(t.count[2])memcpy(q->other,t.other,t.count[2]*sizeof *t.other);
  q->object_count=(int32_t)t.count[0];q->patch_count=(int32_t)t.count[1];q->other_count=(int32_t)t.count[2];
 } else {
  while(held[0])ssx3_grid_object_query_release(t.objects[--held[0]]);
  while(held[1]){struct ssx3_renderer_grid_patch *p=t.patches[--held[1]];ssx3_renderer_grid_patch_release(&p);}
  while(held[2])ssx3_scene_spatial_lifetime_release(t.other[--held[2]]->lifetime);
 }
 return error;
}
int ssx3_player_nearby_select_lights(const struct ssx3_player_nearby_query *q,
 const float position[4],const struct ssx3_scene_light *out[8])
{
 if(!q||!q->scene||!position||!out)return EINVAL;
 if(q->fresh_active&&q->revision!=q->scene->revision)return ESTALE;
 if(q->other_count<0)return ENODATA;
 const struct ssx3_scene_light *lights[512];uint32_t count=0;
 for(int32_t i=0;i<q->other_count;i++)if(q->other[i]->kind==6)
  lights[count++]=(const struct ssx3_scene_light *)((const char *)q->other[i]-offsetof(struct ssx3_scene_light,spatial));
 ssx3_scene_light_select_eight(lights,count,position,out);return 0;
}
