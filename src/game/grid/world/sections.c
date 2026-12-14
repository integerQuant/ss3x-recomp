#include "grid/world/sections.h"
#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
#include "services/numeric/renderer_numeric.h"
#include "scene/lighting/region.h"
int ssx3_grid_sections_open(struct ssx3_grid_sections *s,struct ssx3_grid_scheduler *scheduler)
{
 if(!s||!scheduler||!scheduler->descriptor||!scheduler->world||!scheduler->world->world||s->scheduler)return EINVAL;
 size_t n=scheduler->descriptor->section_count;
 s->sections=n?calloc(n,sizeof *s->sections):NULL;if(n&&!s->sections)return ENOMEM;
 s->scheduler=scheduler;
 for(unsigned i=0;i<2;i++)ssx3_grid_sections_set_view(s,i,scheduler->world->world->homogeneous_origin,0.0f);
 return 0;
}
int ssx3_grid_sections_bind_invalidation(struct ssx3_grid_sections *s,const struct ssx3_grid_invalidation *v)
{
 if(!s||!s->scheduler||s->invalidation||!v||!v->regions||
    (v->player_count&&!v->player_caches))return EINVAL;
 for(size_t i=0;i<v->player_count;i++)if(!v->player_caches[i])return EINVAL;
 s->invalidation=v;return 0;
}
static void invalidate_world(const struct ssx3_grid_invalidation *v)
{
 for(unsigned i=0;i<8;i++)v->regions->slots[i].object_handle=UINT32_MAX;
 for(size_t i=0;i<v->player_count;i++)for(unsigned j=0;j<8;j++)v->player_caches[i][j]=NULL;
}
int ssx3_grid_sections_close(struct ssx3_grid_sections *s)
{
 if(!s)return EINVAL;
 if(s->scheduler&&s->scheduler->world&&s->scheduler->world->world){
  for(size_t i=0;i<s->scheduler->descriptor->section_count;i++)if(s->sections[i].state||s->sections[i].retirement_phase)return EBUSY;
 }
 free(s->sections);memset(s,0,sizeof *s);return 0;
}
int ssx3_grid_sections_request(struct ssx3_grid_sections *s,size_t section,float priority)
{
 if(!s||!s->scheduler||section>=s->scheduler->descriptor->section_count)return EINVAL;
 struct ssx3_grid_section_state *state=&s->sections[section];
 state->priority=priority;
 /* 1A2E90 writes priority first, then resumes state 3 or starts state 0.
  * State 4 is the source's explicit negative result. */
 if(!state->state)state->state=1;
 else if(state->state==3)state->state=5;
 else if(state->state==4)return EBUSY;
 return 0;
}
/* 1A2EE0: state2 is still loading; states5/6 enter real unpin/retire. */
int ssx3_grid_sections_release(struct ssx3_grid_sections *s,size_t section,int *accepted)
{
 if(!s||!s->scheduler||!s->scheduler->descriptor||!s->sections||!accepted||
    section>=s->scheduler->descriptor->section_count)return EINVAL;
 struct ssx3_grid_section_state *state=&s->sections[section];*accepted=1;
 if(state->state==1)state->state=0;
 else if(state->state==2)*accepted=0;
 else if(state->state==5||state->state==6)state->state=3;
 return 0;
}
/* 1A49F0: each patch is visited in descriptor order. A missing native
 * resource stops after the real earlier writes rather than fabricating it. */
int ssx3_grid_world_activate_category(struct ssx3_grid_world *world,
 const struct ssx3_grid_descriptor *descriptor,size_t section)
{
 if(!world||!world->world||world->closing||!descriptor||!descriptor->sections||section>=descriptor->section_count)return EINVAL;
 size_t count=(size_t)descriptor->sections[section].resource_counts[1];
 if(!count)return 0;
 if(section>=world->category_count||!world->categories||!world->categories[section])return ENODATA;
 struct ssx3_world_resource_collection *collection=world->categories[section];
 if(count>collection->count[1]||!collection->slots[1])return ENODATA;
 for(size_t i=0;i<count;i++){
  struct ssx3_renderer_grid_patch *patch=collection->slots[1][i].object;
  if(!patch)return ENODATA;
  patch->spatial.kind|=UINT32_C(0x00400000);
 }
 return 0;
}
/* 1A2F40 publishes state 6 before 1A49F0. A native failure latch prevents
 * an incomplete operation being reported successful by the later state-6 path. */
