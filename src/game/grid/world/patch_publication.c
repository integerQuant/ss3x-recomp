#include "grid/world/patch_publication.h"
#include <string.h>
#include <stddef.h>
#include "services/numeric/renderer_numeric.h"
static void patch_box(struct ssx3_scene_spatial_box *box,
 const struct ssx3_renderer_grid_patch *patch)
{
 memcpy(box->minimum,patch->geometry.minimum,3*sizeof(float));
 memcpy(box->maximum,patch->geometry.maximum,3*sizeof(float));
 box->minimum[3]=1.0f;box->maximum[3]=1.0f;
}
/* 1A4890 records the use before 1A69A0 modifies the texture selector and
 * inserts this very object into spatial list 1. The caller retains any
 * partially created object and pending claim across a real native failure. */
int ssx3_grid_patch_publish(struct ssx3_world_resource_pending *pending,
 struct ssx3_scene_spatial_owner *spatial,struct ssx3_renderer_grid_patch **patch,
 const void *bytes,size_t size,uint16_t texture_base)
{
 if(!pending||!pending->active||pending->kind!=1||!spatial||!patch)return 0;
 if(!pending->recorded&&!ssx3_world_resource_begin_publish(pending))return 0;
 if(!*patch&&!ssx3_renderer_grid_patch_create(patch,bytes,size,texture_base))return 0;
 if(!(*patch)->spatial_registered) {
  struct ssx3_scene_spatial_box box;patch_box(&box,*patch);
  if(!ssx3_scene_spatial_insert(spatial->roots,&(*patch)->spatial,1,&box))return 0;
  (*patch)->spatial_registered=1;
 }
 if(!ssx3_world_resource_finish_publish(pending,*patch,0))return 0;
 *patch=NULL;return 1;
}
/* 1A6489 -> 6B1D0 increments the spatial revision before removal, even
 * though insertion through 6B170 does not. */
int ssx3_grid_patch_retire(struct ssx3_scene_spatial_owner *spatial,
 struct ssx3_renderer_grid_patch **patch)
{
 if(!spatial||!patch||!*patch||!(*patch)->spatial_registered)return 0;
 struct ssx3_scene_spatial_box box;patch_box(&box,*patch);
 ++spatial->revision;
 if(!ssx3_scene_spatial_remove(spatial->roots,&(*patch)->spatial,1,&box))return 0;
 (*patch)->spatial_registered=0;
 ssx3_renderer_grid_patch_stop(*patch);
 ssx3_renderer_grid_patch_release(patch);return 1;
}

/* Source 1F3AF0 checks query-minimum against object-maximum, then
 * query-maximum against object-minimum for each coordinate in order. */
static int patch_intersects(const struct ssx3_scene_spatial_box *box,
 const struct ssx3_renderer_grid_patch *patch)
{
 for(unsigned i=0;i<3;i++) {
  enum ssx3_numeric_order a=ssx3_native_original_compare_f32(box->minimum[i],patch->geometry.maximum[i]);
  if(a==SSX3_NUM_GREATER||a==SSX3_NUM_UNORDERED)return 0;
  enum ssx3_numeric_order b=ssx3_native_original_compare_f32(box->maximum[i],patch->geometry.minimum[i]);
  if(b==SSX3_NUM_LESS||b==SSX3_NUM_UNORDERED)return 0;
 }
 return 1;
}
void ssx3_grid_patch_collect_intersecting(struct ssx3_renderer_grid_patch **out,
 size_t *count,const struct ssx3_scene_spatial_node *node,const struct ssx3_scene_spatial_box *box)
{
 for(struct ssx3_scene_spatial_item *item=node->items[1];item;item=item->next) {
  struct ssx3_renderer_grid_patch *patch=(struct ssx3_renderer_grid_patch *)
   ((char *)item - offsetof(struct ssx3_renderer_grid_patch,spatial));
  if(patch_intersects(box,patch))out[(*count)++]=patch;
 }
 for(unsigned i=0;i<8;i++)if(node->children[i])
  ssx3_grid_patch_collect_intersecting(out,count,node->children[i],box);
}

/* 1A4950 owns the use count. Once it transfers the last object, keep that
 * actual object until 1A6489's spatial removal has really completed. */
int ssx3_grid_patch_release_use(struct ssx3_world_resource_collection *collection,
 uint32_t index,struct ssx3_scene_spatial_owner *spatial,
 struct ssx3_grid_patch_retirement *retirement)
{
 if(!collection||!spatial||!retirement)return 0;
 if(!retirement->patch) {
  void *removed=NULL;int empty=0;
  if(!ssx3_world_resource_release(collection,1,index,&removed,&empty))return 0;
  if(empty)return 1;
  if(!removed)return 1;
  retirement->patch=removed;
 }
 return ssx3_grid_patch_retire(spatial,&retirement->patch);
}

/* 1A4EC0 claims the actual collection slot and records an existing use
 * without rerunning 1A69A0. A new slot records its use before dispatch. */
int ssx3_grid_patch_load(struct ssx3_grid_patch_load *load,
 struct ssx3_world_resource_collection *collection,struct ssx3_world_resource_uses *uses,
 struct ssx3_scene_spatial_owner *spatial,uint32_t selector,
 const void *bytes,size_t size,uint16_t texture_base)
{
 if(!load||!collection||!uses||!spatial)return 0;
 if(!load->pending.active) {
  if(load->patch)return 0;
  enum ssx3_world_claim_result result=ssx3_world_resource_claim(collection,uses,
   &load->pending,1,selector);
  if(result==SSX3_WORLD_CLAIM_EXISTING)return 1;
  if(result!=SSX3_WORLD_CLAIM_NEW)return 0;
 } else if(load->pending.collection!=collection||load->pending.uses!=uses||
           load->pending.selector!=selector||load->pending.kind!=1)return 0;
 return ssx3_grid_patch_publish(&load->pending,spatial,&load->patch,bytes,size,texture_base);
}

int ssx3_grid_patch_load_close(struct ssx3_grid_patch_load *load,
 struct ssx3_scene_spatial_owner *spatial)
{
 if(!load||!spatial)return 0;
 if(load->patch) {
  if(load->patch->spatial_registered) {
   if(!ssx3_grid_patch_retire(spatial,&load->patch))return 0;
  } else ssx3_renderer_grid_patch_release(&load->patch);
 }
 if(load->pending.active) {
  if(load->pending.recorded) {
   if(!ssx3_world_resource_abandon_recorded(&load->pending))return 0;
  } else ssx3_world_resource_abort(&load->pending);
 }
 return 1;
}

int ssx3_grid_patch_retire_last_use(struct ssx3_world_resource_uses *uses,
 struct ssx3_renderer_grid_scene *scene,struct ssx3_world_resource_collection *shared,
 struct ssx3_scene_spatial_owner *spatial,struct ssx3_grid_patch_retirement *retirement)
{
 if(!uses||!scene||!spatial||!retirement)return 0;
 const struct ssx3_world_resource_use *use=ssx3_world_uses_last(uses);
 if(!use||use->kind!=1)return 0;
 struct ssx3_world_resource_collection *collection;
 if(use->collection==0xff)collection=shared;
 else {if(use->collection>=scene->category_count)return 0;collection=scene->categories[use->collection];}
 if(!collection)return 0;
 if(!ssx3_grid_patch_release_use(collection,use->index,spatial,retirement))return 0;
 return ssx3_world_uses_consume_last(uses);
}
