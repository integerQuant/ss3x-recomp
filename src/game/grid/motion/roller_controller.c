#include "grid/actors/actor_timing.h"
#include "grid/motion/roller_controller.h"
#include "player/physics/step_time.h"
#include "grid/class4/owner.h"
#include "grid/objects/class14_owner.h"
#include "grid/objects/class0_owner.h"
#include "grid/actors/actor_process.h"
#include "grid/class4/controller.h"
#include "grid/actors/script_actor_ops.h"
#include "grid/actors/actor_binding.h"
#include "grid/objects/object.h"
#include "grid/resources/record12.h"
#include "replay/grid_replay_object.h"
#include "replay/replay_frames.h"
#include "services/process/game_process_context.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "scene/lighting/region.h"
#include "physics/world/world_owner.h"
#include "physics/world/world_query.h"
#include "physics/contacts/impact.h"
#include "physics/world/world_contact.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include "gameplay/views/pose.h"
#include "player/animation/pose_math.h"
#include "scene/mesh/palette_asset.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
int ssx3_grid_controller_open_position(struct ssx3_grid_class4_controller **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_actor *,struct ssx3_grid_object *,int32_t,const float[4]);
static double product(float a,float b){return ssx3_native_pc24_mul_pair_extended(a,b);}
static double add(double a,double b){return ssx3_native_pc24_add_registers(a,b);}
static double sub(double a,double b){return ssx3_native_pc24_sub_registers(a,b);}
static float store(double a){return ssx3_native_pc24_store_extended(a);}
static float diff(float a,float b,float c,float d){return store(sub(product(a,b),product(c,d)));}
static __m128 sum4(__m128 v){v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));return _mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));}
static __m128 cross(__m128 a,__m128 b)
{
 __m128 x=_mm_mul_ps(_mm_shuffle_ps(a,a,0xc9),_mm_shuffle_ps(b,b,0xd2));
 __m128 y=_mm_mul_ps(_mm_shuffle_ps(a,a,0xd2),_mm_shuffle_ps(b,b,0xc9));return _mm_sub_ps(x,y);
}
static void matrix_vector(float out[4],const float a[9],const float v[4])
{
 float r[4];for(unsigned i=0;i<3;i++)r[i]=store(add(add(product(a[6+i],v[2]),product(a[3+i],v[1])),product(v[0],a[i])));
 r[3]=v[3];memcpy(out,r,sizeof r);
}
static void matrix_product(float out[9],const float a[9],const float b[9])
{
 float r[9];
 r[0]=store(add(add(product(b[2],a[6]),product(b[0],a[0])),product(b[1],a[3])));
 r[3]=store(add(add(product(b[4],a[3]),product(b[5],a[6])),product(b[3],a[0])));
 r[6]=store(add(add(product(a[0],b[6]),product(b[7],a[3])),product(b[8],a[6])));
 r[1]=store(add(add(product(a[1],b[0]),product(b[1],a[4])),product(a[7],b[2])));
 r[4]=store(add(add(product(b[3],a[1]),product(b[4],a[4])),product(b[5],a[7])));
 r[7]=store(add(add(product(b[7],a[4]),product(b[8],a[7])),product(a[1],b[6])));
 r[2]=store(add(add(product(a[2],b[0]),product(b[1],a[5])),product(a[8],b[2])));
 r[5]=store(add(add(product(b[3],a[2]),product(b[4],a[5])),product(b[5],a[8])));
 r[8]=store(add(add(product(b[7],a[5]),product(b[8],a[8])),product(a[2],b[6])));memcpy(out,r,sizeof r);
}
static void matrix_inverse(float out[9],const float a[9])
{
 float c[9]={diff(a[4],a[8],a[7],a[5]),diff(a[7],a[2],a[1],a[8]),diff(a[1],a[5],a[2],a[4]),
  diff(a[6],a[5],a[3],a[8]),diff(a[0],a[8],a[6],a[2]),diff(a[3],a[2],a[0],a[5]),
  diff(a[7],a[3],a[6],a[4]),diff(a[6],a[1],a[7],a[0]),diff(a[4],a[0],a[3],a[1])};
 float determinant=store(add(add(product(c[2],a[6]),product(c[1],a[3])),product(c[0],a[0])));
 float reciprocal=ssx3_native_original_div_f32(1,determinant);
 for(unsigned i=0;i<9;i++)out[i]=ssx3_native_original_mul_f32(c[i],reciprocal);
}
static void inertia(struct ssx3_grid_roller_controller *r)
{
 float m[16],a[9],b[9],t[9];ssx3_native_matrix_quaternion(m,r->rotation);
 for(unsigned j=0;j<3;j++)for(unsigned i=0;i<3;i++)a[j*3+i]=m[j*4+i];
 for(unsigned j=0;j<3;j++)for(unsigned i=0;i<3;i++)b[j*3+i]=a[i*3+j];
 matrix_product(t,a,r->local_inverse_inertia);matrix_product(r->inverse_inertia,t,b);
}
static void velocities(struct ssx3_grid_roller_controller *r)
{
 _mm_storeu_ps(r->velocity,_mm_mul_ps(_mm_loadu_ps(r->momentum),_mm_set1_ps(r->inverse_mass)));
 matrix_vector(r->angular_velocity,r->inverse_inertia,r->angular_momentum);
}
static void set_velocity(struct ssx3_grid_roller_controller *r,const float v[4])
{
 __m128 d=_mm_set1_ps(r->inverse_mass),x=_mm_rcp_ps(d);
 x=_mm_sub_ps(_mm_add_ps(x,x),_mm_mul_ps(_mm_mul_ps(x,d),x));
 _mm_storeu_ps(r->momentum,_mm_mul_ps(_mm_loadu_ps(v),x));memcpy(r->velocity,v,16);
}
static void set_angular_momentum(struct ssx3_grid_roller_controller *r,const float v[4])
{memcpy(r->angular_momentum,v,16);matrix_vector(r->angular_velocity,r->inverse_inertia,v);}
static double energy(const struct ssx3_grid_roller_controller *r)
{
 float a=_mm_cvtss_f32(sum4(_mm_mul_ps(_mm_loadu_ps(r->angular_velocity),_mm_loadu_ps(r->angular_momentum))));
 float b=_mm_cvtss_f32(sum4(_mm_mul_ps(_mm_loadu_ps(r->velocity),_mm_loadu_ps(r->momentum))));
 return ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(a),b);
}
static void root_pose(struct ssx3_grid_class4_controller *c)
{
 struct ssx3_grid_roller_controller *r=c->roller;float p[4],first[4],second[4];
 ssx3_animation_rotate_vector(first,r->rotation,r->origin);
 _mm_storeu_ps(first,_mm_sub_ps(_mm_loadu_ps(c->render->zero_vector),_mm_loadu_ps(first)));
 ssx3_animation_rotate_vector(second,r->rotation,first);
 _mm_storeu_ps(p,_mm_add_ps(_mm_loadu_ps(r->position),_mm_loadu_ps(second)));
 ssx3_native_mesh_local_transform(c->fixed_matrix,p,r->rotation);memcpy(c->fixed_position,p,16);
}
static void translate(struct ssx3_grid_roller_controller *r,const float v[4])
{
 _mm_storeu_ps(r->position,_mm_add_ps(_mm_loadu_ps(r->position),_mm_loadu_ps(v)));
 _mm_storeu_ps(r->collision.center,_mm_add_ps(_mm_loadu_ps(r->collision.center),_mm_loadu_ps(v)));
}
static void derivative(float out[4],const float q[4],const float v[4])
{
 double a=product(v[0],q[3]),b=product(v[1],q[2]),d=product(v[2],q[1]);out[0]=store(ssx3_native_pc24_mul_extended(sub(add(a,b),d),0.5f));
 a=product(v[2],q[0]);b=product(v[1],q[3]);d=product(v[0],q[2]);out[1]=store(ssx3_native_pc24_mul_extended(sub(add(a,b),d),0.5f));
 a=product(v[2],q[3]);b=product(v[0],q[1]);d=product(v[1],q[0]);out[2]=store(ssx3_native_pc24_mul_extended(sub(add(a,b),d),0.5f));
 a=-product(v[0],q[0]);b=product(v[1],q[1]);d=product(v[2],q[2]);out[3]=store(ssx3_native_pc24_mul_extended(sub(sub(a,b),d),0.5f));
}
static void integrate(struct ssx3_grid_class4_controller *c,const float force[4],const float torque[4],float seconds)
{
 struct ssx3_grid_roller_controller *r=c->roller;__m128 dt=_mm_set1_ps(seconds);float d[4];
 _mm_storeu_ps(r->position,_mm_add_ps(_mm_loadu_ps(r->position),_mm_mul_ps(_mm_loadu_ps(r->velocity),dt)));
 derivative(d,r->rotation,r->angular_velocity);
 _mm_storeu_ps(r->rotation,_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(d),dt),_mm_loadu_ps(r->rotation)));
 __m128 q=_mm_loadu_ps(r->rotation),sq=sum4(_mm_mul_ps(q,q)),inv=_mm_rsqrt_ps(sq);
 __m128 scale=_mm_sub_ps(_mm_loadu_ps(c->render->normalization_refinement),_mm_mul_ps(_mm_mul_ps(sq,inv),inv));
 scale=_mm_mul_ps(_mm_mul_ps(scale,inv),_mm_loadu_ps(c->render->normalization_half));_mm_storeu_ps(r->rotation,_mm_mul_ps(scale,q));
 _mm_storeu_ps(r->momentum,_mm_add_ps(_mm_loadu_ps(r->momentum),_mm_mul_ps(_mm_loadu_ps(force),dt)));
 _mm_storeu_ps(r->angular_momentum,_mm_add_ps(_mm_loadu_ps(r->angular_momentum),_mm_mul_ps(_mm_loadu_ps(torque),dt)));
}
static void point_velocity(float out[4],const struct ssx3_grid_roller_controller *r,const float offset[4])
{_mm_storeu_ps(out,_mm_add_ps(_mm_loadu_ps(r->velocity),cross(_mm_loadu_ps(r->angular_velocity),_mm_loadu_ps(offset))));}
static void impulse(struct ssx3_grid_roller_controller *r,const float offset[4],const float v[4])
{
 _mm_storeu_ps(r->momentum,_mm_add_ps(_mm_loadu_ps(r->momentum),_mm_loadu_ps(v)));
 _mm_storeu_ps(r->angular_momentum,_mm_add_ps(_mm_loadu_ps(r->angular_momentum),cross(_mm_loadu_ps(offset),_mm_loadu_ps(v))));velocities(r);
}
static double impulse_denominator(const struct ssx3_grid_roller_controller *r,const float offset[4],const float direction[4])
{
 float a[4],b[4];_mm_storeu_ps(a,cross(_mm_loadu_ps(offset),_mm_loadu_ps(direction)));matrix_vector(b,r->inverse_inertia,a);
 __m128 v=_mm_mul_ps(_mm_loadu_ps(direction),cross(_mm_loadu_ps(b),_mm_loadu_ps(offset)));
 return ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(_mm_cvtss_f32(sum4(v))),r->inverse_mass);
}
static void response(struct ssx3_grid_roller_controller *r,const float point[4],const float normal[4],float restitution,float friction)
{
 float offset[4],velocity[4],direction[4],v[4];_mm_storeu_ps(offset,_mm_sub_ps(_mm_loadu_ps(point),_mm_loadu_ps(r->position)));
 point_velocity(velocity,r,offset);float approach=_mm_cvtss_f32(sum4(_mm_mul_ps(_mm_loadu_ps(velocity),_mm_loadu_ps(normal))));
 if(ssx3_native_original_compare_f32(friction,0)!=SSX3_NUM_EQUAL){
  __m128 tangent=_mm_sub_ps(_mm_loadu_ps(velocity),_mm_mul_ps(_mm_loadu_ps(normal),_mm_set1_ps(approach)));
  float speed=_mm_cvtss_f32(_mm_sqrt_ps(sum4(_mm_mul_ps(tangent,tangent))));
  if(ssx3_native_original_compare_f32(speed,0.001f)==SSX3_NUM_GREATER){
   __m128 d=_mm_set1_ps(speed),x=_mm_rcp_ps(d);x=_mm_sub_ps(_mm_add_ps(x,x),_mm_mul_ps(_mm_mul_ps(d,x),x));
   _mm_storeu_ps(direction,_mm_mul_ps(tangent,x));double denominator=impulse_denominator(r,offset,direction);
   float amount=store(-ssx3_native_pc24_divide_registers(product(speed,friction),denominator));
   _mm_storeu_ps(v,_mm_mul_ps(_mm_loadu_ps(direction),_mm_set1_ps(amount)));impulse(r,offset,v);
   point_velocity(velocity,r,offset);approach=_mm_cvtss_f32(sum4(_mm_mul_ps(_mm_loadu_ps(velocity),_mm_loadu_ps(normal))));
   if(ssx3_native_original_compare_f32(approach,0)==SSX3_NUM_GREATER)return;
  }
 }
 double denominator=impulse_denominator(r,offset,normal);
 double amount=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(restitution),1.0f);
 amount=ssx3_native_pc24_mul_extended(amount,approach);amount=-ssx3_native_pc24_divide_registers(amount,denominator);
 _mm_storeu_ps(v,_mm_mul_ps(_mm_loadu_ps(normal),_mm_set1_ps(store(amount))));impulse(r,offset,v);
}
static int world_contact(struct ssx3_grid_class4_controller *c,const struct ssx3_player_step_time *time)
{
 struct ssx3_grid_roller_controller *r=c->roller;
 if(!c->process||!c->process->gameplay||!c->process->gameplay->player_world||!c->scene)return ENODEV;
 struct ssx3_player_world_owner *world=c->process->gameplay->player_world;
 if(!world->world||world->world!=c->process->gameplay->world||c->scene!=&world->world->spatial||c->render!=world->world->render||!world->surfaces.entries||!world->surfaces.hash)return ENODEV;
 struct ssx3_player_world_query q;int e=ssx3_player_world_actor_query_initialize(&q,&r->collision,&world->surfaces,c->render->zero_vector);if(e)return e;
 q.placement_hint=&r->patch_hint;
 e=ssx3_player_world_query_roots(&q,c->scene->roots);if(e)return e;struct ssx3_world_contact hit;int found=0;
 e=ssx3_world_contact_select(q.records,q.count,-1.0f,&hit,&found);if(e||!found)return e;
 float leaf=ssx3_native_original_mul_f32(r->collision.levels[r->collision.depth].radius,r->collision.scale);
 leaf=ssx3_native_original_mul_f32(leaf,0.5f);float depth=ssx3_native_original_sub_f32(hit.distance,leaf);
 if(ssx3_native_original_compare_f32(depth,0)!=SSX3_NUM_GREATER)return 0;
 float displacement[4],v[4];float distance=ssx3_native_original_add_f32(depth,2);
 _mm_storeu_ps(displacement,_mm_mul_ps(_mm_loadu_ps(hit.normal),_mm_set1_ps(distance)));translate(r,displacement);
 float damping=0.975f;if(time->rate!=60){e=ssx3_player_step_time_decay(time,damping,&damping);if(e)return e;}
 _mm_storeu_ps(v,_mm_mul_ps(_mm_loadu_ps(r->angular_momentum),_mm_set1_ps(damping)));set_angular_momentum(r,v);
 _mm_storeu_ps(v,_mm_mul_ps(_mm_loadu_ps(r->velocity),_mm_set1_ps(damping)));set_velocity(r,v);
 float offset[4],velocity[4];_mm_storeu_ps(offset,_mm_sub_ps(_mm_loadu_ps(hit.point),_mm_loadu_ps(r->position)));point_velocity(velocity,r,offset);
 float approach=_mm_cvtss_f32(sum4(_mm_mul_ps(_mm_loadu_ps(velocity),_mm_loadu_ps(hit.normal))));
 if(ssx3_native_original_compare_f32(approach,0)==SSX3_NUM_LESS){
  float speed=_mm_cvtss_f32(_mm_sqrt_ps(sum4(_mm_mul_ps(_mm_loadu_ps(r->velocity),_mm_loadu_ps(r->velocity)))));
  float restitution=r->restitution;if(ssx3_native_original_compare_f32(speed,r->speed_threshold)==SSX3_NUM_LESS)restitution=0;
  response(r,hit.point,hit.normal,restitution,r->friction);
  r->contact_time=ssx3_native_original_add_f32(r->contact_time,time->seconds);
  if(ssx3_native_original_compare_f32(r->elapsed,5)==SSX3_NUM_GREATER)r->elapsed=10;
 }
 return 0;
}
int ssx3_grid_roller_reset(struct ssx3_grid_class4_controller *c,const struct ssx3_player_impact *impact)
{
 if(!c||!c->roller||!impact)return EINVAL;struct ssx3_grid_roller_controller *r=c->roller;if(r->physics_pending||r->physics_prepared)return EBUSY;r->contact_time=0;
 float up=store(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(5000),r->mass),100));
 if(ssx3_native_original_compare_f32(up,600)==SSX3_NUM_GREATER)up=600;
 __m128 two=_mm_set1_ps(2),inv=_mm_rcp_ps(two);inv=_mm_sub_ps(_mm_add_ps(inv,inv),_mm_mul_ps(_mm_mul_ps(inv,two),inv));
 __m128 v=_mm_mul_ps(_mm_loadu_ps(impact->origin),_mm_set1_ps(impact->strength));v=_mm_mul_ps(v,inv);v=_mm_add_ps(v,_mm_set_ps(0,up,0,0));
 float velocity[4];_mm_storeu_ps(velocity,v);set_velocity(r,velocity);
 float inverse[9],angular[4];matrix_inverse(inverse,r->inverse_inertia);
 _mm_storeu_ps(angular,_mm_mul_ps(_mm_loadu_ps(impact->axis),_mm_set1_ps(10)));memcpy(r->angular_velocity,angular,16);
 matrix_vector(r->angular_momentum,inverse,angular);r->energy=store(energy(r));return 0;
}
static int roller_update(struct ssx3_grid_class4_controller *c,const struct ssx3_player_step_time *time,int defer,int *due)
{
 if(!c||!c->roller||!c->render)return EINVAL;if(c->roller->physics_pending)return EBUSY;if(due)*due=0;struct ssx3_grid_roller_controller *r=c->roller;
 r->elapsed=ssx3_native_original_add_f32(r->elapsed,time->seconds);
 enum ssx3_numeric_order elapsed_order=ssx3_native_original_compare_f32(r->elapsed,11);
 if(elapsed_order==SSX3_NUM_LESS||elapsed_order==SSX3_NUM_UNORDERED){
  float mass=ssx3_native_original_compare_f32(r->inverse_mass,0)==SSX3_NUM_EQUAL?-1:ssx3_native_original_div_f32(1,r->inverse_mass);
  float retention=0.95f,weight=0.05f;
  if(time->rate!=60){int e=ssx3_player_step_time_decay(time,retention,&retention);if(e)return e;weight=ssx3_native_original_sub_f32(1.0f,retention);}
  double a=product(r->energy,retention),b=ssx3_native_pc24_divide_memory(ssx3_native_pc24_mul_extended(energy(r),weight),mass);r->energy=store(add(a,b));
  enum ssx3_numeric_order energetic=ssx3_native_original_compare_f32(r->energy,10000);
  enum ssx3_numeric_order active=ssx3_native_original_compare_f32(r->elapsed,10);
  if(energetic!=SSX3_NUM_LESS&&(active==SSX3_NUM_LESS||active==SSX3_NUM_UNORDERED)){
   float decay=0x1.aaaaaap-1f;if(time->rate!=60){int e=ssx3_player_step_time_decay(time,decay,&decay);if(e)return e;}
   r->contact_time=ssx3_native_original_mul_f32(r->contact_time,decay);
   float amount=ssx3_native_original_mul_f32(r->contact_time,10);
   if(ssx3_native_original_compare_f32(amount,0)==SSX3_NUM_LESS)amount=0;
   if(ssx3_native_original_compare_f32(amount,2)==SSX3_NUM_GREATER)amount=2;
   double factor=add(ssx3_native_pc24_load_extended(r->elapsed),ssx3_native_pc24_load_extended(r->elapsed));
   factor=ssx3_native_pc24_add_memory_extended(factor,1);float damping=store(ssx3_native_pc24_mul_extended(factor,amount));
   float gravity=ssx3_native_original_div_f32(-980,r->inverse_mass),force[4],torque[4];
   _mm_storeu_ps(force,_mm_sub_ps(_mm_set_ps(0,gravity,0,0),_mm_mul_ps(_mm_loadu_ps(r->momentum),_mm_set1_ps(damping))));
   _mm_storeu_ps(torque,_mm_sub_ps(_mm_loadu_ps(c->render->zero_vector),_mm_mul_ps(_mm_loadu_ps(r->angular_momentum),_mm_set1_ps(damping))));
   integrate(c,force,torque,time->seconds);inertia(r);velocities(r);root_pose(c);
   int e=ssx3_grid_collision_actor_transform(&r->collision,c->fixed_matrix,1);if(e)return e;
   if(defer){*due=1;return 0;}e=world_contact(c,time);if(e)return e;root_pose(c);return 0;
  }
  r->elapsed=11;memcpy(r->momentum,c->render->zero_vector,16);memcpy(r->angular_momentum,c->render->zero_vector,16);velocities(r);
 }else{enum ssx3_numeric_order order=ssx3_native_original_compare_f32(r->elapsed,16);
  if(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER){float down[4]={0,0,-10,0};if(time->rate!=60)down[2]=ssx3_native_original_mul_f32(down[2],time->legacy_frames);translate(r,down);root_pose(c);return ssx3_grid_collision_actor_transform(&r->collision,c->fixed_matrix,1);}}
 return 0;
}
int ssx3_grid_roller_update_time(struct ssx3_grid_class4_controller *c,const struct ssx3_player_step_time *time)
{
 int e=ssx3_player_step_time_validate(time);if(e)return e;if(!c||c->kind!=SSX3_GRID_CLASS4_CONTROLLER_ROLLER)return EINVAL;
 struct ssx3_grid_actor_process *owner=c->actor?c->actor->actor.process:c->class14?c->class14->actor.process:c->class0?c->class0->actor.process:NULL;
 if(time->rate==90)return ENOTSUP;
 if((owner&&owner->physics_rate)||(c->roller&&(c->roller->physics_pending||c->roller->physics_prepared)))return EBUSY;
 return roller_update(c,time,0,NULL);
}
int ssx3_grid_roller_admit(const struct ssx3_grid_class4_controller *c)
{
 if(!c||c->kind!=SSX3_GRID_CLASS4_CONTROLLER_ROLLER||!c->roller||!c->render||!c->scene)return EINVAL;
 const struct ssx3_grid_roller_controller *r=c->roller;if(r->physics_pending||r->physics_prepared)return EBUSY;
 if(!r->object||r->object->retired||!r->definition||!r->collision.levels||!r->collision.tree_data)return ENODATA;
 const struct ssx3_grid_record12_output *d=ssx3_grid_record12_output(r->definition);
 if(!d||d->subtype!=3||!d->value.actors||r->collision_index>=d->count||d->value.actors[r->collision_index].tree_data!=r->collision.tree_data)return ENODATA;
 if(!c->process||!c->process->gameplay||!c->process->gameplay->player_world)return ENODEV;
 const struct ssx3_player_world_owner *w=c->process->gameplay->player_world;
 if(!w->world||w->world!=c->process->gameplay->world||w->world->closing||c->scene!=&w->world->spatial||c->render!=w->world->render||!w->surfaces.entries||!w->surfaces.hash)return ENODEV;
 return 0;
}
int ssx3_grid_roller_prepare_time(struct ssx3_grid_class4_controller *c,const struct ssx3_player_step_time *time,int *due)
{
 if(!due)return EINVAL;*due=0;int e=ssx3_player_step_time_validate(time);if(e)return e;
 if(!c||c->kind!=SSX3_GRID_CLASS4_CONTROLLER_ROLLER)return EINVAL;
 struct ssx3_grid_actor_process *owner=c->actor?c->actor->actor.process:c->class14?c->class14->actor.process:c->class0?c->class0->actor.process:NULL;
 if(time->rate!=90||!owner||owner->physics_rate!=90||!owner->physics_running)return EBUSY;
 if(!c->roller)return EINVAL;if(c->roller->physics_pending||c->roller->physics_prepared)return EBUSY;
 c->roller->physics_prepared=1;e=roller_update(c,time,1,due);if(!e&&*due)c->roller->physics_pending=1;return e;
}
int ssx3_grid_roller_resolve_time(struct ssx3_grid_class4_controller *c,const struct ssx3_player_step_time *time)
{
 int e=ssx3_player_step_time_validate(time);if(e)return e;
 if(!c||c->kind!=SSX3_GRID_CLASS4_CONTROLLER_ROLLER||!c->roller)return EINVAL;
 struct ssx3_grid_actor_process *owner=c->actor?c->actor->actor.process:c->class14?c->class14->actor.process:c->class0?c->class0->actor.process:NULL;
 if(time->rate!=90||!owner||owner->physics_rate!=90||!owner->physics_running)return EBUSY;
 if(!c->roller->physics_prepared||c->roller->physics_pending!=1)return EBUSY;c->roller->physics_pending=2;
 e=world_contact(c,time);if(e)return e;root_pose(c);
 e=ssx3_grid_collision_actor_transform(&c->roller->collision,c->fixed_matrix,1);if(!e)c->roller->physics_pending=0;return e;
}
int ssx3_grid_roller_update(struct ssx3_grid_class4_controller *c)
{if(!c)return EINVAL;struct ssx3_grid_actor_process *o=c->actor?c->actor->actor.process:c->class14?c->class14->actor.process:c->class0?c->class0->actor.process:NULL;
 if((o&&o->physics_rate)||(c->roller&&(c->roller->physics_pending||c->roller->physics_prepared)))return EBUSY;
 struct ssx3_player_step_time time;int e=ssx3_player_step_time_init(&time,60);return e?e:roller_update(c,&time,0,NULL);}
