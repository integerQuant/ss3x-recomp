/* The Board subowner's frame operations are reached by the 4A520/4A540
 * dispatchers.  This private translation remains unadmitted until both
 * complete dispatch paths and their callers have been joined. */
#include "player/state/owner.h"
#include "physics/board/board_frame.h"
#include "player/state/reset.h"
#include "physics/contacts/contact_physics.h"
#include "physics/contacts/wall_contact.h"
#include "rendering/renderer/owner.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "player/state/process.h"
#include "services/numeric/renderer_numeric.h"
#include "player/physics/step_time.h"
#include <errno.h>
#include <xmmintrin.h>

/* 48C70: Board state != 0, first Physics phase.  15010 changes the live
 * position and velocity; the trajectory owner must be retained throughout. */
int ssx3_player_board_flight_frame(struct ssx3_player *p,
 const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->world||!s->render_world||!p->contact_physics)return EINVAL;
 struct ssx3_player_contact_physics *c=p->contact_physics;
 const struct ssx3_render_world *w=s->render_world;
 float dt;int e=ssx3_player_step_elapsed(s,p->reset.value_36c,&dt);if(e)return e;
 struct ssx3_player_step_time time;e=ssx3_player_step_time_read(s,&time);if(e)return e;
 e=ssx3_player_contact_physics_sample(c,s->world,w,time.rate,dt,p->motion.position,p->velocity);
 if(e)return e;
 if(c->state==1||c->state==3){
  float depth=ssx3_native_original_sub_f32(c->depth,c->depth_reference);
  /* TEST AH,05 / JP takes equality, greater and unordered. */
  if(ssx3_native_original_sub_compare(c->depth,c->depth_reference,0x1.111112p-6f)==SSX3_NUM_LESS)
   depth=0x1.111112p-6f;
  float rate=ssx3_native_original_div_f32(p->reset.value_36c,depth);
  float limit=ssx3_native_original_mul_f32(p->reset.value_36c,0x1.a876cep+2f);
  e=ssx3_player_wall_align_timed(p,w,c->axis,c->origin,rate,limit,time.seconds);
  if(e)return e;
 }
 float attenuation=ssx3_native_pc24_store_extended(
  ssx3_native_pc24_subtract_reverse_memory(
   ssx3_native_pc24_mul_pair_extended(dt,1.5f),1.0f));
 __m128 angular=_mm_loadu_ps(p->physics.board.release_angular_velocity);
 _mm_storeu_ps(p->physics.board.release_angular_velocity,
  _mm_mul_ps(angular,_mm_set1_ps(attenuation)));
 return ssx3_player_update_transform(p,w->normalization_refinement,w->normalization_half);
}

/* 48430: derivative of the live override quaternion. Retain the source's
 * PC24 products and operation order until each derivative lane is stored. */
static void board_quaternion_derivative(float out[4],const float q[4],const float v[4])
{
 double a,b,c;
 a=ssx3_native_pc24_mul_pair_extended(v[0],q[3]);
 b=ssx3_native_pc24_mul_pair_extended(v[1],q[2]);
 c=ssx3_native_pc24_mul_pair_extended(v[2],q[1]);
 out[0]=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(
  ssx3_native_pc24_sub_registers(ssx3_native_pc24_add_registers(a,b),c),0.5f));
 a=ssx3_native_pc24_mul_pair_extended(v[2],q[0]);
 b=ssx3_native_pc24_mul_pair_extended(v[1],q[3]);
 c=ssx3_native_pc24_mul_pair_extended(v[0],q[2]);
 out[1]=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(
  ssx3_native_pc24_sub_registers(ssx3_native_pc24_add_registers(a,b),c),0.5f));
 a=ssx3_native_pc24_mul_pair_extended(v[2],q[3]);
 b=ssx3_native_pc24_mul_pair_extended(v[0],q[1]);
 c=ssx3_native_pc24_mul_pair_extended(v[1],q[0]);
 out[2]=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(
  ssx3_native_pc24_sub_registers(ssx3_native_pc24_add_registers(a,b),c),0.5f));
 a=-ssx3_native_pc24_mul_pair_extended(v[0],q[0]);
 b=ssx3_native_pc24_mul_pair_extended(v[1],q[1]);
 c=ssx3_native_pc24_mul_pair_extended(v[2],q[2]);
 out[3]=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(
  ssx3_native_pc24_sub_registers(ssx3_native_pc24_sub_registers(a,b),c),0.5f));
}

/* 48940: only the genuine pose override enables this update. Board +10 and
 * +20 are the same impulse owners populated by 48770, not new frame state. */
