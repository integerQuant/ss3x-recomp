/* Mode 4 Physics operations over the real Player, World and service owners.
 * Whole-Player frame scheduling remains a separate admission boundary. */
#include "player/state/owner.h"
#include "platform/common/frame_profile.h"
#include "player/state/reset.h"
#include "physics/contacts/mode4_contact.h"
#include "player/state/process.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "physics/world/world_owner.h"
#include "physics/contacts/nearby_impact.h"
#include "physics/contacts/impact.h"
#include "player/physics/step_time.h"
#include "physics/ground/ground_physics_frame.h"
#include "player/manager/manager.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>

static __m128 mode4_sum(__m128 x)
{x=_mm_add_ps(x,_mm_shuffle_ps(x,x,0xb1));return _mm_add_ps(x,_mm_shuffle_ps(x,x,0x4e));}
static float mode4_dot(__m128 a,__m128 b)
{return _mm_cvtss_f32(mode4_sum(_mm_mul_ps(a,b)));}
static float mode4_length(__m128 a)
{return _mm_cvtss_f32(_mm_sqrt_ss(mode4_sum(_mm_mul_ps(a,a))));}
static __m128 mode4_normalize(__m128 x,const struct ssx3_render_world *w)
{
 __m128 n=mode4_sum(_mm_mul_ps(x,x)),r=_mm_rsqrt_ps(n);
 __m128 k=_mm_sub_ps(_mm_loadu_ps(w->normalization_refinement),_mm_mul_ps(_mm_mul_ps(n,r),r));
 return _mm_mul_ps(_mm_mul_ps(_mm_mul_ps(k,r),_mm_loadu_ps(w->normalization_half)),x);
}

int ssx3_player_mode4_progress(struct ssx3_player_mode4_contact *state,const float current[4],
 const struct ssx3_player_step_time *time,int *escape)
{
 if(!state||!current||!escape)return EINVAL;
 int e=ssx3_player_step_time_validate(time);if(e)return e;
 __m128 position=_mm_loadu_ps(current);
 float traveled=mode4_length(_mm_sub_ps(_mm_loadu_ps(state->position_30),position));
 _mm_storeu_ps(state->position_30,position);
 float threshold=time->rate==60?2.0f:ssx3_native_original_mul_f32(2.0f,time->legacy_frames);
 *escape=0;
 if(ssx3_native_original_compare_f32(traveled,threshold)==SSX3_NUM_GREATER)state->value_40=0.0f;
 else {
  state->value_40=ssx3_native_original_add_f32(state->value_40,time->seconds);
  *escape=ssx3_native_original_compare_f32(state->value_40,0.5f)==SSX3_NUM_GREATER;
 }
 return 0;
}

/* 47D30: select the real Rider-body contact with the Human query mode,
 * displace, then resolve the live velocity and surface reaction. */
