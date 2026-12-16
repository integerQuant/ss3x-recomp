#include "player/state/transition.h"
#include "player/state/owner.h"
#include "physics/contacts/contact_physics.h"
#include "physics/contacts/collision.h"
#include "frontend/scenes/mesh_scene.h"
#include "scripts/world/process.h"
#include "frontend/animation/owner.h"
#include "player/animation/process.h"
#include "services/numeric/game_random.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "scripts/actions/math.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "physics/control/input.h"
#include "player/state/lifecycle.h"
#include "physics/control/control.h"
#include "physics/air/bailout.h"
#include "player/animation/ops.h"
#include "physics/air/landing_animation.h"
#include "player/state/special_trick.h"
#include "gameplay/metrics/scores.h"
#include "physics/contacts/mode4_contact.h"
#include "frontend/scenes/scene_lifetime.h"
#include "player/manager/manager.h"
#include "player/physics/computer_receipt.h"
#include "player/manager/frame.h"
#include "gameplay/metrics/scores.h"
#include "player/speech/metric_speech.h"
#include "player/state/service_scale.h"
#include "physics/sound/player_jump.h"
#include "gameplay/states/transition_manager.h"
#include "player/physics/step_time.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>

/*38D90/3A8A0 ->20DB60/20D7F0: record+0 is category. The final
 * 20F680(1) writes playback rate (+90), NOT the node's blend gain. */
static int leave_contact_animation(struct ssx3_player *p,const struct ssx3_player_reset_services *s,int requested)
{
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists||!s->animations||!s->animations->metadata_initialized)return ENODATA;
 uint32_t current=a->current[1];if(current==0x1b6u)return 0;
 if(current>=SSX3_ANIMATION_SELECTION_COUNT)return EINVAL;
 uint32_t category=s->animations->metadata[current].category;
 if(category!=3&&category!=13)return 0;
 if(!a->lists[1].head)return ENODATA;
 if(category==13&&p->local_human_index>=0&&!p->reset.running&&
    ((p->physics.submode==0&&requested==4&&p->physics.mode==1)||
     (p->physics.submode==4&&requested==0&&p->physics.mode==0)))return 0;
 int error=ssx3_menu_animation_list_fade(a,0,0.1f);if(error)return error;
 float rate=1.0f;memcpy(&a->lists[1].head->transform_parameter,&rate,sizeof rate);return 0;
}
static float rotation_magnitude(float value)
{uint32_t bits;memcpy(&bits,&value,4);bits&=0x7fffffffu;memcpy(&value,&bits,4);return value;}
/* 3BFC0: move the accumulated offsets into the same embedded Physics
 * rotation owner before publishing the signed authored spin goals. */
void ssx3_player_rotation_install_goals(struct ssx3_player_rotation_pose *r,float first,float second)
{
 enum ssx3_numeric_order a=ssx3_native_original_compare_f32(first,0.0f);
 enum ssx3_numeric_order b=ssx3_native_original_compare_f32(second,0.0f);
 r->angle_goal[1]=b==SSX3_NUM_GREATER?0x1.921fb6p+1f:b==SSX3_NUM_LESS?-0x1.921fb6p+1f:0.0f;
 r->angle_goal[0]=a==SSX3_NUM_GREATER?0x1.921fb6p+2f:a==SSX3_NUM_LESS?-0x1.921fb6p+2f:0.0f;
 r->angle_history[1]=ssx3_native_original_add_f32(r->angle_history[1],r->angle_offset[0]);
 r->angle_history[0]=ssx3_native_original_add_f32(r->angle_offset[1],r->angle_history[0]);
 float offset=r->angle_offset[0];r->angle_offset[0]=0.0f;
 r->angle_current[0]=ssx3_native_original_add_f32(r->angle_current[0],offset);
 offset=r->angle_offset[1];r->angle_offset[1]=0.0f;
 r->angle_current[1]=ssx3_native_original_add_f32(offset,r->angle_current[1]);
}

/*3C810: +36C/+378 are Player's314/320 CHANNELS; +3A0/+3A4
 * publish distinct Player348/34C angular rates. */
static int enter_rotation(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!s->module||!s->module->process||!s->render_world)return ENODATA;
 struct ssx3_player_process *t=&s->module->process->player;
 struct ssx3_player_rotation_pose *r=&p->physics.rotation_pose;
 memset(r,0,sizeof *r);r->selection=-1;r->next_time=1.0e30f;
 r->rate[0]=r->rate[1]=t->air_rotation_minimum;
 p->rotation_348=p->rotation_34c=0.0f;
 float a=p->channels[SSX3_PLAYER_ANIMATION_314].current,b=p->channels[SSX3_PLAYER_ANIMATION_320].current;
 if(ssx3_native_float_equal(a,0.0f)&&ssx3_native_float_equal(b,0.0f)){r->state=3;return 0;}
 float maximum=ssx3_native_original_compare_f32(rotation_magnitude(a),rotation_magnitude(b))==SSX3_NUM_GREATER?rotation_magnitude(a):rotation_magnitude(b);
 float rate=ssx3_native_original_mul_f32(s->render_world->player_rotation_speed_scale,maximum);
 if(ssx3_native_original_compare_f32(t->air_rotation_minimum,rate)==SSX3_NUM_GREATER)rate=t->air_rotation_minimum;
 if(!ssx3_native_float_equal(a,0.0f))p->rotation_348=r->rate[0]=rate;
 if(!ssx3_native_float_equal(b,0.0f))p->rotation_34c=r->rate[1]=ssx3_native_original_mul_f32(rate,0x1.555556p-1f);
 r->axis_blend=ssx3_player_rotation_blend_target(p,s->render_world);
 /*3BFC0 is called with (channel320,channel314); the zeroed accumulated
  * angles and offsets are retained while the signed goals are installed. */
 ssx3_player_rotation_install_goals(r,b,a);
 double ratio;int e=ssx3_player_service_rotation(s->characters,s->service_data,(unsigned)p->selection_index,p->speed_stat_override_adc,&ratio);if(e)return e;
 double factor=ssx3_native_pc24_sub_extended(t->air_rotation_animation_multiplier,1.0f);
 factor=ssx3_native_pc24_mul_registers(factor,ratio);float multiplier=ssx3_native_pc24_add_store(factor,1.0f);
 maximum=ssx3_native_original_compare_f32(p->rotation_348,p->rotation_34c)==SSX3_NUM_GREATER?p->rotation_348:p->rotation_34c;
 double playback=ssx3_native_pc24_mul_pair_extended(maximum,multiplier);
 playback=ssx3_native_pc24_divide_memory(playback,s->render_world->player_rotation_speed_scale);
 struct ssx3_menu_animation_owner *aowner=p->load_prefix.animation.animation;
 if(!aowner||!aowner->lists||!aowner->lists[2].head)return ENODATA;
 float stored=ssx3_native_pc24_store_extended(playback);memcpy(&aowner->lists[2].head->transform_parameter,&stored,4);
 r->phase=1;return 0;
}
static int leave_rotation(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!s->module||!s->module->process||!s->render_world)return ENODATA;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists||!a->scene)return ENODATA;
 /*20D7F0(1,.33): remove filter63, start/shorten actual outgoing fades,
  * then publish the list's empty-selection sentinel. */
 int error=ssx3_menu_animation_list_fade(a,1,0.33f);if(error)return error;
 memset(&p->channels[SSX3_PLAYER_ANIMATION_314],0,sizeof p->channels[0]);
 memset(&p->channels[SSX3_PLAYER_ANIMATION_320],0,sizeof p->channels[0]);
 p->channels[SSX3_PLAYER_CHANNEL_13].target=p->channels[SSX3_PLAYER_CHANNEL_14].target=0.0f;
 p->channels[SSX3_PLAYER_CHANNEL_13].step=p->channels[SSX3_PLAYER_CHANNEL_14].step=0x1.111112p-6f;
 int e=ssx3_player_rotation_publish_root(p,a->scene,s->render_world);if(e)return e;
 p->rotation_348=ssx3_native_original_mul_f32(s->module->process->player.air_rotation_exit_multiplier,p->rotation_348);
 if(ssx3_native_original_compare_f32(p->rotation_348,0x1.2d97c8p+2f)==SSX3_NUM_GREATER)p->rotation_348=0x1.f6a7a2p+2f;
 else if(ssx3_native_original_compare_f32(p->rotation_348,0x1.921fb6p+1f)==SSX3_NUM_GREATER)p->rotation_348=0x1.2d97c8p+2f;
 else if(ssx3_native_original_compare_f32(p->rotation_348,0.0f)==SSX3_NUM_GREATER)p->rotation_348=0x1.921fb6p+0f;
 else p->rotation_348=0.0f;
 p->rotation_34c=0.0f;
 if(ssx3_native_original_compare_f32(p->physics.rotation_pose.angle_history[1],p->physics.rotation_pose.angle_goal[1])==SSX3_NUM_GREATER)
  p->rotation_348=ssx3_native_original_negate_f32(p->rotation_348);
 return 0;
}
static int leave_submode(struct ssx3_player *p,const struct ssx3_player_reset_services *s,int requested)
{
 switch(p->physics.submode){
  case 0:case 4:return leave_contact_animation(p,s,requested);
  case 1:{
   if(!s->module||!s->module->process)return ENODATA;
   /*36BB0 addresses the virtual base 0x14 bytes before Player: +3AC is
    * Player+398, and +2F8/+2EC are the channels at +2E4/+2D8. */
   p->animation_state_398=0;
   struct ssx3_player_channel *wake=&p->channels[SSX3_PLAYER_WAKE_2E4];
   struct ssx3_player_channel *lean=&p->channels[SSX3_PLAYER_CHANNEL_10];
   wake->step=ssx3_native_original_mul_f32(s->module->process->player.lean_exit_rate,0x1.111112p-6f);
   wake->target=0.0f;lean->target=0.0f;lean->step=0x1.111112p-5f;
   return 0;
  }
 case 5:{if(p->physics.input_failure)return p->physics.input_failure;int e=leave_rotation(p,s);if(e)p->physics.input_failure=e;return e;}
 case 7:
  if(!s->module||!s->module->process)return ENODATA;
  return ssx3_player_landing_submode_exit(p,&s->module->process->player.landing_transition_step);
 case 8:{
  if(!s->players)return ENODATA;
  if(ssx3_player_manager_tick(s->players)&1u)return 0;
  int e=0;
  if(p->view_icon_class)e=ssx3_player_queue_reaction(p,s->players,4,0.0f);
  struct ssx3_native_sound_context *sound;
  if(!e)e=ssx3_player_sound_binding(p,&sound);
  if(!e)e=ssx3_sound_player_bailout_exit(sound,p,s);
  return e;
 }
 case 11:
  if(!s->module||!s->module->process)return ENODATA;
  p->reset.value_394=0;
  p->channels[SSX3_PLAYER_CHANNEL_7].target=0.0f;
  p->channels[SSX3_PLAYER_CHANNEL_7].step=s->module->process->player.submode11_exit_step;
  return 0;
 case 2:case 3:case 6:case 9:case 10:case 12:case 13:case 14:return 0;
 default:return ENOTSUP;
 }
}
/*48610's virtual base is Player-40: +1C0 is position180, +290
 * velocity250, +410 surface normal3D0, +388/38C angular rates348/34C. */
