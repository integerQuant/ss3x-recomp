#include "grid/class4/controller.h"
#include "grid/actors/draw_history.h"
#include <math.h>
#include "player/physics/step_time.h"
#include "grid/actors/actor_process.h"
#include "grid/motion/roller_controller.h"
#include "grid/class4/motion.h"
#include "grid/class4/owner.h"
#include "grid/objects/class14_owner.h"
#include "grid/objects/class0_owner.h"
#include "grid/objects/object.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include "scripts/actions/math.h"
#include "services/process/game_process_context.h"
#include "gameplay/session/owner.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include <errno.h>
#include <xmmintrin.h>
/* 1E7C70: one path sample and its live orientation/pose. */
static int path1_pose(struct ssx3_grid_class4_controller *c)
{
 if(!c->records||!c->path.path||!c->render)return EINVAL;
 struct ssx3_grid_class4_controller_record *r=&c->records[0];
 int e=ssx3_grid_controller_path_sample(&c->path,c->distance,r->point,r->tangent,r->extra);if(e)return e;
 r->tangent_x_squared=ssx3_native_original_mul_f32(r->tangent[0],r->tangent[0]);
 r->tangent_y_squared=ssx3_native_original_mul_f32(r->tangent[1],r->tangent[1]);
 __m128 v=_mm_loadu_ps(r->tangent),sq=_mm_mul_ps(v,v);
 sq=_mm_add_ps(sq,_mm_shuffle_ps(sq,sq,0xb1));sq=_mm_add_ps(sq,_mm_shuffle_ps(sq,sq,0x4e));
 __m128 inv=_mm_rsqrt_ps(sq);
 __m128 n=_mm_mul_ps(_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(c->render->normalization_refinement),
  _mm_mul_ps(_mm_mul_ps(sq,inv),inv)),inv),_mm_loadu_ps(c->render->normalization_half)),v);
 float unit[4];_mm_storeu_ps(unit,n);float angles[3]={0,0,0};
 if(c->orientation_mode==2||c->orientation_mode==3){float yaw=ssx3_action_atan2(unit[1],unit[0]);
  angles[2]=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(0.0f,yaw));}
 if(c->orientation_mode==1||c->orientation_mode==3){
  float xy=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(r->tangent_x_squared),r->tangent_y_squared);
  float root=ssx3_native_pc24_store_extended(ssx3_native_pc24_sqrt_extended(ssx3_native_pc24_load_extended(xy)));
  float pitch=ssx3_action_atan2(r->tangent[2],root);
  angles[1]=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(pitch),0.0f);
 }
 e=ssx3_grid_class4_rigid_pose(r->point,angles,c->fixed_matrix);if(e)return e;
 if(ssx3_native_original_compare_f32(c->roll,0)!=SSX3_NUM_EQUAL){float roll[16];
  if(!ssx3_native_matrix_axis_angle(roll,c->render->unit_axes[2],c->roll))return EDOM;
  ssx3_native_matrix_multiply(c->fixed_matrix,roll);}
 c->pose_dirty=0;return 0;
}
/* Type-2 virtual +08 = 1E8E10 → 1E84D0. */
int ssx3_grid_class4_controller_update_pose(struct ssx3_grid_class4_controller *c)
{
 if(c&&c->kind==SSX3_GRID_CLASS4_CONTROLLER_PATH1)return path1_pose(c);
 if(!c||c->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2||!c->objects||!c->records||
    !c->object_count||c->object_count>INT32_MAX||!c->path.path||!c->render)return EINVAL;
 float count=ssx3_native_original_i32_f32((int32_t)c->object_count);
 float step=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(c->path.total),count);
 float distance=c->distance,roll[16];
 int use_roll=ssx3_native_original_compare_f32(c->roll,0.0f)!=SSX3_NUM_EQUAL;
 if(use_roll&&!ssx3_native_matrix_axis_angle(roll,c->render->unit_axes[2],c->roll))return EDOM;
 for(size_t i=0;i<c->object_count;i++){
  if(i)distance=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(distance),step);
  float current=distance;enum ssx3_numeric_order low=ssx3_native_original_compare_f32(current,0);
  if(low==SSX3_NUM_LESS)current=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(current),c->path.total);
  else {enum ssx3_numeric_order high=ssx3_native_original_compare_f32(current,c->path.total);
   if(high==SSX3_NUM_EQUAL||high==SSX3_NUM_GREATER)current=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(current,c->path.total));}
  struct ssx3_grid_class4_controller_record *r=&c->records[i];
  if(fabsf(current-r->draw_distance)>c->path.total*0.5f)ssx3_grid_draw_release(&r->draw_history);
  r->draw_distance=current;
  int e=ssx3_grid_controller_path_sample(&c->path,current,r->point,r->tangent,r->extra);if(e)return e;
  if(!c->objects[i])return ENODATA;
  r->tangent_x_squared=ssx3_native_original_mul_f32(r->tangent[0],r->tangent[0]);
  r->tangent_y_squared=ssx3_native_original_mul_f32(r->tangent[1],r->tangent[1]);
  float angles[3]={0,0,0};
  if(c->orientation_mode==2||c->orientation_mode==3)
   angles[2]=ssx3_native_original_negate_f32(ssx3_action_atan2(r->tangent[1],r->tangent[0]));
  if(c->orientation_mode==1||c->orientation_mode==3){
   float x2=r->tangent_x_squared;
   float y2=r->tangent_y_squared;
   float xy=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(x2),y2);
   angles[1]=ssx3_action_atan2(r->tangent[2],ssx3_native_original_sqrt_f32(xy));
  }
  e=ssx3_grid_class4_rigid_pose(r->point,angles,c->objects[i]->draw.lighting_subject.transform);if(e)return e;
  if(use_roll)ssx3_native_matrix_multiply(c->objects[i]->draw.lighting_subject.transform,roll);
 }
 c->pose_dirty=0;return 0;
}
/* Type-2 virtual +04 = 1E7AE0, followed by +40 = 1E6E80 false. */
static int controller_step(struct ssx3_grid_class4_controller *c,int *pose_changed,const float *interval,const float *frames)
{
 if(!c||!pose_changed)return EINVAL;
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_ROLLER){int e=ssx3_grid_roller_update(c);if(e)return e;*pose_changed=0;return 0;}
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT){
  if(!c->process||!c->snapshot_object)return ENODATA;
  int e=ssx3_avalanche_snapshot_transform(&c->process->avalanche,c->snapshot_object,c->fixed_matrix);
  if(e)return e;*pose_changed=0;return 0; /* 1E6E80 */
 }
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_CUSTOM){ /* 1E7360 */
  if(c->custom_player>=0){
   if(!c->process||!c->process->gameplay||!c->process->gameplay->players)return ENODATA;
   struct ssx3_player_manager *m=c->process->gameplay->players;
   if(!m->constructed||c->custom_player>=6||!m->players[c->custom_player])return ENODATA;
   struct ssx3_player *p=m->players[c->custom_player];if(p->manager_owner!=m)return EINVAL;
   if(p!=m->humans[0]&&p!=m->humans[1])return ENOTSUP;
   float step;int e=(interval?(step=*interval,0):ssx3_native_game_process_step(c->process,&step));if(e)return e;
   c->custom_elapsed=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(step),c->custom_elapsed);
   __m128 delta=_mm_sub_ps(_mm_loadu_ps(p->motion.position),_mm_loadu_ps(c->fixed_position));
   __m128 sq=_mm_mul_ps(delta,delta);sq=_mm_add_ps(sq,_mm_shuffle_ps(sq,sq,0xb1));sq=_mm_add_ps(sq,_mm_shuffle_ps(sq,sq,0x4e));
   float distance=_mm_cvtss_f32(_mm_sqrt_ps(sq));
   if(ssx3_native_original_compare_f32(distance,50.0f)==SSX3_NUM_LESS){c->custom_arrived=1;c->pose_dirty=1;*pose_changed=1;return 0;}
   double ratio=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(c->speed),distance);
   float scale=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ratio,c->custom_elapsed));
   if(frames)scale=ssx3_native_original_mul_f32(scale,*frames);
   __m128 move=_mm_mul_ps(delta,_mm_set1_ps(scale));sq=_mm_mul_ps(move,move);
   sq=_mm_add_ps(sq,_mm_shuffle_ps(sq,sq,0xb1));sq=_mm_add_ps(sq,_mm_shuffle_ps(sq,sq,0x4e));
   float length=_mm_cvtss_f32(_mm_sqrt_ps(sq));
   if(ssx3_native_original_compare_f32(length,distance)==SSX3_NUM_GREATER){move=delta;c->custom_arrived=1;}
   _mm_storeu_ps(c->fixed_position,_mm_add_ps(_mm_loadu_ps(c->fixed_position),move));c->pose_dirty=1;
  }
  *pose_changed=c->pose_dirty!=0;return 0;
 }
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_FOLLOW){c->pose_dirty=1;*pose_changed=1;return 0;}
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_FIXED){*pose_changed=c->pose_dirty!=0;return 0;}
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_PATH1){ /* 1E7820 */
  float step;int e;
  if(ssx3_native_original_compare_f32(c->path1_duration,0)==SSX3_NUM_GREATER){
   e=(interval?(step=*interval,0):ssx3_native_game_process_step(c->process,&step));if(e)return e;
   c->path1_duration=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(c->path1_duration,step));
   e=(interval?(step=*interval,0):ssx3_native_game_process_step(c->process,&step));if(e)return e;
   c->speed=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(step,c->path1_acceleration),c->speed);
  }
  if(c->enabled&&!c->path1_finished){
   e=(interval?(step=*interval,0):ssx3_native_game_process_step(c->process,&step));if(e)return e;
   c->distance=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(step,c->speed),c->distance);
   enum ssx3_numeric_order low=ssx3_native_original_compare_f32(c->distance,0);
   enum ssx3_numeric_order high=ssx3_native_original_compare_f32(c->distance,c->path.total);
   if(low==SSX3_NUM_LESS){
    if(c->path1_mode==0||c->path1_mode==4){c->distance=0;c->enabled=0;c->speed=ssx3_native_original_negate_f32(c->speed);c->path1_finished=1;}
    else if(c->path1_mode==2){c->speed=ssx3_native_original_negate_f32(c->speed);c->distance=ssx3_native_original_negate_f32(c->distance);}
    else c->distance=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(c->distance),c->path.total);
   }else if(high==SSX3_NUM_EQUAL||high==SSX3_NUM_GREATER){
    if(c->path1_mode==0||c->path1_mode==4){c->enabled=0;c->path1_finished=1;
     c->distance=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(c->path.total,0.1f));c->speed=ssx3_native_original_negate_f32(c->speed);}
    else if(c->path1_mode==2){c->speed=ssx3_native_original_negate_f32(c->speed);
     double v=ssx3_native_pc24_sub_extended(c->path.total,0.1f);
     v=ssx3_native_pc24_subtract_reverse_memory(v,c->distance);v=ssx3_native_pc24_subtract_reverse_memory(v,c->distance);
     c->distance=ssx3_native_pc24_store_extended(v);}
    else c->distance=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(c->distance,c->path.total));
   }
   c->pose_dirty=1;
  }
  *pose_changed=c->pose_dirty!=0;return 0;
 }
 if(c->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2||!c->process||!c->path.path)return EINVAL;
 float step;int e=(interval?(step=*interval,0):ssx3_native_game_process_step(c->process,&step));if(e)return e;
 double next=ssx3_native_pc24_mul_pair_extended(step,c->speed);
 float distance=ssx3_native_pc24_add_store(next,c->distance);c->distance=distance;
 enum ssx3_numeric_order low=ssx3_native_original_compare_f32(distance,0.0f);
 if(low==SSX3_NUM_LESS)c->distance=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(distance),c->path.total);
 else {enum ssx3_numeric_order high=ssx3_native_original_compare_f32(distance,c->path.total);
  if(high==SSX3_NUM_EQUAL||high==SSX3_NUM_GREATER)c->distance=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(distance,c->path.total));}
 c->pose_dirty=1;*pose_changed=0;return 0;
}
int ssx3_grid_class4_controller_update(struct ssx3_grid_class4_controller *c,int *changed)
{return controller_step(c,changed,NULL,NULL);}
int ssx3_grid_class4_controller_update_time(struct ssx3_grid_class4_controller *c,const struct ssx3_player_step_time *time,int *changed)
{
 if(!c||!changed)return EINVAL;int e=ssx3_player_step_time_validate(time);if(e)return e;
 struct ssx3_grid_actor_process *owner=c->actor?c->actor->actor.process:c->class14?c->class14->actor.process:c->class0?c->class0->actor.process:NULL;
 if(time->rate==90&&(!owner||owner->physics_rate!=90||!owner->physics_running))return EBUSY;
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_ROLLER){e=ssx3_grid_roller_update_time(c,time);if(!e)*changed=1;return e;}
 if(c->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_PATH1&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_CUSTOM&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT)return ENOTSUP;
 return controller_step(c,changed,&time->seconds,time->rate==60?NULL:&time->legacy_frames);
}
int ssx3_grid_class4_controller_update_effects(struct ssx3_grid_class4_controller *c,int *changed)
{
 if(!c||!changed)return EINVAL;
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_TYPE2||c->kind==SSX3_GRID_CLASS4_CONTROLLER_ROLLER){*changed=0;return 0;}
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_PATH1||c->kind==SSX3_GRID_CLASS4_CONTROLLER_CUSTOM){*changed=c->pose_dirty!=0;return 0;}
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_FIXED||c->kind==SSX3_GRID_CLASS4_CONTROLLER_FOLLOW||c->kind==SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT)return controller_step(c,changed,NULL,NULL);
 return ENOTSUP;
}
/* 1E39A0 → type-2 +0C 1E7BD0 forces the bound actor's +C8;
 * its +14 is the real 1E6DD0 false predicate. */
