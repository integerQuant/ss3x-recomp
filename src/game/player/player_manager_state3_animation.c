#include "player/player_step.h"
#include "player/player_manager_frame.h"
#include "player/player_manager_state3_animation.h"
#include "player/player_manager_state3_input.h"
#include "player/player_manager.h"
#include "player/player_owner.h"
#include "player/player_reset.h"
#include "player/player_step_time.h"
#include "player/player_initial_animation.h"
#include "player/player_channels.h"
#include "frontend/menu_animation_owner.h"
#include "rendering/renderer_owner.h"
#include "frontend/menu_scene_lifetime.h"
#include "frontend/menu_mesh_scene.h"
#include "player/animation_pose_math.h"
#include "services/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <xmmintrin.h>

/* 1DBC0/1DC60/1DD00 preserve the x87 PC24 intermediates and F32 stores. */
static double mul(float a,float b){return ssx3_native_pc24_mul_pair_extended(a,b);}
static float twice(double a){return ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(a,a));}
static float diag(float a,float b)
{double v=ssx3_native_pc24_add_registers(mul(a,a),mul(b,b));return ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_add_registers(v,v),1.0f));}
static float sum(float a,float b,float c,float d)
{return twice(ssx3_native_pc24_add_registers(mul(a,b),mul(c,d)));}
static float diff(float a,float b,float c,float d)
{return twice(ssx3_native_pc24_sub_registers(mul(a,b),mul(c,d)));}
static float dot(__m128 a,__m128 b)
{__m128 v=_mm_mul_ps(a,b);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));return _mm_cvtss_f32(_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e)));}
static float absolute(float v)
{uint32_t b;memcpy(&b,&v,4);b&=0x7fffffffu;memcpy(&v,&b,4);return v;}
static int directional(struct ssx3_player *p,unsigned group,__m128 d,uint32_t *offset)
{
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 const struct ssx3_player_pose_binding *b=&p->load_prefix.binding;
 const struct ssx3_player_initial_pose *pose=&p->load_prefix.pose;
 int32_t bone=group==0?b->head:group==1?b->middle_spine:b->hips;
 const float *inverse=group==0?(p->current_stance?pose->turned_head_inverse:pose->head_inverse):
  group==1?(p->current_stance?pose->turned_spine_inverse:pose->spine_inverse):
           (p->current_stance?pose->turned_hips_inverse:pose->hips_inverse);
 if(!scene||!scene->bone_transforms||bone<0||(size_t)bone>=scene->pose_count)return ENODATA;
 float q[4];ssx3_animation_quaternion_product(q,scene->bone_transforms[bone]+4,inverse);
 float first[4]={diag(q[1],q[2]),sum(q[3],q[2],q[1],q[0]),diff(q[0],q[2],q[1],q[3]),0.0f};
 float third[4]={sum(q[3],q[1],q[2],q[0]),diff(q[1],q[2],q[3],q[0]),diag(q[0],q[1]),0.0f};
 float x=dot(d,_mm_loadu_ps(first)),z=dot(d,_mm_loadu_ps(third));
 if(ssx3_native_original_compare_f32(absolute(z),0x1.bc71c8p+9f)==SSX3_NUM_GREATER&&
    ssx3_native_original_compare_f32(absolute(z),absolute(x))==SSX3_NUM_GREATER){
  *offset=ssx3_native_original_compare_f32(z,0.0f)==SSX3_NUM_GREATER?1u:2u;
 }else if(ssx3_native_original_compare_f32(absolute(x),0x1.a0aaacp+8f)==SSX3_NUM_GREATER){
  *offset=ssx3_native_original_compare_f32(x,0.0f)==SSX3_NUM_LESS?4u:3u;
 }else{
  float second[4]={diff(q[1],q[0],q[3],q[2]),diag(q[0],q[2]),sum(q[1],q[2],q[3],q[0]),0.0f};
  float y=dot(d,_mm_loadu_ps(second));
  *offset=ssx3_native_original_compare_f32(y,0.0f)==SSX3_NUM_LESS?6u:5u;
 }
 return 0;
}
/* 219B0 consumes the real loaded Player scene and retained initial poses. */
static int animation_219b0(struct ssx3_player *p,struct ssx3_player_manager *m,
 const struct ssx3_player_reset_services *s,int select)
{
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists||!s->render_world)return ENODATA;
 __m128 d=_mm_sub_ps(_mm_loadu_ps(p->velocity),_mm_loadu_ps(p->reset.vector_430));
 __m128 q=_mm_mul_ps(d,d);
 q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));
 q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));
 float length=_mm_cvtss_f32(_mm_sqrt_ps(q));
 float scale=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(
  ssx3_native_pc24_load_extended(length),0x1.a0aaacp+10f));
 if(ssx3_native_original_compare_f32(scale,0.5f)==SSX3_NUM_LESS)scale=0.5f;
 else if(ssx3_native_original_compare_f32(scale,2.0f)==SSX3_NUM_GREATER)scale=2.0f;
 uint32_t bits;memcpy(&bits,&scale,sizeof bits);
 for(unsigned i=3;i<=5;i++)if(a->lists[i].head)a->lists[i].head->transform_parameter=bits;
 if(!select)return 0;
 int32_t tick;memcpy(&tick,&m->tick,sizeof tick);
 if(tick%6!=p->selection_index)return 0;
 const uint8_t enabled[3]={p->load_prefix.binding.availability_900,
  p->load_prefix.binding.availability_930,p->load_prefix.binding.availability_960};
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(length,0x1.15c71cp+7f);
 int fixed=(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL)&&p->physics.submode!=11;
 for(unsigned i=0;i<3;i++)if(enabled[i]){
  uint32_t offset=0;
  if(!fixed){int e=directional(p,i,d,&offset);if(e)return e;}
  uint32_t selection=0x19bu+7u*i+offset;
  if(a->current[i+3]!=selection){
   int e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,
    s->catalog,s->random,p->load_prefix.character_mask,selection,s->render_world->identity_transform);
   if(e)return e;
  }
 }
 return 0;
}
int ssx3_player_manager_state3_through_animation(struct ssx3_player_manager *m,int *completed)
{return ssx3_player_manager_state3_through_animation_owned(m,completed,NULL);}
int ssx3_player_manager_state3_through_animation_owned(struct ssx3_player_manager *m,int *completed,const struct ssx3_player_step *owner)
{
 if(!m||!completed||!m->constructed)return EINVAL;*completed=0;
 if(ssx3_player_step_admit(m,owner))return EBUSY;
 if(m->populated_init.stage||m->mission_construct.stage)return EBUSY;
 if(ssx3_player_manager_cancellation_busy(m))return EBUSY;
 if(m->state3_animation.error)return m->state3_animation.error;
 if(!m->state3_animation.stage)m->state3_animation.stage=1;
 if(m->state3_animation.stage==1){int done=0;int e=ssx3_player_manager_state3_through_control_owned(m,&done,owner);
  if(done)m->state3_animation.stage=2;if(e){m->state3_animation.error=e;return e;}if(!done)return EBUSY;}
 while(m->state3_animation.index<ssx3_player_manager_frame_count(m)){unsigned i=m->state3_animation.index;
  struct ssx3_player *p=ssx3_player_manager_frame_player(m,i);
  if(!ssx3_player_manager_frame_owns(m,i,p)){m->state3_animation.error=ENODATA;return ENODATA;}
  struct ssx3_player_reset_services s={0};int e=ssx3_player_manager_course_reset_inputs(m,&s);
  struct ssx3_player_step_time timing;
  if(!e)e=ssx3_player_step_time_read(&s,&timing);
  if(!e)e=animation_219b0(p,m,&s,!m->frame.domain||!m->frame.animation_selected);
  if(e){m->state3_animation.error=e;return e;}
  if(timing.rate==60)ssx3_player_channels_update(p->channels);
  else for(unsigned j=0;j<SSX3_PLAYER_CHANNEL_COUNT;j++){
   struct ssx3_player_channel *channel=&p->channels[j];
   float step=ssx3_native_original_mul_f32(channel->step,timing.legacy_frames);
   channel->current=ssx3_player_channel_approach(channel->current,channel->target,step);
  }
  ++m->state3_animation.index;
 }
 if(m->frame.domain)m->frame.animation_selected=1;
 memset(&m->state3_animation,0,sizeof m->state3_animation);*completed=1;return 0;
}
int ssx3_player_manager_state3_through_animation_abort_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{return ssx3_player_manager_state3_through_animation_abort_continue_owned(m,out,NULL);}
int ssx3_player_manager_state3_through_animation_abort_continue_owned(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out,const struct ssx3_player_step *owner)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m)return EINVAL;
 if(ssx3_player_step_admit(m,owner))return EBUSY;
 struct ssx3_runtime_cancel *c=&m->cancellations.animation;
 ssx3_runtime_cancel_begin(c,m->state3_animation.error);
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_state3_through_control_abort_continue_owned(m,&child,owner);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);}
 memset(&m->state3_animation,0,sizeof m->state3_animation);
 return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_manager_state3_through_animation_abort(struct ssx3_player_manager *m)
{
 if(!m||!m->state3_animation.stage)return EINVAL;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_player_manager_state3_through_animation_abort_continue(m,&out);return out.operation_error?out.operation_error:e;
}