static int enter_board(struct ssx3_player *p,const struct ssx3_player_reset_services *s,int old)
{
 if(!s->module||!s->module->process||!s->render_world||!p->contact_physics)return ENODATA;
 if(!p->motion.board){int e=ssx3_player_board_collision_open(&p->motion);if(e)return e;}
 memcpy(p->physics.board.previous_position,p->motion.position,sizeof p->motion.position);
 memcpy(p->physics.board.initial_position,p->motion.position,sizeof p->motion.position);
 if(!old){
  __m128 velocity=_mm_loadu_ps(p->velocity),normal=_mm_loadu_ps(p->surface_normal);
  __m128 dot=_mm_mul_ps(velocity,normal);
  dot=_mm_add_ps(dot,_mm_shuffle_ps(dot,dot,0xb1));
  dot=_mm_add_ps(dot,_mm_shuffle_ps(dot,dot,0x4e));
  float projection=ssx3_native_original_load_store_f32(_mm_cvtss_f32(dot));
  _mm_storeu_ps(p->velocity,_mm_sub_ps(velocity,_mm_mul_ps(normal,_mm_set1_ps(projection))));
  p->physics.board.state=0;
 }else{
  p->physics.board.state=1;
  float extent=ssx3_native_original_mul_f32(s->module->process->player.board_contact_extent,0x1.bc71c8p+4f);
  const struct ssx3_render_world *w=s->render_world;
  ssx3_player_contact_physics_configure(p->contact_physics,p->motion.position,p->velocity,extent,
   w->zero_vector,w->unit_axes[2],w->contact_coordinates_default);
 }
 p->physics.board.flag=0;p->rotation_348=p->rotation_34c=0.0f;return 0;
}
int ssx3_player_physics_change_mode(struct ssx3_player *p,const struct ssx3_player_reset_services *s,int requested)
{
 if(!p||!s||!p->physics.constructed)return EINVAL;
 /* Do not exit an implemented owner to publish an unimplemented one. */
 if(requested!=0&&requested!=1&&requested!=2&&requested!=3&&requested!=4&&requested!=5&&requested!=6)return ENOTSUP;
 int error=0;
 switch(p->physics.mode){
 case 0:error=ssx3_player_ground_physics_exit(p,s->players);break;
 case 1:case 2:case 3:case 6:break; /*41580,48390 and default exit are genuine no-ops. */
 case 4:error=ssx3_player_mode4_exit(p,0.0f);break;
 case 5:
  if(!s->module||!s->module->process||!s->render_world)return ENODATA;
  error=ssx3_player_wall_exit(&p->physics.wall_contact,p,s->render_world,&s->module->process->player);break;
 default:return ENOTSUP;
 }
 if(error)return error;
 int old=p->physics.mode;p->physics.mode=requested;
 if(requested==5){int e=ssx3_player_wall_enter(&p->physics.wall_contact,p);if(e)p->physics.input_failure=e;return e;}
 if(requested==2){int e=enter_board(p,s,old);if(e)p->physics.input_failure=e;return e;}
 if(requested==4){
  if(!s->render_world||!p->scene_lifetime){p->physics.input_failure=ENODATA;return ENODATA;}
  struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
  if(!scene){p->physics.input_failure=ENODATA;return ENODATA;}
  int e=ssx3_player_mode4_enter(&p->physics.mode4_contact,p,scene,s->render_world);
  if(e)p->physics.input_failure=e;return e;
 }
 if(requested==0)return ssx3_player_ground_physics_enter(p,s->surfaces,s->players,s->ground_min_factor);
 if(requested==1){
  if(!s->render_world||!s->contact_extent||!p->contact_physics)return ENODATA;
  const struct ssx3_render_world *w=s->render_world;p->physics.contact_mode_from_five=old==5;
  float extent=ssx3_native_original_mul_f32(*s->contact_extent,0x1.bc71c8p+4f);
  ssx3_player_contact_physics_configure(p->contact_physics,p->motion.position,p->velocity,extent,
   w->zero_vector,w->unit_axes[2],w->contact_coordinates_default);
 }
 return 0;
}
/*48770: the real Board subowner records its impulse and Player override.
 * Projection affects this retained impulse, not Player velocity. */
