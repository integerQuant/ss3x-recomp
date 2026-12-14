#include "scripts/player/player_script.h"
#include "player/state/owner.h"
#include "player/physics/step.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "player/animation/pose_math.h"
#include <errno.h>
#include <string.h>

/* 1F860: the stores between the products are part of the original
 * calculation. The remaining products stay in PC24 until the final store. */
static int euler_quaternion(float out[4],float a,float b,float c)
{
 float c0,s0,c1,s1,c2,s2;
 if(!ssx3_native_original_sincos_f32(ssx3_native_original_mul_f32(c,0.5f),&c0,&s0)||
    !ssx3_native_original_sincos_f32(ssx3_native_original_mul_f32(b,0.5f),&c1,&s1)||
    !ssx3_native_original_sincos_f32(ssx3_native_original_mul_f32(a,0.5f),&c2,&s2))return EDOM;
 float A=ssx3_native_original_mul_f32(c2,c1);
 float B=ssx3_native_original_mul_f32(s2,s1);
 float C=ssx3_native_original_mul_f32(s2,c1);
 float D=ssx3_native_original_mul_f32(c2,s1);
 double left=ssx3_native_pc24_mul_pair_extended(C,c0);
 double right=ssx3_native_pc24_mul_pair_extended(D,s0);
 out[2]=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_registers(left,right));
 left=ssx3_native_pc24_mul_pair_extended(D,c0);
 right=ssx3_native_pc24_mul_pair_extended(C,s0);
 out[1]=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(left,right));
 left=ssx3_native_pc24_mul_pair_extended(s0,A);
 right=ssx3_native_pc24_mul_pair_extended(c0,B);
 out[0]=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_registers(left,right));
 left=ssx3_native_pc24_mul_pair_extended(s0,B);
 right=ssx3_native_pc24_mul_pair_extended(c0,A);
 out[3]=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(left,right));
 return 0;
}

/* 230D0..23171. The numeric vectors are the real process-owned values
 * consumed by 1F050; the caller retains the partially changed Player on error. */
int ssx3_player_script_enter_pose(struct ssx3_player_script *o,
 const float refinement[4],const float half[4])
{
 if(!o||!o->player||!o->world||!refinement||!half)return EINVAL;
 struct ssx3_player *p=o->player;
 int history_error=ssx3_player_physics_discontinuity(p);if(history_error)return history_error;
 ssx3_native_project_vector(p->motion.position,o->event_position,o->relative_matrix);
 float q[4],axis[4],result[4],cosine,sine;
 float c=ssx3_native_original_add_f32(o->event_rotation[0],o->rotation[0]);
 float b=ssx3_native_original_add_f32(o->event_rotation[1],o->rotation[1]);
 int error=euler_quaternion(q,0.0f,b,c);if(error)return error;
 double retained=ssx3_native_pc24_add_memory_extended(
  ssx3_native_pc24_load_extended(o->rotation[2]),o->event_rotation[2]);
 float angle=ssx3_native_pc24_store_extended(
  ssx3_native_pc24_sub_memory_extended(retained,0x1.921fb6p+0f));
 if(!ssx3_native_original_sincos_f32(ssx3_native_original_mul_f32(angle,0.5f),&cosine,&sine))return EDOM;
 for(int i=2;i>=0;i--)axis[i]=ssx3_native_original_mul_f32(sine,o->world->unit_axes[2][i]);
 axis[3]=cosine;
 ssx3_animation_quaternion_product(result,q,axis);
 for(unsigned i=0;i<4;i++)p->orientation[i]=result[i];
 return ssx3_player_update_transform(p,refinement,half);
}

/* 23172..231A1 follows the pose publication and precedes real 309E0. */
int ssx3_player_script_enter_velocity(struct ssx3_player_script *o,const float source_zero[4])
{
 if(!o||!o->player||!source_zero)return EINVAL;
 memcpy(o->player->velocity,source_zero,sizeof o->player->velocity);
 o->event_state_ab0=0;return 0;
}

/* 2532A..254D0: the unconditional live script movement after 25040's
 * event-specific animation branch. The six inputs are F71B0's current
 * locals 3..8, read from the same admitted scope by the caller. The actual
 * later pose evaluation, velocity scaling and collision refresh remain the
 * responsibility of that 25040 caller. */
int ssx3_player_script_update_motion(struct ssx3_player_script *o,
 const float values[6],const float refinement[4],const float half[4])
{
 if(!o||!o->player||!values||!refinement||!half)return EINVAL;
 struct ssx3_player *p=o->player;
 float previous_event[4],previous_angles[3],previous_position[4],delta[4],world_delta[4];
 memcpy(previous_event,o->event_position,sizeof previous_event);
 memcpy(previous_angles,o->event_rotation,sizeof previous_angles);
 o->event_position[0]=values[0];o->event_position[1]=values[1];
 o->event_position[2]=values[2];o->event_position[3]=1.0f;
 o->event_rotation[0]=ssx3_native_original_mul_f32(values[3],0x1.1df46ap-6f);
 ssx3_native_sse_sub4(delta,o->event_position,previous_event);
 o->event_rotation[1]=ssx3_native_original_mul_f32(values[4],0x1.1df46ap-6f);
 memcpy(previous_position,p->motion.position,sizeof previous_position);
 o->event_rotation[2]=ssx3_native_original_mul_f32(values[5],0x1.1df46ap-6f);
 ssx3_native_project_vector(world_delta,delta,o->relative_matrix);
 ssx3_native_sse_add4(p->motion.position,p->motion.position,world_delta);
 ssx3_native_sse_sub4(p->velocity,p->motion.position,previous_position);
 float c=ssx3_native_original_sub_f32(o->event_rotation[0],previous_angles[0]);
 float b=ssx3_native_original_sub_f32(o->event_rotation[1],previous_angles[1]);
 float a=ssx3_native_original_sub_f32(o->event_rotation[2],previous_angles[2]);
 float q[4],product[4];int error=euler_quaternion(q,a,b,c);if(error)return error;
 ssx3_animation_quaternion_product(product,q,p->orientation);
 memcpy(p->orientation,product,sizeof product);
 return ssx3_player_update_transform(p,refinement,half);
}
