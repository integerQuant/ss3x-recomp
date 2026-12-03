#include "native_scene_light_region.h"
#include "native_renderer_numeric.h"
#include "native_scene_light_weight.h"
#include "native_scene_light_accumulate.h"
#include <stdlib.h>
#include <string.h>
void ssx3_scene_light_regions_initialize(struct ssx3_scene_light_regions *regions,
 struct ssx3_scene_spatial_owner *scene)
{
 for(unsigned i=0;i<8;i++) {
  struct ssx3_scene_light_region *r=&regions->slots[i];
  r->object_handle=UINT32_MAX;r->last_frame=0;
  r->query=scene&&scene->query_owners<SIZE_MAX?calloc(1,sizeof *r->query):NULL;
  if(r->query) {
   ++scene->query_owners;r->query->scene=scene;r->query->revision=0;
   r->query->first_count=-1;r->query->second_count=-1;r->query->all_count=-1;
  }
 }
}
void ssx3_scene_light_regions_close(struct ssx3_scene_light_regions *regions)
{
 for(unsigned i=0;i<8;i++) {struct ssx3_scene_region_query *q=regions->slots[i].query;
  if(q){for(int32_t j=0;j<q->all_count;j++)ssx3_scene_spatial_lifetime_release(q->all[j]->lifetime);
   --q->scene->query_owners;free(q->all);free(q->scratch);free(q->lights);free(q);}
  regions->slots[i].query=0;}
}
struct ssx3_scene_light_region *ssx3_scene_light_region_select(
 struct ssx3_scene_light_regions *regions,int32_t frame)
{
 uint32_t bits;int32_t oldest;
 memcpy(&bits,&frame,sizeof bits);++bits;memcpy(&oldest,&bits,sizeof oldest);
 struct ssx3_scene_light_region *selected=0;
 for(unsigned i=0;i<8;i++) {
  struct ssx3_scene_light_region *r=&regions->slots[i];
  if(r->object_handle==UINT32_MAX)return r;
  if(r->last_frame<oldest){oldest=r->last_frame;selected=r;}
 }
 return selected;
}
/* Count actual live list-2 entries before allocating capture backing. This
 * is an admission boundary, not a truncation or per-item history. */
static int count_node(const struct ssx3_scene_spatial_node *node,size_t *count)
{
 if(!node)return 1;
 for(const struct ssx3_scene_spatial_item *p=node->items[2];p;p=p->next){if(*count==SIZE_MAX)return 0;++*count;}
 for(unsigned i=0;i<8;i++)if(!count_node(node->children[i],count))return 0;
 return 1;
}
int ssx3_scene_region_query_update(struct ssx3_scene_region_query *query,
 const struct ssx3_scene_spatial_box *box)
{
 size_t required=0;for(unsigned i=0;i<8;i++)if(!count_node(query->scene->roots[i].node,&required))return 0;
 if(required>INT32_MAX||required>SIZE_MAX/sizeof *query->all||required>SIZE_MAX/sizeof *query->lights)return 0;
 struct ssx3_scene_spatial_item **items=query->scratch;size_t capacity=query->scratch_capacity;
 int new_items=required>capacity;
 if(new_items){items=malloc(required*sizeof *items);if(!items)return 0;capacity=required;}
 const struct ssx3_scene_light **lights=query->lights;size_t lights_capacity=query->lights_capacity;
 int new_lights=required>lights_capacity;
 if(new_lights){lights=malloc(required*sizeof *lights);if(!lights){if(new_items)free(items);return 0;}lights_capacity=required;}
 struct ssx3_scene_spatial_output output={items,0};
 ssx3_scene_spatial_query_roots(&output,query->scene->roots,box);
 size_t i=0;for(;i<output.count;i++)if(!ssx3_scene_spatial_lifetime_retain(items[i]->lifetime))break;
 if(i!=output.count){while(i)ssx3_scene_spatial_lifetime_release(items[--i]->lifetime);if(new_items)free(items);if(new_lights)free(lights);return 0;}
 for(int32_t j=0;j<query->all_count;j++)ssx3_scene_spatial_lifetime_release(query->all[j]->lifetime);
 if(new_items)free(query->scratch);
 query->scratch=query->all;query->scratch_capacity=query->capacity;
 query->all=items;query->capacity=capacity;
 if(new_lights){free(query->lights);query->lights=lights;query->lights_capacity=lights_capacity;}
 memcpy(&query->all_count,&output.count,sizeof output.count);
 query->revision=query->scene->revision;query->second_count=-1;query->first_count=-1;return 1;
}

/* 151C00: each boundary is strictly inside; FCOMP unordered declines. */
int ssx3_scene_light_region_contains(const struct ssx3_scene_light_region *region,
 const float position[3])
{
 for(unsigned i=0;i<3;i++) {
  if(ssx3_native_original_compare_f32(region->box.minimum[i],position[i])!=SSX3_NUM_LESS)return 0;
  if(ssx3_native_original_compare_f32(position[i],region->box.maximum[i])!=SSX3_NUM_LESS)return 0;
 }
 return 1;
}

/* 152692: ADDPS precedes SUBPS, then the real query consumes the box. */
int ssx3_scene_light_region_rebuild(struct ssx3_scene_light_region *region,
 const float position[4])
{
 if(!region->query)return 0;
 const float extent[4]={1000.0f,1000.0f,1000.0f,0.0f};
 float maximum[4],minimum[4];
 ssx3_native_sse_add4(maximum,position,extent);
 ssx3_native_sse_sub4(minimum,position,extent);
 memcpy(region->box.minimum,minimum,sizeof minimum);
 memcpy(region->box.maximum,maximum,sizeof maximum);
 return ssx3_scene_region_query_update(region->query,&region->box);
}

/* Query items are the actual embedded scene objects. The source filters kind 6
 * before treating an object as a light; preserve their query order. */
void ssx3_scene_light_region_apply(struct ssx3_quadratic_lighting *result,
 const struct ssx3_scene_light_region *region,const float position[3])
{
 const struct ssx3_scene_region_query *q=region->query;
 uint32_t n=0;
 uint32_t count=(uint32_t)q->all_count;
 for(uint32_t i=0;i<count;i++) {
  const struct ssx3_scene_spatial_item *item=q->all[i];
  if(item->kind==6)q->lights[n++]=(const struct ssx3_scene_light *)item;
 }
 ssx3_scene_lights_apply_four(result,q->lights,n,position);
}

