#include "player/physics/step_time.h"
#include "physics/contacts/collision_response.h"
#include "grid/actors/actor_binding.h"
#include "player/state/owner.h"
#include "player/state/reset.h"
#include "physics/ground/ground_probe.h"
#include "frontend/scenes/mesh_scene.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/owner.h"
#include "physics/contacts/nearby_impact.h"
#include "physics/world/world_query.h"
#include "physics/sound/player_object.h"
#include "physics/contacts/impact.h"
#include "grid/objects/object.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "player/animation/pose_math.h"
#include "scripts/actions/math.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static float twice(double a)
{return ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(a,a));}
/* 1DC60 on the actual live hips quaternion. */
static __m128 hips_second_axis(const float q[4])
{
 double yz=ssx3_native_pc24_mul_pair_extended(q[1],q[2]);
 double wx=ssx3_native_pc24_mul_pair_extended(q[3],q[0]);
 float z=twice(ssx3_native_pc24_add_registers(yz,wx));
 double xx=ssx3_native_pc24_mul_pair_extended(q[0],q[0]);
 double zz=ssx3_native_pc24_mul_pair_extended(q[2],q[2]);
 double diagonal=ssx3_native_pc24_add_registers(xx,zz);
 float y=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(
  ssx3_native_pc24_add_registers(diagonal,diagonal),1.0f));
 double yx=ssx3_native_pc24_mul_pair_extended(q[1],q[0]);
 double wz=ssx3_native_pc24_mul_pair_extended(q[3],q[2]);
 float x=twice(ssx3_native_pc24_sub_registers(yx,wz));
 return _mm_set_ps(0.0f,z,y,x);
}

