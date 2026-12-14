#include "player/physics/step_time.h"
#include "physics/ground/ground_reaction.h"
#include "grid/actors/actor_binding.h"
#include "grid/objects/object.h"
#include "physics/ground/ground_probe.h"
#include "player/state/owner.h"
#include "player/state/reset.h"
#include "player/state/transition.h"
#include "player/state/lifecycle.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "physics/air/landing.h"
#include "physics/air/landing_animation.h"
#include "physics/air/landing_realign.h"
#include "physics/contacts/mode4_contact.h"
#include "player/animation/ops.h"
#include "player/animation/initial_animation.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "scripts/actions/math.h"
#include "audio/process/sound_process.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static float dot(__m128 a,__m128 b)
{__m128 v=_mm_mul_ps(a,b);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));return _mm_cvtss_f32(_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e)));}
static double mul(float a,float b){return ssx3_native_pc24_mul_pair_extended(a,b);}
static float twice(double a){return ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(a,a));}
static float diag(float a,float b)
{double s=ssx3_native_pc24_add_registers(mul(a,a),mul(b,b));return ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_add_registers(s,s),1.0f));}
static float sum(float a,float b,float c,float d)
{return twice(ssx3_native_pc24_add_registers(mul(a,b),mul(c,d)));}
static float diff(float a,float b,float c,float d)
{return twice(ssx3_native_pc24_sub_registers(mul(a,b),mul(c,d)));}
/* 1DBC0/1DC60/1DD00 on the actual loaded board-root quaternion. */
static void axes(const float q[4],float first[4],float third[4],float *second_z)
{
 first[0]=diag(q[1],q[2]);first[1]=sum(q[3],q[2],q[1],q[0]);
 first[2]=diff(q[0],q[2],q[1],q[3]);first[3]=0;
 third[0]=sum(q[3],q[1],q[2],q[0]);third[1]=diff(q[1],q[2],q[3],q[0]);
 third[2]=diag(q[0],q[1]);third[3]=0;*second_z=sum(q[1],q[2],q[3],q[0]);
}
static float absolute(float x){uint32_t b;memcpy(&b,&x,4);b&=0x7fffffffu;memcpy(&x,&b,4);return x;}
static float velocity_response(float velocity[4],float normal[4],float delta[4])
{
 __m128 n=_mm_loadu_ps(normal),v=_mm_loadu_ps(velocity);float strength=dot(v,n);
 if(ssx3_native_original_compare_f32(strength,0.0f)==SSX3_NUM_LESS){
  strength=ssx3_native_original_negate_f32(strength);n=_mm_mul_ps(n,_mm_set1_ps(-1.0f));
  _mm_storeu_ps(normal,n);
 }
 if(ssx3_native_original_compare_f32(strength,0x1.15c71cp+9f)!=SSX3_NUM_GREATER)strength=0x1.15c71cp+9f;
 float speed=_mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(dot(v,v))));
 if(ssx3_native_original_compare_f32(strength,speed)!=SSX3_NUM_LESS)strength=speed;
 _mm_storeu_ps(velocity,_mm_mul_ps(n,_mm_set1_ps(strength)));
 velocity[2]=ssx3_native_pc24_store_extended(mul(velocity[2],0.1f));
 _mm_storeu_ps(delta,_mm_sub_ps(_mm_loadu_ps(velocity),v));
 return strength;
}
static uint32_t classify_landing(const float quaternion[4],const float normal[4],int submode,
 int animation_state,int stance)
{
 float first[4],third[4],second_z;axes(quaternion,first,third,&second_z);
 __m128 n=_mm_loadu_ps(normal);
 float along=dot(_mm_loadu_ps(first),n),up=dot(_mm_loadu_ps(third),n);
 float angle=ssx3_action_atan2(up,along);
 if(submode==1)return stance?2u:1u;
 if(animation_state)return ssx3_native_original_compare_f32(absolute(angle),0x1.921fb6p+0f)==SSX3_NUM_GREATER?2u:1u;
 if(submode==12)return 3;
 if(ssx3_native_original_compare_f32(second_z,0.0f)==SSX3_NUM_LESS)
  return ssx3_native_original_compare_f32(up,0.0f)==SSX3_NUM_LESS?4u:3u;
 if(ssx3_native_original_compare_f32(absolute(angle),0x1.4f1a6cp+1f)==SSX3_NUM_GREATER)return 2;
 if(ssx3_native_original_compare_f32(absolute(angle),0x1.0c1524p-1f)==SSX3_NUM_LESS)return 1;
 return ssx3_native_original_compare_f32(angle,-0x1.0c1524p-1f)==SSX3_NUM_LESS?4u:3u;
}
static int fail(struct ssx3_player *p,int e){if(e)p->physics.input_failure=e;return e;}
int ssx3_player_ground_reaction(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_player_process *process,int *found)
{
 if(!p||!s||!process||!found||!s->render_world||!s->animations||!p->scene_lifetime||
    !s->module||!s->module->process||process!=&s->module->process->player)return EINVAL;
 *found=0;if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 if(!scene)return ENODATA;
 struct ssx3_player_ground_contact contact;int hit=0;
 int e=ssx3_player_ground_probe(p,scene,s->render_world,p->load_prefix.animation.animation,s->animations,&contact,&hit);
 if(e||!hit)return e;
 float delta[4];float strength=velocity_response(p->velocity,contact.normal,delta);
 if(contact.object&&contact.object->actor){
  /* 2B3B3 subtracts the velocity delta from process 37E140 before A8. */
  float force[4];_mm_storeu_ps(force,_mm_sub_ps(_mm_loadu_ps(process->impact_zero_direction),_mm_loadu_ps(delta)));
  struct ssx3_player_step_time time;e=ssx3_player_step_time_read(s,&time);if(e)return fail(p,e);
  e=ssx3_grid_actor_contact_time(contact.object->actor,&contact,force,SSX3_GRID_CONTACT_IMPULSE,&time);if(e)return fail(p,e);
 }
 int32_t root=p->load_prefix.binding.board_root;
 if(root<0||(size_t)root>=scene->pose_count||!scene->bone_transforms)return fail(p,ENODATA);
 uint32_t old_kind=p->reset.value_390;
 p->reset.value_390=classify_landing(scene->bone_transforms[root]+4,contact.normal,
  p->physics.submode,p->animation_state_398,p->current_stance);
 p->surface_material_index=contact.surface_index;
 if(p->physics.mode==1)e=ssx3_player_finish_landing(p,s,process,0,p->reset.value_390,p->animation_state_398,&contact,strength);
 else {float contribution;e=ssx3_player_finish_landing_score(p,p->current_stance!=p->spawn_stance,0,
    p->reset.value_390,p->animation_state_398,&contribution);
  if(!e)e=ssx3_player_apply_score_gain(p,contribution,1);
 }
 if(e)return fail(p,e);
 struct ssx3_native_sound_context *sound;e=ssx3_player_sound_binding(p,&sound);if(e)return fail(p,e);
 sound->player_surface_override=contact.surface_index;
 e=ssx3_player_physics_change_mode(p,s,4);if(e)return fail(p,e);
 int submode=p->physics.submode;
 if(submode!=0&&submode!=4&&submode!=5&&submode!=11){
  if(old_kind!=p->reset.value_390){
   if(old_kind==3||old_kind==4){
    float turn=old_kind==3?0x1.921fb6p+0f:-0x1.921fb6p+0f,axis[4];memcpy(axis,p->transform+8,sizeof axis);
    e=ssx3_player_turn_axis(p,s->render_world,axis,turn);if(!e)e=ssx3_player_script_animation_turn(p->load_prefix.animation.animation,turn,s->render_world->unit_axes[2],s->render_world->homogeneous_origin);
    if(!e)e=ssx3_player_animation_future_turn(p->load_prefix.animation.animation,0,s->render_world->unit_axes[2],s->render_world->homogeneous_origin);
    if(e)return fail(p,e);
   }
   e=ssx3_player_landing_realign(p,s->render_world);if(e)return fail(p,e);
  }
 }else{
  int previous=submode==4||submode==5;
  e=ssx3_player_physics_change_submode(p,s,13);if(!e)e=ssx3_player_landing_realign(p,s->render_world);if(e)return fail(p,e);
  if(!p->animation_state_398){e=ssx3_player_landing_animation(p,s,previous);if(!e)e=ssx3_player_physics_change_submode(p,s,7);}
  else {uint32_t selection=p->animation_state_398==1?0x1au:0x22u;
   e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,p->load_prefix.character_mask,selection,s->render_world->identity_transform);
   if(!e)e=ssx3_player_physics_change_submode(p,s,1);
  }
  if(e)return fail(p,e);
 }
 e=ssx3_player_mode4_contact_normal(&p->physics.mode4_contact,p,s->render_world,contact.normal);if(e)return fail(p,e);
 *found=1;return 0;
}