int ssx3_player_board_override_frame(struct ssx3_player *p,
 const struct ssx3_player_reset_services *s)
{
 if(!p||!s)return EINVAL;
 if(!p->pose_override)return 0;
 if(!s->render_world||!s->module||!s->module->process)return ENODATA;
 const struct ssx3_render_world *w=s->render_world;
 float dt;int e=ssx3_player_step_elapsed(s,p->reset.value_36c,&dt);if(e)return e;
 return ssx3_player_board_override_advance(p,w,s->module->process->player.board_contact_extent,dt);
}
int ssx3_player_board_override_advance(struct ssx3_player *p,const struct ssx3_render_world *w,
 float board_contact_extent,float dt)
{
 if(!p||!w)return EINVAL;if(!p->pose_override)return 0;
 __m128 pos=_mm_loadu_ps(p->pose_override_transform);
 __m128 impulse=_mm_loadu_ps(p->physics.board.impulse);
 _mm_storeu_ps(p->pose_override_transform,_mm_add_ps(pos,_mm_mul_ps(impulse,_mm_set1_ps(dt))));
 float v[4];_mm_storeu_ps(v,impulse);
 __m128 accel=_mm_set_ps(0.0f,-1800.0f,
  ssx3_native_original_mul_f32(v[1],-0x1.99999ap-3f),
  ssx3_native_original_mul_f32(v[0],-0x1.99999ap-3f));
 impulse=_mm_add_ps(impulse,_mm_mul_ps(accel,_mm_set1_ps(dt)));
 __m128 n=_mm_mul_ps(impulse,impulse);n=_mm_add_ps(n,_mm_shuffle_ps(n,n,0xb1));
 n=_mm_add_ps(n,_mm_shuffle_ps(n,n,0x4e));
 float speed=_mm_cvtss_f32(_mm_sqrt_ss(n));
 float maximum=ssx3_native_original_mul_f32(board_contact_extent,0x1.bc71c8p+4f);
 if(ssx3_native_original_compare_f32(speed,maximum)==SSX3_NUM_GREATER)
  impulse=_mm_mul_ps(impulse,_mm_set1_ps(ssx3_native_original_div_f32(maximum,speed)));
 _mm_storeu_ps(p->physics.board.impulse,impulse);
 float damping=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(
  ssx3_native_pc24_mul_pair_extended(dt,0.5f),1.0f));
 __m128 angular=_mm_mul_ps(_mm_loadu_ps(p->physics.board.angular_impulse),_mm_set1_ps(damping));
 _mm_storeu_ps(p->physics.board.angular_impulse,angular);
 float derivative[4];float *q=p->pose_override_transform+4;
 board_quaternion_derivative(derivative,q,p->physics.board.angular_impulse);
 __m128 delta=_mm_mul_ps(_mm_loadu_ps(derivative),_mm_set1_ps(dt));
 float lanes[4];_mm_storeu_ps(lanes,delta);
 for(unsigned i=0;i<4;i++)q[i]=ssx3_native_original_add_f32(lanes[i],q[i]);
 __m128 quat=_mm_loadu_ps(q),m=_mm_mul_ps(quat,quat);
 m=_mm_add_ps(m,_mm_shuffle_ps(m,m,0xb1));m=_mm_add_ps(m,_mm_shuffle_ps(m,m,0x4e));
 __m128 rsqrt=_mm_rsqrt_ps(m),ref=_mm_loadu_ps(w->normalization_refinement);
 ref=_mm_sub_ps(ref,_mm_mul_ps(_mm_mul_ps(m,rsqrt),rsqrt));
 ref=_mm_mul_ps(_mm_mul_ps(ref,rsqrt),_mm_loadu_ps(w->normalization_half));
 _mm_storeu_ps(q,_mm_mul_ps(ref,quat));
 return 0;
}

#include "frontend/scenes/mesh_scene.h"
#include "frontend/scenes/scene_lifetime.h"
/* 48B50's actual board-child bone and model scale are the inputs to the
 * existing 1F2980 collision-body operation. */
static int board_refresh_body(struct ssx3_player *p)
{
 if(!p||!p->scene_lifetime||!p->motion.board)return ENODATA;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 if(!scene||!scene->bone_transforms)return ENODATA;
 int32_t bone=p->load_prefix.binding.board_child;
 if(bone<0||(size_t)bone>=scene->pose_count)return ENODATA;
 return ssx3_player_collision_setup_board(&p->motion,scene->bone_transforms[bone],scene->scale[0]);
}

#include "physics/world/world_owner.h"
#include "physics/world/world_query.h"
#include "physics/world/world_contact.h"
#include "physics/ground/ground_contact.h"
#include "grid/objects/object.h"
#include "grid/actors/actor_binding.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/game_random.h"
#include <string.h>
static __m128 board_sum4(__m128 v)
{v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));return _mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));}
/* 1F2A70 updates the actual board body's root, then its spheres, reloading
 * the incoming displacement at every iteration. */
static void board_displace_body(struct ssx3_player_collision_body *b,const float delta[4])
{
 _mm_storeu_ps(b->root.center,_mm_add_ps(_mm_loadu_ps(b->root.center),_mm_loadu_ps(delta)));
 for(int32_t i=0;i<b->count;i++)
  _mm_storeu_ps(b->parts[i].center,_mm_add_ps(_mm_loadu_ps(b->parts[i].center),_mm_loadu_ps(delta)));
}
static int board_apply_actor(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_world_contact *hit,const float velocity[4],float factor)
{
 if(!hit->object||!hit->object->actor)return 0;
 if(!s->module||!s->module->process)return ENODATA;
 int32_t frequency;int e=ssx3_native_game_process_frequency(s->module->process,&frequency);if(e)return e;
 float f=ssx3_native_original_mul_f32(ssx3_native_original_i32_f32(frequency),factor);
 float force[4];_mm_storeu_ps(force,_mm_mul_ps(_mm_loadu_ps(velocity),_mm_set1_ps(f)));
 struct ssx3_player_ground_contact c={.object=hit->object,.material_part=hit->part,.segment=hit->triangle};
 memcpy(c.point,hit->point,16);memcpy(c.normal,hit->normal,16);
 memcpy(c.auxiliary0,hit->auxiliary0,16);memcpy(c.auxiliary1,hit->auxiliary1,16);
 struct ssx3_player_step_time time;e=ssx3_player_step_time_read(s,&time);if(e)return e;
 return ssx3_grid_actor_contact_time(hit->object->actor,&c,force,SSX3_GRID_CONTACT_IMPULSE,&time);
}
/* 49260: override Board collision, evaluated before the 4A540 branch.
 * Both snapshot vectors are the real query bounds and share the cells that
 * 48610 first initialized to the Player's position. */
