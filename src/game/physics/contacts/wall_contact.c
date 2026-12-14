#include "physics/contacts/wall_contact.h"
#include "player/state/owner.h"
#include "physics/ground/ground_contact.h"
#include "player/animation/pose_math.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "grid/objects/object.h"
#include "frontend/scenes/mesh_scene.h"
#include "player/state/process.h"
#include "player/state/reset.h"
#include "physics/contacts/contact_physics.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "scripts/actions/math.h"
#include "physics/ground/ground_probe.h"
#include "player/state/special_mode.h"
#include "player/state/transition.h"
#include "player/animation/process.h"
#include "frontend/animation/owner.h"
#include <errno.h>
#include "player/physics/step_time.h"
#include <string.h>
#include <xmmintrin.h>
static __m128 sum4(__m128 v)
{v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));return _mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));}
static __m128 cross(__m128 a,__m128 b)
{
 __m128 br=_mm_shuffle_ps(b,b,0xc9),first=_mm_mul_ps(a,br);
 return _mm_sub_ps(_mm_shuffle_ps(first,first,0xc9),_mm_mul_ps(br,_mm_shuffle_ps(a,a,0xd2)));
}
static __m128 normalize(__m128 v,const struct ssx3_render_world *w)
{
 __m128 n=sum4(_mm_mul_ps(v,v)),r=_mm_rsqrt_ps(n);
 __m128 scale=_mm_sub_ps(_mm_loadu_ps(w->normalization_refinement),_mm_mul_ps(_mm_mul_ps(n,r),r));
 return _mm_mul_ps(_mm_mul_ps(_mm_mul_ps(scale,r),_mm_loadu_ps(w->normalization_half)),v);
}
static __m128 divide(__m128 v,float length)
{
 __m128 n=_mm_set1_ps(length),r=_mm_rcp_ps(n);
 return _mm_mul_ps(v,_mm_sub_ps(_mm_add_ps(r,r),_mm_mul_ps(_mm_mul_ps(n,r),r)));
}
static float asin_stage(float x)
{
 double square=ssx3_native_pc24_mul_pair_extended(x,x);
 double root=ssx3_native_pc24_sqrt_extended(ssx3_native_pc24_subtract_reverse_memory(square,1.0f));float result;
 __asm__ volatile("flds %2; fldl %1; fpatan; fstps %0":"=m"(result):"m"(root),"m"(x):"st","st(1)");return result;
}
/*1DBC0's actual first axis, including retained PC24 products before stores. */
static __m128 first_axis(const float q[4])
{
 double yy=ssx3_native_pc24_mul_pair_extended(q[1],q[1]),zz=ssx3_native_pc24_mul_pair_extended(q[2],q[2]);
 double sum=ssx3_native_pc24_add_registers(yy,zz);
 float x=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_add_registers(sum,sum),1.0f));
 double wz=ssx3_native_pc24_mul_pair_extended(q[3],q[2]),yx=ssx3_native_pc24_mul_pair_extended(q[1],q[0]);
 sum=ssx3_native_pc24_add_registers(wz,yx);float y=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(sum,sum));
 double xz=ssx3_native_pc24_mul_pair_extended(q[0],q[2]),yw=ssx3_native_pc24_mul_pair_extended(q[1],q[3]);
 sum=ssx3_native_pc24_sub_registers(xz,yw);float z=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(sum,sum));
 return _mm_set_ps(0.0f,z,y,x);
}
static int align(float orientation[4],__m128 axis,float length)
{
 if(ssx3_native_original_compare_f32(length,0.001f)!=SSX3_NUM_GREATER)return 0;
 float vector[4],q[4],result[4];_mm_storeu_ps(vector,divide(axis,length));
 float clamped=ssx3_native_original_compare_f32(length,1.0f)==SSX3_NUM_LESS?length:1.0f;
 int e=ssx3_animation_quaternion_from_axis(q,vector,asin_stage(clamped));if(e)return e;
 ssx3_animation_quaternion_product(result,q,orientation);memcpy(orientation,result,sizeof result);return 0;
}
int ssx3_player_wall_configure(struct ssx3_player_wall_contact *o,const struct ssx3_player *p,
 const struct ssx3_menu_mesh_scene *scene,const struct ssx3_render_world *w,float duration,
 const struct ssx3_player_ground_contact *contact)
{
 if(!o||!p||!scene||!w||!contact||!scene->bone_transforms)return EINVAL;
 /*The actual45D10+910 resolves Player+870, the cached HEAD bone. */
 int32_t head=p->load_prefix.binding.head;if(head<0||(size_t)head>=scene->pose_count)return ENODATA;
 memcpy(o->initial_position,p->motion.position,sizeof o->initial_position);
 memcpy(o->exit_velocity,w->zero_vector,sizeof o->exit_velocity);
 memcpy(o->normal,contact->normal,sizeof o->normal);memcpy(o->contact_position,contact->point,sizeof o->contact_position);
 _mm_storeu_ps(o->bone_direction,normalize(_mm_sub_ps(_mm_loadu_ps(contact->point),_mm_loadu_ps(scene->bone_transforms[head])),w));
 o->duration=duration;o->elapsed=0.0f;
 o->velocity_dot=_mm_cvtss_f32(sum4(_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_loadu_ps(o->normal))));
 o->object_flag=contact->object&&(contact->object->draw.lighting_subject.flags&1u);
 float orientation[4];memcpy(orientation,p->orientation,sizeof orientation);
 __m128 axis=cross(_mm_loadu_ps(p->transform+8),_mm_loadu_ps(w->unit_axes[2]));
 float length=_mm_cvtss_f32(_mm_sqrt_ps(sum4(_mm_mul_ps(axis,axis))));
 int e=align(orientation,axis,length);if(e)return e;
 __m128 first=first_axis(orientation);float horizontal[4];memcpy(horizontal,o->normal,sizeof horizontal);horizontal[2]=0.0f;
 __m128 normal=normalize(_mm_loadu_ps(horizontal),w);
 float projection=_mm_cvtss_f32(sum4(_mm_mul_ps(normal,first)));
 o->reverse=ssx3_native_original_compare_f32(projection,0.0f)==SSX3_NUM_LESS;
 if(o->reverse)normal=_mm_mul_ps(normal,_mm_set1_ps(-1.0f));
 if(p->current_stance)o->reverse=!o->reverse;
 axis=cross(first,normal);length=_mm_cvtss_f32(_mm_sqrt_ps(sum4(_mm_mul_ps(axis,axis))));
 e=align(orientation,axis,length);if(e)return e;
 float inverse[4],delta[4];for(unsigned i=0;i<3;i++)inverse[i]=ssx3_native_original_negate_f32(p->orientation[i]);inverse[3]=p->orientation[3];
 ssx3_animation_quaternion_product(delta,orientation,inverse);
 ssx3_animation_quaternion_to_axis(delta,&o->angular_rate,o->angular_axis,w->unit_axes[0]);
 o->angular_rate=ssx3_native_original_div_f32(o->angular_rate,o->duration);return 0;
}
int ssx3_player_wall_enter(const struct ssx3_player_wall_contact *o,struct ssx3_player *p)
{
 if(!o||!p)return EINVAL;
 _mm_storeu_ps(p->velocity,divide(_mm_sub_ps(_mm_loadu_ps(o->contact_position),_mm_loadu_ps(p->motion.position)),o->duration));return 0;
}
int ssx3_player_wall_exit_velocity(struct ssx3_player_wall_contact *o,const struct ssx3_player *p,
 const struct ssx3_render_world *w,const struct ssx3_player_process *t,int *ready)
{
 if(!o||!p||!w||!t||!ready)return EINVAL;*ready=0;
 for(unsigned i=0;i<4;i++)if(!ssx3_native_float_equal(o->exit_velocity[i],w->zero_vector[i])){*ready=1;return 0;}
 unsigned kind=p->reset.value_394;
 __m128 normal=_mm_loadu_ps(o->normal),up=_mm_loadu_ps(w->unit_axes[2]),direction;
 float vertical;
 if(kind==3){
  direction=normalize(cross(up,normal),w);
  float scale=ssx3_native_original_mul_f32(t->wall_exit_tuning[o->object_flag?7:1],o->velocity_dot);
  float along=ssx3_native_original_mul_f32(t->wall_exit_tuning[o->object_flag?6:0],0x1.bc71c8p+4f);
  float dot=_mm_cvtss_f32(sum4(_mm_mul_ps(_mm_loadu_ps(o->bone_direction),direction)));
  if(ssx3_native_original_compare_f32(dot,0.0f)==SSX3_NUM_LESS)along=ssx3_native_original_negate_f32(along);
  _mm_storeu_ps(o->exit_velocity,_mm_sub_ps(_mm_mul_ps(normal,_mm_set1_ps(scale)),_mm_mul_ps(direction,_mm_set1_ps(along))));
  vertical=o->object_flag?t->wall_exit_tuning[5]:t->wall_exit_vertical[0];
 }else if(kind==4||kind==5){
  direction=normalize(cross(normal,up),w);
  float dot=_mm_cvtss_f32(sum4(_mm_mul_ps(direction,_mm_loadu_ps(o->bone_direction))));
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(dot,0.0f);
  if((kind==4&&order==SSX3_NUM_LESS)||(kind==5&&order==SSX3_NUM_GREATER))direction=_mm_mul_ps(direction,_mm_set1_ps(-1.0f));
  float scale=ssx3_native_original_mul_f32(t->wall_exit_tuning[o->object_flag?8:2],0x1.bc71c8p+4f);
  _mm_storeu_ps(o->exit_velocity,_mm_mul_ps(direction,_mm_set1_ps(scale)));
  vertical=o->object_flag?t->wall_exit_tuning[9]:t->wall_exit_vertical[1];
 }else if(kind==6){
  float scale=ssx3_native_original_mul_f32(t->wall_exit_tuning[4],0x1.bc71c8p+4f);
  _mm_storeu_ps(o->exit_velocity,_mm_mul_ps(normal,_mm_set1_ps(scale)));
  double added=ssx3_native_pc24_mul_pair_extended(t->wall_exit_tuning[3],0x1.bc71c8p+4f);
  o->exit_velocity[2]=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(added,o->exit_velocity[2]));
  *ready=1;return 0;
 }else return 0;
 o->exit_velocity[2]=ssx3_native_original_mul_f32(vertical,0x1.bc71c8p+4f);*ready=1;return 0;
}
int ssx3_player_wall_exit(struct ssx3_player_wall_contact *o,struct ssx3_player *p,
 const struct ssx3_render_world *w,const struct ssx3_player_process *t)
{
 int ready;int e=ssx3_player_wall_exit_velocity(o,p,w,t,&ready);if(e)return e;
 memcpy(p->velocity,o->exit_velocity,sizeof p->velocity);return 0;
}
static void third_axis(float out[4],const float q[4])
{
 double sum=ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_pair_extended(q[0],q[0]),ssx3_native_pc24_mul_pair_extended(q[1],q[1]));
 out[2]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_add_registers(sum,sum),1.0f));
 sum=ssx3_native_pc24_sub_registers(ssx3_native_pc24_mul_pair_extended(q[2],q[1]),ssx3_native_pc24_mul_pair_extended(q[3],q[0]));
 out[1]=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(sum,sum));
 sum=ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_pair_extended(q[3],q[1]),ssx3_native_pc24_mul_pair_extended(q[2],q[0]));
 out[0]=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(sum,sum));out[3]=0.0f;
}
static int rotate_orientation(float q[4],const float axis[4],float angle)
{
 float rotation[4],result[4];int e=ssx3_animation_quaternion_from_axis(rotation,axis,angle);if(e)return e;
 ssx3_animation_quaternion_product(result,rotation,q);memcpy(q,result,sizeof result);return 0;
}
int ssx3_player_wall_align_timed(struct ssx3_player *p,const struct ssx3_render_world *w,
 const float normal[4],const float direction[4],float rate,float limit,float seconds)
{
 if(!p||!w||!normal||!direction)return EINVAL;
 float target[4],up[4];memcpy(target,p->orientation,sizeof target);third_axis(up,p->orientation);
 __m128 old_up=_mm_loadu_ps(up),new_up=_mm_loadu_ps(normal),axis=cross(old_up,new_up);
 float length=_mm_cvtss_f32(_mm_sqrt_ps(sum4(_mm_mul_ps(axis,axis))));
 int e=0;
 if(!ssx3_native_float_equal(length,0.0f)){
  float unit[4];_mm_storeu_ps(unit,divide(axis,length));
  float sine=ssx3_native_original_compare_f32(length,0x1.fffebp-1f)==SSX3_NUM_GREATER?0x1.fffebp-1f:length;
  float angle=asin_stage(sine);
  if(ssx3_native_original_compare_f32(_mm_cvtss_f32(sum4(_mm_mul_ps(old_up,new_up))),0.0f)==SSX3_NUM_LESS)
   angle=ssx3_native_original_sub_f32(0x1.921fb6p+1f,angle);
  e=rotate_orientation(target,unit,angle);if(e)return e;
 }
 int moving=0;for(unsigned i=0;i<4;i++)if(!ssx3_native_float_equal(direction[i],w->zero_vector[i]))moving=1;
 if(moving){
  float inverse[4],local[4];for(unsigned i=0;i<3;i++)inverse[i]=ssx3_native_original_negate_f32(target[i]);inverse[3]=target[3];
  ssx3_animation_rotate_vector(local,inverse,direction);
  e=rotate_orientation(target,normal,ssx3_native_original_negate_f32(ssx3_action_atan2(local[0],local[1])));if(e)return e;
 }
 float inverse[4],delta[4],angle,unit[4];
 for(unsigned i=0;i<3;i++)inverse[i]=ssx3_native_original_negate_f32(p->orientation[i]);inverse[3]=p->orientation[3];
 ssx3_animation_quaternion_product(delta,target,inverse);ssx3_animation_quaternion_to_axis(delta,&angle,unit,w->unit_axes[0]);
 angle=ssx3_native_original_mul_f32(angle,rate);
 if(ssx3_native_original_compare_f32(angle,limit)!=SSX3_NUM_LESS)angle=limit;
 angle=ssx3_native_original_mul_f32(angle,seconds);
 e=rotate_orientation(p->orientation,unit,angle);if(e)return e;
 return ssx3_player_update_transform(p,w->normalization_refinement,w->normalization_half);
}
int ssx3_player_wall_align(struct ssx3_player *p,const struct ssx3_render_world *w,
 const float normal[4],const float direction[4],float rate,float limit)
{return ssx3_player_wall_align_timed(p,w,normal,direction,rate,limit,0x1.111112p-6f);}
int ssx3_player_wall_frame(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->render_world||!s->world||!s->module||!s->module->process||p->load_state!=7||p->physics.mode!=5)return EINVAL;
 if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 struct ssx3_player_wall_contact *o=&p->physics.wall_contact;
 struct ssx3_player_contact_physics *c=p->contact_physics;if(!c)return ENODATA;
 const struct ssx3_render_world *w=s->render_world;const struct ssx3_player_process *t=&s->module->process->player;
 float dt;int e=ssx3_player_step_elapsed(s,p->reset.value_36c,&dt);if(e)return e;
 struct ssx3_player_step_time time;e=ssx3_player_step_time_read(s,&time);if(e)return e;
 o->elapsed=ssx3_native_original_add_f32(dt,o->elapsed);
 enum ssx3_numeric_order before=ssx3_native_original_compare_f32(o->elapsed,o->duration);e=0;
 if(before==SSX3_NUM_LESS||before==SSX3_NUM_EQUAL){
  float fraction=ssx3_native_original_div_f32(o->elapsed,o->duration);
  float ease=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(fraction,2.0f),fraction));
  __m128 initial=_mm_loadu_ps(o->initial_position);
  _mm_storeu_ps(p->motion.position,_mm_add_ps(_mm_mul_ps(_mm_sub_ps(initial,_mm_loadu_ps(o->contact_position)),_mm_set1_ps(ease)),initial));
  p->motion.position[3]=1.0f;
  e=rotate_orientation(p->orientation,o->angular_axis,ssx3_native_original_mul_f32(dt,o->angular_rate));if(e)goto done;
 }else{
  memcpy(p->motion.position,o->contact_position,sizeof p->motion.position);memcpy(p->velocity,w->zero_vector,sizeof p->velocity);
  int empty=1;for(unsigned i=0;i<4;i++)if(!ssx3_native_float_equal(o->exit_velocity[i],w->zero_vector[i]))empty=0;
  if(empty){
   int ready;e=ssx3_player_wall_exit_velocity(o,p,w,t,&ready);if(e)goto done;
   if(ready){
    _mm_storeu_ps(o->flight_position,_mm_add_ps(_mm_loadu_ps(o->contact_position),_mm_mul_ps(_mm_loadu_ps(w->unit_axes[2]),_mm_set1_ps(5.0f))));
    memcpy(o->flight_direction,o->exit_velocity,sizeof o->flight_direction);
    ssx3_player_contact_physics_configure(c,o->flight_position,o->flight_direction,ssx3_native_original_mul_f32(t->wall_flight_speed,0x1.bc71c8p+4f),w->zero_vector,w->unit_axes[2],w->contact_coordinates_default);
    unsigned count=0;while(count<8||(c->state!=1&&c->state!=3)){
     e=ssx3_player_contact_physics_sample(c,s->world,w,60,0x1.111112p-6f,o->flight_position,o->flight_direction);if(e)goto done;++count;
    }
   }
  }else if(c->state==1||c->state==3){
   float dot=_mm_cvtss_f32(sum4(_mm_mul_ps(_mm_loadu_ps(c->axis),_mm_loadu_ps(o->exit_velocity))));
   if(ssx3_native_original_compare_f32(dot,0.0f)==SSX3_NUM_GREATER){
    e=ssx3_player_wall_align_timed(p,w,c->axis,c->origin,ssx3_native_original_mul_f32(p->reset.value_36c,0x1.a876cep+2f),ssx3_native_original_add_f32(p->reset.value_36c,p->reset.value_36c),time.seconds);if(e)goto done;
   }
  }else{e=ssx3_player_contact_physics_sample(c,s->world,w,60,0x1.111112p-6f,o->flight_position,o->flight_direction);if(e)goto done;}
 }
 e=ssx3_player_update_transform(p,w->normalization_refinement,w->normalization_half);