int ssx3_player_mode4_collision_frame(struct ssx3_player *p,
 const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->world||!s->render_world||!s->module||!s->module->process||!p->motion.rider)return EINVAL;
 if(p->physics.submode==9)return 0;
 struct ssx3_player_step_time time;int time_error=ssx3_player_step_time_read(s,&time);if(time_error)return time_error;
 struct ssx3_player_mode4_contact *state=&p->physics.mode4_contact;
 const struct ssx3_render_world *w=s->render_world;
 const float *zero=s->module->process->player.impact_zero_direction;
 struct ssx3_world_contact hit;int found=0;
 int e=ssx3_player_nearby_select_contact(&p->nearby,p->motion.rider,s->world,zero,
  (uint8_t)!ssx3_player_view_icon_class(p),NULL,p->intersect_hints.wall,&hit,&found);
 if(e||!found)return e;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(hit.distance,0.0f);
 if(order==SSX3_NUM_LESS)return 0;
 __m128 normal=_mm_loadu_ps(hit.normal),surface=_mm_loadu_ps(p->surface_normal);
 float alignment=mode4_dot(surface,normal);
 order=ssx3_native_original_compare_f32(alignment,-0x1.fff2e4p-1f);
 if(order==SSX3_NUM_LESS)return 0;
 if(ssx3_native_original_compare_f32(alignment,0.0f)==SSX3_NUM_LESS)
  normal=mode4_normalize(_mm_sub_ps(normal,_mm_mul_ps(surface,_mm_set1_ps(alignment))),w);
 float displacement[4];_mm_storeu_ps(displacement,_mm_mul_ps(
  _mm_mul_ps(normal,_mm_set1_ps(0x1.19999ap+0f)),_mm_set1_ps(hit.distance)));
 e=ssx3_player_motion_displace(&p->motion,displacement);if(e)return e;
 e=ssx3_player_update_transform(p,w->normalization_refinement,w->normalization_half);if(e)return e;
 int escape=0;e=ssx3_player_mode4_progress(state,p->motion.position,&time,&escape);if(e)return e;
 if(escape){
  __m128 forward=_mm_loadu_ps(p->transform+4);
  float d=mode4_dot(forward,normal);
  __m128 direction;
  if(ssx3_native_original_compare_f32(d,-0x1.ff7ceep-1f)==SSX3_NUM_LESS)direction=forward;
  else direction=mode4_normalize(_mm_sub_ps(forward,_mm_mul_ps(normal,_mm_set1_ps(d))),w);
  _mm_storeu_ps(p->velocity,_mm_mul_ps(direction,_mm_set1_ps(0x1.15c71cp+10f)));
 }
 __m128 velocity=_mm_loadu_ps(p->velocity);
 float incoming=mode4_dot(_mm_sub_ps(_mm_loadu_ps(zero),normal),velocity);
 if(ssx3_native_original_compare_f32(incoming,0.0f)==SSX3_NUM_LESS)return 0;
 struct ssx3_player_impact impact;
 memcpy(impact.point,hit.point,16);
 _mm_storeu_ps(impact.origin,mode4_normalize(velocity,w));
 _mm_storeu_ps(impact.axis,normal);
 float extra=ssx3_native_original_mul_f32(incoming,0.5f);
 if(ssx3_native_original_compare_f32(extra,0x1.bc71c8p+4f)==SSX3_NUM_LESS)extra=0x1.bc71c8p+4f;
 impact.strength=extra;
 float amount=ssx3_native_original_add_f32(incoming,extra);
 _mm_storeu_ps(p->velocity,_mm_add_ps(velocity,_mm_mul_ps(normal,_mm_set1_ps(amount))));
 return ssx3_player_impact_surface_response(p,s,&impact,hit.material);
}

#include "frontend/scenes/scene_lifetime.h"
#include "physics/contacts/collision_response.h"
#include "player/physics/bounds.h"
#include "physics/contacts/pair_response.h"
#include "player/state/transition.h"
#include "player/state/lifecycle.h"
#include "physics/sound/player_jump.h"
/* 481A0: the second mode-4 phase, including its actual 47D30 and peer
 * response. The owner admits this only after the corresponding 46E10 phase. */
int ssx3_player_mode4_second_frame(struct ssx3_player *p,
 const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->render_world||!p->scene_lifetime||!p->motion.rider)return EINVAL;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 if(!scene)return ENODATA;
 struct ssx3_player_mode4_contact *state=&p->physics.mode4_contact;
 ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 int e;
 if(state->flag_20){
  p->channels[SSX3_PLAYER_CHANNEL_5].step=0x1.111112p-5f;
  p->channels[SSX3_PLAYER_CHANNEL_5].target=0.0f;
  e=ssx3_player_launch(p,-1.0f);if(e)return e;
 }
 uint32_t mask=0x16u;
 if(p->physics.submode==12){
  static const uint32_t selections[4]={0x141u,0x16u,2u,2u};
  int32_t index=p->physics.special_trick.index;
  if(index<0||index>=4)return ENODATA;
  mask=selections[index];
 }
 p->motion.rider->selection_mask=mask;
 e=ssx3_player_collision_frame(p,scene,s,NULL);if(e)return e;
 p->motion.rider->selection_mask=3u;
 e=ssx3_player_mode4_collision_frame(p,s);if(e)return e;
 p->motion.rider->selection_mask=UINT32_MAX;
 e=ssx3_player_pair_frame(p,s);if(e)return e;
 if(state->flag_20&&p->physics.mode==4){
  e=ssx3_player_physics_change_mode(p,s,1);if(e)return e;
  struct ssx3_native_sound_context *sound;
  e=ssx3_player_sound_binding(p,&sound);if(e)return e;
  e=ssx3_sound_player_jump(sound,p,s);if(e)return e;
 }
 __m128 velocity=_mm_loadu_ps(p->velocity);float speed=mode4_length(velocity);
 if(ssx3_native_original_compare_f32(speed,p->speed_limit_350)==SSX3_NUM_GREATER){
  float scale=ssx3_native_original_div_f32(p->speed_limit_350,speed);
  _mm_storeu_ps(p->velocity,_mm_mul_ps(velocity,_mm_set1_ps(scale)));
 }
 return 0;
}

