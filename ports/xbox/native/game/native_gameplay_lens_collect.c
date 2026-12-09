#include "native_gameplay_owner.h"
#include "native_gameplay_world_draw.h"
#include "native_grid_object.h"
#include "native_grid_curve_resource.h"
#include "native_renderer_grid_cache.h"
#include "native_gameplay_final_managers.h"
#include "native_gameplay_course.h"
#include "native_game_process_context.h"
#include "native_avalanche_owner.h"
#include <stddef.h>
#include <limits.h>
#include "native_gameplay_world.h"
#include "native_game_view_layout.h"
#include "native_game_view.h"
#include "native_grid_view_frustum.h"
#include "native_grid_occlusion_volume.h"
#include "native_grid_spatial_marker.h"
#include "native_renderer_internal.h"
#include "native_renderer_source.h"
#include "native_renderer_owner.h"
#include "native_renderer_matrix.h"
#include "native_renderer_numeric.h"
#include <errno.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <xmmintrin.h>
struct lens_group {const struct ssx3_scene_spatial_node *node;uint32_t mask;};
struct lens_groups {
 struct lens_group complete[512],partial[512];
 unsigned complete_count,partial_count;
 const struct ssx3_grid_occlusion_owner *occlusion;
 float matrix[16];
};
static int32_t signed_bits(uint32_t bits)
{int32_t value;memcpy(&value,&bits,4);return value;}
static float plane_dot(const float point[4],const float plane[4])
{
 __m128 a=_mm_loadu_ps(point),b=_mm_loadu_ps(plane);
 __asm__ volatile("mulps %1,%0":"+x"(a):"x"(b));
 b=_mm_shuffle_ps(a,a,0xb1);__asm__ volatile("addps %1,%0":"+x"(a):"x"(b));
 b=_mm_shuffle_ps(a,a,0x4e);__asm__ volatile("addps %1,%0":"+x"(a):"x"(b));
 return _mm_cvtss_f32(a);
}
static unsigned occlusion_relation(const struct ssx3_grid_occlusion_volume *volume,const float sphere[4])
{
 float center[4]={sphere[0],sphere[1],sphere[2],1.0f};unsigned partial=0;
 float negative=ssx3_native_original_negate_f32(sphere[3]);
 for(unsigned i=0;i<5;i++){
  const float *plane=i?volume->edge_planes[i-1]:volume->primary;
  float d=plane_dot(center,plane);
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(d,negative);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL)return 1;
  order=ssx3_native_original_compare_f32(d,sphere[3]);
  if(order==SSX3_NUM_LESS)partial=1;
 }
 return partial?2:0;
}
static float cell_scale(const struct ssx3_scene_spatial_cell *cell)
{
 uint32_t bits=((uint32_t)cell->level+127u)<<23;float scale;memcpy(&scale,&bits,4);return scale;
}
static void cell_bounds(const struct ssx3_scene_spatial_cell *cell,float low[3],float high[3])
{
 float scale=cell_scale(cell);int32_t coords[3]={cell->x,cell->y,cell->z};
 for(int i=2;i>=0;i--)low[i]=ssx3_native_original_sub_mul_f32(ssx3_native_original_i32_f32(coords[i]),0x1.99999ap-3f,scale);
 for(int i=2;i>=0;i--){uint32_t next;memcpy(&next,&coords[i],4);++next;
  high[i]=ssx3_native_original_add_mul_f32(ssx3_native_original_i32_f32(signed_bits(next)),0x1.99999ap-3f,scale);}
}
static void cell_sphere(const struct ssx3_scene_spatial_cell *cell,float sphere[4])
{
 float scale=cell_scale(cell);uint32_t radius_bits=0x3f9b3116u;float radius;memcpy(&radius,&radius_bits,4);
 sphere[3]=ssx3_native_original_mul_f32(scale,radius);
 int32_t coords[3]={cell->x,cell->y,cell->z};
 for(int i=2;i>=0;i--)sphere[i]=ssx3_native_original_add_mul_f32(ssx3_native_original_i32_f32(coords[i]),0.5f,scale);
}
static int collect_group(struct lens_groups *groups,const struct ssx3_scene_spatial_node *node,
 const struct ssx3_scene_spatial_cell *cell,uint32_t mask,int fully_visible)
{
 if(!node)return 0;float low[3],high[3],sphere[4];int visibility=0;
 if(!fully_visible){cell_bounds(cell,low,high);visibility=ssx3_native_box_visibility(low,high,groups->matrix);}
 if(mask)cell_sphere(cell,sphere);
 if(!fully_visible&&visibility==1)return 0;
 if(mask){
  for(unsigned i=0;i<groups->occlusion->selected_count;i++)if(mask&(1u<<i)){
   unsigned relation=occlusion_relation(groups->occlusion->candidates[i].volume,sphere);
   if(!relation)return 0;
   if(relation==1)mask&=~(1u<<i);
  }
 }
 if(fully_visible||visibility==0){if(groups->complete_count==512)return ERANGE;groups->complete[groups->complete_count++]=(struct lens_group){node,mask};fully_visible=1;}
 else {if(groups->partial_count==512)return ERANGE;groups->partial[groups->partial_count++]=(struct lens_group){node,mask};fully_visible=0;}
 if(cell->level==11)return 0;
 static const unsigned order[8]={0,4,6,2,3,7,5,1};
 for(unsigned i=0;i<8;i++){
  unsigned n=order[i];if(!node->children[n])continue;
  struct ssx3_scene_spatial_cell child={signed_bits((uint32_t)cell->level-1u),
   signed_bits((uint32_t)cell->x*2u+((n>>2)&1u)),signed_bits((uint32_t)cell->y*2u+((n>>1)&1u)),
   signed_bits((uint32_t)cell->z*2u+(n&1u))};
  int e=collect_group(groups,node->children[n],&child,mask,fully_visible);if(e)return e;
 }
 return 0;
}
static int sphere_blocked(const struct lens_groups *groups,uint32_t mask,const float sphere[4])
{
 float point[4]={sphere[0],sphere[1],sphere[2],1.0f};
 for(unsigned i=0;i<groups->occlusion->selected_count;i++)if(mask&(1u<<i)){
  const struct ssx3_grid_occlusion_volume *v=groups->occlusion->candidates[i].volume;unsigned inside=1;
  for(unsigned j=0;j<5;j++){
   enum ssx3_numeric_order order=ssx3_native_original_compare_f32(plane_dot(point,j?v->edge_planes[j-1]:v->primary),sphere[3]);
   if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL){inside=0;break;}
  }
  if(inside)return 1;
 }return 0;
}
static int surface_active(const struct ssx3_native_grid_actor *actor,unsigned section,int group,int *active)
{
 *active=0;if(group<0)return 0;
 if(!actor->sections.sections||section>=actor->descriptor.section_count||!actor->scheduler.groups||
  (unsigned)group>=actor->descriptor.group_count)return ENODATA;
 *active=actor->sections.sections[section].state==6&&actor->scheduler.groups[group].state==3;return 0;
}
void ssx3_native_gameplay_world_draw_end(struct ssx3_native_gameplay_world_draw *draw)
{
 if(!draw||!draw->active)return;
 while(draw->markers_held){struct ssx3_grid_spatial_marker *m=draw->markers[--draw->markers_held];ssx3_scene_spatial_lifetime_release(&m->lifetime);}
 for(unsigned bucket=0;bucket<2;bucket++){
  while(draw->curves_held[bucket]){struct ssx3_grid_curve_instance *c=draw->curves[bucket][--draw->curves_held[bucket]];ssx3_scene_spatial_lifetime_release(&c->lifetime);}
  while(draw->patches_held[bucket]){struct ssx3_renderer_grid_patch *p=draw->patches[bucket][--draw->patches_held[bucket]];ssx3_renderer_grid_patch_release(&p);}
  while(draw->objects_held[bucket])ssx3_grid_object_query_release(draw->objects[bucket][--draw->objects_held[bucket]]);
 }
 if(draw->world)--draw->world->frame_draw_borrowers;
 memset(draw,0,sizeof *draw);
}
static int world_draw_hold(struct ssx3_native_gameplay_world_draw *draw)
{
 if(draw->world->frame_draw_borrowers==UINT_MAX)return EOVERFLOW;
 ++draw->world->frame_draw_borrowers;draw->active=1;
 for(unsigned bucket=0;bucket<2;bucket++){
  while(draw->objects_held[bucket]<draw->object_count[bucket]){
   struct ssx3_grid_object *o=draw->objects[bucket][draw->objects_held[bucket]];
   if(!ssx3_grid_object_query_retain(o))goto failed;++draw->objects_held[bucket];
  }
  while(draw->patches_held[bucket]<draw->patch_count[bucket]){
   struct ssx3_renderer_grid_patch *p=draw->patches[bucket][draw->patches_held[bucket]];
   if(!ssx3_renderer_grid_patch_retain_new(p))goto failed;++draw->patches_held[bucket];
  }
  while(draw->curves_held[bucket]<draw->curve_count[bucket]){
   struct ssx3_grid_curve_instance *c=draw->curves[bucket][draw->curves_held[bucket]];
   if(!ssx3_scene_spatial_lifetime_retain(&c->lifetime))goto failed;++draw->curves_held[bucket];
  }
 }
 while(draw->markers_held<draw->marker_count){
  struct ssx3_grid_spatial_marker *m=draw->markers[draw->markers_held];
  if(!ssx3_scene_spatial_lifetime_retain(&m->lifetime))goto failed;++draw->markers_held;
 }
 return 0;
failed:ssx3_native_gameplay_world_draw_end(draw);return EBUSY;
}
int ssx3_native_gameplay_world_draw_begin(struct ssx3_native_gameplay_state *g,unsigned view,struct ssx3_native_gameplay_world_draw *out)
{
 if(!g||!out||!g->world||!g->world->render||!g->occlusion||!g->views||view>=g->views->active_count||view>=2)return EINVAL;
 if(out->active||!g->world->constructing||g->world->closing)return EBUSY;
 memset(out,0,sizeof *out);out->world=g->world;
 struct ssx3_renderer *r=g->world->render->renderer;struct ssx3_game_view *camera=g->views->owned_views[view];
 if(!r||!r->camera_matrix||!camera)return ENODATA;
 if(!ssx3_renderer_is_source(r))return EPERM;
 int e=ssx3_grid_occlusion_view_selected(g->occlusion,r,camera);if(e){fprintf(stderr,"WORLD_DRAW_BEGIN_FAILURE stage=occlusion view=%u error=%d\n",view,e);return e;}
 struct lens_groups groups={.occlusion=g->occlusion};memcpy(groups.matrix,r->first_transform,sizeof groups.matrix);
 ssx3_native_matrix_multiply(groups.matrix,r->camera_matrix);
 for(unsigned i=0;i<8;i++){
  const struct ssx3_scene_spatial_root *root=&g->world->spatial.roots[i];
  e=collect_group(&groups,root->node,&root->cell,g->occlusion->mask,0);if(e){fprintf(stderr,"WORLD_DRAW_BEGIN_FAILURE stage=collect view=%u root=%u error=%d complete=%u partial=%u\n",view,i,e,groups.complete_count,groups.partial_count);return e;}
 }
 const struct ssx3_native_grid_actor *actor=&g->world->parent.grid;
 for(unsigned partial=0;partial<2;partial++){
  const struct lens_group *nodes=partial?groups.partial:groups.complete;
  unsigned n=partial?groups.partial_count:groups.complete_count;
  for(unsigned i=0;i<n;i++)for(struct ssx3_scene_spatial_item *item=nodes[i].node->items[1];item;item=item->next){
   struct ssx3_renderer_grid_patch *p=(void *)((char *)item - offsetof(struct ssx3_renderer_grid_patch,spatial));
   int active;e=surface_active(actor,p->surface_category,p->surface_index,&active);if(e){fprintf(stderr,"WORLD_DRAW_BEGIN_FAILURE stage=patch view=%u error=%d section=%u index=%d\n",view,e,p->surface_category,p->surface_index);return e;}if(!active)continue;
   int relation=partial?ssx3_native_box_visibility(p->geometry.minimum,p->geometry.maximum,groups.matrix):0;
   if(relation==1||sphere_blocked(&groups,nodes[i].mask,p->draw_sphere))continue;
   if(relation!=0&&relation!=2)continue;unsigned bucket=relation==2;
   if(out->patch_count[bucket]==2048)return ERANGE;out->patches[bucket][out->patch_count[bucket]++]=p;
  }
  for(unsigned i=0;i<n;i++)for(struct ssx3_scene_spatial_item *item=nodes[i].node->items[0];item;item=item->next){
   struct ssx3_grid_object *p=(struct ssx3_grid_object *)item;if((item->kind&3u)!=3u)continue;
   unsigned section=(p->key>>8)&255u;int group=(int16_t)(p->key>>16),active=1;
   if(section!=255u){e=surface_active(actor,section,group,&active);if(e){fprintf(stderr,"WORLD_DRAW_BEGIN_FAILURE stage=object view=%u error=%d key=%08x section=%u group=%d\n",view,e,p->key,section,group);return e;}}if(!active)continue;
   int relation=partial?ssx3_native_box_visibility(p->box.minimum,p->box.maximum,groups.matrix):0;
   if(relation==1||sphere_blocked(&groups,nodes[i].mask,p->center_radius))continue;
   if(relation!=0&&relation!=2)continue;unsigned bucket=relation==2;
   if(out->object_count[bucket]==2048)return ERANGE;out->objects[bucket][out->object_count[bucket]++]=p;
  }
  for(unsigned i=0;i<n;i++)for(struct ssx3_scene_spatial_item *item=nodes[i].node->items[2];item;item=item->next){
   if(item->kind==8){if(out->marker_count==256)return ERANGE;out->markers[out->marker_count++]=(struct ssx3_grid_spatial_marker *)item;}
   else if(item->kind==7){struct ssx3_grid_curve_instance *p=(struct ssx3_grid_curve_instance *)item;
    int relation=partial?ssx3_native_box_visibility(p->box.minimum,p->box.maximum,groups.matrix):0;
    if(relation==1||sphere_blocked(&groups,nodes[i].mask,p->vector))continue;
    if(relation!=0&&relation!=2)continue;unsigned bucket=relation==2;
    if(out->curve_count[bucket]==128)return ERANGE;out->curves[bucket][out->curve_count[bucket]++]=p;
   }
  }
 }
 e=world_draw_hold(out);if(e)fprintf(stderr,"WORLD_DRAW_BEGIN_FAILURE stage=hold view=%u error=%d patches=%zu/%zu objects=%zu/%zu curves=%zu/%zu markers=%zu\n",view,e,out->patch_count[0],out->patch_count[1],out->object_count[0],out->object_count[1],out->curve_count[0],out->curve_count[1],out->marker_count);return e;
}
int ssx3_native_gameplay_world_draw_lens(struct ssx3_native_gameplay_state *g,unsigned view,const struct ssx3_native_gameplay_world_draw *draw)
{return !draw||!draw->active?EINVAL:ssx3_native_gameplay_lens_draw_view(g,view,(struct ssx3_grid_spatial_marker **)draw->markers,draw->marker_count);}
int ssx3_native_gameplay_lens_draw_world_view(struct ssx3_native_gameplay_state *g,unsigned view)
{
 struct ssx3_native_gameplay_world_draw draw={0};int e=ssx3_native_gameplay_world_draw_begin(g,view,&draw);
 if(!e)e=ssx3_native_gameplay_world_draw_lens(g,view,&draw);
 ssx3_native_gameplay_world_draw_end(&draw);return e;
}