void ssx3_player_board_override(struct ssx3_player *p,const float impulse[4],
 const float angular_impulse[4],const float transform[8])
{
 memcpy(p->pose_override_transform,transform,8*sizeof(float));p->pose_override=1;
 memcpy(p->physics.board.angular_impulse,angular_impulse,4*sizeof(float));
 __m128 velocity=_mm_loadu_ps(impulse);
 if(!p->physics.board.state){
  __m128 normal=_mm_loadu_ps(p->surface_normal),dot=_mm_mul_ps(normal,velocity);
  dot=_mm_add_ps(dot,_mm_shuffle_ps(dot,dot,0xb1));
  dot=_mm_add_ps(dot,_mm_shuffle_ps(dot,dot,0x4e));
  float projection=ssx3_native_original_load_store_f32(_mm_cvtss_f32(dot));
  velocity=_mm_sub_ps(velocity,_mm_mul_ps(normal,_mm_set1_ps(projection)));
 }
 _mm_storeu_ps(p->physics.board.impulse,velocity);
}
/* 48840: release the live board into the actual Player/World motion owner. */
int ssx3_player_board_release(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const float velocity[4],const float angular_velocity[4])
{
 memcpy(p->physics.board.release_angular_velocity,angular_velocity,4*sizeof(float));
 if(velocity!=p->velocity)memcpy(p->velocity,velocity,4*sizeof(float));
 if(!p->physics.board.state){
  __m128 v=_mm_loadu_ps(velocity),n=_mm_loadu_ps(p->surface_normal),dot=_mm_mul_ps(n,v);
  dot=_mm_add_ps(dot,_mm_shuffle_ps(dot,dot,0xb1));
  dot=_mm_add_ps(dot,_mm_shuffle_ps(dot,dot,0x4e));
  float projection=ssx3_native_original_load_store_f32(_mm_cvtss_f32(dot));
  _mm_storeu_ps(p->velocity,_mm_sub_ps(_mm_loadu_ps(p->velocity),_mm_mul_ps(n,_mm_set1_ps(projection))));
 }else{
  if(!s||!s->module||!s->module->process||!s->render_world||!p->contact_physics)return ENODATA;
  const struct ssx3_render_world *w=s->render_world;
  float extent=ssx3_native_original_mul_f32(s->module->process->player.board_contact_extent,0x1.bc71c8p+4f);
  ssx3_player_contact_physics_configure(p->contact_physics,p->motion.position,p->velocity,extent,
   w->zero_vector,w->unit_axes[2],w->contact_coordinates_default);
 }
 p->physics.board.flag=0;return 0;
}
static int enter_bailout(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 p->air_stream_intensity=0.0f;p->effect_intensity_354=0.0f;
 p->physics.bailout.flag_54=0;p->physics.bailout.value_70=0.0f;
 struct ssx3_native_sound_context *sound;int e=ssx3_player_sound_binding(p,&sound);if(e)return e;
 e=ssx3_sound_player_bailout_enter(sound,p);if(e)return e;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 struct ssx3_menu_mesh_scene *scene=a?a->scene:NULL;
 if(!scene||!scene->ready||!scene->bone_transforms||!s->render_world||!s->scripts)return ENODATA;
 int32_t hips=p->load_prefix.binding.hips,board=p->load_prefix.binding.board_child;
 if(hips<0||board<0||(size_t)hips>=scene->pose_count||(size_t)board>=scene->pose_count)return ENODATA;
 memcpy(p->physics.bailout.hips,scene->bone_transforms[hips],8*sizeof(float));
 memcpy(p->physics.bailout.board,scene->bone_transforms[board],8*sizeof(float));
 _mm_storeu_ps(p->physics.bailout.hips,_mm_add_ps(_mm_loadu_ps(p->physics.bailout.hips),_mm_loadu_ps(p->motion.position_990)));
 _mm_storeu_ps(p->physics.bailout.board,_mm_add_ps(_mm_loadu_ps(p->physics.bailout.board),_mm_loadu_ps(p->motion.position_990)));
 p->physics.bailout.phase=0;
 uint32_t category;if(!ssx3_animation_process_category(s->animations,a,2,&category))return ENODATA;
 if(category==0x16u){ssx3_player_board_override(p,p->velocity,s->render_world->zero_vector,p->physics.bailout.board);p->pose_feet_weight_384=0.0f;}
 e=ssx3_player_finish_replay_statistics(p,0);if(e)return e;
 return ssx3_wscript_process_enqueue_wipeout(s->scripts);
}
/*38E40's adjusted base is Player-4: velocity254 is Player250,
 *rotation34C is348 and normal3DC is3D8. */
static int enter_contact_recovery(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p->metrics||!s->module||!s->module->process)return ENODATA;
 float discarded;int e=ssx3_rider_metrics_course_reset(p->metrics,1,&discarded);if(e)return e;
 __m128 square=_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_loadu_ps(p->velocity));
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
 float speed=_mm_cvtss_f32(_mm_sqrt_ps(square));
 p->physics.contact_recovery_phase=
  ssx3_native_original_compare_f32(speed,s->module->process->player.contact_recovery_speed)!=SSX3_NUM_GREATER&&
  ssx3_native_float_equal(p->rotation_348,0.0f)&&
  ssx3_native_original_compare_f32(p->surface_normal[2],0.8f)!=SSX3_NUM_LESS;
 return 0;
}
/*3BCC0: actual embedded submode9 and the SAME per-view TransitionMan
 *created by GameModule, including the original four-slot shape pool. */