int ssx3_player_board_override_collision(struct ssx3_player *p,
 const struct ssx3_player_reset_services *s)
{
 if(!p||!s)return EINVAL;if(!p->pose_override)return 0;
 if(!s->world||!s->render_world||!s->module||!s->module->process)return ENODATA;
 int e=board_refresh_body(p);if(e)return e;
 struct ssx3_player_collision_body *body=p->motion.board;
 struct ssx3_scene_spatial_box bounds;e=ssx3_player_collision_bounds(body,&bounds);if(e)return e;
 memcpy(p->physics.board.previous_position,bounds.minimum,16);
 memcpy(p->physics.board.initial_position,bounds.maximum,16);
 struct ssx3_world_contact hit;int found=0;
 e=ssx3_player_world_overlap(s->world,body,s->module->process->player.impact_zero_direction,&hit,&found);if(e)return e;
 if(!found)return 0;
 enum ssx3_numeric_order depth_order=ssx3_native_original_compare_f32(hit.distance,0.0f);
 /* TEST AH,05 / JNP declines ordered LESS only; unordered continues. */
 if(depth_order==SSX3_NUM_LESS)return 0;
 __m128 normal=_mm_loadu_ps(hit.normal);
 __m128 displacement=_mm_mul_ps(_mm_mul_ps(normal,_mm_set1_ps(0x1.19999ap+0f)),_mm_set1_ps(hit.distance));
 float move[4];_mm_storeu_ps(move,displacement);
 _mm_storeu_ps(p->pose_override_transform,_mm_add_ps(_mm_loadu_ps(p->pose_override_transform),displacement));
 board_displace_body(body,move);
 _mm_storeu_ps(p->physics.board.previous_position,_mm_add_ps(_mm_loadu_ps(p->physics.board.previous_position),displacement));
 _mm_storeu_ps(p->physics.board.initial_position,_mm_add_ps(_mm_loadu_ps(p->physics.board.initial_position),displacement));
 __m128 impulse=_mm_loadu_ps(p->physics.board.impulse);
 __m128 reverse=_mm_sub_ps(_mm_loadu_ps(s->module->process->player.impact_zero_direction),normal);
 float incoming=_mm_cvtss_f32(board_sum4(_mm_mul_ps(reverse,impulse)));
 enum ssx3_numeric_order impact_order=ssx3_native_original_compare_f32(incoming,0x1.15c71cp+9f);
 enum ssx3_numeric_order slope_order=ssx3_native_original_compare_f32(hit.normal[2],0x1.99999ap-1f);
 if((impact_order==SSX3_NUM_LESS||impact_order==SSX3_NUM_UNORDERED)&&slope_order!=SSX3_NUM_LESS){
  e=board_apply_actor(p,s,&hit,p->physics.board.impulse,0x1.99999ap-5f);if(e)return e;
  memcpy(p->physics.board.impulse,s->render_world->zero_vector,16);
  memcpy(p->physics.board.angular_impulse,s->render_world->zero_vector,16);return 0;
 }
 float half=ssx3_native_original_mul_f32(incoming,0.5f);
 /* FCOM minimum,half / TEST 41 / JNE: unordered preserves half. */
 if(ssx3_native_original_compare_f32(0x1.bc71c8p+4f,half)==SSX3_NUM_GREATER)half=0x1.bc71c8p+4f;
 float scale=ssx3_native_original_add_f32(incoming,half);
 __m128 change=_mm_mul_ps(normal,_mm_set1_ps(scale));
 _mm_storeu_ps(p->physics.board.impulse,_mm_add_ps(impulse,change));
 float applied[4];_mm_storeu_ps(applied,change);
 e=board_apply_actor(p,s,&hit,applied,-0x1.99999ap-5f);if(e)return e;
 __m128 angular=_mm_mul_ps(_mm_loadu_ps(p->physics.board.angular_impulse),_mm_set1_ps(0x1.b33334p-1f));
 _mm_storeu_ps(p->physics.board.angular_impulse,angular);
 float magnitude=_mm_cvtss_f32(_mm_sqrt_ss(board_sum4(_mm_mul_ps(angular,angular))));
 if(ssx3_native_original_compare_f32(magnitude,0x1.921fb6p+3f)==SSX3_NUM_LESS){
  if(!s->renderer||!s->renderer->owner||s->renderer->owner->world!=s->render_world)return ENODATA;
  struct ssx3_game_random *random=&s->renderer->owner->world->random;
  float a=ssx3_native_pc24_store_extended(ssx3_game_random_range(random,-0x1.921fb6p+0f,0x1.921fb6p+0f));
  float b=ssx3_native_pc24_store_extended(ssx3_game_random_range(random,-0x1.921fb6p+1f,0x1.921fb6p+1f));
  float ca,sa,cb,sb;
  if(!ssx3_native_original_sincos_f32(a,&ca,&sa)||!ssx3_native_original_sincos_f32(b,&cb,&sb))return EDOM;
  float amount=ssx3_native_pc24_store_extended(ssx3_game_random_range(random,45.0f,180.0f));
  float vector[4]={ssx3_native_original_mul_f32(sb,ca),ssx3_native_original_mul_f32(cb,ca),sa,0.0f};
  float radians=ssx3_native_original_mul_f32(amount,0x1.1df46ap-6f);
  angular=_mm_add_ps(angular,_mm_mul_ps(_mm_loadu_ps(vector),_mm_set1_ps(radians)));
  _mm_storeu_ps(p->physics.board.angular_impulse,angular);
 }
 return 0;
}