int ssx3_grid_class4_controller_after_update(struct ssx3_grid_class4_controller *c,int *finish)
{
 if(!c||!finish)return EINVAL;
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_ROLLER){if(!c->roller)return ENODATA;
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(c->roller->elapsed,17);
  *finish=order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER;return 0;}
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_PATH1){*finish=c->path1_finished!=0;c->path1_finished=0;return 0;}
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_FIXED||c->kind==SSX3_GRID_CLASS4_CONTROLLER_FOLLOW||c->kind==SSX3_GRID_CLASS4_CONTROLLER_CUSTOM||c->kind==SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT){*finish=0;return 0;}
 if(c->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2)return EINVAL;
 if(c->class0){struct ssx3_grid_class0_actor *a=c->class0;
  if(!a->object||a->object->actor!=&a->actor||!c->records||!c->object_count)return EINVAL;
  /* Class 0 +C8 is 1D4E50: clear the dirty bit.  The box/extent
   * operation 1DCD10 is +BC, invoked when adopting a controller. */
  a->actor.source_flags&=(unsigned short)~1u;*finish=0;return 0;}
 if(c->class14){struct ssx3_grid_class14_actor *a=c->class14;
  if(!a->object||a->object->actor!=&a->actor)return EINVAL;a->actor.source_flags|=1u;
  int e=ssx3_grid_class14_refresh(a);if(e)return e;
  *finish=0;return 0;}
 if(!c->actor||!c->actor->object||c->actor->object->actor!=&c->actor->actor)return EINVAL;
 struct ssx3_grid_class4_actor *a=c->actor;a->actor.source_flags|=1u;
 if(a->part_count){float pose[16];int e=ssx3_grid_class4_part_transform(a,0,pose);if(e)return e;}
 else {a->changed=1;a->actor.source_flags&=(unsigned short)~1u;}
 *finish=0;return 0;
}