static int enter_recovery(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 p->physics.recovery.phase=0;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists||!a->lists[2].head)return ENODATA;
 a->lists[2].head->transform_parameter=0;
 /*3BC90 tests846 and840; it does not add the distinct844 gate. */
 if(!p->animation_events_enabled||p->local_human_index<0)return 0;
 struct ssx3_transition_manager *m=ssx3_gameplay_module_transition(s->module,p->local_human_index);
 if(!m||m->closing)return ENODATA;
 if(m->active){int e=ssx3_transition_manager_reset(m);if(e)return e;}
 const float white[4]={1,1,1,1};
 struct ssx3_transition_shape *second=ssx3_transition_shape_solid(m->pool,white);
 struct ssx3_transition_shape *first=ssx3_transition_shape_solid(m->pool,white);
 return ssx3_transition_manager_start_plain(m,1,first,second,0.5f,0.0f,0.5f,NULL);
}
/*3F380: selected special-trick entry, using the real Rider/score owners. */
static int enter_special_trick(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 int32_t index=p->physics.special_trick.index;if(index<0||index>=4)return ENOTSUP;
 if(!p->metrics||!s->render_world||!s->animations||!s->catalog||!s->random)return ENODATA;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;if(!a||!a->lists)return ENODATA;
 const uint32_t *row=ssx3_player_special_trick_table[index];uint32_t state=p->reset.value_390,selection;
 int e=0;
 if(state==4){e=ssx3_player_animation_future_turn(a,-0x1.921fb6p+0f,s->render_world->unit_axes[2],s->render_world->homogeneous_origin);selection=row[0];}
 else if(state==3)selection=row[1];
 else{
  if(state==2){p->current_stance=0;a->transform_enabled=0;}
  e=ssx3_player_animation_future_turn(a,-0x1.921fb6p+0f,s->render_world->unit_axes[2],s->render_world->homogeneous_origin);
  selection=row[state==2?2:3];
 }
 if(e)return e;
 e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,
  p->load_prefix.character_mask,selection,s->render_world->identity_transform);if(e)return e;
 float gain=ssx3_rider_metrics_begin_special(p->metrics,(int32_t)row[8],(int32_t)state);
 e=ssx3_player_apply_score_gain(p,gain,1);if(e)return e;
 p->reset.value_390=3;p->physics.special_trick.phase=0;
 e=ssx3_menu_animation_list_fade(a,1,0.33f);if(e)return e;
 return ssx3_menu_animation_list_fade(a,0,0.33f);
}
int ssx3_player_physics_change_submode(struct ssx3_player *p,const struct ssx3_player_reset_services *s,int requested)
{
 if(!p||!s||!p->physics.constructed)return EINVAL;
 if(requested!=0&&requested!=1&&requested!=2&&requested!=3&&requested!=4&&requested!=5&&requested!=6&&requested!=7&&requested!=8&&requested!=9&&requested!=10&&requested!=11&&requested!=12&&requested!=13&&requested!=14)return ENOTSUP;
 if(requested==12&&(p->physics.special_trick.index<0||p->physics.special_trick.index>=4))return ENOTSUP;
 if(requested==6){
  /*39310 is already the real complete entry. Preserve its publish-before-
   * entry ordering without pretending that other exit states were cleared. */
  int e=leave_submode(p,s,requested);if(e)return e;
  if(!s->render_world)return ENODATA;
  return ssx3_player_start_physics_enter(p,s->animations,s->catalog,s->random,
   s->render_world->identity_transform,s->render_world->homogeneous_origin,s->render_world->unit_axes[2]);
 }
 int error=leave_submode(p,s,requested);if(error)return error;p->physics.submode=requested;
 if(requested==2){
  p->channels[SSX3_PLAYER_CHANNEL_1].target=0.0f;
  p->channels[SSX3_PLAYER_CHANNEL_1].step=0x1.111112p-5f;
  if(!s->module||!s->module->process)error=ENODATA;
  else error=ssx3_player_select_orientation_animation(p,s,s->module->process->player.jump_animation);
  if(error)p->physics.input_failure=error;return error;
 }
 if(requested==7){
  if(!s->module||!s->module->process)error=ENODATA;
  else error=ssx3_player_landing_submode_enter(&p->physics.landing,p,&s->module->process->player.landing_transition_step);
  if(error)p->physics.input_failure=error;return error;
 }
 if(requested==8){error=enter_bailout(p,s);if(error)p->physics.input_failure=error;return error;}
 if(requested==9){error=enter_recovery(p,s);if(error)p->physics.input_failure=error;return error;}
 if(requested==10){error=enter_contact_recovery(p,s);if(error)p->physics.input_failure=error;return error;}
 if(requested==12){error=enter_special_trick(p,s);if(error)p->physics.input_failure=error;return error;}
 if(requested==11){error=ssx3_player_wall_submode_enter(p,s);if(error)p->physics.input_failure=error;return error;}
 if(requested==5){error=enter_rotation(p,s);if(error)p->physics.input_failure=error;return error;}
 if(requested==0)ssx3_player_physics_enter_submode_zero(p);
 if(requested==1){
  /*36890: the adjusted +3D4 is Player+3C0, NOT a normal vector. */
  p->physics.ground_lean.phase=0;p->reset.physics_3c0=0.0f;
  p->physics.ground_lean.first=p->physics.ground_lean.second=p->physics.ground_lean.third=0.0f;
  p->physics.ground_lean.flag=0;
 }
 if(requested==4){
  float x=p->channels[SSX3_PLAYER_BEND_260].current,y=p->channels[SSX3_PLAYER_CAMERA_290].current;
  uint32_t bits;memcpy(&bits,&x,sizeof bits);bits&=0x7fffffffu;float ax;memcpy(&ax,&bits,sizeof ax);
  p->physics.special_motion.magnitude=ssx3_native_original_compare_f32(y,ax)==SSX3_NUM_GREATER?y:ax;
  p->physics.special_motion.angle=ssx3_action_atan2(y,x);
  p->physics.special_motion.active=p->physics.special_motion.phase=1;p->physics.special_motion.index=-1;
  p->channels[SSX3_PLAYER_ANIMATION_314].target=p->channels[SSX3_PLAYER_ANIMATION_320].target=0.0f;
  p->channels[SSX3_PLAYER_ANIMATION_314].step=p->channels[SSX3_PLAYER_ANIMATION_320].step=0x1.111112p-5f;
 }
 return 0;
}
int ssx3_player_ground_lean_axis(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 float axis,int *taken)
{
 if(!taken)return EINVAL;*taken=0;
 if(!p||!s||!p->physics.constructed||p->load_state!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 if(ssx3_native_float_equal(axis,0.0f)||p->reset.value_390==4||p->reset.value_390==3)return 0;
 if(p->physics.mode==0){
  /*148B0's packed, four-lane sum; only an ordered strictly negative
   * projection declines. This is not the pose's 3-lane dot. */
  __m128 dot=_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_loadu_ps(p->surface_tangent));
  dot=_mm_add_ps(dot,_mm_shuffle_ps(dot,dot,0xb1));
  dot=_mm_add_ps(dot,_mm_shuffle_ps(dot,dot,0x4e));
  if(ssx3_native_original_compare_f32(_mm_cvtss_f32(dot),0.0f)==SSX3_NUM_LESS)return 0;
 }
 if(!s->render_world||!s->animations||!s->catalog||!s->random)return ENODATA;
 int right=ssx3_native_original_compare_f32(axis,0.0f)==SSX3_NUM_GREATER;
 int e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,
  s->random,p->load_prefix.character_mask,right?0x18u:0x20u,s->render_world->identity_transform);
 if(!e){
  p->animation_state_398=right?1:2;
  e=ssx3_player_physics_change_submode(p,s,1);
 }
 /*Selection can already advance RNG or alter Rider lists, even on error.
  * Use the packet owner's existing latch rather than allowing a replay. */
 if(e){p->physics.input_failure=e;return e;}
 *taken=1;return 0;
}
int ssx3_player_ground_lean(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_replay_input_record *packet,int *taken)
{
 if(!p||!packet||p->physics.submode!=0)return EINVAL;
 return ssx3_player_ground_lean_axis(p,s,ssx3_player_input_axis6(packet->second,6),taken);
}
static int lean_select(struct ssx3_player *p,const struct ssx3_player_reset_services *s,uint32_t selection)
{
 int e=ENODATA;
 if(s->render_world&&s->animations&&s->catalog&&s->random)
  e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,
   s->random,p->load_prefix.character_mask,selection,s->render_world->identity_transform);
 if(e)p->physics.input_failure=e;
 return e;
}
int ssx3_player_ground_lean_begin(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_replay_input_record *packet)
{
 if(!p||!s||!packet||!p->physics.constructed||p->load_state!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 if(p->physics.submode!=1||p->physics.ground_lean.phase!=0)return EINVAL;
 struct ssx3_player_channel *lean=&p->channels[SSX3_PLAYER_CHANNEL_10];
 struct ssx3_player_channel *wake=&p->channels[SSX3_PLAYER_WAKE_2E4];
 float forward=ssx3_player_input_axis6(packet->second,0);
 float side=ssx3_player_input_axis6(packet->second,6);
 uint32_t bits;memcpy(&bits,&side,4);bits&=0x7fffffffu;memcpy(&side,&bits,4);
 enum ssx3_numeric_order half=ssx3_native_original_compare_f32(side,0.5f);
 if(ssx3_native_float_equal(forward,0.0f)&&(half==SSX3_NUM_LESS||half==SSX3_NUM_EQUAL)){
  lean->target=0.0f;
  lean->step=ssx3_native_original_mul_f32(p->reset.value_36c,0x1.111112p-5f);
  p->physics.ground_lean.phase=3;
  return lean_select(p,s,p->animation_state_398==2?0x21u:0x19u);
 }
 if(!s->module||!s->module->process)return ENODATA;
 wake->target=0.5f;
 double rate=ssx3_native_pc24_mul_pair_extended(s->module->process->player.lean_exit_rate,p->reset.value_36c);
 wake->step=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(rate,0x1.111112p-6f));
 lean->target=1.0f;
 lean->step=ssx3_native_original_mul_f32(p->reset.value_36c,0x1.111112p-5f);
 if(!ssx3_native_float_equal(lean->current,1.0f))return 0;
 if(!p->metrics){p->physics.input_failure=ENODATA;return ENODATA;}
 float contribution=ssx3_rider_metrics_begin_ground(p->metrics,p->animation_state_398);
 int e=ssx3_player_apply_score_gain(p,contribution,1u);
 if(e){p->physics.input_failure=e;return e;}
 p->physics.ground_lean.phase=1;
 e=lean_select(p,s,p->animation_state_398==2?0x24u:0x1cu);if(e)return e;
 struct ssx3_player_channel *balance=&p->channels[SSX3_PLAYER_CHANNEL_12];
 balance->current=balance->target=p->animation_state_398==2?1.0f:0.0f;
 balance->step=0.0f;return 0;
}
int ssx3_player_ground_lean_release(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_replay_input_record *packet,int *taken)
{
 if(!taken)return EINVAL;*taken=0;
 if(!p||!s||!packet||!p->physics.constructed||p->load_state!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 if(p->physics.submode!=1||p->physics.ground_lean.phase!=1)return EINVAL;
 struct ssx3_player_step_time time;int time_error=ssx3_player_step_time_read(s,&time);if(time_error)return time_error;
 float forward=ssx3_player_input_axis6(packet->second,0);
 float side=ssx3_player_input_axis6(packet->second,6);
 uint32_t bits;memcpy(&bits,&side,4);bits&=0x7fffffffu;memcpy(&side,&bits,4);
 enum ssx3_numeric_order half=ssx3_native_original_compare_f32(side,0.5f);
 if(ssx3_native_float_equal(forward,0.0f)&&(half==SSX3_NUM_LESS||half==SSX3_NUM_EQUAL)){
  /*Source stores the product only after adding the prior elapsed value. */
  double elapsed=ssx3_native_pc24_mul_pair_extended(p->reset.value_36c,time.seconds);
  p->physics.ground_lean.third=ssx3_native_pc24_add_store(elapsed,p->physics.ground_lean.third);
 }else p->physics.ground_lean.third=0.0f;
 int release=ssx3_native_original_compare_f32(p->physics.ground_lean.third,0.5f)==SSX3_NUM_GREATER;
 if(!release&&p->animation_state_398==2)
  release=ssx3_native_original_compare_f32(forward,0.8f)==SSX3_NUM_GREATER;
 if(!release&&p->animation_state_398==1)
  release=ssx3_native_original_compare_f32(forward,-0.8f)==SSX3_NUM_LESS;
 struct ssx3_player_channel *wake=&p->channels[SSX3_PLAYER_WAKE_2E4];
 if(release){
  wake->target=0.0f;wake->step=ssx3_native_original_mul_f32(p->reset.value_36c,0x1.111112p-5f);
 }
 int ready=release&&ssx3_native_original_compare_f32(wake->current,0.5f)==SSX3_NUM_LESS;
 if(!ready)ready=ssx3_native_float_equal(wake->current,0.0f);
 if(!ready)return 0;
 struct ssx3_player_channel *lean=&p->channels[SSX3_PLAYER_CHANNEL_10];
 lean->target=0.0f;lean->step=ssx3_native_original_mul_f32(p->reset.value_36c,0x1.111112p-5f);
 int e=lean_select(p,s,p->animation_state_398==2?0x21u:0x19u);if(e)return e;
 p->physics.ground_lean.phase=3;*taken=1;return 0;
}
int ssx3_player_ground_lean_resume(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_replay_input_record *packet,int *waiting,int *resumed)
{
 if(!waiting||!resumed)return EINVAL;*waiting=*resumed=0;
 if(!p||!s||!packet||!p->physics.constructed||p->load_state!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 if(p->physics.submode!=1||p->physics.ground_lean.phase!=3)return EINVAL;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists)return ENODATA;
 uint32_t selection=a->current[2];
 struct ssx3_player_channel *lean=&p->channels[SSX3_PLAYER_CHANNEL_10];
 if((selection!=0x19u&&selection!=0x21u)||
    ssx3_native_original_compare_f32(lean->current,0.0f)!=SSX3_NUM_GREATER)return 0;
 *waiting=1;
 float axis=ssx3_player_input_axis6(packet->second,0);
 int negative=ssx3_native_original_compare_f32(axis,-0.5f)==SSX3_NUM_LESS;
 int positive=ssx3_native_original_compare_f32(axis,0.5f)==SSX3_NUM_GREATER;
 if(!((selection==0x21u&&negative)||(selection==0x19u&&positive)))return 0;
 int e=lean_select(p,s,negative?0x20u:0x18u);if(e)return e;
 p->animation_state_398=negative?2:1;
 lean->target=1.0f;lean->step=ssx3_native_original_mul_f32(p->reset.value_36c,0x1.111112p-5f);
 p->physics.ground_lean.phase=0;*resumed=1;return 0;
}
/*36A00's original three intervals. Keep PC24 arithmetic until the caller's
 * F32 store; repeated coordinates and unordered inputs retain source branches. */
double ssx3_player_curve4_evaluate(const float p[4][2],float value)
{
 unsigned i;
 if(ssx3_native_original_compare_f32(value,p[1][0])==SSX3_NUM_GREATER){
  if(ssx3_native_original_compare_f32(value,p[2][0])==SSX3_NUM_GREATER){
   if(ssx3_native_original_compare_f32(value,p[3][0])==SSX3_NUM_GREATER)return p[3][1];
   i=2;
  }else i=1;
 }else{
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(value,p[0][0]);
  if(order==SSX3_NUM_LESS)return p[0][1];
  i=0;
 }
 double y=ssx3_native_pc24_sub_extended(p[i+1][1],p[i][1]);
 double x=ssx3_native_pc24_sub_extended(value,p[i][0]);
 double numerator=ssx3_native_pc24_mul_registers(y,x);
 double denominator=ssx3_native_pc24_sub_extended(p[i+1][0],p[i][0]);
 double fraction=ssx3_native_pc24_divide_registers(numerator,denominator);
 return ssx3_native_pc24_add_memory_extended(fraction,p[i][1]);
}
float ssx3_player_curve4_sample(const float p[4][2],float value)
{return ssx3_native_pc24_store_extended(ssx3_player_curve4_evaluate(p,value));}
int ssx3_player_ground_lean_balance(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_replay_input_record *packet,int *taken)
{
 if(!taken)return EINVAL;*taken=0;
 if(!p||!s||!packet||!p->physics.constructed||p->load_state!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 if(p->physics.submode!=1||p->physics.ground_lean.phase!=1)return EINVAL;
 if(!s->module||!s->module->process)return ENODATA;
 struct ssx3_player_process *t=&s->module->process->player;
 struct ssx3_player_channel *wake=&p->channels[SSX3_PLAYER_WAKE_2E4];
 float dt;int time_error=ssx3_player_step_elapsed(s,p->reset.value_36c,&dt);if(time_error)return time_error;
 p->physics.ground_lean.first=ssx3_native_original_add_f32(dt,p->physics.ground_lean.first);
 if(ssx3_native_float_equal(wake->current,1.0f))
  p->physics.ground_lean.second=ssx3_native_original_add_f32(dt,p->physics.ground_lean.second);
 else p->physics.ground_lean.second=0.0f;
 float target=ssx3_player_input_axis6(packet->second,0);
 if(p->animation_state_398==2)target=ssx3_native_original_negate_f32(target);
 if(ssx3_native_original_compare_f32(target,0.0f)==SSX3_NUM_LESS)target=0.0f;
 enum ssx3_numeric_order elapsed=ssx3_native_original_compare_f32(p->physics.ground_lean.first,t->lean_balance_ramp_seconds);
 if(elapsed==SSX3_NUM_LESS||elapsed==SSX3_NUM_EQUAL){
  double limit=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(1.0f),t->lean_balance_ramp_seconds);
  limit=ssx3_native_pc24_mul_extended(limit,p->physics.ground_lean.first);
  limit=ssx3_native_pc24_add_memory_extended(limit,1.0f);
  float maximum=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(limit,0.5f));
  if(ssx3_native_original_compare_f32(maximum,target)==SSX3_NUM_LESS)target=maximum;
 }else{
  float side=ssx3_player_input_axis6(packet->second,6);uint32_t bits;memcpy(&bits,&side,4);bits&=0x7fffffffu;memcpy(&side,&bits,4);
  if(ssx3_native_original_compare_f32(target,side)!=SSX3_NUM_GREATER)target=side;
  target=ssx3_native_original_compare_f32(target,0.5f)==SSX3_NUM_GREATER?1.0f:0.0f;
 }
 enum ssx3_numeric_order desired=ssx3_native_original_compare_f32(target,0.5f);
 enum ssx3_numeric_order actual=ssx3_native_original_compare_f32(wake->current,0.5f);
 int crossing=((desired==SSX3_NUM_LESS||desired==SSX3_NUM_EQUAL)&&actual==SSX3_NUM_GREATER)||
  ((desired==SSX3_NUM_GREATER||desired==SSX3_NUM_EQUAL)&&actual==SSX3_NUM_LESS);
 float rate=t->lean_exit_rate;int e=0;
 if(!crossing){
  float first=ssx3_player_curve4_sample(t->lean_balance_curve[0].point,wake->current);
  float second=ssx3_player_curve4_sample(t->lean_balance_curve[1].point,wake->current);
  double ratio=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(1.0f),t->lean_balance_curve_seconds);
  float blend=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ratio,p->physics.ground_lean.first));
  if(ssx3_native_original_compare_f32(blend,1.0f)!=SSX3_NUM_LESS)blend=1.0f;
  double a=ssx3_native_pc24_sub_extended(1.0f,blend);
  a=ssx3_native_pc24_mul_extended(a,first);
  double b=ssx3_native_pc24_mul_pair_extended(blend,second);
  rate=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(a,b));
  if(ssx3_native_original_compare_f32(wake->current,0.8f)==SSX3_NUM_GREATER){
   struct ssx3_native_sound_context *sound=NULL;e=ssx3_player_sound_binding(p,&sound);
   if(!e)e=ssx3_player_lean_warning(sound,p,s->service_data);
   if(e)goto failed;
  }
 }
 wake->target=target;wake->step=ssx3_native_original_mul_f32(rate,dt);
 if(ssx3_native_original_compare_f32(p->physics.ground_lean.second,t->lean_balance_bailout_seconds)==SSX3_NUM_GREATER){
  if(!s->render_world){e=ENODATA;goto failed;}
  __m128 square=_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_loadu_ps(p->velocity));
  square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
  square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
  struct ssx3_player_bailout_contact contact;
  memcpy(contact.point,p->motion.position,sizeof contact.point);
  contact.strength=_mm_cvtss_f32(_mm_sqrt_ps(square));
  /*The intervening velocity/length temporary occupies unused input+10.
   *2F5B0 consumes the actual default normal at input+20 instead. */
  _mm_storeu_ps(contact.normal,_mm_sub_ps(_mm_loadu_ps(s->render_world->zero_vector),
   _mm_loadu_ps(s->render_world->homogeneous_origin)));
  e=ssx3_player_bailout(p,s,p->animation_state_398==2?0x167u:0x166u,0,p->surface_material_index,&contact);
  if(e)goto failed;*taken=1;
 }
 return 0;
 failed:p->physics.input_failure=e;return e;
}
static float lean_abs(float value)
{uint32_t bits;memcpy(&bits,&value,4);bits&=0x7fffffffu;memcpy(&value,&bits,4);return value;}
static int lean_turn_clip(uint32_t selection)
{return selection==0x1du||selection==0x1eu||selection==0x25u||selection==0x26u;}
/*379A0 must inspect the real current selection before choosing the metric
 * half-turn or future-Rider-only stance operation. */
