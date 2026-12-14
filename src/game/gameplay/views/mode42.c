#include "gameplay/views/mode42.h"
#include "player/state/owner.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static __m128 norm2(__m128 a)
{__m128 q=_mm_mul_ps(a,a);q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));return _mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));}
static __m128 normalized(__m128 v,float length)
{__m128 q=_mm_set1_ps(length),r=_mm_rcp_ps(q);return _mm_mul_ps(v,_mm_sub_ps(_mm_add_ps(r,r),_mm_mul_ps(_mm_mul_ps(q,r),r)));}
/* 5F9D0 mixes the actual hips pose and the Player's virtual +10 position. */
int ssx3_game_view_mode42_target(struct ssx3_game_view_mode42 *o,float out[4])
{
 if(!o||!out||!o->base.constructed)return EINVAL;
 struct ssx3_player *p=o->base.calculation.target.player;
 struct ssx3_menu_mesh_scene *scene=p->scene_lifetime?ssx3_menu_scene_lifetime_scene(p->scene_lifetime):p->scene_load.scene;
 int32_t hips=p->load_prefix.binding.hips;
 if(!scene||!scene->bone_transforms||hips<0||(size_t)hips>=scene->pose_count)return ENODATA;
 float weight=o->base.process->mode42.target_blend;
 __m128 first=_mm_mul_ps(_mm_loadu_ps(scene->bone_transforms[hips]),_mm_set1_ps(weight));
 float remain=ssx3_native_original_sub_f32(1.0f,weight);
 __m128 second=_mm_mul_ps(_mm_loadu_ps(p->motion.position),_mm_set1_ps(remain));
 _mm_storeu_ps(out,_mm_add_ps(second,first));return 0;
}
/* 5FA50 maintains the real +380 direction before deriving camera position. */
int ssx3_game_view_mode42_desired(struct ssx3_game_view_mode42 *o,const float velocity[4],float out[4])
{
 if(!o||!velocity||!out||!o->base.constructed)return EINVAL;
 struct ssx3_player *p=o->base.calculation.target.player;const struct ssx3_game_view_mode42_tuning *t=&o->base.process->mode42;
 const float *source=p->physics.mode==5?p->physics.wall_contact.normal:velocity;
 __m128 direction=_mm_loadu_ps(source);float length=_mm_cvtss_f32(_mm_sqrt_ps(norm2(direction)));
 if(ssx3_native_original_compare_f32(length,0.01f)==SSX3_NUM_LESS)direction=_mm_loadu_ps(p->transform+4);
 else direction=normalized(direction,length);
 __m128 original=direction;float remaining=ssx3_native_original_sub_f32(1.0f,t->direction_blend);
 direction=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(o->previous_direction),_mm_set1_ps(t->direction_blend)),_mm_mul_ps(direction,_mm_set1_ps(remaining)));
 length=_mm_cvtss_f32(_mm_sqrt_ps(norm2(direction)));
 if(ssx3_native_original_compare_f32(length,0.02f)==SSX3_NUM_LESS)direction=original;
 else direction=normalized(direction,length);
 _mm_storeu_ps(o->previous_direction,direction);
 float target[4];int e=ssx3_game_view_mode42_target(o,target);if(e)return e;
 __m128 result=_mm_add_ps(_mm_loadu_ps(target),_mm_mul_ps(_mm_loadu_ps(o->base.world->unit_axes[2]),_mm_set1_ps(30.0f)));
 result=_mm_sub_ps(result,_mm_mul_ps(direction,_mm_set1_ps(t->distance)));_mm_storeu_ps(out,result);return 0;
}
static float remap(float low,float high,float value)
{
 if(ssx3_native_original_compare_f32(value,low)==SSX3_NUM_LESS)return 0.0f;
 if(ssx3_native_original_compare_f32(value,high)==SSX3_NUM_GREATER)return 1.0f;
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_registers(ssx3_native_pc24_sub_extended(value,low),ssx3_native_pc24_sub_extended(high,low)));
}
/* 605A0. This is separate from 60B00 and does not invoke Chase's frame. */
int ssx3_game_view_mode42_update(struct ssx3_game_view_mode42 *o,uint32_t tick)
{
 (void)tick;if(!o||!o->base.constructed)return EINVAL;
 struct ssx3_game_view_chase *b=&o->base;struct ssx3_game_view_calculation *c=&b->calculation;
 const struct ssx3_game_view_mode42_tuning *t=&b->process->mode42;struct ssx3_game_view_sample sample;
 int e=ssx3_game_view_calculate_velocity(c,&t->velocity,b->world->zero_vector,b->refinement,b->half,&sample);if(e)return e;
 b->camera.projection[0]=ssx3_native_original_mul_f32(t->fov,0x1.921fb6p-1f);
 __m128 delta=_mm_sub_ps(_mm_loadu_ps(c->target_position),_mm_loadu_ps(c->camera_position));
 float distance=_mm_cvtss_f32(_mm_sqrt_ps(norm2(delta)));
 float ratio=remap(t->near_distance,t->far_distance,distance);
 double retained=ssx3_native_pc24_sub_extended(1.0f,ratio);
 float blend=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(retained,t->position_blend));
 if(sample.physics_mode==5)blend=ssx3_native_pc24_store_extended(ssx3_native_pc24_sqrt_extended(ssx3_native_pc24_load_extended(blend)));
 float desired[4];e=ssx3_game_view_mode42_desired(o,sample.velocity,desired);if(e)return e;
 float remaining=ssx3_native_original_sub_f32(1.0f,blend);
 __m128 result=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(c->camera_position),_mm_set1_ps(blend)),_mm_mul_ps(_mm_loadu_ps(desired),_mm_set1_ps(remaining)));
 _mm_storeu_ps(c->camera_position,result);
 float target[4];e=ssx3_game_view_mode42_target(o,target);if(e)return e;
 result=_mm_add_ps(_mm_loadu_ps(target),_mm_mul_ps(_mm_loadu_ps(b->world->unit_axes[2]),_mm_set1_ps(t->target_height)));
 _mm_storeu_ps(c->target_position,result);return 0;
}
static int commit(struct ssx3_game_view_mode42 *o)
{
 struct ssx3_game_view_chase *b=&o->base;const struct ssx3_game_view_mode42_tuning *t=&b->process->mode42;
 return ssx3_game_view_commit_pose(&b->pose,&b->position,&b->camera,b->world,t->pose_first,t->pose_second,t->pose_rising,t->pose_falling);
}
/* 5FCA0 -> 63DD0 -> virtual 605A0/66C30 ->62570 ->605A0. */
int ssx3_game_view_mode42_reset(struct ssx3_game_view_mode42 *o,int32_t identity,uint32_t tick)
{
 if(!o||!o->base.constructed)return EINVAL;struct ssx3_game_view_chase *b=&o->base;
 if(identity!=ssx3_game_view_target_identity(&b->calculation.target))return 0;
 struct ssx3_player *p=b->calculation.target.player;memcpy(o->previous_direction,p->transform+4,sizeof o->previous_direction);
 int e=ssx3_game_view_mode42_desired(o,p->velocity,b->calculation.camera_position);if(e)return e;
 float target[4];e=ssx3_game_view_mode42_target(o,target);if(e)return e;
 _mm_storeu_ps(b->calculation.target_position,_mm_add_ps(_mm_loadu_ps(target),_mm_mul_ps(_mm_loadu_ps(b->world->unit_axes[2]),_mm_set1_ps(b->process->mode42.target_height))));
 e=ssx3_game_view_base_reset_state(b,identity,b->process->mode42.distance_floor);if(e)return e;
 e=ssx3_game_view_mode42_update(o,tick);if(e)return e;e=commit(o);if(e)return e;
 ssx3_game_view_base_reset_heading(b,b->process->mode42.reset_direction,b->process->mode42.reset_up);
 return ssx3_game_view_mode42_update(o,tick);
}
int ssx3_game_view_mode42_frame(struct ssx3_game_view_mode42 *o,uint32_t tick)
{
 if(!o||!o->base.constructed)return EINVAL;
 if(o->base.position.fallback_applied){int e=ssx3_game_view_mode42_reset(o,ssx3_game_view_target_identity(&o->base.calculation.target),tick);if(e)return e;}
 int e=ssx3_game_view_mode42_update(o,tick);return e?e:commit(o);
}