#include "physics/contacts/nearby_impact.h"
#include "physics/triggers/placement_shape.h"
#include "rendering/renderer/grid_cache.h"
/* 490C0: sweep around the actual Player position along the selected sphere
 * contact normal, update the shared patch fields, then invoke actor +A4. */
static int board_sweep_contact(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const float normal[4],struct ssx3_world_contact *out,int *found)
{
 if(!p||!s||!s->world||!normal||!out||!found||!p->intersect_hints.line)return EINVAL;
 __m128 center=_mm_loadu_ps(p->motion.position),delta=_mm_mul_ps(_mm_loadu_ps(normal),_mm_set1_ps(200.0f));
 float start[4],end[4];_mm_storeu_ps(start,_mm_sub_ps(center,delta));_mm_storeu_ps(end,_mm_add_ps(center,delta));
 struct ssx3_player_placement_shape shape;
 int e=ssx3_player_placement_shape_init(&shape,start,end,0x1.266666p-1f,2);if(e)return e;
 e=ssx3_player_nearby_select_placement(&p->nearby,&shape,s->world,p->intersect_hints.line,out,found);if(e||!*found)return e;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(out->distance,0.0f);
 if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED){*found=0;return 0;}
 if(out->patch){
  p->surface_patch_key=(int32_t)out->patch->resource_key;
  memcpy(p->surface_patch_coordinates,out->coordinates,sizeof out->coordinates);
  p->surface_patch_flags=(uint16_t)(out->patch->spatial.kind>>16);
 }else p->surface_patch_key=-1;
 if(out->object&&out->object->actor){
  struct ssx3_player_ground_contact c={.object=out->object,.material_part=out->part,.segment=out->triangle};
  memcpy(c.point,out->point,16);memcpy(c.normal,out->normal,16);
  memcpy(c.auxiliary0,out->auxiliary0,16);memcpy(c.auxiliary1,out->auxiliary1,16);
  e=ssx3_grid_actor_surface_velocity(out->object->actor,&c);if(e)return e;
  memcpy(out->auxiliary0,c.auxiliary0,16);memcpy(out->auxiliary1,c.auxiliary1,16);
 }
 return 0;
}

#include "player/physics/bounds.h"
#include "physics/contacts/collision_response.h"
#include "physics/contacts/pair_response.h"
/* 496B0: second-phase airborne Board contact. The already-composed Rider
 * sphere and retained nearby list are borrowed for the whole operation. */