int ssx3_grid_sections_activate(struct ssx3_grid_sections *s,size_t section,int *active)
{
 if(!s||!s->scheduler||!s->scheduler->descriptor||!s->scheduler->world||!s->sections||!active)return EINVAL;
 if(section>=s->scheduler->descriptor->section_count)return EINVAL;
 *active=0;struct ssx3_grid_section_state *state=&s->sections[section];
 if(state->activation_error)return state->activation_error;
 if(state->state==6){*active=1;return 0;}
 if(state->state!=5)return 0;
 state->state=6;
 int error=ssx3_grid_world_activate_category(s->scheduler->world,s->scheduler->descriptor,section);
 if(error)return state->activation_error=error;
 *active=1;return 0;
}
int ssx3_grid_sections_deactivate(struct ssx3_grid_sections *s,size_t section)
{
 if(!s||!s->scheduler||!s->scheduler->descriptor||!s->sections||section>=s->scheduler->descriptor->section_count)return EINVAL;
 struct ssx3_grid_section_state *state=&s->sections[section];
 if(state->activation_error)return state->activation_error;
 if(state->state==6)state->state=5;
 return 0;
}
static int ssx3_grid_view_update(struct ssx3_grid_sections *,unsigned,int32_t,int32_t);
static int unpin_tree(struct ssx3_grid_scheduler *scheduler,
 const struct ssx3_grid_descriptor_node *node,int32_t tick)
{
 while(node){
  if(node->group){int e=ssx3_grid_scheduler_unpin(scheduler,node->group->identifier,tick);if(e)return e;}
  if(node->child){int e=unpin_tree(scheduler,node->child,tick);if(e)return e;}
  node=node->next;
 }
 return 0;
}
static int tree_inactive(const struct ssx3_grid_scheduler *scheduler,
 const struct ssx3_grid_descriptor_node *node)
{
 while(node){
  if(node->group&&scheduler->groups[node->group->identifier].state)return 0;
  if(node->child&&!tree_inactive(scheduler,node->child))return 0;
  node=node->next;
 }
 return 1;
}
int ssx3_grid_sections_tick(struct ssx3_grid_sections *s,int32_t tick,int32_t elapsed)
{
 if(!s||!s->scheduler||!s->scheduler->world||!s->scheduler->world->world)return EINVAL;
 struct ssx3_grid_scheduler *scheduler=s->scheduler;
 struct ssx3_grid_world *world=scheduler->world;
 s->loaded_count=s->active_count=0;
 for(size_t i=0;i<scheduler->descriptor->section_count;i++){
  struct ssx3_grid_section_state *state=&s->sections[i];
  const struct ssx3_grid_descriptor_section *section=&scheduler->descriptor->sections[i];
  if(state->retirement_phase){
   if(!ssx3_grid_world_close_category(world,(unsigned)i))return EBUSY;
   invalidate_world(s->invalidation);state->retirement_phase=0;state->activation_error=0;
  }
  if(state->state==1){
   if(section->group_index<0||(size_t)section->group_index>=scheduler->descriptor->group_count)return EINVAL;
   if(!world->capacity)return ENODEV;
   if(!world->capacity->sections[i].pool){int e=ssx3_grid_capacity_open_section(world->capacity,(unsigned)i,section->name);if(e)return e;}
   if(!world->categories[i]&&!ssx3_grid_world_open_category(world,(unsigned)i,section->resource_counts))return ENOMEM;
   int e=ssx3_grid_scheduler_request(scheduler,(size_t)section->group_index,state->priority,tick);if(e)return e;
   e=ssx3_grid_scheduler_pin(scheduler,(size_t)section->group_index,1);if(e)return e;
   state->state=2;
  }else if(state->state==2){
   if(section->group_index<0||(size_t)section->group_index>=scheduler->descriptor->group_count)return EINVAL;
   if(scheduler->groups[section->group_index].state==3){
    state->state=5;
    if(!world->world->geometry_group)return EINVAL;
    if(!ssx3_grid_world_category_ready(world,(unsigned)i))return world->source_error?world->source_error:EIO;
   }
  }else if(state->state==3){
   if(section->group_index<0||(size_t)section->group_index>=scheduler->descriptor->group_count)return EINVAL;
   int e=ssx3_grid_scheduler_unpin(scheduler,(size_t)section->group_index,tick);if(e)return e;
   e=unpin_tree(scheduler,section->root,tick);if(e)return e;state->state=4;
  }else if(state->state==4){
   if(section->group_index<0||(size_t)section->group_index>=scheduler->descriptor->group_count)return EINVAL;
   if(!scheduler->groups[section->group_index].state&&tree_inactive(scheduler,section->root)){
    if(!s->invalidation)return ENOTSUP;
    state->state=0;state->retirement_phase=1;
    if(!ssx3_grid_world_close_category(world,(unsigned)i))return EBUSY;
    invalidate_world(s->invalidation);state->retirement_phase=0;state->activation_error=0;
   }
  }else if(state->state==5)s->loaded_count++;
  else if(state->state==6){s->loaded_count++;s->active_count++;}
 }
 for(unsigned v=0;v<2;v++)if(s->views[v].enabled){
  int e=ssx3_grid_view_update(s,v,tick,elapsed);if(e)return e;
 }
 return 0;
}
int ssx3_grid_actor_tick(struct ssx3_grid_sections *s,int32_t tick,int32_t elapsed)
{
 int e=ssx3_grid_sections_tick(s,tick,elapsed);if(e)return e;
 e=ssx3_grid_scheduler_tick(s->scheduler,tick);if(e)return e;
 return ssx3_grid_scheduler_pump(s->scheduler);
}

