#include "physics/contacts/nearby_impact.h"
#include "physics/contacts/nearby_query.h"
#include "physics/world/world_query.h"
#include "physics/world/world_owner.h"
#include "gameplay/world/world.h"
#include "rendering/renderer/owner.h"
#include "grid/objects/object.h"
#include "grid/actors/actor_binding.h"
#include "physics/ground/ground_contact.h"
#include <errno.h>
#include <stdio.h>
/*1F45D0: Player+830's retained list, not the World-root traversal. */
int ssx3_player_nearby_collect_impacts(const struct ssx3_player_nearby_query *nearby,
 const struct ssx3_player_collision_body *body,struct ssx3_player_world_owner *owner,
 const float zero_direction[4],struct ssx3_player_world_query *q)
{
 if(!nearby||!nearby->scene||!body||!body->configured||!owner||!owner->world||
    !owner->world->render||!zero_direction||!q)return EINVAL;
 int e=ssx3_player_nearby_functional(nearby);if(e)return e;
 e=ssx3_player_world_query_initialize(q,body,&owner->surfaces,owner->world->render->zero_vector,zero_direction);
 if(e)return e;
 q->object_filter=0; /* 28FF8 pushes the real all-material selector. */
 for(int32_t i=0;i<nearby->object_count;i++){
  struct ssx3_grid_object *object=nearby->objects[i];if(!object)return ENODATA;
  uint32_t flags=object->spatial.kind;
  if(flags&(0x20u|0x40u)){e=ssx3_world_object_collect(q,object);if(e){
   fprintf(stderr,"PLAYER_NEARBY_IMPACT_STOP error=%d handle=%08x actor=%d class=%d flags=%08x parts=%d material=%d lifetime=%d records=%zu\n",
    e,object->draw.lighting_subject.handle,object->actor?(int)object->actor->kind:-1,object->actor?(int)object->actor->source_class:-1,
    flags,object->model?object->model->model.part_count:-1,object->material?(int)object->material->kind:-1,
    object->actor&&object->actor->lifetime,q->count);return e;}}
 }
 return 0;
}

