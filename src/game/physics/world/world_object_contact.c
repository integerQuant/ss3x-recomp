#include "physics/world/world_query.h"
#include "physics/triggers/placement_shape.h"
#include "grid/objects/object.h"
#include "grid/actors/actor_binding.h"
#include "grid/class4/owner.h"
#include "grid/objects/class14_owner.h"
#include "grid/objects/class0_owner.h"
#include "grid/objects/class5_owner.h"
#include "grid/objects/class9_owner.h"
#include "grid/objects/class14_transform.h"
#include "grid/objects/basic_owner.h"
#include "grid/objects/basic_variant.h"
#include "grid/class4/controller.h"
#include "grid/class4/attachments.h"
#include "grid/resources/record12.h"
#include "physics/world/world_mesh_contact.h"
#include "physics/world/world_actor_contact.h"
#include "physics/world/world_sphere_triangle.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <xmmintrin.h>
int ssx3_grid_class4_controller_bounds(struct ssx3_grid_class4_controller *,const struct ssx3_scene_spatial_box **);
int ssx3_grid_class5_collect(struct ssx3_grid_class5_actor *,struct ssx3_player_world_query *);
/* 1F3670 intentionally retests the root sphere for every selected bit;
 * the original loop never advances its root pointer. */
static int box_contact(const struct ssx3_player_collision_body *body,const struct ssx3_patch_source_group *group,
 const float zero[4],struct ssx3_world_contact *out)
{
 float normal[4],point[4],depth;
 if(!ssx3_grid_collision_box_face(group->minimum,group->maximum,body->root.center,body->root.radius,normal,point,&depth))return 0;
 if(body->selection_mask){
  float best=-1.0f;int hit=0;
  for(int32_t i=0;i<body->count;i++)if(body->selection_mask&(UINT32_C(1)<<((uint32_t)i&31u))){
   if(ssx3_grid_collision_box_face(group->minimum,group->maximum,body->root.center,body->root.radius,normal,point,&depth)&&
      ssx3_native_original_compare_f32(depth,best)==SSX3_NUM_GREATER){best=depth;hit=1;}
  }
  if(!hit)return 0;depth=best;
 }
 float correction[4];_mm_storeu_ps(correction,_mm_mul_ps(_mm_loadu_ps(normal),_mm_set1_ps(depth)));
 memset(out,0,sizeof *out);memcpy(out->point,point,sizeof point);
 memcpy(out->auxiliary0,zero,sizeof out->auxiliary0);memcpy(out->auxiliary1,zero,sizeof out->auxiliary1);
 ssx3_world_contact_normalize(correction,out->normal,&out->distance);
 out->kind=2;out->part=-1;out->material=-1;out->triangle=-1;return 1;
}
/* 1E7490: controller +50 invokes the original query box callback only
 * for selector bit 1, then overlays the 1D9B70 metadata on its results. */
static int custom_contacts(struct ssx3_player_world_query *q,struct ssx3_grid_object *o,
 struct ssx3_grid_class4_controller *c)
{
 if(!(q->object_filter&1u))return 0;
 if(!c->records||!q->zero||q->count>q->capacity)return EINVAL;
 const struct ssx3_scene_spatial_box *box=&c->records[0].box;
 struct ssx3_world_contact hits[2];size_t count=0;
 if(q->collision_actor){int hit=0;int e=ssx3_world_actor_box(q->collision_actor,box->minimum,box->maximum,q->zero,&hits[0],&hit);if(e)return e;count=(size_t)hit;}
 else if(q->placement){float points[2][4],normals[2][4],fractions[2];
  count=(size_t)ssx3_player_placement_box(q->placement,box->minimum,box->maximum,points,normals,fractions);
  for(size_t i=0;i<count;i++){memset(&hits[i],0,sizeof hits[i]);memcpy(hits[i].point,points[i],16);
   memcpy(hits[i].normal,normals[i],16);hits[i].distance=fractions[i];}
 }else if(q->body){struct ssx3_patch_source_group group={0};
  memcpy(group.minimum,box->minimum,3*sizeof(float));memcpy(group.maximum,box->maximum,3*sizeof(float));
  count=(size_t)box_contact(q->body,&group,q->zero,&hits[0]);
 }else return EINVAL;
 if(count>q->capacity-q->count)return ENOSPC;
 for(size_t i=0;i<count;i++){struct ssx3_world_contact *r=&q->records[q->count++];*r=hits[i];
  memcpy(r->auxiliary0,q->zero,16);memcpy(r->auxiliary1,q->zero,16);
  r->kind=1;r->object=o;r->patch=NULL;r->part=0;r->material=-1;r->triangle=-1;}
 return 0;
}
/* Static 1ED050 uses real model-owned matrices and the object's authored
 * scale. Admission verifies the compact definition once before direct use. */