int ssx3_player_board_air_contact_frame(struct ssx3_player *p,
 const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->world||!s->render_world||!s->module||!s->module->process||
    !p->motion.rider||!p->contact_physics||!p->scene_lifetime)return EINVAL;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 if(!scene)return ENODATA;
 struct ssx3_world_contact sphere;int found=0;
 int e=ssx3_player_nearby_select_contact(&p->nearby,p->motion.rider,s->world,
  s->module->process->player.impact_zero_direction,(uint8_t)!ssx3_player_view_icon_class(p),
  NULL,p->intersect_hints.wall,&sphere,&found);if(e)return e;
 enum ssx3_numeric_order order=found?ssx3_native_original_compare_f32(sphere.distance,0.0f):SSX3_NUM_LESS;
 if(found&&order!=SSX3_NUM_LESS&&order!=SSX3_NUM_UNORDERED){
  struct ssx3_world_contact ground;int ground_found=0;
  e=board_sweep_contact(p,s,sphere.normal,&ground,&ground_found);if(e)return e;
  enum ssx3_numeric_order plane=ground_found?ssx3_native_original_compare_f32(ground.distance,0x1.99999ap-2f):SSX3_NUM_LESS;
  int transition=0;float velocity_dot=0.0f;
  if(ground_found&&plane!=SSX3_NUM_LESS&&plane!=SSX3_NUM_UNORDERED){
   __m128 n=_mm_loadu_ps(ground.normal);
   velocity_dot=_mm_cvtss_f32(board_sum4(_mm_mul_ps(_mm_loadu_ps(p->velocity),n)));
   float height=_mm_cvtss_f32(board_sum4(_mm_mul_ps(
    _mm_sub_ps(_mm_loadu_ps(p->motion.position),_mm_loadu_ps(ground.point)),n)));
   enum ssx3_numeric_order velocity_order=ssx3_native_original_compare_f32(velocity_dot,0.0f);
   enum ssx3_numeric_order height_order=ssx3_native_original_compare_f32(height,10.0f);
   transition=velocity_order!=SSX3_NUM_GREATER&&velocity_order!=SSX3_NUM_UNORDERED&&
              height_order!=SSX3_NUM_GREATER&&height_order!=SSX3_NUM_UNORDERED;
  }
  if(transition){
   /* 146E0 clears only ContactPhysics+98, before the real 300C0 effect. */
   p->contact_physics->depth=0.0f;
   int accepted;e=ssx3_player_spray_impact(&p->physics.effects.spray,p,ground.point,ground.normal,
    velocity_dot,ground.material,0,&accepted);if(e)return e;
   p->physics.bailout.flag_54=1;memcpy(p->physics.bailout.impact_velocity_60,p->velocity,16);
   memcpy(p->reset.vector_430,ground.auxiliary0,16);memcpy(p->surface_normal,ground.normal,16);
   p->surface_material_index=ground.material;memcpy(p->surface_contact_position,ground.point,16);
   __m128 n=_mm_loadu_ps(ground.normal);
   __m128 delta=_mm_sub_ps(_mm_loadu_ps(p->motion.position),_mm_loadu_ps(ground.point));
   p->surface_plane_offset_4b4=_mm_cvtss_f32(board_sum4(_mm_mul_ps(delta,n)));
   __m128 adjustment=_mm_mul_ps(n,_mm_set1_ps(ssx3_native_original_negate_f32(velocity_dot)));
   _mm_storeu_ps(p->velocity,_mm_add_ps(_mm_loadu_ps(p->velocity),adjustment));
   float reaction[4];_mm_storeu_ps(reaction,_mm_sub_ps(
    _mm_loadu_ps(s->module->process->player.impact_zero_direction),adjustment));
   e=board_apply_actor(p,s,&ground,reaction,1.0f);if(e)return e;
   delta=_mm_sub_ps(_mm_loadu_ps(p->motion.position),_mm_loadu_ps(ground.point));
   float depth=_mm_cvtss_f32(board_sum4(_mm_mul_ps(delta,n)));
   if(ssx3_native_original_compare_f32(depth,0.0f)==SSX3_NUM_LESS){
    float move[4];_mm_storeu_ps(move,_mm_mul_ps(n,_mm_set1_ps(ssx3_native_original_negate_f32(depth))));
    e=ssx3_player_motion_displace(&p->motion,move);if(e)return e;
   }
   p->physics.board.state=0;
  }else{
   __m128 n=_mm_loadu_ps(sphere.normal);
   __m128 move=_mm_mul_ps(_mm_mul_ps(n,_mm_set1_ps(0x1.19999ap+0f)),_mm_set1_ps(sphere.distance));
   float displacement[4];_mm_storeu_ps(displacement,move);
   e=ssx3_player_motion_displace(&p->motion,displacement);if(e)return e;
   int project=0;
   if(!ground_found||plane==SSX3_NUM_LESS)project=1;
   else{
    float alignment=_mm_cvtss_f32(board_sum4(_mm_mul_ps(_mm_loadu_ps(ground.normal),n)));
    if(ssx3_native_original_compare_f32(alignment,0x1.ccccccp-1f)==SSX3_NUM_LESS)project=1;
   }
   if(project){
    __m128 velocity=_mm_loadu_ps(p->velocity);
    float component=_mm_cvtss_f32(board_sum4(_mm_mul_ps(n,velocity)));
    if(ssx3_native_original_compare_f32(component,0.0f)==SSX3_NUM_LESS)
     _mm_storeu_ps(p->velocity,_mm_sub_ps(velocity,_mm_mul_ps(n,_mm_set1_ps(component))));
   }
   float extent=ssx3_native_original_mul_f32(s->module->process->player.board_contact_extent,0x1.bc71c8p+4f);
   const struct ssx3_render_world *w=s->render_world;
   ssx3_player_contact_physics_configure(p->contact_physics,p->motion.position,p->velocity,extent,
    w->zero_vector,w->unit_axes[2],w->contact_coordinates_default);
  }
 }
 ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 e=ssx3_player_collision_frame(p,scene,s,NULL);if(e)return e;
 return ssx3_player_pair_frame(p,s);
}

static int board_contact_surface_velocity(struct ssx3_world_contact *hit)
{
 if(!hit->object||!hit->object->actor)return 0;
 struct ssx3_player_ground_contact c={.object=hit->object,.material_part=hit->part,.segment=hit->triangle};
 memcpy(c.point,hit->point,16);memcpy(c.normal,hit->normal,16);
 memcpy(c.auxiliary0,hit->auxiliary0,16);memcpy(c.auxiliary1,hit->auxiliary1,16);
 int e=ssx3_grid_actor_surface_velocity(hit->object->actor,&c);if(e)return e;
 memcpy(hit->auxiliary0,c.auxiliary0,16);memcpy(hit->auxiliary1,c.auxiliary1,16);return 0;
}
/* 48D90: Board state 0, second phase. Source uses the enabled directional
 * plane gate and the retained Player+838 hint on its coarse sphere query. */