static float dot4(__m128 a,__m128 b)
{
 __m128 v=_mm_mul_ps(a,b);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));
 return _mm_cvtss_f32(_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e)));
}
static __m128 cross4(__m128 a,__m128 b)
{
 __m128 shuffled=_mm_shuffle_ps(b,b,0xc9),v=_mm_mul_ps(a,shuffled);
 return _mm_sub_ps(_mm_shuffle_ps(v,v,0xc9),_mm_mul_ps(shuffled,_mm_shuffle_ps(a,a,0xd2)));
}
/* 29480 rotates the Player quaternion but does not itself run 1F050. */
int ssx3_player_collision_align(struct ssx3_player *p,const struct ssx3_render_world *w,
 const struct ssx3_world_contact *contact)
{
 if(!p||!w||!contact)return EINVAL;
 __m128 axis=_mm_loadu_ps(p->transform+8),reference=_mm_loadu_ps(p->transform+4);
 __m128 cross=cross4(axis,_mm_loadu_ps(contact->normal));
 __m128 square=_mm_mul_ps(cross,cross);square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
 __m128 reciprocal=_mm_rsqrt_ps(square);
 __m128 factor=_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(w->normalization_refinement),
  _mm_mul_ps(_mm_mul_ps(square,reciprocal),reciprocal)),reciprocal),_mm_loadu_ps(w->normalization_half));
 __m128 normal=_mm_mul_ps(factor,cross);
 float angle=ssx3_action_atan2(dot4(reference,normal),dot4(reference,cross4(axis,normal)));
 if(ssx3_native_original_compare_f32(angle,0.0f)==SSX3_NUM_GREATER){
  angle=ssx3_native_original_sub_f32(0x1.eb7c16p+0f,angle);
  if(ssx3_native_original_compare_f32(angle,0.0f)==SSX3_NUM_LESS)return 0;
  if(ssx3_native_original_compare_f32(angle,0x1.657184p-2f)==SSX3_NUM_GREATER)angle=0x1.657184p-2f;
 }else{
  angle=ssx3_native_original_sub_f32(-0x1.eb7c16p+0f,angle);
  if(ssx3_native_original_compare_f32(angle,-0x1.657184p-2f)==SSX3_NUM_LESS)angle=-0x1.657184p-2f;
  else if(ssx3_native_original_compare_f32(angle,0.0f)==SSX3_NUM_GREATER)return 0;
 }
 if(ssx3_native_float_equal(angle,0.0f))return 0;
 float quaternion[4],result[4],direction[4],cosine,sine;_mm_storeu_ps(direction,axis);
 float half=ssx3_native_original_mul_f32(ssx3_native_original_negate_f32(angle),0.5f);
 if(!ssx3_native_original_sincos_f32(half,&cosine,&sine))return EDOM;
 quaternion[2]=ssx3_native_original_mul_f32(sine,direction[2]);
 quaternion[1]=ssx3_native_original_mul_f32(sine,direction[1]);
 quaternion[0]=ssx3_native_original_mul_f32(direction[0],sine);quaternion[3]=cosine;
 ssx3_animation_quaternion_product(result,p->orientation,quaternion);
 memcpy(p->orientation,result,sizeof result);return 0;
}
int ssx3_player_collision_frame(struct ssx3_player *p,const struct ssx3_menu_mesh_scene *scene,
 const struct ssx3_player_reset_services *s,const float projection[4])
{
 if(!p||!s||!s->module||!s->module->process||!s->render_world||!s->world)return EINVAL;
 if(p->physics.submode==9)return 0;
 int e=ssx3_player_collision_ground_prefix(p,scene,s);if(e)return e;
 if(!p->motion.rider)return ENODATA;
 const float *zero=s->module->process->player.impact_zero_direction;
 struct ssx3_player_world_query query;
 e=ssx3_player_nearby_collect_impacts(&p->nearby,p->motion.rider,s->world,zero,&query);if(e)return e;
 struct ssx3_world_contact contact;float distance;int found;
 e=ssx3_player_nearby_select_impact(p,&query,&contact,&distance,&found);if(e)return e;
 enum ssx3_numeric_order distance_order=found?ssx3_native_original_compare_f32(distance,0.0f):SSX3_NUM_LESS;
 if(found&&(distance_order==SSX3_NUM_EQUAL||distance_order==SSX3_NUM_GREATER)){
  const float *plane=(p->physics.mode==0||(p->physics.mode==2&&p->physics.board.state==0))?
   p->surface_normal:projection;
  if(plane){
   __m128 normal=_mm_loadu_ps(contact.normal),unit=_mm_loadu_ps(plane);
   __m128 projected=_mm_sub_ps(normal,_mm_mul_ps(unit,_mm_set1_ps(dot4(normal,unit))));
   float length=_mm_cvtss_f32(_mm_sqrt_ps(_mm_set1_ps(dot4(projected,projected))));
   if(ssx3_native_original_compare_f32(length,0x1.0624dep-10f)!=SSX3_NUM_LESS){
    __m128 l=_mm_set1_ps(length),reciprocal=_mm_rcp_ps(l);
    reciprocal=_mm_sub_ps(_mm_add_ps(reciprocal,reciprocal),_mm_mul_ps(_mm_mul_ps(l,reciprocal),reciprocal));
    _mm_storeu_ps(contact.normal,_mm_mul_ps(projected,reciprocal));
   }else memcpy(contact.normal,plane,16);
  }else if(p->physics.mode==4){
   /* 2C30F: use Physics+D0 itself or process zero minus that vector;
    * equality and unordered follow the latter Source branch. */
   __m128 axis=_mm_loadu_ps(p->physics.mode4_contact.collision_axis_00);
   enum ssx3_numeric_order side=ssx3_native_original_compare_f32(
    dot4(_mm_loadu_ps(contact.normal),axis),0.0f);
   if(side!=SSX3_NUM_GREATER)axis=_mm_sub_ps(_mm_loadu_ps(zero),axis);
   _mm_storeu_ps(contact.normal,axis);
  }
  struct ssx3_player_impact impact;
  e=ssx3_player_impact_construct(p,s->render_world,zero,&contact,&impact);if(e)return e;
  if(!contact.object||!contact.object->material||!contact.object->material->parts||
    contact.part<0||(size_t)contact.part>=contact.object->material->part_count)return ENODATA;
  uint32_t flags=contact.object->material->parts[contact.part].flags;
  if((flags&2u)&&!(contact.object->spatial.kind&0x2000u)){
   e=ssx3_player_impact_publish(&p->impact_publication,&contact,&impact);if(e)return e;
  }
  if(flags&1u){e=ssx3_player_impact_object_response(p,s,&contact,&impact,distance);if(e)return e;}
  if(!(contact.object->spatial.kind&0x2000u)){
   e=ssx3_sound_player_object_collision(p,contact.object,contact.part,s);if(e)return e;
  }
 }
 return ssx3_player_course_trigger_update(&s->module->process->player.course_triggers,s->module->world,p);
}