#include "physics/ground/ground_probe.h"
#include "physics/ground/ground_contact.h"
#include "grid/objects/object.h"
#include "grid/actors/actor_binding.h"
#include "grid/motion/path.h"
#include "frontend/scenes/mesh_scene.h"
/* Internal 46E10 contact sampling and accepted-normal publication. */
static int mode4_ground_input(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 struct ssx3_player_ground_contact *contact,int *found,int *accepted,float *elapsed,float *normal_speed,
 float *speed_term,float *speed_squared)
{
 struct ssx3_player_mode4_contact *state=&p->physics.mode4_contact;
 const struct ssx3_render_world *w=s->render_world;
 int time_error=ssx3_player_step_elapsed(s,p->reset.value_36c,elapsed);if(time_error)return time_error;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 if(!scene||!scene->bone_transforms)return ENODATA;
 int32_t bone=p->load_prefix.binding.board_root;
 if(bone<0||(size_t)bone>=scene->pose_count)return ENODATA;
 const float *pose=scene->bone_transforms[bone];
 if(p->physics.submode==12)state->result_1c=0.0f;
 __m128 velocity=_mm_loadu_ps(p->velocity);float speed=mode4_length(velocity);
 if(ssx3_native_original_compare_f32(speed,p->speed_limit_350)==SSX3_NUM_GREATER){
  float ratio=ssx3_native_original_div_f32(p->speed_limit_350,speed);
  _mm_storeu_ps(p->velocity,_mm_mul_ps(velocity,_mm_set1_ps(ratio)));
 }
 state->flag_20=1;p->camera_flag_609=0;
 *found=0;*accepted=0;
 int e=ssx3_player_nearby_nearest_ground(&p->nearby,w,pose,300.0f,1,contact,found);
 if(e||!*found)return e;
 if(contact->object&&contact->object->actor){
  int rail=0;e=ssx3_grid_actor_is_rail(contact->object->actor,&rail);if(e)return e;
  if(rail)p->camera_flag_609=1;
 }
 if(contact->path)memcpy(&state->path_id_24,contact->path->header,sizeof state->path_id_24);
 else state->path_id_24=-1;
 if(contact->object&&contact->object->actor){
  e=ssx3_grid_actor_surface_velocity(contact->object->actor,contact);if(e)return e;
 }
 p->surface_material_index=contact->surface_index;
 memcpy(p->surface_contact_position,contact->point,16);
 memcpy(p->reset.vector_430,contact->auxiliary0,16);
 speed=mode4_length(_mm_loadu_ps(p->velocity));
 if(ssx3_native_original_compare_f32(0x1.15c71cp+9f,speed)==SSX3_NUM_GREATER)
  speed=0x1.15c71cp+9f;
 *speed_term=ssx3_native_original_mul_f32(speed,0x1.d7dbf6p-11f);
 *speed_squared=ssx3_native_original_mul_f32(*speed_term,*speed_term);
 if(ssx3_native_original_compare_f32(state->value_14,0x1.333334p-1f)==SSX3_NUM_LESS)
  p->channels[SSX3_PLAYER_CHANNEL_9].current=2.0f;
 e=ssx3_player_ground_validate(&p->nearby,w,pose,p->motion.position_990,
  p->channels[SSX3_PLAYER_CHANNEL_9].current,p->animation_state_398,contact,accepted);
 if(e||!*accepted)return e;
 state->flag_20=0;
 state->value_14=ssx3_native_original_add_f32(state->value_14,*elapsed);
 __m128 normal=_mm_loadu_ps(contact->normal);
 __m128 relative=_mm_sub_ps(_mm_loadu_ps(p->velocity),_mm_loadu_ps(p->reset.vector_430));
 float approach=mode4_dot(relative,normal);
 *normal_speed=approach;
 if(ssx3_native_original_compare_f32(approach,0.0f)==SSX3_NUM_LESS){
  *normal_speed=ssx3_native_original_negate_f32(approach);
  normal=_mm_mul_ps(normal,_mm_set1_ps(-1.0f));
 }
 _mm_storeu_ps(contact->normal,normal);
 _mm_storeu_ps(state->collision_axis_00,normal);
 return 0;
}

