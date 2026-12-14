#include "grid/class4/controller.h"
#include "grid/objects/object.h"
#include "grid/class4/owner.h"
#include "grid/objects/basic_owner.h"
#include "grid/objects/class14_owner.h"
#include "grid/objects/class14_transform.h"
#include "grid/objects/class0_owner.h"
#include "grid/actors/actor_binding.h"
#include "physics/world/object_transform.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
/* Concrete 1E84D0 moving-controller pose update is supplied by its owner. */
int ssx3_grid_class4_controller_update_pose(struct ssx3_grid_class4_controller *);
int ssx3_grid_class0_root(struct ssx3_grid_class0_actor *,const float **);
/* 1E71A0 calls +70 on the bound actor when +64 is true.  In the
 * false case 1D6A50 composes the visited object's part under +60. */
static int follower_part(struct ssx3_grid_object *o,int32_t part,float out[16])
{
 struct ssx3_grid_actor *a=o->actor;if(!a||!a->object)return EINVAL;
 if(a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4){if(part<0)return ERANGE;return ssx3_grid_class4_part_transform(a->class4,part,out);}
 if(a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic){if(part<0)return ERANGE;return ssx3_grid_class4_part_transform(&a->basic->base,part,out);}
 if(a->kind==SSX3_GRID_ACTOR_CLASS14&&a->class14){if(part<0)return ERANGE;return ssx3_grid_class14_part_transform(a->class14,part,out);}
 const float *root=a->object->draw.lighting_subject.transform;
 if(a->kind==SSX3_GRID_ACTOR_CLASS0&&a->class0){int e=ssx3_grid_class0_root(a->class0,&root);if(e)return e;}
 else if(a->kind!=SSX3_GRID_ACTOR_CLASS15&&a->kind!=SSX3_GRID_ACTOR_CLASS5&&
         a->kind!=SSX3_GRID_ACTOR_CLASS9&&a->kind!=SSX3_GRID_ACTOR_HIDDEN_PATHS&&
         a->kind!=SSX3_GRID_ACTOR_DISABLED&&a->kind!=SSX3_GRID_ACTOR_FLOAT_RAIL&&
         a->kind!=SSX3_GRID_ACTOR_SPRING_RAIL)return ENOTSUP;
 return ssx3_player_object_part_transform_root(o,part,root,out);
}
/* 1E3A70 forwards the actual command to virtual +10. Type 2's
 * implementation is the real 1E6DC0 return; other controller types retain
 * their own admission boundary. Spline children are not in this traversal. */
int ssx3_grid_class4_controller_event(struct ssx3_grid_class4_controller *c,int32_t event,float value)
{
 if(!c)return EINVAL;
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_PATH1){ /* 1E79A0 */
  if(event==400){c->speed=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(value,0x1.bc71c8p+4f));c->path1_finished=0;c->enabled=1;}
  else if(event==401){c->path1_finished=0;c->enabled=1;}
  else if(event==402){c->speed=ssx3_native_original_negate_f32(c->speed);c->path1_finished=0;c->enabled=1;}
  return 0;
 }
 if(c->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_FIXED&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_FOLLOW&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_CUSTOM&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_ROLLER)return ENOTSUP;
 (void)event;(void)value;return 0;
}
/* Type-2 virtual +2C = 1E80B0. */
int ssx3_grid_class4_controller_bounds(struct ssx3_grid_class4_controller *c,
 const struct ssx3_scene_spatial_box **out)
{
 if(!c||!out||(c->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_FIXED&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_FOLLOW&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_PATH1&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_CUSTOM&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_ROLLER)||!c->records||!c->object_count)return EINVAL;
 *out=&c->records[0].box;return 0;
}
/* Type-2 virtual +48 = 1E8100. The lead cloned object's transform is the
 * real controller pose; a dirty pose runs the actual owner update first. */
int ssx3_grid_class4_controller_transform(struct ssx3_grid_class4_controller *c,const float **out)
{
 if(!c||!out)return EINVAL;
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_PATH1){if(c->pose_dirty){int e=ssx3_grid_class4_controller_update_pose(c);if(e)return e;}
  *out=c->fixed_matrix;return 0;}
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_FOLLOW){
  if(c->pose_dirty){
   if(c->follow_evaluating)return ENOTSUP; /* actual recursive follow graph */
   c->follow_evaluating=1;
   if(c->follow_object&&c->follow_object->actor){
    float m[16];int e=follower_part(c->follow_object,c->follow_part,m);
    if(e){c->follow_evaluating=0;return e;}
    memcpy(c->fixed_matrix,m,sizeof m);
    __m128 v=_mm_loadu_ps(c->fixed_position);
    __m128 x=_mm_mul_ps(_mm_loadu_ps(m),_mm_shuffle_ps(v,v,0));
    __m128 y=_mm_mul_ps(_mm_loadu_ps(m+4),_mm_shuffle_ps(v,v,0x55));
    __m128 z=_mm_mul_ps(_mm_loadu_ps(m+8),_mm_shuffle_ps(v,v,0xaa));
    __m128 w=_mm_mul_ps(_mm_loadu_ps(m+12),_mm_shuffle_ps(v,v,0xff));
    __m128 p=_mm_add_ps(w,_mm_add_ps(z,_mm_add_ps(y,x)));
    _mm_storeu_ps(c->fixed_matrix+12,_mm_add_ps(_mm_loadu_ps(c->fixed_matrix+12),p));
   }
   c->pose_dirty=0;c->follow_evaluating=0;
  }
  *out=c->fixed_matrix;return 0;
 }
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT||c->kind==SSX3_GRID_CLASS4_CONTROLLER_ROLLER){*out=c->fixed_matrix;return 0;}
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_FIXED||c->kind==SSX3_GRID_CLASS4_CONTROLLER_CUSTOM){
  if(c->pose_dirty){for(unsigned i=0;i<4;i++)c->fixed_matrix[12+i]=c->fixed_position[i];c->pose_dirty=0;}
  *out=c->fixed_matrix;return 0;}
 if(c->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2||!c->objects||!c->object_count)return EINVAL;
 if(c->pose_dirty){int e=ssx3_grid_class4_controller_update_pose(c);if(e)return e;}
 if(!c->objects[0])return ENODATA;
 *out=c->objects[0]->draw.lighting_subject.transform;return 0;
}