static int lean_stop_turn(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 uint32_t selection=a->current[2];if(!lean_turn_clip(selection))return 0;
 enum ssx3_numeric_order half=ssx3_native_original_compare_f32(lean_abs(p->channels[SSX3_PLAYER_CHANNEL_12].current),0.5f);
 int first=selection==0x1du||selection==0x1eu;
 int metric=first?(half==SSX3_NUM_EQUAL||half==SSX3_NUM_GREATER):(half==SSX3_NUM_LESS||half==SSX3_NUM_EQUAL);
 int e;
 if(metric){
  if(!p->metrics)return ENODATA;
  float gain=ssx3_rider_metrics_ground_turn(p->metrics,p->animation_state_398);
  e=ssx3_player_apply_score_gain(p,gain,1u);if(e)return e;
  e=lean_select(p,s,first?0x24u:0x1cu);if(e)return e;
  p->animation_state_398=first?2:1;return 0;
 }
 e=ssx3_player_lean_toggle_stance(p,s->render_world);if(e)return e;
 return lean_select(p,s,first?0x1cu:0x24u);
}
/*37B30: capture the balance magnitude before379A0 changes stance/channel.
 * The genuine2C5E0 is RET; clearing390 is its complete caller-visible work. */
int ssx3_player_ground_lean_jump(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_replay_input_record *packet,int *taken)
{
 if(!taken)return EINVAL;*taken=0;
 if(!p||!s||!packet||!p->physics.constructed||p->load_state!=7||p->physics.submode!=1)return EINVAL;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 if(packet->first&0x20000u)p->physics.ground_lean.flag=1;
 int released=p->physics.ground_lean.flag&&!(packet->first&0x20000u);
 float balance=lean_abs(p->channels[SSX3_PLAYER_CHANNEL_12].current);
 if(!released)return 0;
 int e=lean_stop_turn(p,s);if(e)goto failed;
 e=lean_select(p,s,ssx3_native_original_compare_f32(balance,0.5f)==SSX3_NUM_GREATER?0x23u:0x1bu);if(e)goto failed;
 p->reset.value_390=0;
 if(!s->module||!s->module->process){e=ENODATA;goto failed;}
 e=ssx3_player_launch(p,s->module->process->player.jump_charge);if(e)goto failed;
 e=ssx3_player_physics_change_mode(p,s,1);if(e)goto failed;
 e=ssx3_player_physics_change_submode(p,s,5);if(e)goto failed;
 struct ssx3_native_sound_context *sound;
 e=ssx3_player_sound_binding(p,&sound);
 if(!e)e=ssx3_sound_player_jump(sound,p,s);
 if(e)goto failed;
 *taken=1;return 0;
failed:p->physics.input_failure=e;return e;
}
int ssx3_player_ground_lean_steer(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_replay_input_record *packet,int *taken)
{
 if(!taken)return EINVAL;*taken=0;
 if(!p||!s||!packet||!p->physics.constructed||p->load_state!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 if(p->physics.submode!=1||p->physics.ground_lean.phase!=1)return EINVAL;
 struct ssx3_player_step_time time;int time_error=ssx3_player_step_time_read(s,&time);if(time_error)return time_error;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists||!s->render_world||!s->module||!s->module->process)return ENODATA;
 struct ssx3_player_channel *balance=&p->channels[SSX3_PLAYER_CHANNEL_12];
 struct ssx3_player_channel *wake=&p->channels[SSX3_PLAYER_WAKE_2E4];
 float forward=ssx3_player_input_axis6(packet->second,0),side=ssx3_player_input_axis6(packet->second,6);
 float dominant=ssx3_native_original_compare_f32(lean_abs(forward),lean_abs(side))==SSX3_NUM_GREATER?forward:side;
 float input=lean_abs(dominant);
 __m128 dot=_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_loadu_ps(p->surface_tangent));
 dot=_mm_add_ps(dot,_mm_shuffle_ps(dot,dot,0xb1));dot=_mm_add_ps(dot,_mm_shuffle_ps(dot,dot,0x4e));
 int e=0;
 if(ssx3_native_original_compare_f32(input,0.1f)==SSX3_NUM_LESS||
    ssx3_native_original_compare_f32(_mm_cvtss_f32(dot),0.0f)==SSX3_NUM_LESS||p->physics.ground_lean.flag){
  /*378E0: no new clamp or clock; preserve the strict half thresholds. */
  enum ssx3_numeric_order low=ssx3_native_original_compare_f32(balance->current,-0.5f);
  enum ssx3_numeric_order high=ssx3_native_original_compare_f32(balance->current,0.5f);
  balance->target=low==SSX3_NUM_LESS?-1.0f:high==SSX3_NUM_GREATER?1.0f:0.0f;
  balance->step=ssx3_native_original_mul_f32(p->reset.value_36c,0x1.99999cp-6f);
  float value=lean_abs(balance->current);
  if(ssx3_native_original_compare_f32(value,0.2f)==SSX3_NUM_GREATER&&
     ssx3_native_original_compare_f32(value,0.8f)==SSX3_NUM_LESS){*taken=1;return 0;}
  if(ssx3_native_original_compare_f32(input,0.1f)==SSX3_NUM_LESS)p->physics.ground_lean.third=1.0f;
  e=lean_stop_turn(p,s);goto done;
 }
 if(p->current_stance)side=ssx3_native_original_negate_f32(side);
 float angle=ssx3_action_atan2(side,forward);
 float old_angle=ssx3_native_original_mul_f32(balance->current,0x1.921fb6p+1f);
 float difference=ssx3_action_wrap_angle(ssx3_native_original_sub_f32(angle,old_angle));
 uint32_t selection=a->current[2];int turning=lean_turn_clip(selection);
 enum ssx3_numeric_order snap=ssx3_native_original_compare_f32(lean_abs(difference),0x1.e28c76p-2f);
 if(!turning&&(snap==SSX3_NUM_GREATER||snap==SSX3_NUM_EQUAL)){
  balance->step=0.0f;
  if(ssx3_native_original_compare_f32(lean_abs(balance->current),0.5f)==SSX3_NUM_GREATER)
   balance->target=balance->current=ssx3_native_original_compare_f32(difference,0.0f)==SSX3_NUM_GREATER?-0.85f:0.85f;
  else balance->target=balance->current=ssx3_native_original_compare_f32(difference,0.0f)==SSX3_NUM_LESS?-0.15f:0.15f;
 }else{
  float interval=time.rate==60?0x1.111112p-5f:ssx3_native_original_add_f32(time.seconds,time.seconds);
  double delta=ssx3_native_pc24_mul_pair_extended(p->reset.value_36c,interval);
  float change=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(delta,difference));
  double next=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(change),old_angle);
  if(ssx3_native_original_compare_f32(old_angle,0.0f)==SSX3_NUM_LESS&&ssx3_native_original_compare_f32(change,0.0f)==SSX3_NUM_GREATER)
   next=ssx3_native_pc24_sub_memory_extended(next,0x1.921fb6p+2f);
  else if(ssx3_native_original_compare_f32(old_angle,0.0f)==SSX3_NUM_GREATER&&ssx3_native_original_compare_f32(change,0.0f)==SSX3_NUM_LESS)
   next=ssx3_native_pc24_add_memory_extended(next,0x1.921fb6p+2f);
  float wrapped=ssx3_action_wrap_angle(ssx3_native_pc24_store_extended(next));
  balance->current=balance->target=ssx3_native_original_mul_f32(wrapped,0x1.45f306p-2f);balance->step=0.0f;
 }
 float value=lean_abs(balance->current);
 enum ssx3_numeric_order low=ssx3_native_original_compare_f32(value,0.15f),high=ssx3_native_original_compare_f32(value,0.85f);
 if(low==SSX3_NUM_LESS||low==SSX3_NUM_UNORDERED||high==SSX3_NUM_GREATER||high==SSX3_NUM_UNORDERED){e=lean_stop_turn(p,s);goto done;}
 wake->target=0.5f;
 double rate=ssx3_native_pc24_mul_pair_extended(s->module->process->player.lean_exit_rate,p->reset.value_36c);
 wake->step=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(rate,0x1.111112p-6f));
 int positive=ssx3_native_original_compare_f32(balance->current,0.0f)==SSX3_NUM_GREATER;
 uint32_t wanted=p->animation_state_398==1?(positive?0x1du:0x1eu):(positive?0x25u:0x26u);
 if(selection!=wanted){
  if(!turning){e=ssx3_player_lean_toggle_stance(p,s->render_world);if(e)goto done;}
  e=lean_select(p,s,wanted);if(e)goto done;
 }
 *taken=1;
 done:if(e)p->physics.input_failure=e;return e;
}
/*2DD80: consume only an eligible, due reaction. Player890/894 are the
 * cached upper-body mask including morph, not independent offset fields. */