void ssx3_grid_roller_close(struct ssx3_grid_roller_controller **slot)
{
 if(!slot||!*slot)return;struct ssx3_grid_roller_controller *r=*slot;
 ssx3_world_placement_hint_clear(&r->patch_hint);
 ssx3_grid_collision_actor_close(&r->collision);if(r->definition)ssx3_grid_record12_read_release(r->definition);if(r->object)ssx3_grid_object_query_release(r->object);free(r);*slot=NULL;
}
static int backing(struct ssx3_grid_class4_controller *c,struct ssx3_grid_object *object,struct ssx3_grid_record12 *record,const struct ssx3_grid_collision_actor *source)
{
 if(!object||!source)return ENODATA;
 const struct ssx3_grid_record12_output *definition=ssx3_grid_record12_output(record);
 if(!definition||definition->subtype!=3||!definition->value.actors||definition->count>UINT32_MAX)return ENODATA;
 size_t index=0;while(index<definition->count&&source!=&definition->value.actors[index])++index;
 if(index==definition->count)return EINVAL;if(!source->levels)return ENODATA;
 if(!ssx3_grid_object_query_retain(object))return EBUSY;
 struct ssx3_grid_roller_controller *r=calloc(1,sizeof *r);if(!r){ssx3_grid_object_query_release(object);return ENOMEM;}
 r->object=object;r->collision_index=(uint32_t)index;c->roller=r;int e=ssx3_grid_record12_read_retain(record);if(e)return e;r->definition=record;
 e=ssx3_grid_collision_actor_clone(&r->collision,source);if(e)return e;
 memcpy(r->origin,source->extra,12);r->origin[3]=0;
 for(unsigned i=0;i<9;i++)r->local_inverse_inertia[i]=ssx3_native_original_mul_f32(source->basis_b[i],0.5f);return 0;
}
int ssx3_grid_controller_open_roller(struct ssx3_grid_class4_controller **out,const struct ssx3_grid_script_actor_services *s,struct ssx3_grid_actor *binding,const struct ssx3_grid_script_roller_parameters *p,const struct ssx3_world_contact *contact,const struct ssx3_player_impact *impact)
{
 if(!out||*out||!s||!s->render||!p||!contact||!impact||!contact->object||!contact->collision_actor||!contact->collision_definition)return EINVAL;
 float zero[4]={0};int e=ssx3_grid_controller_open_position(out,s,binding,NULL,0,zero);if(e)return e;
 struct ssx3_grid_class4_controller *c=*out;c->kind=SSX3_GRID_CLASS4_CONTROLLER_ROLLER;c->process=s->process;
 e=backing(c,contact->object,contact->collision_definition,contact->collision_actor);if(e)return e;struct ssx3_grid_roller_controller *r=c->roller;
 r->mass=p->mass;r->coefficient=p->coefficient;r->inverse_mass=ssx3_native_original_div_f32(1,p->mass);
 const float *matrix=contact->object->draw.lighting_subject.transform;ssx3_game_view_matrix_orientation(r->rotation,matrix);
 float first[4],second[4];ssx3_animation_rotate_vector(first,r->rotation,r->origin);ssx3_animation_rotate_vector(second,r->rotation,first);
 _mm_storeu_ps(r->position,_mm_add_ps(_mm_loadu_ps(matrix+12),_mm_loadu_ps(second)));
 root_pose(c);inertia(r);velocities(r);r->restitution=0.1f;r->friction=0.4f;r->speed_threshold=0x1.15c71cp+8f;r->reserved_scalar=0;
 uint32_t flags=contact->object->draw.lighting_subject.flags;flags=((flags&~0x22u)|0x45u);
 contact->object->draw.lighting_subject.flags=flags;contact->object->spatial.kind=flags;
 return ssx3_grid_roller_reset(c,impact);
}
static void word(unsigned char *p,uint32_t x){p[0]=(unsigned char)x;p[1]=(unsigned char)(x>>8);p[2]=(unsigned char)(x>>16);p[3]=(unsigned char)(x>>24);}
static uint32_t read_word(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void put(unsigned char *p,float v){uint32_t u;memcpy(&u,&v,4);word(p,u);}
static float get(const unsigned char *p){uint32_t u=read_word(p);float v;memcpy(&v,&u,4);return v;}
int ssx3_grid_controller_roller_replay_write(const struct ssx3_grid_class4_controller *c,struct ssx3_replay_frame *f)
{
 if(!c||c->kind!=SSX3_GRID_CLASS4_CONTROLLER_ROLLER||!c->roller||!c->roller->object||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 const struct ssx3_grid_actor_process *owner=c->actor?c->actor->actor.process:c->class14?c->class14->actor.process:c->class0?c->class0->actor.process:NULL;
 if((owner&&owner->physics_rate&&!ssx3_grid_timing_writing(owner,f))||c->roller->physics_pending||c->roller->physics_prepared)return EBUSY;
 const struct ssx3_grid_roller_controller *r=c->roller;
 const struct ssx3_grid_record12_output *definition=ssx3_grid_record12_output(r->definition);
 if(!definition||definition->subtype!=3||!definition->value.actors||r->collision_index>=definition->count||
    definition->value.actors[r->collision_index].tree_data!=r->collision.tree_data)return ENODATA;
 uint32_t id;int e=ssx3_replay_frame_collision_id(f,r->definition,&id);if(e)return e;unsigned char p[128]={0};word(p+68,id);
 for(unsigned i=0;i<4;i++){put(p+4*i,r->position[i]);put(p+16+4*i,r->rotation[i]);put(p+32+4*i,r->momentum[i]);put(p+48+4*i,r->angular_momentum[i]);}
 put(p+64,r->inverse_mass);put(p+80,r->energy);put(p+84,r->mass);put(p+88,r->coefficient);put(p+92,r->reserved_scalar);
 put(p+96,r->restitution);put(p+100,r->friction);put(p+104,r->speed_threshold);put(p+108,r->elapsed);put(p+112,c->extent);put(p+116,r->contact_time);
 word(p+120,r->object->draw.lighting_subject.handle);word(p+124,r->collision_index);return ssx3_replay_frame_write(f,p,sizeof p);
}
int ssx3_grid_controller_roller_replay_restore(struct ssx3_grid_class4_controller **out,const struct ssx3_grid_script_actor_services *s,struct ssx3_grid_actor *binding,struct ssx3_replay_frame *f)
{
 if(!out||*out||!s||!s->world||!s->render||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char p[128];int e=ssx3_replay_frame_read(f,p,sizeof p);if(e)return e;
 struct ssx3_grid_object *object=ssx3_grid_replay_object(s->world,s->object_pool,read_word(p+120));if(!object)return ENODATA;
 struct ssx3_grid_record12 *record=NULL;uint32_t id=read_word(p+68);if(id){e=ssx3_replay_frame_collision_get(f,id,&record);if(e)return e;}else if(object->material&&object->material->kind==3)record=object->material->definition;
 const struct ssx3_grid_record12_output *definition=ssx3_grid_record12_output(record);
 if(!definition||definition->subtype!=3||!definition->count||!definition->value.actors)return ENODATA;
 uint32_t index=read_word(p+124);if(index>=definition->count)return ERANGE;
 float zero[4]={0};e=ssx3_grid_controller_open_position(out,s,binding,NULL,0,zero);if(e)return e;
 struct ssx3_grid_class4_controller *c=*out;c->kind=SSX3_GRID_CLASS4_CONTROLLER_ROLLER;c->process=s->process;
 e=backing(c,object,record,&definition->value.actors[index]);if(e)return e;struct ssx3_grid_roller_controller *r=c->roller;
 for(unsigned i=0;i<4;i++){r->position[i]=get(p+4*i);r->rotation[i]=get(p+16+4*i);r->momentum[i]=get(p+32+4*i);r->angular_momentum[i]=get(p+48+4*i);}
 r->inverse_mass=get(p+64);r->energy=get(p+80);r->mass=get(p+84);r->coefficient=get(p+88);r->reserved_scalar=get(p+92);
 r->restitution=get(p+96);r->friction=get(p+100);r->speed_threshold=get(p+104);r->elapsed=get(p+108);c->extent=get(p+112);r->contact_time=get(p+116);
 root_pose(c);e=ssx3_grid_collision_actor_transform(&r->collision,c->fixed_matrix,1);if(e)return e;inertia(r);velocities(r);return 0;
}