/* 2B780: Physics mode 4 and a real nearest-ground miss return without a
 * response. Its speed/direction check also returns before any mutation. */
int ssx3_player_collision_ground_prefix(struct ssx3_player *p,const struct ssx3_menu_mesh_scene *scene,
 const struct ssx3_player_reset_services *services)
{
 if(!p)return EINVAL;
 if(p->physics.mode==4)return 0;
 if(!scene||!services||!services->render_world||!services->module||!services->module->process)return EINVAL;
 const struct ssx3_render_world *world=services->render_world;
 int32_t hips=p->load_prefix.binding.hips;
 if(hips<0||(size_t)hips>=scene->pose_count||!scene->bone_transforms)return ENODATA;
 const float *center=scene->bone_transforms[hips];
 __m128 axis=hips_second_axis(center+4);
 struct ssx3_player_ground_contact contact;int found=0;
 int e=ssx3_player_nearby_nearest_ground(&p->nearby,world,center,300.0f,1,&contact,&found);
 if(e||!found)return e;
 __m128 velocity=_mm_loadu_ps(p->velocity),s=_mm_mul_ps(velocity,velocity);
 s=_mm_add_ps(s,_mm_shuffle_ps(s,s,0xb1));s=_mm_add_ps(s,_mm_shuffle_ps(s,s,0x4e));
 float speed=_mm_cvtss_f32(_mm_sqrt_ps(s));
 if(ssx3_native_original_compare_f32(speed,0x1.0624dep-10f)==SSX3_NUM_GREATER){
  __m128 delta=_mm_sub_ps(_mm_loadu_ps(contact.point),_mm_loadu_ps(center));
  __m128 product=_mm_mul_ps(delta,velocity);
  product=_mm_add_ps(product,_mm_shuffle_ps(product,product,0xb1));
  product=_mm_add_ps(product,_mm_shuffle_ps(product,product,0x4e));
  double threshold=ssx3_native_pc24_mul_pair_extended(speed,-0.2f);
  if(ssx3_native_pc24_compare_registers(threshold,
    ssx3_native_pc24_load_extended(_mm_cvtss_f32(product)))==SSX3_NUM_GREATER)return 0;
 }
 __m128 delta=_mm_sub_ps(_mm_loadu_ps(contact.point),_mm_loadu_ps(center));
 __m128 projection=_mm_mul_ps(axis,delta);
 projection=_mm_add_ps(projection,_mm_shuffle_ps(projection,projection,0xb1));
 projection=_mm_add_ps(projection,_mm_shuffle_ps(projection,projection,0x4e));
 float distance=_mm_cvtss_f32(projection);
 if(ssx3_native_original_compare_f32(distance,-50.0f)==SSX3_NUM_LESS)distance=-50.0f;
 else if(ssx3_native_original_compare_f32(distance,50.0f)==SSX3_NUM_GREATER)distance=50.0f;
 __m128 closest=_mm_add_ps(_mm_loadu_ps(center),_mm_mul_ps(axis,_mm_set1_ps(distance)));
 __m128 residual=_mm_sub_ps(closest,_mm_loadu_ps(contact.point));
 __m128 square=_mm_mul_ps(residual,residual);
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
 if(ssx3_native_original_compare_f32(_mm_cvtss_f32(_mm_sqrt_ps(square)),50.0f)==SSX3_NUM_GREATER)return 0;
 struct ssx3_player_ground_contact board_contact;int board_found=0;
 e=ssx3_player_ground_probe(p,scene,world,p->load_prefix.animation.animation,
  services->animations,&board_contact,&board_found);
 if(e||board_found)return e;
 /* 2B930: the selected path record remains borrowed from the nearby owner.
  * Actor-attached records require the real virtual +A4/+A8 owners. */
 float normal[4];memcpy(normal,contact.normal,sizeof normal);
 float approach=dot4(velocity,_mm_loadu_ps(normal));
 if(ssx3_native_original_compare_f32(approach,0.0f)==SSX3_NUM_LESS){
  approach=ssx3_native_original_negate_f32(approach);
  _mm_storeu_ps(normal,_mm_mul_ps(_mm_loadu_ps(normal),_mm_set1_ps(-1.0f)));
 }
 memcpy(contact.normal,normal,sizeof normal);
 if(contact.object&&contact.object->actor){
  e=ssx3_grid_actor_surface_velocity(contact.object->actor,&contact);if(e)return e;
 }
 struct ssx3_world_contact source={0};memcpy(source.point,contact.point,16);memcpy(source.normal,normal,16);
 struct ssx3_player_impact impact;
 e=ssx3_player_impact_construct(p,world,services->module->process->player.impact_zero_direction,&source,&impact);if(e)return e;
 impact.strength=approach;
 /* The hips-to-contact vector loses its contact-normal component, and on
  * the real 22F00 modes also its Player+3D0 component. */
 __m128 n=_mm_loadu_ps(normal),away=_mm_sub_ps(_mm_loadu_ps(center),_mm_loadu_ps(contact.point));
 __m128 direction=_mm_sub_ps(away,_mm_mul_ps(n,_mm_set1_ps(dot4(away,n))));
 if(p->physics.mode==0||(p->physics.mode==2&&p->physics.board.state==0)){
  __m128 plane=_mm_loadu_ps(p->surface_normal);
  direction=_mm_sub_ps(direction,_mm_mul_ps(plane,_mm_set1_ps(dot4(direction,plane))));
 }
 float length=_mm_cvtss_f32(_mm_sqrt_ps(_mm_set1_ps(dot4(direction,direction))));
 if(ssx3_native_original_compare_f32(length,0.001f)==SSX3_NUM_LESS)direction=n;
 else{
  __m128 l=_mm_set1_ps(length),reciprocal=_mm_rcp_ps(l);
  reciprocal=_mm_sub_ps(_mm_add_ps(reciprocal,reciprocal),_mm_mul_ps(_mm_mul_ps(l,reciprocal),reciprocal));
  direction=_mm_mul_ps(direction,reciprocal);
 }
 _mm_storeu_ps(impact.axis,direction);
 float separation=dot4(away,direction);
 if(ssx3_native_original_compare_f32(separation,50.0f)==SSX3_NUM_LESS){
  float correction=ssx3_native_original_sub_f32(50.0f,separation),move[4];
  _mm_storeu_ps(move,_mm_mul_ps(direction,_mm_set1_ps(correction)));
  e=ssx3_player_motion_displace(&p->motion,move);if(e)return e;
 }
 __m128 previous=velocity,relative=_mm_sub_ps(_mm_loadu_ps(contact.auxiliary0),previous);
 float impulse=dot4(relative,direction);
 if(ssx3_native_original_compare_f32(impulse,0.0f)!=SSX3_NUM_GREATER)impulse=0.0f;
 impulse=ssx3_native_original_add_f32(impulse,0x1.bc71c8p+5f);
 velocity=_mm_add_ps(previous,_mm_mul_ps(direction,_mm_set1_ps(impulse)));
 _mm_storeu_ps(p->velocity,velocity);
 /* 14850 computes the process-frequency-scaled force before virtual+A8. */
 int32_t frequency;e=ssx3_native_game_process_frequency(services->module->process,&frequency);if(e)return e;
 __m128 force=_mm_mul_ps(_mm_sub_ps(previous,velocity),_mm_set1_ps(ssx3_native_original_i32_f32(frequency)));
 if(contact.object&&contact.object->actor){float force_value[4];_mm_storeu_ps(force_value,force);
  struct ssx3_player_step_time time;e=ssx3_player_step_time_read(services,&time);if(e)return e;
  e=ssx3_grid_actor_contact_time(contact.object->actor,&contact,force_value,SSX3_GRID_CONTACT_IMPULSE,&time);if(e)return e;}
 if(p->physics.mode==0){
  memcpy(source.normal,impact.axis,16);
  e=ssx3_player_collision_align(p,world,&source);if(e)return e;
  e=ssx3_player_update_transform(p,world->normalization_refinement,world->normalization_half);if(e)return e;
 }
 return ssx3_player_impact_surface_response(p,services,&impact,contact.surface_index);
}