done:if(e)p->physics.input_failure=e;return e;
}
int ssx3_player_wall_attempt(struct ssx3_player *p,const struct ssx3_player_reset_services *s,int *taken)
{
 if(!p||!s||!taken||!s->module||!s->module->process||!s->render_world||!s->animations)return EINVAL;
 *taken=0;if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 ssx3_player_special_event(&p->physics.effects.special,2);
 if(p->physics.mode==1){
  if(ssx3_native_original_compare_f32(p->velocity[2],-0x1.15c71cp+9f)==SSX3_NUM_LESS||
     ssx3_native_original_compare_f32(p->board_transform[10],0.0f)==SSX3_NUM_LESS)return 0;
  uint32_t kind;if(!ssx3_animation_process_category(s->animations,p->load_prefix.animation.animation,2,&kind))return ENODATA;
  if(kind==18||kind==19||kind==20)return 0;
 }
 const struct ssx3_player_process *t=&s->module->process->player;const struct ssx3_render_world *w=s->render_world;
 __m128 v=_mm_loadu_ps(p->velocity);float speed=_mm_cvtss_f32(_mm_sqrt_ps(sum4(_mm_mul_ps(v,v))));
 __m128 direction=ssx3_native_original_compare_f32(speed,0x1.bc71c8p+4f)==SSX3_NUM_GREATER?
  divide(v,speed):_mm_loadu_ps(p->transform+4);
 float center[4];_mm_storeu_ps(center,_mm_add_ps(_mm_loadu_ps(p->motion.position),_mm_mul_ps(direction,_mm_set1_ps(t->wall_probe_distance))));
 struct ssx3_player_ground_contact contact={0};int found=0;
 int e=ssx3_player_nearby_nearest_ground(&p->nearby,w,center,300.0f,2,&contact,&found);if(e)goto done;
 if(!found)goto done;
 uint32_t bits;float vertical;memcpy(&bits,contact.normal+2,4);bits&=0x7fffffffu;memcpy(&vertical,&bits,4);
 if(ssx3_native_original_compare_f32(vertical,0.9f)==SSX3_NUM_GREATER)goto done;
 __m128 distance=_mm_sub_ps(_mm_loadu_ps(center),_mm_loadu_ps(contact.point));
 float length=_mm_cvtss_f32(_mm_sqrt_ps(sum4(_mm_mul_ps(distance,distance))));
 if(ssx3_native_original_compare_f32(length,t->wall_probe_distance)==SSX3_NUM_GREATER)goto done;
 float forward=_mm_cvtss_f32(sum4(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(contact.point),_mm_loadu_ps(p->motion.position)),v)));
 if(ssx3_native_original_compare_f32(forward,0.0f)==SSX3_NUM_LESS)goto done;
 if(ssx3_native_original_compare_f32(speed,0x1.15c71cp+8f)==SSX3_NUM_LESS)speed=0x1.15c71cp+8f;
 float duration=ssx3_native_original_div_f32(0x1.5b38e4p+10f,speed);
 if(ssx3_native_original_compare_f32(duration,0.5f)==SSX3_NUM_LESS)duration=0.5f;
 else if(ssx3_native_original_compare_f32(duration,1.5f)==SSX3_NUM_GREATER)duration=1.5f;
 duration=ssx3_native_original_mul_f32(duration,0.5f);
 float normal_dot=_mm_cvtss_f32(sum4(_mm_mul_ps(_mm_loadu_ps(contact.normal),v)));
 if(ssx3_native_original_compare_f32(normal_dot,0.0f)==SSX3_NUM_LESS)
  _mm_storeu_ps(contact.normal,_mm_mul_ps(_mm_loadu_ps(contact.normal),_mm_set1_ps(-1.0f)));
 e=ssx3_player_physics_change_submode(p,s,13);if(e)goto done;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->scene){e=ENODATA;goto done;}
 e=ssx3_player_wall_configure(&p->physics.wall_contact,p,a->scene,w,duration,&contact);if(e)goto done;
 e=ssx3_player_wall_submode_configure(&p->physics.wall_submode,p,t,duration,&contact,p->physics.wall_contact.reverse);if(e)goto done;
 e=ssx3_player_physics_change_submode(p,s,11);if(e)goto done;
 e=ssx3_player_physics_change_mode(p,s,5);if(!e)*taken=1;
done:if(e)p->physics.input_failure=e;return e;
}