int ssx3_player_update_reaction(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!p->physics.constructed||p->load_state!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 if(!p->reset.value_3b8)return 0;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists||!s->players)return ENODATA;
 uint32_t category;
 if(!s->animations||!s->animations->metadata_initialized)return ENODATA;
 if(!ssx3_animation_process_category(s->animations,a,2,&category))return EINVAL;
 if(category==5u)return 0;
 if(!ssx3_animation_process_category(s->animations,a,1,&category))return EINVAL;
 if(category)return 0;
 if(!ssx3_animation_process_category(s->animations,a,2,&category))return EINVAL;
 if(category==10u)return 0;
 uint32_t bits=ssx3_player_manager_tick(s->players)-(uint32_t)p->reset.value_3b4;
 int32_t elapsed;memcpy(&elapsed,&bits,sizeof elapsed);
 if(elapsed<0)return 0;
 int e=0;
 if(elapsed<180){
  uint32_t kind=p->reset.value_3b8;
  if(kind>=1&&kind<=4){
   uint64_t mask=p->load_prefix.binding.upper;
   a->mask[0]=(uint32_t)mask;a->mask[1]=(uint32_t)(mask>>32);
   e=lean_select(p,s,kind==4?0x13au:0x13bu);
   a->mask[0]=a->mask[1]=UINT32_MAX;
   if(e)goto failed;
   if(kind<=2){
    struct ssx3_native_sound_context *sound;e=ssx3_player_sound_binding(p,&sound);
    if(!e)e=ssx3_sound_player_reaction(sound,p,s,(uint8_t)(kind==2));
    if(e)goto failed;
   }
  }else if((kind==5||kind==6)&&
   ssx3_native_original_compare_f32(lean_abs(p->channels[SSX3_PLAYER_CHANNEL_1].current),0.75f)==SSX3_NUM_LESS&&
   p->physics.submode==0){e=lean_select(p,s,0x13eu);if(e)goto failed;}
 }
 p->reset.value_3b4=-1;p->reset.value_3b8=0;return 0;