/* Class16's 1D7490 vtable2E7D88 has the same false +64/static transform
 * and 1D6980 surface-velocity return already owned by the native actor.
 * A retained object can still have static flags after course re-publication. */
static int static_contacts(struct ssx3_player_world_query *q,struct ssx3_grid_object *o)
{
 if(q->capacity>sizeof q->records/sizeof q->records[0]||q->count>q->capacity)return EINVAL;
 const struct ssx3_patch_model *model=&o->model->model;
 const struct ssx3_grid_material_state *material=o->material;
 const struct ssx3_grid_record12_output *definition=ssx3_grid_record12_output(material->definition);
 size_t parts=model->part_count>0?(size_t)model->part_count:0,entries=0,needed=0;
 if(parts>model->part_capacity||material->part_count<parts)return EINVAL;
 for(size_t i=0;i<parts;i++)if(model->groups[i]){entries++;int16_t surface=ssx3_grid_material_surface(&material->parts[i]);
  if(q->object_filter==0||(q->object_filter==1?surface==-1:surface!=-1))needed=entries;}
 struct ssx3_grid_class4_actor *base=NULL;
 struct ssx3_grid_class14_actor *dynamic=NULL;
 struct ssx3_grid_class0_actor *common=NULL;
 if(o->actor){
  if(o->actor->kind==SSX3_GRID_ACTOR_CLASS4)base=o->actor->class4;
  else if(o->actor->kind==SSX3_GRID_ACTOR_BASIC&&o->actor->basic)base=&o->actor->basic->base;
  else if(o->actor->kind==SSX3_GRID_ACTOR_CLASS14)dynamic=o->actor->class14;
  else if(o->actor->kind==SSX3_GRID_ACTOR_CLASS0)common=o->actor->class0;
  if(dynamic&&dynamic->retiring)return EBUSY;
  if(common&&(common->retiring||common->init_failure))return common->retiring?EBUSY:common->init_failure;
  if(common&&common->controller_error)return common->controller_error;if(common&&common->update_failure)return common->update_failure;
  if(o->actor->kind==SSX3_GRID_ACTOR_CLASS9&&o->actor->class9&&(o->actor->class9->retiring||o->actor->class9->failure))return o->actor->class9->retiring?EBUSY:o->actor->class9->failure;
  if(!base&&!dynamic&&!common&&!(o->actor->kind==SSX3_GRID_ACTOR_CLASS15&&o->actor->class15)&&
     !(o->actor->kind==SSX3_GRID_ACTOR_DISABLED&&o->actor->disabled)&&
     !(o->actor->kind==SSX3_GRID_ACTOR_CLASS9&&o->actor->class9)&&
     !(o->actor->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS&&o->actor->hidden_paths)&&
     !(o->actor->rail&&(o->actor->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||o->actor->kind==SSX3_GRID_ACTOR_SPRING_RAIL)))return ENOTSUP;
 }
 if(parts>SIZE_MAX/sizeof(float[16]))return EOVERFLOW;
 float (*matrices)[16]=parts?calloc(parts,sizeof *matrices):NULL;if(parts&&!matrices)return ENOMEM;
 int error=0;struct ssx3_world_contact *local_hits=NULL;
 /* 1E8470/1EBFF0 build clone matrices from that visited clone's own
  * transform. The root uses the actor's ordinary cached world matrices. */
 int clone=base&&o!=base->object;
 if(clone){const float (*snapshot)[16]=NULL;
  if(base->actor.source_class==3&&base->actor.kind==SSX3_GRID_ACTOR_BASIC){
   const struct ssx3_grid_basic_class3 *v=(const void *)base;
   if(v->active||(v->keep_final&&v->finished))snapshot=(const float (*)[16])v->snapshot;
  }
  int e=ssx3_grid_class4_compose_snapshot(model,base->motions,base->position_2c,
   o->draw.scale,o->draw.lighting_subject.transform,matrices,parts,snapshot);if(e){error=e;goto finish;}}
 int dynamic_clone=dynamic&&o!=dynamic->object;
 if(dynamic_clone){int e=ssx3_grid_class14_compose(o,&dynamic->motion,o->draw.lighting_subject.transform,matrices,parts);if(e){error=e;goto finish;}}
 const float *common_root=o->draw.lighting_subject.transform;
 if(common&&o==common->object){int e=ssx3_grid_class0_root(common,&common_root);if(e){error=e;goto finish;}}
 float scale=o->draw.scale;
 __m128 scale4=_mm_set_ps(1.0f,scale,scale,scale);size_t entry_index=0;int definition_admitted=0;
 for(size_t i=0;i<parts;i++){
  const struct ssx3_patch_model_part *part=&model->parts[i];
  if(base){
   if(!clone){error=ssx3_grid_class4_part_transform(base,(int32_t)i,matrices[i]);if(error)break;}
  }else if(dynamic){
   if(!dynamic_clone){error=ssx3_grid_class14_part_transform(dynamic,(int32_t)i,matrices[i]);if(error)break;}
  }else{
   float local[16];memcpy(local,part->transform,sizeof local);
   _mm_storeu_ps(local+12,_mm_mul_ps(_mm_loadu_ps(local+12),scale4));
   if(part->parent>=0&&(size_t)part->parent>=i){error=EINVAL;break;}
   const float *parent=part->parent<0?common_root:matrices[part->parent];
   memcpy(matrices[i],parent,sizeof matrices[i]);ssx3_native_matrix_multiply(matrices[i],local);
  }
  const struct ssx3_patch_source_group *group=model->groups[i];if(!group)continue;
  size_t index=entry_index;if(material->kind!=2)entry_index++;
  int16_t surface=ssx3_grid_material_surface(&material->parts[i]);
  if((q->object_filter==1&&surface!=-1)||(q->object_filter==2&&surface==-1))continue;
  float inverse[16];memcpy(inverse,matrices[i],sizeof inverse);ssx3_native_matrix_rigid_inverse(inverse,q->zero);
  float reciprocal=ssx3_native_original_div_f32(1.0f,scale);
  struct ssx3_grid_collision_actor local_actor;
  struct ssx3_player_collision_body local_body;
  struct ssx3_player_placement_shape local_shape;
  if(q->collision_actor){
   error=ssx3_grid_collision_actor_project(&local_actor,q->collision_actor,inverse,reciprocal);if(error)break;
   if(material->kind!=2&&!ssx3_world_actor_overlaps_box(&local_actor,group->minimum,group->maximum))continue;
  }else if(q->placement){
   local_shape=*q->placement;float projected[4];__m128 factor=_mm_set_ps(1.0f,reciprocal,reciprocal,reciprocal);
   ssx3_native_project_vector(projected,local_shape.original_start,inverse);
   _mm_storeu_ps(local_shape.start,_mm_mul_ps(_mm_loadu_ps(projected),factor));
   ssx3_native_project_vector(projected,local_shape.original_delta,inverse);
   _mm_storeu_ps(local_shape.delta,_mm_mul_ps(_mm_loadu_ps(projected),factor));
   if(material->kind!=2&&!ssx3_player_placement_overlaps_box(&local_shape,group->minimum,group->maximum))continue;
  }else{
   ssx3_player_world_transform_body(&local_body,q->body,inverse,reciprocal);
   if(material->kind!=2&&!ssx3_player_world_body_overlaps_box(&local_body,group->minimum,group->maximum))continue;
  }
  if(material->kind!=2&&!definition_admitted){
   if(!definition||definition->count<needed||(material->kind==1&&definition->subtype!=1)||
      (material->kind==3&&definition->subtype!=3)){error=ENODATA;break;}
   definition_admitted=1;
  }
  size_t capacity=q->capacity-q->count,n=0;
  if(!local_hits){size_t scratch_capacity=capacity<2?2:capacity;local_hits=malloc(scratch_capacity*sizeof *local_hits);if(!local_hits){error=ENOMEM;break;}}
  if(material->kind==2&&q->collision_actor){int hit=0;
   error=ssx3_world_actor_box(&local_actor,group->minimum,group->maximum,q->zero,&local_hits[0],&hit);n=(size_t)hit;
  }else if(material->kind==2&&q->placement){
   float points[2][4],normals[2][4],fractions[2];
   n=(size_t)ssx3_player_placement_box(&local_shape,group->minimum,group->maximum,points,normals,fractions);
   for(size_t j=0;j<n;j++){memset(&local_hits[j],0,sizeof local_hits[j]);
    memcpy(local_hits[j].point,points[j],sizeof points[j]);memcpy(local_hits[j].normal,normals[j],sizeof normals[j]);
    local_hits[j].distance=fractions[j];local_hits[j].triangle=-1;}
  }else if(material->kind==2){n=(size_t)box_contact(&local_body,group,q->zero,&local_hits[0]);}
  else if(material->kind==1){
   const struct ssx3_grid_record12_entry *entry=&definition->value.entries[index];
   if(q->collision_actor)error=ssx3_world_mesh_actor(entry,&local_actor,(group->flags&1u)!=0,q->zero,local_hits,capacity,&n);
   else if(q->placement)error=ssx3_world_mesh_placement(entry,&local_shape,(group->flags&1u)!=0,q->zero,local_hits,capacity,&n);
   else error=ssx3_world_mesh_contacts_gated(entry,&local_body,(group->flags&1u)!=0,q->zero_direction,q->direction_gate,local_hits,capacity,&n);
  }else if(q->collision_actor){int hit=0;
   error=ssx3_world_actor_pair(&local_actor,&definition->value.actors[index],q->zero,&local_hits[0],&hit);n=(size_t)hit;
  }else if(!q->placement){
   struct ssx3_grid_collision_query query={.root=local_body.root,.parts=local_body.parts,.part_count=local_body.count,.part_capacity=20};
   float correction[4],point[4],direction[4],distance;int hit=0;
   error=ssx3_grid_collision_actor_query(&definition->value.actors[index],&query,correction,point,&hit);
   if(!error&&hit){
    ssx3_world_contact_normalize(correction,direction,&distance);
    memset(&local_hits[0],0,sizeof local_hits[0]);
    memcpy(local_hits[0].point,point,sizeof point);memcpy(local_hits[0].normal,direction,sizeof direction);
    local_hits[0].distance=distance;local_hits[0].triangle=-1;n=1;
   }
  }
  if(error)break;
  if(n>capacity){error=ENOSPC;break;}
  for(size_t j=0;j<n;j++){
   struct ssx3_world_contact *r=&q->records[q->count++];*r=local_hits[j];float point[4],normal[4];
   _mm_storeu_ps(point,_mm_mul_ps(_mm_loadu_ps(r->point),scale4));
   ssx3_native_project_vector(r->point,point,matrices[i]);
   ssx3_native_project_vector(normal,r->normal,matrices[i]);memcpy(r->normal,normal,sizeof normal);
   memcpy(r->auxiliary0,q->zero,sizeof r->auxiliary0);memcpy(r->auxiliary1,q->zero,sizeof r->auxiliary1);
   r->kind=1;r->object=o;r->patch=NULL;r->part=(int32_t)i;
   r->collision_actor=material->kind==3?&definition->value.actors[index]:NULL;
   r->collision_definition=material->kind==3?material->definition:NULL;
   if(surface!=-1)r->material=surface; /* 1ED4xx preserves the hit's own material otherwise. */
  }
 }
 finish:free(local_hits);free(matrices);return error;
}
int ssx3_world_object_collect(struct ssx3_player_world_query *q,struct ssx3_grid_object *o)
{
 if(!q||!o)return EINVAL;
 const struct ssx3_scene_spatial_box *bounds=&o->box;
 if(!(o->spatial.kind&0x20u)){
  if(!(o->spatial.kind&0x40u)||!o->actor)return 0;
  struct ssx3_grid_class4_actor *base=NULL;
  if(o->actor->kind==SSX3_GRID_ACTOR_CLASS4)base=o->actor->class4;
  else if(o->actor->kind==SSX3_GRID_ACTOR_BASIC&&o->actor->basic)base=&o->actor->basic->base;
  if(o->actor->kind==SSX3_GRID_ACTOR_CLASS14&&o->actor->class14){
   int e=ssx3_grid_class14_bounds(o->actor->class14,&bounds);if(e)return e;if(!bounds)return ENODATA;
   for(int i=0;i<3;i++)if(!(q->bounds.minimum[i]<=bounds->maximum[i])||!(bounds->minimum[i]<=q->bounds.maximum[i]))return 0;
   goto bounds_checked;
  }
  if(o->actor->kind==SSX3_GRID_ACTOR_CLASS0&&o->actor->class0){struct ssx3_grid_class0_actor *a=o->actor->class0;
   if(a->retiring)return EBUSY;if(a->init_failure)return a->init_failure;if(a->controller_error)return a->controller_error;if(a->update_failure)return a->update_failure;
   if(!a->attachments||!a->attachments->controller)return 0;
   int e=ssx3_grid_class4_controller_bounds(a->attachments->controller,&bounds);if(e)return e;
   if(!bounds)return ENODATA;for(int i=0;i<3;i++)if(!(q->bounds.minimum[i]<=bounds->maximum[i])||!(bounds->minimum[i]<=q->bounds.maximum[i]))return 0;
   goto bounds_checked;
  }
  if(o->actor->kind==SSX3_GRID_ACTOR_CLASS5&&o->actor->class5){struct ssx3_grid_class5_actor *a=o->actor->class5;
   if(a->retiring)return EBUSY;if(a->failure)return a->failure;bounds=&a->box;
   for(int i=0;i<3;i++)if(!(q->bounds.minimum[i]<=bounds->maximum[i])||!(bounds->minimum[i]<=q->bounds.maximum[i]))return 0;
   goto bounds_checked;
  }
  if(o->actor->kind==SSX3_GRID_ACTOR_CLASS9&&o->actor->class9)return o->actor->class9->retiring?EBUSY:o->actor->class9->failure;
  if(!base){if((o->actor->kind==SSX3_GRID_ACTOR_CLASS15&&o->actor->class15)||(o->actor->kind==SSX3_GRID_ACTOR_DISABLED&&o->actor->disabled)||(o->actor->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS&&o->actor->hidden_paths)||(o->actor->rail&&(o->actor->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||o->actor->kind==SSX3_GRID_ACTOR_SPRING_RAIL)))return 0;return ENOTSUP;}
  if(!base->attachments||!base->attachments->controller)return 0;
  int e=ssx3_grid_class4_controller_bounds(base->attachments->controller,&bounds);if(e)return e;
  /* 1F3BC0 uses inclusive comparisons and declines unordered values. */
  for(int i=0;i<3;i++)if(!(q->bounds.minimum[i]<=bounds->maximum[i])||
    !(bounds->minimum[i]<=q->bounds.maximum[i]))return 0;
 }else{
  __m128 minimum=_mm_set_ps(0.0f,bounds->minimum[2],bounds->minimum[1],bounds->minimum[0]);
  __m128 maximum=_mm_set_ps(0.0f,bounds->maximum[2],bounds->maximum[1],bounds->maximum[0]);
  __m128 a=_mm_cmplt_ps(_mm_loadu_ps(q->bounds.minimum),maximum);
  __m128 b=_mm_cmplt_ps(minimum,_mm_loadu_ps(q->bounds.maximum));
  if((_mm_movemask_ps(a)&_mm_movemask_ps(b)&7)!=7)return 0;
 }
 bounds_checked:
 if(o->actor){struct ssx3_grid_class4_attachments *v=NULL;
  if(o->actor->kind==SSX3_GRID_ACTOR_CLASS4&&o->actor->class4)v=o->actor->class4->attachments;
  else if(o->actor->kind==SSX3_GRID_ACTOR_BASIC&&o->actor->basic)v=o->actor->basic->base.attachments;
  else if(o->actor->kind==SSX3_GRID_ACTOR_CLASS14&&o->actor->class14)v=o->actor->class14->attachments;
  else if(o->actor->kind==SSX3_GRID_ACTOR_CLASS0&&o->actor->class0)v=o->actor->class0->attachments;
  if(v&&v->controller&&v->controller->kind==SSX3_GRID_CLASS4_CONTROLLER_CUSTOM){
   if(!o->actor->lifetime||!ssx3_scene_spatial_lifetime_retain(o->actor->lifetime))return EBUSY;
   int e=custom_contacts(q,o,v->controller);ssx3_scene_spatial_lifetime_release(o->actor->lifetime);return e;}}
 if(o->actor&&o->actor->kind==SSX3_GRID_ACTOR_CLASS5&&o->actor->class5){
  if(!ssx3_scene_spatial_lifetime_retain(o->actor->lifetime))return EBUSY;
  int e=ssx3_grid_class5_collect(o->actor->class5,q);ssx3_scene_spatial_lifetime_release(o->actor->lifetime);return e;}
 if(!o->material)return 0;
 if(o->material->kind!=1&&o->material->kind!=2&&o->material->kind!=3)return 0;
 struct ssx3_grid_actor *actor=o->actor;
 if(actor){
  struct ssx3_grid_class4_actor *base=actor->kind==SSX3_GRID_ACTOR_CLASS4?actor->class4:
   actor->kind==SSX3_GRID_ACTOR_BASIC&&actor->basic?&actor->basic->base:NULL;
  if(!actor->lifetime)return ENOTSUP;
  if(actor->kind==SSX3_GRID_ACTOR_CLASS9&&actor->class9&&(actor->class9->retiring||actor->class9->failure))return actor->class9->retiring?EBUSY:actor->class9->failure;
  if(!base&&!(actor->kind==SSX3_GRID_ACTOR_CLASS0&&actor->class0)&&!(actor->kind==SSX3_GRID_ACTOR_CLASS14&&actor->class14)&&!(actor->kind==SSX3_GRID_ACTOR_CLASS15&&actor->class15)&&!(actor->kind==SSX3_GRID_ACTOR_DISABLED&&actor->disabled)&&!(actor->kind==SSX3_GRID_ACTOR_CLASS9&&actor->class9)&&!(actor->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS&&actor->hidden_paths)&&!(actor->rail&&(actor->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||actor->kind==SSX3_GRID_ACTOR_SPRING_RAIL)))return ENOTSUP;
  if(actor->kind==SSX3_GRID_ACTOR_CLASS0&&actor->class0&&actor->class0->attachments&&actor->class0->attachments->controller&&
     actor->class0->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2&&
     actor->class0->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FIXED&&
     actor->class0->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FOLLOW&&actor->class0->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_PATH1&&
     actor->class0->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT&&
     actor->class0->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_ROLLER)return ENOTSUP;
  if(actor->kind==SSX3_GRID_ACTOR_CLASS14&&actor->class14&&actor->class14->attachments&&actor->class14->attachments->controller&&
     actor->class14->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2&&
     actor->class14->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FIXED&&
     actor->class14->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FOLLOW&&actor->class14->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_PATH1&&
     actor->class14->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT&&
     actor->class14->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_ROLLER)return ENOTSUP;
  /* 1DCF30 asks controller virtual +4C. These three use 1E6EB0 false,
   * so 1ED050 continues through its ordinary per-part mesh collector. */
  if(base&&base->attachments&&base->attachments->controller&&
     base->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2&&
     base->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FIXED&&
     base->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FOLLOW&&base->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_PATH1&&
     base->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT&&
     base->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_ROLLER)return ENOTSUP;
  if(!ssx3_scene_spatial_lifetime_retain(actor->lifetime))return EBUSY;
 }
 int error=static_contacts(q,o);
 if(actor)ssx3_scene_spatial_lifetime_release(actor->lifetime);
 return error;
}