int ssx3_player_mode4_relax_velocity(float velocity[4],const float surface[4],const float axis[4],
 float normal_speed,float scale,const struct ssx3_player_step_time *time,uint64_t sequence)
{
 if(!velocity||!surface||!axis)return EINVAL;
 int due=0,e=ssx3_player_ground_filter_due(time,sequence,&due);if(e)return e;
 __m128 relative=_mm_sub_ps(_mm_loadu_ps(velocity),_mm_loadu_ps(surface));
 __m128 normal=_mm_loadu_ps(axis);
 float approach=normal_speed;
 float reference=ssx3_native_original_mul_f32(scale,0x1.111112p-6f);
 float blend=ssx3_native_original_mul_f32(reference,30.0f);
 float remaining=ssx3_native_original_sub_f32(1.0f,blend);
 if(time->rate==90){
  if(remaining>=0.0f&&remaining<=1.0f){
   e=ssx3_player_step_time_decay(time,remaining,&remaining);if(e)return e;
   blend=ssx3_native_original_sub_f32(1.0f,remaining);
  }else if(!due)return 0;
 }
 float old_length=mode4_length(relative);
 __m128 next=_mm_add_ps(_mm_mul_ps(_mm_mul_ps(normal,_mm_set1_ps(approach)),_mm_set1_ps(blend)),
  _mm_mul_ps(relative,_mm_set1_ps(remaining)));
 float new_length=mode4_length(next);
 if(ssx3_native_original_compare_f32(new_length,0x1.0624dep-10f)==SSX3_NUM_GREATER)
  next=_mm_mul_ps(next,_mm_set1_ps(ssx3_native_original_div_f32(old_length,new_length)));
 _mm_storeu_ps(velocity,_mm_add_ps(next,_mm_loadu_ps(surface)));
 return 0;
}

/* Initial accepted-contact relaxation in 46E10, 47174..473BD. */
static int mode4_contact_relax(struct ssx3_player *p,struct ssx3_player_process *process,
 const float pose_position[4],const struct ssx3_player_ground_contact *contact,float elapsed,
 float *forward_offset,float normal_speed,const struct ssx3_player_reset_services *s)
{
 struct ssx3_player_step_time time;int e=ssx3_player_step_time_read(s,&time);if(e)return e;
 __m128 offset=_mm_sub_ps(_mm_loadu_ps(contact->point),_mm_loadu_ps(pose_position));
 __m128 forward=_mm_loadu_ps(p->transform),up=_mm_loadu_ps(p->transform+8);
 *forward_offset=mode4_dot(forward,offset);
 float across=mode4_dot(up,offset);
 float span=ssx3_native_original_mul_f32(elapsed,1000.0f);
 if(ssx3_native_original_compare_f32(across,-span)==SSX3_NUM_LESS)across=-span;
 else if(ssx3_native_original_compare_f32(across,span)==SSX3_NUM_GREATER)across=span;
 _mm_storeu_ps(p->motion.position,_mm_add_ps(_mm_loadu_ps(p->motion.position),
  _mm_mul_ps(up,_mm_set1_ps(across))));
 e=ssx3_player_mode4_relax_velocity(p->velocity,p->reset.vector_430,contact->normal,normal_speed,p->reset.value_36c,
  &time,s->physics_step?s->physics_step->deadline_sequence:0);if(e)return e;
 if(!(process->mode4_gravity_flags&1u)){
  __m128 initial=_mm_set_ps(0.0f,-980.0f,0.0f,0.0f);
  process->mode4_gravity_flags|=1u;
  _mm_storeu_ps(process->mode4_gravity,initial);
 }
 return 0;
}