int ssx3_player_board_ground_contact_frame(struct ssx3_player *p,
 const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->world||!s->render_world||!s->module||!s->module->process||
    !p->motion.rider||!p->scene_lifetime)return EINVAL;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 if(!scene)return ENODATA;
 const struct ssx3_render_world *w=s->render_world;
 struct ssx3_world_contact hit;int found=0;
 int e=ssx3_player_nearby_select_contact(&p->nearby,p->motion.rider,s->world,
  s->module->process->player.impact_zero_direction,1,p->surface_normal,
  p->intersect_hints.wall,&hit,&found);if(e)return e;
 enum ssx3_numeric_order distance=found?ssx3_native_original_compare_f32(hit.distance,0.0f):SSX3_NUM_LESS;
 if(found&&distance!=SSX3_NUM_LESS&&distance!=SSX3_NUM_UNORDERED){
  __m128 normal=_mm_loadu_ps(hit.normal),surface=_mm_loadu_ps(p->surface_normal);
  float dot=_mm_cvtss_f32(board_sum4(_mm_mul_ps(surface,normal)));
  if(ssx3_native_original_compare_f32(dot,-0x1.fff2e4p-1f)==SSX3_NUM_GREATER){
   if(ssx3_native_original_compare_f32(dot,0.0f)==SSX3_NUM_LESS){
    normal=_mm_sub_ps(normal,_mm_mul_ps(surface,_mm_set1_ps(dot)));
    __m128 squared=board_sum4(_mm_mul_ps(normal,normal)),inv=_mm_rsqrt_ps(squared);
    __m128 factor=_mm_sub_ps(_mm_loadu_ps(w->normalization_refinement),_mm_mul_ps(_mm_mul_ps(squared,inv),inv));
    normal=_mm_mul_ps(_mm_mul_ps(_mm_mul_ps(factor,inv),_mm_loadu_ps(w->normalization_half)),normal);
    _mm_storeu_ps(hit.normal,normal);
   }
   e=board_contact_surface_velocity(&hit);if(e)return e;
   normal=_mm_loadu_ps(hit.normal);
   __m128 displacement=_mm_mul_ps(_mm_mul_ps(normal,_mm_set1_ps(0x1.19999ap+0f)),_mm_set1_ps(hit.distance));
   float move[4];_mm_storeu_ps(move,displacement);
   e=ssx3_player_motion_displace(&p->motion,move);if(e)return e;
   __m128 relative=_mm_sub_ps(_mm_loadu_ps(p->velocity),_mm_loadu_ps(hit.auxiliary0));
   __m128 inverse=_mm_sub_ps(_mm_loadu_ps(s->module->process->player.impact_zero_direction),normal);
   float incoming=_mm_cvtss_f32(board_sum4(_mm_mul_ps(inverse,relative)));
   enum ssx3_numeric_order nonnegative=ssx3_native_original_compare_f32(incoming,0.0f);
   if(nonnegative!=SSX3_NUM_LESS&&nonnegative!=SSX3_NUM_UNORDERED){
    float half=ssx3_native_original_mul_f32(incoming,0.5f);
    if(ssx3_native_original_compare_f32(half,0x1.bc71c8p+4f)==SSX3_NUM_LESS)half=0x1.bc71c8p+4f;
    else if(ssx3_native_original_compare_f32(half,0x1.15c71cp+9f)==SSX3_NUM_GREATER)half=0x1.15c71cp+9f;
    float amount=ssx3_native_original_add_f32(incoming,half);
    _mm_storeu_ps(p->velocity,_mm_add_ps(_mm_loadu_ps(p->velocity),_mm_mul_ps(normal,_mm_set1_ps(amount))));
   }
  }
 }
 ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 e=ssx3_player_collision_frame(p,scene,s,NULL);if(e)return e;
 e=ssx3_player_pair_frame(p,s);if(e)return e;
 if(p->physics.board.flag){p->physics.board.state=1;p->physics.board.flag=0;}
 __m128 velocity=_mm_loadu_ps(p->velocity);
 float magnitude=_mm_cvtss_f32(_mm_sqrt_ss(board_sum4(_mm_mul_ps(velocity,velocity))));
 if(ssx3_native_original_compare_f32(magnitude,50.0f)==SSX3_NUM_LESS)
  memcpy(p->velocity,w->zero_vector,16);
 return 0;
}

#include "physics/world/surface_properties.h"
#include "player/state/transition.h"
#include "physics/air/recovery.h"
#include "player/animation/process.h"
#include "frontend/animation/owner.h"
static float board_length(__m128 v)
{return _mm_cvtss_f32(_mm_sqrt_ss(board_sum4(_mm_mul_ps(v,v))));}
static int board_configure_flight(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p->contact_physics||!s->module||!s->module->process||!s->render_world)return ENODATA;
 const struct ssx3_render_world *w=s->render_world;
 float extent=ssx3_native_original_mul_f32(s->module->process->player.board_contact_extent,0x1.bc71c8p+4f);
 ssx3_player_contact_physics_configure(p->contact_physics,p->motion.position,p->velocity,extent,
  w->zero_vector,w->unit_axes[2],w->contact_coordinates_default);
 p->physics.board.flag=1;return 0;
}
/* 49BC0: Board state 0, first Physics phase. It borrows the live material,
 * Rider selection, selected model and retained nearby contacts. */
