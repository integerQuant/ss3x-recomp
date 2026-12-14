#include "grid/class4/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "player/physics/step_time.h"
#include "grid/actors/actor_process.h"
#include "services/process/game_process_context.h"
#include <errno.h>
#include <string.h>
/* Source 1E27C0 through 1E28E6. The caller must next execute 1EB9F0's
 * actual WScript 1671E0(object) and only mark dirty if it still owns object. */
static float absolute(float x)
{uint32_t bits;memcpy(&bits,&x,4);bits&=0x7fffffffu;memcpy(&x,&bits,4);return x;}
static float mul(float a,float b)
{return ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(a,b));}
static float add(float a,float b)
{return ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(a),b);}
void ssx3_grid_class4_integrate(struct ssx3_grid_class4_actor *a,float step)
{
 a->previous_30=a->position_28;
 float force=mul(a->force_4c,a->scale_54);
 if(ssx3_native_original_compare_f32(a->scale_54,0)==SSX3_NUM_LESS)force=-force;
 double delta=ssx3_native_pc24_sub_extended(a->position_28,a->value_70);
 delta=ssx3_native_pc24_mul_extended(delta,a->value_6c);
 force=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(delta,force));
 delta=ssx3_native_pc24_mul_pair_extended(a->value_68,a->acceleration_74);
 force=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(delta,force));
 a->velocity_50=mul(step,a->acceleration_74);
 if(ssx3_native_original_compare_f32(absolute(a->velocity_50),a->limit_64)==SSX3_NUM_GREATER){
  if(ssx3_native_original_compare_f32(a->velocity_50,0)==SSX3_NUM_LESS)a->velocity_50=-a->limit_64;
  else a->velocity_50=a->limit_64;
 }
 a->position_28=add(a->velocity_50,a->position_28);a->previous_34=a->position_28;
 a->acceleration_74=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(force,step),a->acceleration_74);
 enum ssx3_numeric_order lower=ssx3_native_original_compare_f32(a->position_28,a->lower_5c);
 enum ssx3_numeric_order upper=ssx3_native_original_compare_f32(a->position_28,a->upper_60);
 if(lower==SSX3_NUM_LESS||upper==SSX3_NUM_GREATER){
  a->position_28=lower==SSX3_NUM_LESS?a->lower_5c:a->upper_60;
  if(ssx3_native_original_compare_f32(absolute(a->acceleration_74),0.1f)==SSX3_NUM_GREATER)
   a->acceleration_74=mul(a->acceleration_74,a->mode_58);
  else a->velocity_50=a->acceleration_74=0.0f;
 }
 a->position_2c=a->position_28;a->force_4c=0.0f;a->actor.contact_rate=0;
}

int ssx3_grid_class4_integrate_time(struct ssx3_grid_class4_actor *a,const struct ssx3_player_step_time *time)
{
 if(!a||a->actor.kind!=SSX3_GRID_ACTOR_CLASS4||!a->process||!a->actor.bound||!a->object)return EINVAL;int e=ssx3_player_step_time_validate(time);if(e)return e;
 if(time->rate==90&&(!a->actor.process||a->actor.process->physics_rate!=90||!a->actor.process->physics_running))return EBUSY;
 if(a->actor.contact_rate&&a->actor.contact_rate!=time->rate)return EBUSY;
 if(a->update_failure)return a->update_failure;if(a->controller_error)return a->controller_error;if(a->pending_controller)return EBUSY;
 int32_t frequency;e=ssx3_native_game_process_frequency(a->process,&frequency);if(e)return e;if(frequency!=60)return ENOTSUP;
 float limit=a->limit_64;if(time->rate!=60)a->limit_64=mul(limit,time->legacy_frames);
 ssx3_grid_class4_integrate(a,time->seconds);a->limit_64=limit;
 a->motion_rate=time->rate;a->changed=1;a->actor.source_flags|=1u;return 0;
}