/* 473BD..47542: preserve the literal zero multiplication in the original
 * gravity/normal calculation and the actual actor +A8 callback. */
static int mode4_contact_accelerate(struct ssx3_player *p,const struct ssx3_player_reset_services *s,struct ssx3_player_process *process,
 const struct ssx3_player_ground_contact *contact,float elapsed,float normal_speed)
{
 __m128 normal=_mm_loadu_ps(contact->normal),gravity=_mm_loadu_ps(process->mode4_gravity);
 __m128 zero_term=_mm_mul_ps(_mm_mul_ps(normal,_mm_set1_ps(normal_speed)),_mm_set1_ps(0.0f));
 __m128 acceleration=_mm_sub_ps(_mm_mul_ps(normal,_mm_set1_ps(mode4_dot(gravity,normal))),zero_term);
 if(ssx3_native_original_compare_f32(p->camera_scalar_368,0.0f)==SSX3_NUM_GREATER){
  float factor=process->mode4_tuning[0];
  if(ssx3_native_original_compare_f32(normal_speed,0.0f)!=SSX3_NUM_GREATER)
   factor=ssx3_native_original_negate_f32(factor);
  factor=ssx3_native_original_mul_f32(factor,p->camera_scalar_368);
  acceleration=_mm_add_ps(acceleration,_mm_mul_ps(normal,_mm_set1_ps(factor)));
 }
 if(contact->object&&contact->object->actor){
  float impulse[4];_mm_storeu_ps(impulse,_mm_sub_ps(gravity,zero_term));
  struct ssx3_player_step_time time;int e=ssx3_player_step_time_read(s,&time);if(e)return e;
  e=ssx3_grid_actor_contact_time(contact->object->actor,contact,impulse,SSX3_GRID_CONTACT_FORCE,&time);if(e)return e;
 }
 __m128 velocity=_mm_add_ps(_mm_loadu_ps(p->velocity),_mm_mul_ps(acceleration,_mm_set1_ps(elapsed)));
 _mm_storeu_ps(p->velocity,velocity);
 _mm_storeu_ps(p->motion.position,_mm_add_ps(_mm_loadu_ps(p->motion.position),_mm_mul_ps(velocity,_mm_set1_ps(elapsed))));
 return 0;
}