#include "player/state/owner.h"
#include "physics/world/world_contact.h"
#include "services/numeric/renderer_numeric.h"
#include <stdint.h>
#include <string.h>
#include <xmmintrin.h>
static float abs_bits(float x)
{uint32_t b;memcpy(&b,&x,4);b&=0x7fffffffu;memcpy(&x,&b,4);return x;}
static int part_active(const struct ssx3_world_contact *c,int *active)
{
 /*1F45D0's results are object contacts. Original 28FE0 dereferences the
  * object/material/part unconditionally; missing native backing is not a hit. */
 if(!c->object||!c->object->material||c->part<0||
    (size_t)c->part>=c->object->material->part_count||!c->object->material->parts)return ENODATA;
 const struct ssx3_grid_material_part *part=&c->object->material->parts[c->part];
 *active=(part->flags&1u)&&!ssx3_native_float_equal(part->factor,0.0f);return 0;
}
static int behind(const struct ssx3_world_contact *c,const float center[4])
{
 __m128 x=_mm_sub_ps(_mm_loadu_ps(c->point),_mm_loadu_ps(center));
 x=_mm_mul_ps(x,_mm_loadu_ps(c->normal));
 x=_mm_add_ps(x,_mm_shuffle_ps(x,x,0xb1));x=_mm_add_ps(x,_mm_shuffle_ps(x,x,0x4e));
 return ssx3_native_original_compare_f32(_mm_cvtss_f32(x),0.0f)==SSX3_NUM_LESS;
}
int ssx3_player_nearby_select_impact(struct ssx3_player *p,const struct ssx3_player_world_query *q,
 struct ssx3_world_contact *out,float *distance,int *found)
{
 if(!p||!q||!out||!distance||!found||!q->body)return EINVAL;
 *found=0;if(!q->count){*distance=-1.0f;return 0;}
 if(q->count>64)return EOVERFLOW;
 const struct ssx3_world_contact *first=&q->records[0];size_t selected=0,keys=0;
 if(first->object)p->collision_object_keys[keys++]=(int32_t)first->object->draw.lighting_subject.handle;
 int active=0,e=part_active(first,&active);if(e)return e;
 int selected_active=active,selected_behind=behind(first,q->body->root.center);
 /*1F7010 constructed with flag1 has virtual+8 return -1. */
 float best=abs_bits(ssx3_native_original_sub_f32(first->distance,-1.0f));
 for(size_t i=1;i<q->count;i++){
  const struct ssx3_world_contact *c=&q->records[i];
  if(c->object){uint32_t key=c->object->draw.lighting_subject.handle;size_t j=0;
   while(j<keys&&(uint32_t)p->collision_object_keys[j]!=key)++j;
   if(j==keys)p->collision_object_keys[keys++]=(int32_t)key;
  }
  e=part_active(c,&active);if(e)return e;
  float candidate=abs_bits(ssx3_native_original_sub_f32(c->distance,-1.0f));
  if(active!=selected_active){if(active){selected=i;selected_active=1;best=candidate;}continue;}
  int back=behind(c,q->body->root.center);
  if(back&&!selected_behind){selected_behind=1;selected=i;best=candidate;continue;}
  if(!back&&selected_behind)continue;
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(candidate,best);
  if(order==SSX3_NUM_LESS){selected=i;best=candidate;}
  else if(order==SSX3_NUM_EQUAL){
   const struct ssx3_world_contact *old=&q->records[selected];
   if(c->object&&(!old->object||c->object->draw.lighting_subject.handle<old->object->draw.lighting_subject.handle))selected=i;
  }
 }
 *out=q->records[selected];
 if(q->count>1){
  __m128 sum=_mm_loadu_ps(q->zero);
  for(size_t i=0;i<q->count;i++){e=part_active(&q->records[i],&active);if(e)return e;
   if(active)sum=_mm_add_ps(sum,_mm_loadu_ps(q->records[i].normal));}
  __m128 sq=_mm_mul_ps(sum,sum);sq=_mm_add_ps(sq,_mm_shuffle_ps(sq,sq,0xb1));
  sq=_mm_add_ps(sq,_mm_shuffle_ps(sq,sq,0x4e));__m128 length=_mm_sqrt_ps(sq);
  if(ssx3_native_original_compare_f32(_mm_cvtss_f32(length),0x1.0624dep-10f)==SSX3_NUM_GREATER){
   __m128 reciprocal=_mm_rcp_ps(length);
   reciprocal=_mm_sub_ps(_mm_add_ps(reciprocal,reciprocal),_mm_mul_ps(_mm_mul_ps(length,reciprocal),reciprocal));
   _mm_storeu_ps(out->normal,_mm_mul_ps(sum,reciprocal));
  }
 }
 p->collision_object_keys[keys]=-1;
 /* 28FE0 invokes selected object actor virtual+A4 after the key terminator
  * and before reading distance. The same actor owns the velocity lanes. */
 if(out->object&&out->object->actor){
  struct ssx3_player_ground_contact c={.object=out->object,.material_part=out->part,.segment=out->triangle};
  memcpy(c.point,out->point,16);memcpy(c.normal,out->normal,16);
  memcpy(c.auxiliary0,out->auxiliary0,16);memcpy(c.auxiliary1,out->auxiliary1,16);
  e=ssx3_grid_actor_surface_velocity(out->object->actor,&c);if(e)return e;
  memcpy(out->auxiliary0,c.auxiliary0,16);memcpy(out->auxiliary1,c.auxiliary1,16);
 }
 *distance=out->distance;*found=1;return 0;
}

#include "physics/world/world_patch_contact.h"
#include "player/state/intersect_hint.h"
/* 1F41A0 -> 1F3F40: this is the Player's already-retained nearby list,
 * not a fresh World root query. 1F7010's mode determines both patch grid
 * resolution and the original virtual+8 selection reference. */