failed:p->physics.input_failure=e;return e;
}
int ssx3_player_ground_lean_reverse(struct ssx3_player *p,const struct ssx3_player_reset_services *s,int *taken)
{
 if(!taken)return EINVAL;*taken=0;
 if(!p||!s||!p->physics.constructed||p->load_state!=7||p->physics.submode!=1)return EINVAL;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists)return ENODATA;
 uint32_t selection=a->current[2];
 if(selection==0x17u||selection==0x1fu){*taken=1;return 0;}
 if(selection==0x25u||selection==0x26u||selection==0x1du||selection==0x1eu||
    p->physics.mode!=0||!ssx3_native_float_equal(p->rotation_348,0.0f))return 0;
 int turned,e=ssx3_player_reverse_stance(p,s->render_world,&turned);
 if(e){p->physics.input_failure=e;return e;}
 if(!turned)return 0;
 int first=p->animation_state_398==1;
 e=lean_select(p,s,first?0x17u:0x1fu);if(e)return e;
 p->animation_state_398=first?2:1;*taken=1;return 0;
}
int ssx3_player_enter_script_physics(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 /*22F70 calls submode13 before mode3, even when already in those states. */
 int e=ssx3_player_physics_change_submode(p,s,13);if(e)return e;
 return ssx3_player_physics_change_mode(p,s,3);
}
int ssx3_player_transition_initial_course(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||p->physics.mode!=3||p->physics.submode!=13)return EINVAL;
 int e=ssx3_player_physics_change_submode(p,s,0);if(e)return e;
 return ssx3_player_physics_change_mode(p,s,0);
}
int ssx3_player_transition_initial_special(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->render_world||!s->contact_extent||!p->contact_physics||
    p->physics.mode!=3||p->physics.submode!=13)return EINVAL;
 int e=ssx3_player_physics_change_mode(p,s,1);if(e)return e;
 return ssx3_player_physics_change_submode(p,s,4);
}

/*36D30: the ground-lean owner observes the real Physics mode switch to
 *airborne, finishes its return turn/score, then enters submode5. */
int ssx3_player_ground_lean_air(struct ssx3_player *p,const struct ssx3_player_reset_services *s,int *taken)
{
 if(!taken)return EINVAL;*taken=0;
 if(!p||!s||!p->physics.constructed||p->load_state!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 if(p->physics.mode!=1)return 0;
 p->reset.value_390=0; /*2C5E0 is RET. */
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists||!p->metrics)return ENODATA;
 uint32_t selection=a->current[2];int turn=lean_turn_clip(selection),e=0;
 if(p->physics.ground_lean.phase==2){
  if(!turn){*taken=1;return 0;}
  struct ssx3_player_channel *balance=&p->channels[SSX3_PLAYER_CHANNEL_12];
  balance->step=ssx3_native_original_mul_f32(p->reset.value_36c,0x1.99999cp-6f);
  float magnitude=lean_abs(balance->current);
  if(selection==0x1du||selection==0x1eu){
   enum ssx3_numeric_order order=ssx3_native_original_compare_f32(balance->current,0.0f);
   balance->target=order==SSX3_NUM_LESS?-1.0f:1.0f;
   order=ssx3_native_original_compare_f32(magnitude,0.85f);
   if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED){*taken=1;return 0;}
  }else{
   balance->target=0.0f;
   enum ssx3_numeric_order order=ssx3_native_original_compare_f32(magnitude,0.15f);
   if(order==SSX3_NUM_GREATER||order==SSX3_NUM_UNORDERED){*taken=1;return 0;}
  }
  float amount=ssx3_rider_metrics_ground_turn(p->metrics,p->animation_state_398);
  e=ssx3_player_apply_score_gain(p,amount,1u);if(e)goto failed;
  e=ssx3_player_finish_lean_score(p,&amount);if(e)goto failed;
  e=ssx3_player_apply_score_gain(p,amount,1u);if(e)goto failed;
  e=lean_select(p,s,0x11fu);if(e)goto failed;
 }else if(turn){p->physics.ground_lean.phase=2;*taken=1;return 0;}
 else {e=lean_select(p,s,p->animation_state_398==1?0x1bu:0x23u);if(e)goto failed;}
 e=ssx3_player_physics_change_submode(p,s,5);if(e)goto failed;
 *taken=1;return 0;
failed:p->physics.input_failure=e;return e;
}

int ssx3_player_contact_recovery(struct ssx3_player *p,const struct ssx3_player_reset_services *s,int *taken)
{
 if(!taken)return EINVAL;*taken=0;
 if(!p||!s||!p->physics.constructed||p->load_state!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
 if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED)return 0;
 int e=ssx3_player_physics_change_submode(p,s,10);if(e){p->physics.input_failure=e;return e;}
 *taken=1;return 0;
}

/*2DA60: finish the actual390 posture, preserving Player/Rider turn order. */
int ssx3_player_finish_posture(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!p->physics.constructed||p->load_state!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 uint32_t state=p->reset.value_390;if(!state)return 0;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 const struct ssx3_render_world *w=s->render_world;int e=0;
 if(!a||!a->lists||!w)return ENODATA;
 if(p->physics.mode==1){
  if(state==3||state==4){e=ssx3_player_animation_future_turn(a,0.0f,w->unit_axes[2],w->homogeneous_origin);if(e)goto failed;}
  e=lean_select(p,s,state==3?0x11au:state==4?0x115u:0x10cu);if(e)goto failed;
 }else if(!p->physics.mode){
  if(state==3||state==4){
   float angle=state==3?0x1.921fb6p+0f:-0x1.921fb6p+0f,up[4];memcpy(up,p->transform+8,sizeof up);
   e=ssx3_player_turn_axis(p,w,up,angle);if(e)goto failed;
   e=ssx3_player_script_animation_turn(a,angle,w->unit_axes[2],w->homogeneous_origin);if(e)goto failed;
   e=ssx3_player_animation_future_turn(a,0.0f,w->unit_axes[2],w->homogeneous_origin);if(e)goto failed;
  }
  e=lean_select(p,s,5u);if(e)goto failed;
 }
 p->reset.value_390=0;return 0;
failed:p->physics.input_failure=e;return e;
}
int ssx3_player_ground_lean_end(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!p->physics.constructed||p->load_state!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 if(!p->load_prefix.animation.animation||!p->load_prefix.animation.animation->lists)return ENODATA;
 struct ssx3_player_channel *balance=&p->channels[SSX3_PLAYER_CHANNEL_12];
 balance->step=ssx3_native_original_mul_f32(p->reset.value_36c,0x1.99999cp-6f);
 balance->target=ssx3_native_original_compare_f32(balance->current,-0.5f)==SSX3_NUM_LESS?-1.0f:
  ssx3_native_original_compare_f32(balance->current,0.5f)==SSX3_NUM_GREATER?1.0f:0.0f;
 int e=lean_stop_turn(p,s);if(e)goto failed;
 if(p->animation_state_398==1||p->animation_state_398==2){float amount;
  e=ssx3_player_finish_lean_score(p,&amount);if(e)goto failed;
  e=ssx3_player_apply_score_gain(p,amount,1u);if(e)goto failed;
 }
 return 0;
failed:p->physics.input_failure=e;return e;
}
/*380F0 calls each decision once, in the original order. */
int ssx3_player_ground_lean_active(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_replay_input_record *packet)
{
 if(!p||!s||!packet)return EINVAL;
 int taken=0,e=ssx3_player_ground_lean_reverse(p,s,&taken);if(e||taken)return e;
 e=ssx3_player_ground_lean_jump(p,s,packet,&taken);if(e||taken)return e;
 e=ssx3_player_ground_lean_steer(p,s,packet,&taken);if(e||taken)return e;
 e=ssx3_player_ground_lean_balance(p,s,packet,&taken);if(e||taken)return e;
 return ssx3_player_ground_lean_release(p,s,packet,&taken);
}