#include "player/state/service_scale.h"
#include "player/state/channels.h"
static float mode4_absolute(float value)
{uint32_t bits;memcpy(&bits,&value,4);bits&=0x7fffffffu;memcpy(&value,&bits,4);return value;}
static float mode4_clamp(float value,float low,float high)
{
 if(ssx3_native_original_compare_f32(value,low)==SSX3_NUM_LESS)return low;
 if(ssx3_native_original_compare_f32(value,high)==SSX3_NUM_GREATER)return high;
 return value;
}
/* 47542..478E5: accepted-contact steering and genuine +18/+10 producers. */
static int mode4_contact_steer(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 struct ssx3_player_process *process,const struct ssx3_player_ground_contact *contact,
 float elapsed,float forward_offset,float speed_term,float speed_squared,float *orientation_tilt)
{
 struct ssx3_player_mode4_contact *state=&p->physics.mode4_contact;
 float up_z=p->transform[10];
 float gain=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(
  ssx3_native_pc24_load_extended(mode4_clamp(speed_term,0.5f,2.0f)),
  ssx3_native_original_mul_f32(process->mode4_tuning[1],100.0f)));
 float steering=p->channels[SSX3_PLAYER_CHANNEL_5].current;
 if(ssx3_native_original_compare_f32(up_z,0.0f)==SSX3_NUM_LESS)
  steering=ssx3_native_original_negate_f32(steering);
 steering=ssx3_native_original_mul_f32(steering,gain);
 int near_vertical=ssx3_native_original_compare_f32(mode4_absolute(contact->normal[2]),0x1.d70a3ep-1f)==SSX3_NUM_GREATER;
 enum ssx3_numeric_order since=ssx3_native_original_compare_f32(state->value_14,0x1.333334p-1f);
 float curvature;
 if(since==SSX3_NUM_LESS||near_vertical)curvature=-5.0f;
 else {
  curvature=(p->reset.value_390==4||p->reset.value_390==3)?process->mode4_tuning[1]:process->mode4_tuning[2];
  if(contact->path&&(contact->path->header[0x1c]&4u))
   curvature=ssx3_native_original_mul_f32(curvature,process->mode4_tuning[4]);
  else if(ssx3_native_original_compare_f32(mode4_absolute(forward_offset),process->mode4_tuning[3])==SSX3_NUM_LESS&&
          ssx3_native_original_compare_f32(-1.0f,curvature)==SSX3_NUM_LESS)curvature=-1.0f;
  int present=0;int e=ssx3_player_service_kind_access(p,3,&present);if(e)return e;
  if(!present||!s->characters||!s->service_data)return ENODATA;
  double ratio;e=ssx3_player_service_mode4(s->characters,s->service_data,(unsigned)p->selection_index,p->speed_stat_override_adc,&ratio);
  if(e)return e;
  double denominator=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(process->mode4_tuning[5]),1.0f);
  denominator=ssx3_native_pc24_mul_registers(denominator,ratio);
  denominator=ssx3_native_pc24_add_memory_extended(denominator,1.0f);
  float factor=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_registers(ssx3_native_pc24_load_extended(1.0f),denominator));
  curvature=ssx3_native_original_mul_f32(curvature,factor);
 }
 float offset=forward_offset;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(curvature,0.0f);
 if(order!=SSX3_NUM_LESS&&order!=SSX3_NUM_UNORDERED)offset=mode4_clamp(offset,-20.0f,20.0f);
 float inverse=ssx3_native_original_div_f32(1.0f,speed_squared);
 curvature=ssx3_native_original_mul_f32(curvature,mode4_clamp(inverse,1.0f,4.0f));
 float adjustment=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_registers(
  ssx3_native_pc24_load_extended(steering),ssx3_native_pc24_mul_pair_extended(curvature,offset)));
 if(ssx3_native_original_compare_f32(up_z,0.0f)==SSX3_NUM_LESS&&
    ssx3_native_original_compare_f32(mode4_absolute(forward_offset),20.0f)==SSX3_NUM_LESS){
  float limit=ssx3_native_original_mul_f32(gain,ssx3_native_original_compare_f32(forward_offset,0.0f)==SSX3_NUM_GREATER?-2.0f:2.0f);
  if(ssx3_native_original_compare_f32(forward_offset,0.0f)==SSX3_NUM_GREATER){
   if(ssx3_native_original_compare_f32(adjustment,limit)==SSX3_NUM_GREATER)adjustment=limit;
  }else if(ssx3_native_original_compare_f32(adjustment,limit)==SSX3_NUM_LESS)adjustment=limit;
 }
 float movement=ssx3_native_original_mul_f32(adjustment,elapsed);
 _mm_storeu_ps(p->motion.position,_mm_add_ps(_mm_loadu_ps(p->motion.position),
  _mm_mul_ps(_mm_loadu_ps(p->transform),_mm_set1_ps(movement))));
 int special=p->reset.value_390==4||p->reset.value_390==3;
 float divisor=special?0x1.d41d42p-7f:0x1.111112p-5f;
 state->value_18=mode4_clamp(ssx3_native_original_mul_f32(forward_offset,divisor),-1.0f,1.0f);
 float target=ssx3_native_original_mul_f32(state->value_18,special?0x1.0c1524p-1f:0x1.657184p-2f);
 float tilt_limit=special?0x1.657184p-1f:0x1.657184p-2f;
 *orientation_tilt=mode4_clamp(state->result_1c,-tilt_limit,tilt_limit);
 if(ssx3_native_original_compare_f32(up_z,0.0f)==SSX3_NUM_LESS)target=ssx3_native_original_negate_f32(target);
 state->angle_10=ssx3_player_channel_approach(state->angle_10,target,ssx3_native_original_mul_f32(elapsed,300.0f));
 return 0;
}

