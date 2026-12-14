#include "gameplay/views/chase.h"
#include "player/state/owner.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static __m128 normalize(__m128 v){__m128 q=_mm_mul_ps(v,v);q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));q=_mm_sqrt_ps(q);__m128 r=_mm_rcp_ps(q);return _mm_mul_ps(v,_mm_sub_ps(_mm_add_ps(r,r),_mm_mul_ps(_mm_mul_ps(q,r),r)));}
int ssx3_game_view_chase_construct(struct ssx3_game_view_chase *o,struct ssx3_player *player,
 struct ssx3_game_view_process *process,const struct ssx3_render_world *world,const float refinement[4],const float half[4])
{
 if(!o||o->constructed||!player||!process||!world||!refinement||!half)return EINVAL;
 /* Native allocation initializes the source-unspecified +2D1 byte once;
  * subsequent resets leave that byte alone, as 63DD0 does. */
 memset(o,0,sizeof *o);o->process=process;o->tuning=&process->default_chase;o->world=world;o->refinement=refinement;o->half=half;
 int e=ssx3_game_view_target_bind(&o->calculation.target,player);if(e)return e;
 o->position.calculation=&o->calculation;
 o->motion.position=&o->position;o->recovery.position=&o->position;o->adjust.position=&o->position;
 ssx3_native_game_camera_construct(&o->camera,world->unit_axes[0]);
 o->camera.projection[0]=0x1.921fb6p-1f;o->camera.projection[1]=10.0f;o->camera.projection[2]=30000.0f;
 memcpy(o->calculation.camera_position,world->homogeneous_origin,4*sizeof(float));
 memcpy(o->calculation.heading,world->zero_vector,4*sizeof(float));
 o->position.distance=200.0f;o->position.fov_factor=1.0f;o->position.mode5_time=10.0f;
 o->calculation.fade_ticks=5000;o->calculation.heading_filter.proportional=process->filter_p;
 o->calculation.heading_filter.integral=process->filter_i;o->calculation.heading_filter.derivative=process->filter_d;
 o->constructed=1;return 0;
}
int ssx3_game_view_chase_update(struct ssx3_game_view_chase *o,uint32_t tick)
{
 if(!o||!o->constructed)return EINVAL;struct ssx3_game_view_process *t=o->process;const struct ssx3_render_world *w=o->world;
 const struct ssx3_game_view_chase_tuning *v=o->tuning;
 struct ssx3_game_view_sample s;int e=ssx3_game_view_calculate_velocity(&o->calculation,&t->velocity,w->zero_vector,o->refinement,o->half,&s);if(e)return e;
 if(v->path!=SSX3_CHASE_LOOK_BACK)ssx3_game_view_update_fade(&o->calculation,&s);
 ssx3_game_view_update_mode1(&o->calculation,&s,tick);ssx3_game_view_capture_target(&o->calculation,&s);
 e=ssx3_game_view_update_heading(&o->calculation,&s,&t->heading);if(e)return e;
 e=ssx3_game_view_apply_distance(&o->position,&s,&v->distance,w->unit_axes[2]);if(e)return e;
 struct ssx3_game_view_height_tuning height=v->height;height.smoothing=t->height_smoothing;
 e=ssx3_game_view_apply_height(&o->position,&s,&height,w->unit_axes[2]);if(e)return e;
 e=ssx3_game_view_apply_fov(&o->position,&s,&v->fov,w->unit_axes[2]);if(e)return e;o->camera.projection[0]=o->position.field_of_view;
 if(v->path==SSX3_CHASE_STANDARD){e=ssx3_game_view_apply_mode5(&o->position,&s,&t->mode5,w->unit_axes[2]);if(e)return e;}
 e=ssx3_game_view_apply_target_height(&o->position,&s,&v->target_height,w->unit_axes[2]);if(e)return e;
 if(v->path==SSX3_CHASE_LOOK_BACK)return ssx3_game_view_adjust_transition(&o->adjust,&s,t->transition_threshold,t->transition_enter,t->transition_exit,w->unit_axes[2]);
 e=ssx3_game_view_apply_motion(&o->motion,&s,&t->motion,&v->motion,&t->motion_publication,w->unit_axes[2],w->zero_vector);if(e)return e;
 e=ssx3_game_view_recover(&o->recovery,&s,v->recovery_return,t->recovery_keys,&t->recovery_publication,w->unit_axes[2]);if(e)return e;
 e=ssx3_game_view_adjust_motion(&o->adjust,&s,v->motion_distance,t->motion_retention,w->unit_axes[2],w->zero_vector);if(e)return e;
 if(v->path==SSX3_CHASE_COMPASS)return 0;
 e=ssx3_game_view_adjust_flag(&o->adjust,v->flag_lateral,v->flag_axial,v->flag_vertical,t->flag_retention,w->unit_axes[2],o->refinement,o->half);if(e)return e;
 return ssx3_game_view_adjust_transition(&o->adjust,&s,t->transition_threshold,t->transition_enter,t->transition_exit,w->unit_axes[2]);
}
int ssx3_game_view_chase_frame(struct ssx3_game_view_chase *o,uint32_t tick,int secondary)
{
 if(!o||!o->constructed)return EINVAL;int e;
 if(o->position.fallback_applied){
  e=ssx3_game_view_chase_reset(o,ssx3_game_view_target_identity(&o->calculation.target),tick);if(e)return e;
 }
 e=ssx3_game_view_chase_update(o,tick);if(e)return e;
 /*66C30 does not read its argument.60AD0 writes a separate local enable
  * byte1, so BOTH incoming0 and outgoing1 use66AC0 alignment/smoothing. */
 (void)secondary;
 return ssx3_game_view_commit_pose(&o->pose,&o->position,&o->camera,o->world,o->process->pitch_first,o->process->pitch_second,o->tuning->pitch_rising,o->tuning->pitch_falling);
}
int ssx3_game_view_base_reset_state(struct ssx3_game_view_chase *o,int32_t identity,float initial_height)
{
 if(!o||!o->constructed)return EINVAL;struct ssx3_game_view_calculation *c=&o->calculation;
 if(identity!=ssx3_game_view_target_identity(&c->target))return 0;
 o->position.fallback_applied=0;o->shake.active=0;o->shake.fade=0.0f;
 const float *direction=ssx3_game_view_target_direction(&c->target),*velocity=ssx3_game_view_target_velocity(&c->target);
 o->position.fov_factor=1.0f;o->position.mode5_time=10.0f;o->position.height=initial_height;o->position.scalar_peak=0.0f;
 c->fade_ticks=5000;c->mode1_triggered=0;c->mode1_aux=0;c->mode1_suppress_delay=0;c->mode1_delay=-1;c->last_mode1_tick=0;
 memcpy(c->heading,direction,4*sizeof(float));memcpy(c->previous_velocity,direction,4*sizeof(float));
 _mm_storeu_ps(c->previous_fast_velocity,_mm_mul_ps(_mm_loadu_ps(direction),_mm_set1_ps(2.0f)));
 memcpy(c->previous_horizontal,velocity,4*sizeof(float));c->previous_horizontal[2]=0.0f;
 memset(c->heading_filter.inputs,0,sizeof c->heading_filter.inputs);memset(c->heading_filter.outputs,0,sizeof c->heading_filter.outputs);memset(c->heading_filter.errors,0,sizeof c->heading_filter.errors);c->heading_filter.cursor=0;
 memset(o->adjust.motion_filter,0,sizeof o->adjust.motion_filter);_mm_storeu_ps(o->adjust.held_difference,_mm_mul_ps(_mm_loadu_ps(direction),_mm_set1_ps(250.0f)));
 o->adjust.camera_flag_blend=0.0f;o->adjust.transition=0.5f;o->adjust.transition_state=1;
 o->position.peak_decay=o->position.previous_scalar=o->position.vertical=o->position.stored_height=o->position.stored_target_scalar=0.0f;
 o->motion.primary_offset[0]=o->motion.primary_offset[1]=o->motion.secondary_offset[0]=o->motion.secondary_offset[1]=0.0f;
 o->motion.amplitude=0.0f;o->motion.damping=0.92f;o->motion.strength=1.0f;o->motion.damping_active=1;o->motion.secondary_active=0;
 memcpy(o->recovery.prior_difference,o->world->zero_vector,sizeof o->recovery.prior_difference);
 o->recovery.return_time=o->recovery.blend_time=o->recovery.blend_duration=0.0f;

 return 0;
}
void ssx3_game_view_base_reset_heading(struct ssx3_game_view_chase *o,float direction_scale,float up_scale)
{
 const float *direction=ssx3_game_view_target_direction(&o->calculation.target);
 __m128 heading=_mm_sub_ps(_mm_mul_ps(_mm_loadu_ps(direction),_mm_set1_ps(direction_scale)),_mm_mul_ps(_mm_loadu_ps(o->world->unit_axes[2]),_mm_set1_ps(up_scale)));
 _mm_storeu_ps(o->calculation.heading,normalize(heading));
}
int ssx3_game_view_chase_reset(struct ssx3_game_view_chase *o,int32_t identity,uint32_t tick)
{
 if(!o||!o->constructed)return EINVAL;
 if(identity!=ssx3_game_view_target_identity(&o->calculation.target))return 0;
 int e=ssx3_game_view_base_reset_state(o,identity,o->tuning->initial_height);if(e)return e;
 e=ssx3_game_view_chase_update(o,tick);if(e)return e;
 e=ssx3_game_view_commit_pose(&o->pose,&o->position,&o->camera,o->world,o->process->pitch_first,o->process->pitch_second,o->tuning->pitch_rising,o->tuning->pitch_falling);if(e)return e;
 ssx3_game_view_base_reset_heading(o,o->tuning->reset_direction_scale,o->tuning->reset_up_scale);
 return ssx3_game_view_chase_update(o,tick);
}

int ssx3_game_view_chase_close(struct ssx3_game_view_chase *o)
{
 if(!o)return EINVAL;if(!o->constructed)return 0;
 /*Source serializes the process publications with their consumers. Unpublish
  * only this actual owner's curves; never clear another camera's publication. */
 struct ssx3_game_view_curve_publication *motion=&o->process->motion_publication;
 if(motion->first==&o->motion.primary[0]||motion->second==&o->motion.primary[1]){
  motion->enabled=0;motion->first=NULL;motion->second=NULL;
 }
 struct ssx3_game_view_recovery_publication *recovery=&o->process->recovery_publication;
 if(recovery->curve==&o->recovery.curve){recovery->enabled=0;recovery->curve=NULL;}
 int e=ssx3_game_view_motion_close(&o->motion,motion);if(e)return e;
 e=ssx3_game_view_recovery_close(&o->recovery,&o->process->recovery_publication);if(e)return e;
 e=ssx3_game_view_target_close(&o->calculation.target);if(e)return e;
 o->constructed=0;return 0;
}