/* 1A31E0 stores the unclamped radius in the SSE bounds expansion, but only
 * an ordered-positive value in the view's distance limit. */
int ssx3_grid_sections_set_view(struct ssx3_grid_sections *s,unsigned index,const float position[4],float radius)
{
 if(!s||!position||index>=2)return EINVAL;
 struct ssx3_grid_view *view=&s->views[index];memcpy(view->position,position,sizeof view->position);
 view->radius=ssx3_native_original_compare_f32(radius,0.0f)==SSX3_NUM_GREATER?radius:0.0f;
 const float extent[4]={radius,radius,radius,0.0f};
 ssx3_native_sse_sub4(view->minimum,position,extent);
 ssx3_native_sse_add4(view->maximum,position,extent);
 view->current_distance=0;view->nearest_distance=0;view->last_update=0;view->dirty=1;
 return 0;
}
static int overlap(const struct ssx3_grid_view *v,const struct ssx3_grid_descriptor_node *n)
{
 for(unsigned i=0;i<3;i++){
  enum ssx3_numeric_order a=ssx3_native_original_compare_f32(v->minimum[i],n->maximum[i]);
  if(a==SSX3_NUM_GREATER||a==SSX3_NUM_UNORDERED)return 0;
  enum ssx3_numeric_order b=ssx3_native_original_compare_f32(v->maximum[i],n->minimum[i]);
  if(b==SSX3_NUM_LESS||b==SSX3_NUM_UNORDERED)return 0;
 }
 return 1;
}
/* 1A33C0: one exterior axis returns its distance; two or three use the
 * original ordered F32 stores of squared distances and the source sqrt. */