#include "physics/contacts/wall_contact.h"
static __m128 mode4_cross(__m128 a,__m128 b)
{
 __m128 br=_mm_shuffle_ps(b,b,0xc9),v=_mm_mul_ps(a,br);
 return _mm_sub_ps(_mm_shuffle_ps(v,v,0xc9),_mm_mul_ps(br,_mm_shuffle_ps(a,a,0xd2)));
}
/* 478E8..47A98. The axis stored at Player+3D0 is the 46AD0 output;
 * Physics+D0 retains the earlier oriented contact normal. */
static int mode4_contact_orientation(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_player_ground_contact *contact,float tilt)
{
 struct ssx3_player_mode4_contact *state=&p->physics.mode4_contact;
 const struct ssx3_render_world *w=s->render_world;
 struct ssx3_player_step_time time;int time_error=ssx3_player_step_time_read(s,&time);if(time_error)return time_error;
 float axis_values[4],cos_angle,sin_angle,cos_tilt,sin_tilt;
 if(!ssx3_native_original_sincos_f32(state->angle_10,&cos_angle,&sin_angle))return EDOM;
 int e=ssx3_player_mode4_axis(state,p,w,contact->normal,axis_values);if(e)return e;
 memcpy(p->surface_normal,axis_values,16);
 __m128 axis=_mm_loadu_ps(axis_values),normal=_mm_loadu_ps(contact->normal);
 __m128 cross=mode4_cross(axis,normal);
 __m128 rotated=_mm_add_ps(_mm_mul_ps(axis,_mm_set1_ps(cos_angle)),_mm_mul_ps(cross,_mm_set1_ps(sin_angle)));
 if(!ssx3_native_original_sincos_f32(tilt,&cos_tilt,&sin_tilt))return EDOM;
 __m128 other=_mm_sub_ps(_mm_mul_ps(cross,_mm_set1_ps(cos_tilt)),_mm_mul_ps(normal,_mm_set1_ps(sin_tilt)));
 __m128 direction=mode4_normalize(mode4_cross(other,rotated),w);
 float alignment=mode4_dot(direction,_mm_loadu_ps(p->transform+4));
 float factor=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(
  ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(alignment),1.0f),0.5f));
 double remaining=ssx3_native_pc24_sub_extended(1.0f,factor);
 double scaled=ssx3_native_pc24_mul_pair_extended(factor,15.0f);
 float gain=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(scaled,remaining));
 float rate=ssx3_native_original_mul_f32(gain,p->reset.value_36c);
 float orientation[4],reference[4];_mm_storeu_ps(orientation,rotated);_mm_storeu_ps(reference,direction);
 return ssx3_player_wall_align_timed(p,w,orientation,reference,rate,0x1.2a05f2p+33f,time.seconds);
}

/* 1D450: the source's vector divide uses RCP plus one refinement. */
static __m128 mode4_divide(__m128 value,float divisor)
{
 __m128 d=_mm_set1_ps(divisor),r=_mm_rcp_ps(d);
 return _mm_mul_ps(value,_mm_sub_ps(_mm_add_ps(r,r),_mm_mul_ps(_mm_mul_ps(d,r),r)));
}
/* 47A9D..47D0E: a found contact declined by 29BC0. This is distinct from
 * an actual nearest-query miss, which reaches 1F050 directly. */