int ssx3_player_nearby_select_contact(const struct ssx3_player_nearby_query *nearby,
 const struct ssx3_player_collision_body *body,struct ssx3_player_world_owner *owner,
 const float zero_direction[4],uint8_t param2,const float *gate,
 struct ssx3_player_intersect_hint *hint,struct ssx3_world_contact *out,int *found)
{
 if(!nearby||!nearby->scene||!body||!body->configured||!owner||!owner->world||
    !owner->world->render||!zero_direction||!out||!found)return EINVAL;
 if(nearby->patch_count<0||nearby->object_count<0)return ENODATA;
 if(nearby->patch_count>64||nearby->object_count>64)return EOVERFLOW;
 struct ssx3_player_world_query q;
 int e=ssx3_player_nearby_functional(nearby);if(e)return e;
 e=ssx3_player_world_query_initialize(&q,body,&owner->surfaces,
  owner->world->render->zero_vector,zero_direction);if(e)return e;
 q.direction_gate=gate;
 /* 1F3F40 passes material selector 2, unlike 1F45D0's selector 0. */
 q.object_filter=2;
 for(int32_t i=0;i<nearby->patch_count;i++){
  struct ssx3_renderer_grid_patch *patch=nearby->patches[i];if(!patch)return ENODATA;
  e=ssx3_world_patch_collect_sphere(q.surfaces,patch,body,&q.bounds,q.zero,
   !param2,gate,hint,q.records,q.capacity,&q.count);if(e)return e;
 }
 for(int32_t i=0;i<nearby->object_count;i++){
  struct ssx3_grid_object *object=nearby->objects[i];if(!object)return ENODATA;
  if(object->spatial.kind&(0x20u|0x40u)){e=ssx3_world_object_collect(&q,object);if(e)return e;}
 }
 float reference=param2?-1.0f:ssx3_native_original_mul_f32(body->root.radius,2.0f);
 return ssx3_world_contact_select(q.records,q.count,reference,out,found);
}

#include "physics/triggers/placement_shape.h"
/* The 490C0 line query uses the same 1F3F40 ordered retained lists, with
 * the live Player+834 hint and the 1F0CF0 placement callback family. */
int ssx3_player_nearby_collect_placement(const struct ssx3_player_nearby_query *nearby,
 const struct ssx3_player_placement_shape *shape,struct ssx3_player_world_owner *owner,
 struct ssx3_player_intersect_hint *hint,struct ssx3_player_world_query *out)
{
 if(!nearby||!nearby->scene||!shape||!owner||!owner->world||!owner->world->render||!out)return EINVAL;
 if(nearby->patch_count<0||nearby->object_count<0)return ENODATA;
 if(nearby->patch_count>64||nearby->object_count>64)return EOVERFLOW;
 int admission=ssx3_player_nearby_functional(nearby);if(admission)return admission;
 struct ssx3_player_world_query q={0};q.placement=shape;q.surfaces=&owner->surfaces;
 q.capacity=64;q.object_filter=2;q.zero=owner->world->render->zero_vector;q.zero_direction=q.zero;
 memcpy(q.bounds.minimum,shape->minimum,16);memcpy(q.bounds.maximum,shape->maximum,16);
 memcpy(q.center,shape->center,16);
 for(int32_t i=0;i<nearby->patch_count;i++){
  struct ssx3_renderer_grid_patch *patch=nearby->patches[i];if(!patch)return ENODATA;
  int e=ssx3_world_patch_placement_collect_player_hint(q.surfaces,patch,shape,&q.bounds,
   q.zero,q.records,q.capacity,&q.count,hint);if(e)return e;
 }
 for(int32_t i=0;i<nearby->object_count;i++){
  struct ssx3_grid_object *object=nearby->objects[i];if(!object)return ENODATA;
  if(object->spatial.kind&(0x20u|0x40u)){int e=ssx3_world_object_collect(&q,object);if(e)return e;}
 }
 *out=q;return 0;
}
int ssx3_player_nearby_select_placement(const struct ssx3_player_nearby_query *nearby,
 const struct ssx3_player_placement_shape *shape,struct ssx3_player_world_owner *owner,
 struct ssx3_player_intersect_hint *hint,struct ssx3_world_contact *out,int *found)
{
 if(!out||!found)return EINVAL;
 struct ssx3_player_world_query q;
 int e=ssx3_player_nearby_collect_placement(nearby,shape,owner,hint,&q);if(e)return e;
 return ssx3_world_contact_select(q.records,q.count,shape->radius,out,found);
}