int ssx3_player_board_ground_motion(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->render_world||!s->module||!s->module->process||!s->world||!p->scene_lifetime)return EINVAL;
 const struct ssx3_render_world *w=s->render_world;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);if(!scene)return ENODATA;
 float dt;int e=ssx3_player_step_elapsed(s,p->reset.value_36c,&dt);if(e)return e;
 struct ssx3_player_step_time time;e=ssx3_player_step_time_read(s,&time);if(e)return e;
 __m128 velocity=_mm_loadu_ps(p->velocity),angular=_mm_loadu_ps(p->physics.board.release_angular_velocity);
 float speed=board_length(velocity),angular_speed=board_length(angular);
 float target=ssx3_native_original_div_f32(speed,80.0f);
 double difference=ssx3_native_pc24_sub_extended(target,angular_speed);
 double step=ssx3_native_pc24_mul_pair_extended(dt,5.0f);
 float next_angular=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
  ssx3_native_pc24_mul_registers(step,difference),angular_speed));
 if(ssx3_native_original_compare_f32(angular_speed,0x1.0624dep-10f)==SSX3_NUM_GREATER){
  angular=_mm_mul_ps(angular,_mm_set1_ps(ssx3_native_original_div_f32(next_angular,angular_speed)));
  _mm_storeu_ps(p->physics.board.release_angular_velocity,angular);
 }
 if(!s->surfaces||!s->surfaces->rows||p->surface_material_index<0||
    p->surface_material_index>=SSX3_SURFACE_PROPERTY_COUNT)return ENODATA;
 const struct ssx3_surface_properties *material=&s->surfaces->rows[p->surface_material_index];
 __m128 surface=_mm_loadu_ps(p->surface_normal),relative=_mm_sub_ps(velocity,_mm_loadu_ps(p->reset.vector_430));
 float projection=_mm_cvtss_f32(board_sum4(_mm_mul_ps(relative,surface)));
 __m128 tangent=_mm_sub_ps(relative,_mm_mul_ps(surface,_mm_set1_ps(projection)));
 float tangential_speed=board_length(tangent);
 float curve_input=ssx3_native_original_mul_f32(tangential_speed,0x1.26e978p-5f); /* 27D02C = .036 */
 double curve=ssx3_player_curve4_evaluate(material->curve,curve_input);
 float friction=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
  ssx3_native_pc24_mul_extended(curve,3.0f),1.5f));
 if(ssx3_native_original_compare_f32(tangential_speed,0x1.15c71cp+10f)==SSX3_NUM_LESS){
  int use=p->pose_override!=0;
  if(!use){
   if(!s->animations||!p->load_prefix.animation.animation)return ENODATA;
   uint32_t category;if(!ssx3_animation_process_category(s->animations,p->load_prefix.animation.animation,2,&category))return ENODATA;
   use=category==0x1du||category==0x19u;
  }
  if(use){
   float blend=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(
    ssx3_native_pc24_mul_pair_extended(tangential_speed,0x1.d7dbf6p-11f),1.0f));
   blend=ssx3_native_original_mul_f32(blend,blend);blend=ssx3_native_original_mul_f32(blend,blend);
   double a=ssx3_native_pc24_mul_extended(
    ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_load_extended(blend),1.0f),friction);
   double b=ssx3_native_pc24_mul_pair_extended(blend,40.0f);
   friction=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(a,b));
  }
 }
 float slope=ssx3_native_original_add_f32(p->surface_normal[2],0x1.333334p-2f);
 enum ssx3_numeric_order slope_order=ssx3_native_original_compare_f32(slope,0.0f);
 if(slope_order==SSX3_NUM_LESS)slope=0.0f;
 else if(ssx3_native_original_compare_f32(slope,1.0f)==SSX3_NUM_GREATER)slope=1.0f;
 friction=ssx3_native_original_mul_f32(slope,friction);
 float reciprocal_dt=ssx3_native_original_div_f32(1.0f,dt);
 if(ssx3_native_original_compare_f32(friction,reciprocal_dt)==SSX3_NUM_GREATER)friction=reciprocal_dt;
 __m128 acceleration=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(w->unit_axes[2]),_mm_set1_ps(-1800.0f)),
  _mm_mul_ps(tangent,_mm_set1_ps(ssx3_native_original_negate_f32(friction))));
 _mm_storeu_ps(p->motion.position,_mm_add_ps(_mm_loadu_ps(p->motion.position),_mm_mul_ps(velocity,_mm_set1_ps(dt))));
 velocity=_mm_add_ps(velocity,_mm_mul_ps(acceleration,_mm_set1_ps(dt)));
 float limit=ssx3_native_original_mul_f32(s->module->process->player.board_contact_extent,0x1.bc71c8p+4f);
 speed=board_length(velocity);
 if(ssx3_native_original_compare_f32(speed,limit)==SSX3_NUM_GREATER)
  velocity=_mm_mul_ps(velocity,_mm_set1_ps(ssx3_native_original_div_f32(limit,speed)));
 _mm_storeu_ps(p->velocity,velocity);
 __m128 forward=_mm_add_ps(_mm_loadu_ps(p->transform+4),_mm_mul_ps(velocity,_mm_set1_ps(0x1.d7dbf6p-9f)));
 __m128 square=board_sum4(_mm_mul_ps(forward,forward)),inv=_mm_rsqrt_ps(square);
 __m128 norm=_mm_sub_ps(_mm_loadu_ps(w->normalization_refinement),_mm_mul_ps(_mm_mul_ps(square,inv),inv));
 float direction[4];_mm_storeu_ps(direction,_mm_mul_ps(_mm_mul_ps(_mm_mul_ps(norm,inv),_mm_loadu_ps(w->normalization_half)),forward));
 float align_rate=ssx3_native_original_add_f32(p->reset.value_36c,p->reset.value_36c);
 float align_limit=ssx3_native_original_mul_f32(p->reset.value_36c,0x1.a876cep+2f);
 e=ssx3_player_wall_align_timed(p,w,p->surface_normal,direction,align_rate,align_limit,time.seconds);if(e)return e;
 struct ssx3_world_contact hit;int found=0;e=board_sweep_contact(p,s,p->surface_normal,&hit,&found);if(e)return e;
 if(!found){e=board_configure_flight(p,s);if(e)return e;return ssx3_player_update_transform(p,w->normalization_refinement,w->normalization_half);}
 memcpy(p->reset.vector_430,hit.auxiliary0,16);memcpy(p->surface_normal,hit.normal,16);
 p->surface_material_index=hit.material;memcpy(p->surface_contact_position,hit.point,16);
 __m128 n=_mm_loadu_ps(hit.normal),delta=_mm_sub_ps(_mm_loadu_ps(p->motion.position),_mm_loadu_ps(hit.point));
 float height=_mm_cvtss_f32(board_sum4(_mm_mul_ps(delta,n)));p->surface_plane_offset_4b4=height;
 float thickness=ssx3_native_original_mul_f32(scene->scale[0],material->parameter18);
 enum ssx3_numeric_order outside=ssx3_native_original_compare_f32(ssx3_native_original_negate_f32(thickness),height);
 int spray=0;float spray_strength=0.0f;
 if(outside==SSX3_NUM_GREATER){
  float normal_speed=_mm_cvtss_f32(board_sum4(_mm_mul_ps(_mm_loadu_ps(p->velocity),n)));
  spray_strength=board_length(_mm_loadu_ps(hit.auxiliary0));
  if(ssx3_native_original_compare_f32(normal_speed,0.0f)==SSX3_NUM_LESS)
   _mm_storeu_ps(p->velocity,_mm_sub_ps(_mm_loadu_ps(p->velocity),_mm_mul_ps(n,_mm_set1_ps(normal_speed))));
  float correction=ssx3_native_original_add_f32(height,thickness);
  _mm_storeu_ps(p->motion.position,_mm_sub_ps(_mm_loadu_ps(p->motion.position),_mm_mul_ps(n,_mm_set1_ps(correction))));
  spray=1;
 }else if(ssx3_native_original_compare_f32(height,0.0f)==SSX3_NUM_LESS){
  spray_strength=board_length(_mm_loadu_ps(p->velocity));
  float spring=ssx3_native_original_mul_div_f32(height,-2700.0f,thickness);
  float normal_speed=_mm_cvtss_f32(board_sum4(_mm_mul_ps(_mm_loadu_ps(p->velocity),n)));
  float impulse=ssx3_native_original_mul_f32(ssx3_native_original_sub_f32(spring,normal_speed),dt);
  _mm_storeu_ps(p->velocity,_mm_add_ps(_mm_loadu_ps(p->velocity),_mm_mul_ps(n,_mm_set1_ps(impulse))));
  spray=1;
 }else if(ssx3_native_original_compare_f32(height,10.0f)==SSX3_NUM_GREATER){
  float normal_speed=_mm_cvtss_f32(board_sum4(_mm_mul_ps(_mm_loadu_ps(p->velocity),n)));
  if(ssx3_native_original_compare_f32(normal_speed,0.0f)==SSX3_NUM_LESS)
   _mm_storeu_ps(p->velocity,_mm_sub_ps(_mm_loadu_ps(p->velocity),_mm_mul_ps(n,_mm_set1_ps(normal_speed))));
  e=board_configure_flight(p,s);if(e)return e;
 }
 if(spray){int accepted;e=ssx3_player_spray_impact(&p->physics.effects.spray,p,hit.point,hit.normal,
  spray_strength,hit.material,0,&accepted);if(e)return e;}
 if(hit.object&&hit.object->actor){
  __m128 force=_mm_add_ps(_mm_sub_ps(relative,_mm_loadu_ps(p->velocity)),_mm_loadu_ps(p->reset.vector_430));
  struct ssx3_player_step_time time;e=ssx3_player_step_time_read(s,&time);if(e)return e;
  float reference_dt=time.rate==60?dt:ssx3_native_original_mul_f32(p->reset.value_36c,0x1.111112p-6f);
  __m128 t=_mm_set1_ps(reference_dt),r=_mm_rcp_ps(t);r=_mm_sub_ps(_mm_add_ps(r,r),_mm_mul_ps(_mm_mul_ps(t,r),r));
  float force_vector[4];_mm_storeu_ps(force_vector,_mm_mul_ps(force,r));
  struct ssx3_player_ground_contact c={.object=hit.object,.material_part=hit.part,.segment=hit.triangle};
  memcpy(c.point,hit.point,16);memcpy(c.normal,hit.normal,16);
  memcpy(c.auxiliary0,hit.auxiliary0,16);memcpy(c.auxiliary1,hit.auxiliary1,16);
  e=ssx3_grid_actor_contact_time(hit.object->actor,&c,force_vector,SSX3_GRID_CONTACT_IMPULSE,&time);if(e)return e;
 }
 if(hit.material<0||hit.material>=SSX3_SURFACE_PROPERTY_COUNT)return ENODATA;
 if(s->surfaces->rows[hit.material].flag44||(hit.patch&&(hit.patch->spatial.kind&UINT32_C(0x00020000)))){
  int taken;e=ssx3_player_recovery_handoff(p,s,0,1,&taken);if(e)return e;
 }
 return ssx3_player_update_transform(p,w->normalization_refinement,w->normalization_half);
}

/* The actual 2FE50 / 2FEC0 mode-2 targets. Whole-Player scheduling and
 * Replay admission are separate owners. */
int ssx3_player_board_first_phase(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!p->physics.constructed||p->physics.mode!=2||p->load_state!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 int e=ssx3_player_board_override_frame(p,s);if(!e)
  e=p->physics.board.state?ssx3_player_board_flight_frame(p,s):ssx3_player_board_ground_motion(p,s);
 if(e)p->physics.input_failure=e;return e;
}
int ssx3_player_board_second_phase(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!p->physics.constructed||p->physics.mode!=2||p->load_state!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 int e=ssx3_player_board_override_collision(p,s);if(!e)
  e=p->physics.board.state?ssx3_player_board_air_contact_frame(p,s):ssx3_player_board_ground_contact_frame(p,s);
 if(e)p->physics.input_failure=e;return e;
}