static uint32_t terrain_mask(const struct ssx3_renderer_grid_patch *patch,const float origin[4],float slope,float offset,float *fade_out)
{
 __m128 p[4],o=_mm_loadu_ps(origin);
 for(unsigned i=0;i<4;i++){
  float point[4]={patch->draw_detail[3*i],patch->draw_detail[3*i+1],patch->draw_detail[3*i+2],1.0f};
  p[i]=_mm_sub_ps(_mm_loadu_ps(point),o);p[i]=_mm_mul_ps(p[i],p[i]);
 }
 __m128 a=p[0],b=p[1],c=p[2],d=p[3],e=a,f=c;
 a=_mm_shuffle_ps(a,b,0x44);c=_mm_shuffle_ps(c,d,0x44);
 e=_mm_shuffle_ps(e,b,0x66);f=_mm_shuffle_ps(f,d,0x66);
 __m128 q=e;a=_mm_shuffle_ps(a,c,0x88);q=_mm_shuffle_ps(q,c,0xdd);e=_mm_shuffle_ps(e,f,0x88);
 a=_mm_add_ps(a,q);a=_mm_add_ps(a,e);b=_mm_shuffle_ps(a,a,0x8d);a=_mm_add_ps(a,b);
 a=_mm_mul_ps(a,_mm_set1_ps(slope));a=_mm_add_ps(a,_mm_set1_ps(offset));
 a=_mm_min_ps(a,_mm_set1_ps(2.0f));a=_mm_max_ps(a,_mm_set1_ps(1.0f));
 *fade_out=_mm_cvtss_f32(b);
 float v[4];_mm_storeu_ps(v,a);static const unsigned order[4]={0,3,2,1};uint32_t mask=0;
 for(unsigned i=0;i<4;i++)mask|=(uint32_t)(uint8_t)((uint32_t)ssx3_float_to_game_int(v[order[i]])<<2)<<(8*i);
 return mask;
}
int ssx3_native_gameplay_world_draw_objects(struct ssx3_native_gameplay_state *g,const struct ssx3_native_gameplay_world_draw *draw)
{
 if(!g||!draw||!draw->active||draw->world!=g->world||!g->process||!g->views||!g->world||!g->world->render)return EINVAL;
 struct ssx3_renderer *r=g->world->render->renderer;
 if(!r||!r->effect_assets||!r->current_draw_state||!ssx3_renderer_is_source(r))return EPERM;
 int32_t particle=r->effect_assets->particle_selector_index;
 if(particle<0||particle>=SSX3_EFFECT_ASSET_COUNT)return ERANGE;
 uint16_t selector=(uint16_t)r->effect_assets->selectors[particle];
 memcpy(&r->current_draw_state->texture_id[1],&selector,2);
 r->current_draw_state->raster=(r->current_draw_state->raster&0xfffff8ffu)|0x880u;
 r->current_draw_state->flags|=0xcu;
 struct ssx3_patch_source_world world;int e=ssx3_native_gameplay_patch_world(g,&world);if(e)return e;
 uint32_t flags=g->views->active_count>1?0x400u:0xc00u;
 for(unsigned bucket=0;bucket<2;bucket++){
  if(bucket)flags|=0x20u;
  for(size_t i=0;i<draw->object_count[bucket];i++){
   struct ssx3_grid_object *object=draw->objects[bucket][i];struct ssx3_patch_tint_source tint,*color=NULL;
   if((object->draw.transform_flags&2u)&&((flags&1u)||(object->draw.lighting_subject.flags&0x4000u))){
    e=ssx3_avalanche_object_tint(&g->process->avalanche,object,&tint);if(e)return e;color=&tint;
   }
   if(!ssx3_grid_object_draw(object,r,&world,NULL,0,NULL,flags,color))return r->native_error?r->native_error:EIO;
  }
 }
 return 0;
}
int ssx3_native_gameplay_world_draw_fog(struct ssx3_native_gameplay_state *g,const struct ssx3_native_gameplay_world_draw *draw)
{
 if(!g||!draw||!draw->active||draw->world!=g->world)return EINVAL;
 for(unsigned bucket=0;bucket<2;bucket++)if(draw->curve_count[bucket]){
  int e=ssx3_native_gameplay_draw_fog(g,draw->curves[bucket],draw->curve_count[bucket],bucket?2u:0u);if(e)return e;
 }
 return ssx3_native_gameplay_finish_fog(g);
}
int ssx3_native_gameplay_world_draw_terrain(struct ssx3_native_gameplay_state *g,const struct ssx3_native_gameplay_world_draw *draw)
{
 if(!g||!draw||!draw->active||draw->world!=g->world||!g->world||!g->world->render)return EINVAL;
 struct ssx3_render_world *world=g->world->render;struct ssx3_renderer *r=world->renderer;
 if(!r||!r->camera_matrix||!world->geometry_group)return ENODATA;
 struct ssx3_renderer_grid_cache *cache=(void *)((char *)world->geometry_group - offsetof(struct ssx3_renderer_grid_cache,group));
 float negative[4],origin[4];ssx3_native_sse_sub4(negative,world->zero_vector,r->camera_matrix+12);
 if(!ssx3_native_pc24_transform(origin,negative,r->camera_matrix))return EIO;origin[3]=1.0f;
 float near=cache->distance_limit,far=ssx3_native_original_add_f32(near,1.0f);
 float near_square=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_pair_extended(near,near),ssx3_native_pc24_mul_pair_extended(near,near)));
 float far_square=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_pair_extended(far,far),ssx3_native_pc24_mul_pair_extended(far,far)));
 double numerator=ssx3_native_pc24_sub_extended(1.0f,2.0f),denominator=ssx3_native_pc24_sub_extended(far_square,near_square);
 float slope=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_registers(numerator,denominator));
 double product=ssx3_native_pc24_mul_pair_extended(slope,near_square);
 float offset=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(product,2.0f));
 for(unsigned bucket=0;bucket<2;bucket++)for(size_t i=0;i<draw->patch_count[bucket];i++){
  struct ssx3_renderer_grid_patch *patch=draw->patches[bucket][i];float fade_input=0.0f;
  uint32_t mask=terrain_mask(patch,origin,slope,offset,&fade_input);
  ssx3_renderer_grid_set_fade(cache,fade_input);
  if((patch->geometry.flags&0x800000u)&&(mask&0x08080808u)){
   if(!g->post_menu)return ENODATA;
   if(g->post_menu->final_visual){int e=ssx3_final_visual_append_detail(g->post_menu,patch);if(e)return e;}
  }
  if(!ssx3_renderer_grid_enqueue(cache,r,patch,mask))return r->native_error?r->native_error:EIO;
 }
 return 0;
}