static void mode4_contact_declined(struct ssx3_player *p,const float pose[8],
 const struct ssx3_player_ground_contact *contact)
{
 __m128 normal=_mm_loadu_ps(contact->normal);
 __m128 offset=_mm_sub_ps(_mm_loadu_ps(pose),_mm_loadu_ps(contact->point));
 float length=mode4_length(offset);
 __m128 direction;
 if(ssx3_native_original_compare_f32(length,0x1.0624dep-10f)==SSX3_NUM_LESS)direction=normal;
 else {
  direction=mode4_divide(offset,length);
  if(ssx3_native_original_compare_f32(mode4_absolute(mode4_dot(direction,normal)),0.5f)==SSX3_NUM_GREATER)
   direction=normal;
 }
 __m128 velocity=_mm_loadu_ps(p->velocity);float incoming=mode4_dot(velocity,direction);
 if(ssx3_native_original_compare_f32(incoming,0.0f)==SSX3_NUM_LESS){
  float speed=mode4_length(velocity);
  if(ssx3_native_original_compare_f32(speed,0x1.0624dep-10f)==SSX3_NUM_LESS)direction=normal;
  else {
   float ratio=ssx3_native_original_div_f32(incoming,speed);
   __m128 residual=_mm_sub_ps(direction,_mm_mul_ps(velocity,_mm_set1_ps(ratio)));
   float residual_length=mode4_length(residual);
   if(ssx3_native_original_compare_f32(residual_length,0x1.0624dep-10f)==SSX3_NUM_GREATER)
    direction=mode4_divide(residual,residual_length);
   else direction=mode4_divide(velocity,speed);
  }
 }
 _mm_storeu_ps(p->velocity,_mm_add_ps(velocity,_mm_mul_ps(direction,_mm_set1_ps(0x1.15c71cp+8f))));
}

/* 46E10 complete first phase: the two separate found/declined and no-hit
 * paths retain the original Physics+D0 contents. */
int ssx3_player_mode4_first_frame(struct ssx3_player *p,
 const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->world||!s->render_world||!s->module||!s->module->process||!p->scene_lifetime)return EINVAL;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 if(!scene||!scene->bone_transforms)return ENODATA;
 int32_t bone=p->load_prefix.binding.board_root;
 if(bone<0||(size_t)bone>=scene->pose_count)return ENODATA;
 const float *pose=scene->bone_transforms[bone];
 struct ssx3_player_process *process=&s->module->process->player;
 struct ssx3_player_ground_contact contact;
 int found,accepted;float elapsed,normal_speed,speed_term,speed_squared;
 int e=mode4_ground_input(p,s,&contact,&found,&accepted,&elapsed,&normal_speed,&speed_term,&speed_squared);
 if(e)return e;
 if(ssx3_frame_profile_enabled()&&s->physics_step&&p->local_human_index>=0){
  const struct ssx3_native_physics_stamp *stamp=&s->physics_step->stamp;
  ssx3_frame_profile_log("NATIVE_MODE4_CONTACT monotonic_ns=%llu owner=%llu epoch=%llu step=%llu tick=%u player=%d found=%d accepted=%d rail=%u\n",
   (unsigned long long)ssx3_frame_profile_clock(CLOCK_MONOTONIC),(unsigned long long)stamp->owner,
   (unsigned long long)stamp->epoch,(unsigned long long)stamp->step,stamp->legacy_tick,p->local_human_index,
   found,accepted,(unsigned)p->camera_flag_609);
 }
 if(found){
  if(accepted){
   float offset,tilt;
   e=mode4_contact_relax(p,process,pose,&contact,elapsed,&offset,normal_speed,s);if(e)return e;
   e=mode4_contact_accelerate(p,s,process,&contact,elapsed,normal_speed);if(e)return e;
   e=mode4_contact_steer(p,s,process,&contact,elapsed,offset,speed_term,speed_squared,&tilt);if(e)return e;
   e=mode4_contact_orientation(p,s,&contact,tilt);if(e)return e;
  }else mode4_contact_declined(p,pose,&contact);
 }
 return ssx3_player_update_transform(p,s->render_world->normalization_refinement,s->render_world->normalization_half);
}