/*371B0: run the real return/re-entry decision before its score/posture
 *finish, including the distinct landed-on-rail mode4 branch. */
int ssx3_player_ground_lean_return(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_replay_input_record *packet)
{
 int waiting=0,resumed=0,e=ssx3_player_ground_lean_resume(p,s,packet,&waiting,&resumed);
 if(e||waiting)return e;
 if(p->animation_state_398==1||p->animation_state_398==2){float amount;
  e=ssx3_player_finish_lean_score(p,&amount);if(e)goto failed;
  e=ssx3_player_apply_score_gain(p,amount,1u);if(e)goto failed;
 }
 if(p->physics.mode==4){
  e=ssx3_player_landing_animation(p,s,0);if(e)goto failed;
  e=ssx3_player_physics_change_submode(p,s,7);
 }else{
  e=ssx3_player_finish_posture(p,s);if(e)goto failed;
  e=ssx3_player_physics_change_submode(p,s,0);
 }
 if(e)goto failed;return 0;
failed:p->physics.input_failure=e;return e;
}

/*2DFE0 consumes the actual proximity records; their sensing producer and
 *the enclosing frame still need their independent native caller admission. */
int ssx3_player_update_nearby_reaction(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!p->physics.constructed||p->load_state!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 uint32_t category;
 if(!a||!a->lists||!s->animations||!s->module||!s->module->process)return ENODATA;
 if(!ssx3_animation_process_category(s->animations,a,1,&category))return EINVAL;
 struct ssx3_player_step_time time;int time_error=ssx3_player_step_time_read(s,&time);if(time_error)return time_error;
 unsigned repeat=0;
 if(time.rate==90){struct ssx3_player_manager *m=s->players;
  if(!m||!m->frame.active||!m->frame.domain||m->frame.stage!=3||!m->frame.domain_owner||
     s->physics_step!=&m->state3_pose_frame||!m->state3_pose_frame.executing)return EBUSY;
  unsigned i=0;while(i<m->frame.count&&m->frame.roster[i]!=p)++i;
  if(i>=m->frame.count||!ssx3_player_manager_frame_owns(m,i,p))return EBUSY;
  repeat=m->physics_since_legacy!=0;
 }
 if(category){p->reset.physics_3bc=0.0f;return 0;}
 p->reset.physics_3bc=ssx3_native_original_add_f32(p->reset.physics_3bc,time.seconds);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(p->reset.physics_3bc,1.0f);
 if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED)return 0;
 if(!s->random||!s->players)return ENODATA;
 if(repeat)return 0;
 const struct ssx3_player_process *t=&s->module->process->player;
 float heading=ssx3_action_atan2(p->transform[5],p->transform[4]);
 uint32_t selection=0;uint64_t mask=0;
 if(ssx3_game_random_next(s->random)%100u<90u){
  for(unsigned i=0;i<6;i++){
   struct ssx3_player_proximity *near=&p->proximity[i];if(!near->active||!near->contact)continue;
   uint32_t deadline_bits=near->reaction_tick+600u,now_bits=ssx3_player_manager_tick(s->players);
   int32_t deadline,now;memcpy(&deadline,&deadline_bits,4);memcpy(&now,&now_bits,4);if(deadline>now)continue;
   float delta=ssx3_action_wrap_angle(ssx3_native_original_sub_f32(near->heading,heading));
   if(ssx3_native_original_compare_f32(near->distance,t->nearby_reaction_distance)!=SSX3_NUM_LESS||
      ssx3_native_original_compare_f32(lean_abs(delta),0x1.0c1524p+0f)!=SSX3_NUM_GREATER)continue;
   near->reaction_tick=ssx3_player_manager_tick(s->players);mask=p->load_prefix.binding.full_upper;
   selection=ssx3_native_original_compare_f32(lean_abs(delta),0x1.2d97c8p+1f)==SSX3_NUM_GREATER?0x13fu:
    ((unsigned)(ssx3_native_original_compare_f32(delta,0.0f)==SSX3_NUM_LESS)==p->current_stance?0x141u:0x140u);
   break;
  }
 }
 if(!selection){
  /*The second unsigned random remainder is always below100 in Source;
   *its draw still occurs even when no active proximity record exists. */
  (void)ssx3_game_random_next(s->random);
  for(unsigned i=0;i<6;i++){
   const struct ssx3_player_proximity *near=&p->proximity[i];if(!near->active)continue;
   float delta=ssx3_action_wrap_angle(ssx3_native_original_sub_f32(near->heading,heading));
   if(ssx3_native_original_compare_f32(near->distance,t->nearby_look_distance)!=SSX3_NUM_LESS||
      ssx3_native_original_compare_f32(lean_abs(delta),0x1.0c1524p+1f)!=SSX3_NUM_GREATER)continue;
   mask=p->load_prefix.binding.neck;
   selection=(unsigned)(ssx3_native_original_compare_f32(delta,0.0f)==SSX3_NUM_LESS)==p->current_stance?0x13du:0x13cu;
   break;
  }
 }
 if(!selection)return 0;
 a->mask[0]=(uint32_t)mask;a->mask[1]=(uint32_t)(mask>>32);
 int e=lean_select(p,s,selection);a->mask[0]=a->mask[1]=UINT32_MAX;
 if(e)p->physics.input_failure=e;return e;
}

/*3A9B0 receives a real mutable9x5 table. Its submode2 virtual base is
 *exactly Player (Physics210 + vb27E648 displacementC60 = PlayerE70). */
static int orientation_selection(float x,float y,uint8_t stance,uint32_t kind,const uint32_t table[9][5],uint32_t *out)
{
 float ax=lean_abs(x),ay=lean_abs(y);
 float maximum=ssx3_native_original_compare_f32(ax,ay)==SSX3_NUM_GREATER?ax:ay;
 float angle=ssx3_action_atan2(ssx3_native_original_negate_f32(y),stance?ssx3_native_original_negate_f32(x):x);
 unsigned row=0;
 if(!ssx3_native_float_equal(maximum,0.0f)){
  if(ssx3_native_original_compare_f32(lean_abs(angle),0x1.5fdbbep+1f)==SSX3_NUM_GREATER)row=1;
  else if(ssx3_native_original_compare_f32(angle,0x1.f6a7a2p+0f)==SSX3_NUM_GREATER)row=2;
  else if(ssx3_native_original_compare_f32(angle,0x1.2d97c8p+0f)==SSX3_NUM_GREATER)row=3;
  else if(ssx3_native_original_compare_f32(angle,0x1.921fb6p-2f)==SSX3_NUM_GREATER)row=4;
  else if(ssx3_native_original_compare_f32(angle,-0x1.f6a7a2p+0f)==SSX3_NUM_LESS)row=5;
  else if(ssx3_native_original_compare_f32(angle,-0x1.2d97c8p+0f)==SSX3_NUM_LESS)row=6;
  else if(ssx3_native_original_compare_f32(angle,-0x1.921fb6p-2f)==SSX3_NUM_LESS)row=7;
  else row=8;
 }
 if(kind>=5)return ERANGE;
 *out=table[row][kind];return 0;
}
int ssx3_player_select_orientation_animation(struct ssx3_player *p,const struct ssx3_player_reset_services *s,const uint32_t table[9][5])
{
 if(!p||!s||!table)return EINVAL;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists)return ENODATA;
 uint32_t selection;int e=orientation_selection(p->channels[SSX3_PLAYER_ANIMATION_314].current,
  p->channels[SSX3_PLAYER_ANIMATION_320].current,p->current_stance,p->reset.value_390,table,&selection);
 if(e)return e;
 if(selection==a->current[2])return 0;
 return lean_select(p,s,selection);
}

int ssx3_player_jump_buttons(struct ssx3_player *p,const struct ssx3_player_reset_services *s,uint8_t first,uint8_t second,int *taken)
{
 if(!taken)return EINVAL;*taken=0;
 if(!p||!s||!p->physics.constructed||p->load_state!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 int mode0=p->physics.submode==0;
 if(second){ssx3_player_special_event(&p->physics.effects.special,1);if(mode0)ssx3_player_computer_jump_consumed(p,s);}
 if((!ssx3_native_float_equal(p->reset.physics_3c0,0.0f)||!first)&&!second){p->reset.physics_3c0=1.0f;return 0;}
 int e=0;
 if(p->physics.submode==1){e=ssx3_player_ground_lean_end(p,s);if(e)goto failed;}
 e=ssx3_player_physics_change_submode(p,s,2);if(e)goto failed;
 if(mode0&&(first||second))ssx3_player_computer_jump_consumed(p,s);
 *taken=1;return 0;
failed:p->physics.input_failure=e;return e;
}