static float node_distance(const struct ssx3_grid_view *v,const struct ssx3_grid_descriptor_node *n)
{
 int outside[3],count=0;
 for(unsigned i=0;i<3;i++){
  enum ssx3_numeric_order a=ssx3_native_original_compare_f32(n->minimum[i],v->position[i]);
  int inside=a!=SSX3_NUM_GREATER&&a!=SSX3_NUM_UNORDERED;
  if(inside){enum ssx3_numeric_order b=ssx3_native_original_compare_f32(v->position[i],n->maximum[i]);
   inside=b!=SSX3_NUM_GREATER&&b!=SSX3_NUM_UNORDERED;}
  outside[i]=!inside;count+=outside[i];
 }
 if(!count)return -1.0f;
 float sum=0.0f;
 for(unsigned i=0;i<3;i++)if(outside[i]){
  float delta=ssx3_native_original_sub_f32(v->position[i],n->maximum[i]);
  if(ssx3_native_original_compare_f32(delta,0.0f)==SSX3_NUM_LESS)
   delta=ssx3_native_original_sub_f32(n->minimum[i],v->position[i]);
  sum=count>1?ssx3_native_original_mul_add_f32(delta,delta,sum):ssx3_native_original_add_f32(delta,sum);
 }
 return count>1?ssx3_native_original_sqrt_f32(sum):sum;
}
static float plane_dot(const float plane[4],const float point[4])
{
 __m128 x=_mm_mul_ps(_mm_loadu_ps(plane),_mm_loadu_ps(point));
 __m128 y=_mm_shuffle_ps(x,x,0xb1);x=_mm_add_ps(x,y);
 y=_mm_shuffle_ps(x,x,0x4e);x=_mm_add_ps(x,y);return _mm_cvtss_f32(x);
}
static float view_priority(float distance,float radius)
{
 double ratio=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(distance),radius);
 double inverse=ssx3_native_pc24_subtract_reverse_memory(ratio,1.0f);
 double range=ssx3_native_pc24_sub_extended(0x1.99999ap-1f,0.0f);
 double scaled=ssx3_native_pc24_mul_registers(inverse,range);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(scaled,0.0f));
}
static int visit_view(struct ssx3_grid_sections *s,struct ssx3_grid_view *view,
 const struct ssx3_grid_descriptor_node *node,int update_current,int32_t tick)
{
 while(node){
  if(!overlap(view,node))return 0;
  if(node->group){
   float distance=node_distance(view,node),priority,selected=view->current_distance;
   unsigned id=node->group->identifier;
   if(ssx3_native_original_compare_f32(distance,0.0f)==SSX3_NUM_LESS){
    priority=0x1.99999ap-1f;if(s->scheduler->groups[id].state!=3)selected=0.0f;
   }else{
    if(ssx3_native_original_compare_f32(distance,view->radius)==SSX3_NUM_GREATER)return 0;
    priority=view_priority(distance,view->radius);
    if(ssx3_native_original_compare_f32(distance,view->current_distance)==SSX3_NUM_LESS&&
       s->scheduler->groups[id].state!=3)selected=distance;
   }
   if(update_current)view->current_distance=selected;
   if(ssx3_native_original_compare_f32(selected,view->nearest_distance)==SSX3_NUM_LESS)
    view->nearest_distance=selected;
   int e=ssx3_grid_scheduler_request(s->scheduler,id,priority,tick);if(e)return e;
  }
  if(node->child&&ssx3_native_original_compare_f32(plane_dot(node->child_plane,view->minimum),0.0f)==SSX3_NUM_LESS){
   int e=visit_view(s,view,node->child,update_current,tick);if(e)return e;
  }
  if(!node->next||ssx3_native_original_compare_f32(plane_dot(node->next_plane,view->maximum),0.0f)!=SSX3_NUM_LESS)return 0;
  node=node->next;
 }
 return 0;
}
static int ssx3_grid_view_update(struct ssx3_grid_sections *s,unsigned index,int32_t tick,int32_t elapsed)
{
 struct ssx3_grid_view *view=&s->views[index];
 view->current_distance=view->nearest_distance=view->radius;
 for(size_t i=0;i<s->scheduler->descriptor->section_count;i++){
  uint32_t state=s->sections[i].state;
  if(state==5||state==6){int e=visit_view(s,view,s->scheduler->descriptor->sections[i].root,state==6,tick);if(e)return e;}
 }
 view->dirty=0;view->last_update=elapsed;return 0;
}

/* 1A3D10 calls 1A39A0 even if a normal World tick already visited this view.
 * tick and elapsed are the real update and timer-delivery counters. */
int ssx3_grid_sections_query_view(struct ssx3_grid_sections *s,unsigned index,
 int32_t tick,int32_t elapsed,float *distance,int *written)
{
 if(!s||!s->scheduler||!s->scheduler->descriptor||!s->sections||index>=2||!distance||!written)return EINVAL;
 *written=0;
 if(!s->views[index].enabled)return 0;
 int e=ssx3_grid_view_update(s,index,tick,elapsed);if(e)return e;
 *distance=ssx3_native_original_sub_f32(s->views[index].nearest_distance,0.5f);
 *written=1;return 0;
}

int ssx3_grid_sections_query_current_view(struct ssx3_grid_sections *s,unsigned index,
 int32_t tick,int32_t elapsed,float *distance,int *valid)
{
 if(!s||!s->scheduler||!s->scheduler->descriptor||!s->sections||index>=2||!distance||!valid)return EINVAL;
 *valid=0;
 if(!s->views[index].enabled)return 0;
 int e=ssx3_grid_view_update(s,index,tick,elapsed);if(e)return e;
 *distance=ssx3_native_original_sub_f32(s->views[index].current_distance,0.5f);
 *valid=ssx3_native_original_compare_f32(*distance,0.0f)==SSX3_NUM_GREATER;
 return 0;
}
