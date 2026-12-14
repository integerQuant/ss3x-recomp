#include "physics/air/air_physics.h"
#include "player/state/owner.h"
#include "player/state/reset.h"
#include "physics/contacts/contact_physics.h"
#include "physics/contacts/wall_contact.h"
#include "physics/world/surface_properties.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "player/effects/effect_process.h"
#include "player/physics/step_time.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <xmmintrin.h>
static float air_physics_dot(__m128 a,__m128 b)
{__m128 v=_mm_mul_ps(a,b);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));return _mm_cvtss_f32(_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e)));}
static float air_physics_absolute(float x)
{uint32_t bits;memcpy(&bits,&x,4);bits&=0x7fffffffu;memcpy(&x,&bits,4);return x;}
/* 1F990: live kind-12 scene settings feed the process-owned 640-lane
 * sine table, and the retained concrete Player class owns virtual +0C. */
int ssx3_player_environment_impulse(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p->view_icon_class)return 0;
 if(!s->module||!s->module->process||!s->module->effect_settings)return ENODATA;
 struct ssx3_player_effect_process *effects=s->module->effect_settings;
 if(!effects->constructed||p->selection_index<0||p->selection_index>=8)return ENODATA;
 struct ssx3_player_effect_setting *setting=effects->records[p->selection_index].settings[8];
 if(!setting||setting->kind!=12||!setting->world)return ENODATA;
 float magnitude=ssx3_native_original_mul_f32(setting->current[4],0x1.bc71c8p+4f);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(magnitude,0x1.5b38e4p+10f);
 if(order==SSX3_NUM_GREATER)magnitude=0x1.5b38e4p+10f;
 else {
  order=ssx3_native_original_compare_f32(magnitude,0x1.15c71cp+8f);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED)return 0;
 }
 double angle=ssx3_native_pc24_mul_pair_extended(setting->current[3],0x1.1df46ap+2f);
 angle=ssx3_native_pc24_divide_memory(angle,0x1.921fb6p+1f);
 uint32_t index=ssx3_native_pc24_integer_low_word(angle)&511u;
 const float *table=s->module->process->player.sine_table;
 __m128 direction=_mm_set_ps(0.0f,0.0f,table[index],table[index+128u]);
 float projected=air_physics_dot(_mm_loadu_ps(p->velocity),direction);
 float remaining=ssx3_native_original_sub_f32(magnitude,projected);
 if(ssx3_native_original_compare_f32(remaining,0.0f)!=SSX3_NUM_GREATER)return 0;
 struct ssx3_player_step_time time;int e=ssx3_player_step_time_read(s,&time);if(e)return e;
 float gain=time.rate==60?0x1.eb852p-7f:ssx3_native_original_mul_f32(0x1.eb852p-7f,time.legacy_frames);
 __m128 impulse=_mm_mul_ps(_mm_mul_ps(direction,_mm_set1_ps(remaining)),_mm_set1_ps(gain));
 float lanes[4];_mm_storeu_ps(lanes,impulse);
 if(!p->player_class||!p->player_class->apply_impulse)return ENOTSUP;
 return p->player_class->apply_impulse(p,s,lanes);
}
/* 41590: actual 1F990 setting impulse and ContactPhysics sample. */
int ssx3_player_air_physics_first(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->world||!s->render_world||!p->contact_physics)return EINVAL;
 float elapsed;int e=ssx3_player_step_elapsed(s,p->reset.value_36c,&elapsed);if(e)return e;
 struct ssx3_player_step_time time;e=ssx3_player_step_time_read(s,&time);if(e)return e;
 e=ssx3_player_environment_impulse(p,s);if(e)return e;
 const struct ssx3_render_world *w=s->render_world;
 struct ssx3_player_contact_physics *contact=p->contact_physics;
 e=ssx3_player_contact_physics_sample(contact,s->world,w,time.rate,elapsed,p->motion.position,p->velocity);if(e)return e;
 memcpy(p->surface_normal,p->board_transform+8,16);
 memcpy(p->reset.vector_430,w->zero_vector,16);
 if(contact->state==1||contact->state==3){
  int32_t surface=contact->surface_kind;
  if(!s->surfaces||!s->surfaces->rows||surface<0||surface>=SSX3_SURFACE_PROPERTY_COUNT)return ENODATA;
  uint16_t detail=(uint16_t)contact->surface_detail;
  if(surface!=0x12&&!s->surfaces->rows[surface].flag44&&detail!=UINT16_MAX&&(detail&8u)){
   float depth=ssx3_native_original_sub_f32(contact->depth,contact->depth_reference);
   if(ssx3_native_original_sub_compare(contact->depth,contact->depth_reference,0x1.111112p-6f)==SSX3_NUM_LESS)
    depth=0x1.111112p-6f;
   float rate=ssx3_native_original_div_f32(p->reset.value_36c,depth);
   float limit=ssx3_native_original_mul_f32(p->reset.value_36c,0x1.657184p+0f);
   const float *direction=w->zero_vector;float adjusted[4];
   if(!(p->physics.submode==5&&ssx3_native_original_compare_f32(
       air_physics_absolute(p->physics.rotation_pose.angle_offset[0]),0x1.657184p-4f)==SSX3_NUM_GREATER)){
    if(ssx3_native_original_compare_f32(contact->axis[2],0x1.333334p-2f)==SSX3_NUM_LESS||p->physics.contact_mode_from_five){
     __m128 v=_mm_loadu_ps(contact->origin);
     if(ssx3_native_original_compare_f32(air_physics_dot(v,_mm_loadu_ps(p->transform+4)),0.0f)==SSX3_NUM_LESS)
      v=_mm_mul_ps(v,_mm_set1_ps(-1.0f));
     _mm_storeu_ps(adjusted,v);direction=adjusted;
    }
   }
   e=ssx3_player_wall_align_timed(p,w,contact->axis,direction,rate,limit,time.seconds);if(e)return e;
  }
 }
 return ssx3_player_update_transform(p,w->normalization_refinement,w->normalization_half);
}

#include "frontend/scenes/mesh_scene.h"
#include "frontend/scenes/scene_lifetime.h"
#include "physics/contacts/nearby_impact.h"
#include "physics/triggers/placement_shape.h"
#include "physics/world/world_contact.h"
#include "grid/objects/object.h"
#include "grid/actors/actor_binding.h"
#include "physics/ground/ground_contact.h"
/* 41850: the actual board-root ±200 sweep on Player's existing line hint.
 * A successful actor A4 mutates the returned contact before the caller reads
 * its retained result; no secondary contact owner is introduced. */
static int air_physics_sweep(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 struct ssx3_world_contact *out,int *found)
{
 if(!p||!s||!s->world||!out||!found||!p->scene_lifetime||!p->intersect_hints.line)return EINVAL;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 if(!scene||!scene->bone_transforms)return ENODATA;
 int32_t root=p->load_prefix.binding.board_root;
 if(root<0||(size_t)root>=scene->pose_count)return ENODATA;
 __m128 center=_mm_loadu_ps(scene->bone_transforms[root]);
 __m128 delta=_mm_mul_ps(_mm_loadu_ps(p->board_transform+8),_mm_set1_ps(200.0f));
 float start[4],end[4];_mm_storeu_ps(start,_mm_sub_ps(center,delta));_mm_storeu_ps(end,_mm_add_ps(center,delta));
 struct ssx3_player_placement_shape shape;
 int e=ssx3_player_placement_shape_init(&shape,start,end,0x1.266666p-1f,2);if(e)return e;
 e=ssx3_player_nearby_select_placement(&p->nearby,&shape,s->world,p->intersect_hints.line,out,found);
 if(e||!*found)return e;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(out->distance,0.0f);
 if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED){*found=0;return 0;}
 if(out->object&&out->object->actor){
  struct ssx3_player_ground_contact c={.object=out->object,.material_part=out->part,.segment=out->triangle};
  memcpy(c.point,out->point,16);memcpy(c.normal,out->normal,16);
  memcpy(c.auxiliary0,out->auxiliary0,16);memcpy(c.auxiliary1,out->auxiliary1,16);
  e=ssx3_grid_actor_surface_velocity(out->object->actor,&c);if(e)return e;
  memcpy(out->auxiliary0,c.auxiliary0,16);memcpy(out->auxiliary1,c.auxiliary1,16);
 }
 return 0;
}

#include "frontend/animation/owner.h"
#include "player/animation/process.h"
#include "player/state/service_scale.h"
#include "services/numeric/game_random.h"
struct air_landing_contact {struct ssx3_world_contact hit;float incoming,speed;};
/* 4227F..42675: choose the real landing or bailout branch from the
 * current Rider events and the live Player frame.  A zero selection means
 * the ordinary landing branch; no event or animation state is supplied. */
static int air_physics_landing_choice(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct air_landing_contact *local,uint32_t *selection)
{
 if(!p||!s||!local||!selection||!s->animations||!s->module||!s->module->process)return EINVAL;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 uint32_t category;if(!a||!ssx3_animation_process_category(s->animations,a,2,&category))return ENODATA;
 *selection=0;
 struct ssx3_menu_animation_node *node=a->lists[2].head;
 if(category==0x14u||category==0x15u){
  if(!node)return ENODATA;
  unsigned event=category==0x14u?2u:3u;
  if(!(node->event_active&(1u<<event)))*selection=0x169u;
  return 0;
 }
 int forced=0;
 if(category==0x13u||category==0x12u){
  if(!node)return ENODATA;
  forced=!(node->event_active&4u)&&(category==0x13u||(node->event_active&1u));
 }
 __m128 normal=_mm_loadu_ps(p->surface_normal);
 float z=air_physics_dot(_mm_loadu_ps(p->transform+8),normal);
 if(forced||ssx3_native_original_compare_f32(z,0.0f)==SSX3_NUM_LESS){
  float x=air_physics_dot(_mm_loadu_ps(p->transform),normal);
  float y=air_physics_dot(_mm_loadu_ps(p->transform+4),normal);
  float ax=air_physics_absolute(x),ay=air_physics_absolute(y),az=air_physics_absolute(z);
  if(ssx3_native_original_compare_f32(ay,ax)==SSX3_NUM_GREATER&&ssx3_native_original_compare_f32(ay,az)==SSX3_NUM_GREATER)
   *selection=ssx3_native_original_compare_f32(y,0.0f)==SSX3_NUM_LESS?0x162u:0x163u;
  else if(ssx3_native_original_compare_f32(az,ax)==SSX3_NUM_GREATER&&ssx3_native_original_compare_f32(az,ay)==SSX3_NUM_GREATER){
   if(ssx3_native_original_compare_f32(z,0.0f)==SSX3_NUM_LESS)*selection=0x15eu;
   else {
    if(!s->random)return ENODATA;
    __m128 v=_mm_loadu_ps(p->velocity),square=_mm_mul_ps(v,v);
    square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
    square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
    float speed=_mm_cvtss_f32(_mm_sqrt_ss(square));
    uint32_t mask=ssx3_native_original_compare_f32(speed,0x1.15c71cp+11f)==SSX3_NUM_GREATER?3u:1u;
    uint32_t choice=ssx3_game_random_next(s->random)&mask;
    *selection=choice==0?0x160u:choice==1?0x161u:0x15fu;
   }
  }else *selection=ssx3_native_original_compare_f32(x,0.0f)==SSX3_NUM_LESS?0x165u:0x164u;
  return 0;
 }
 if(p->animation_state_398)return 0;
 if(!s->characters||!s->service_data||p->selection_index<0)return ENODATA;
 double ratio;int e=ssx3_player_service_mode4(s->characters,s->service_data,(unsigned)p->selection_index,p->speed_stat_override_adc,&ratio);
 if(e)return e;
 const struct ssx3_player_process *t=&s->module->process->player;
 double coefficient=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(t->air_landing_stat_scale),1.0f);
 coefficient=ssx3_native_pc24_mul_registers(coefficient,ratio);
 coefficient=ssx3_native_pc24_add_memory_extended(coefficient,1.0f);
 float limit=ssx3_native_original_mul_f32(ssx3_native_pc24_store_extended(coefficient),t->air_landing_alignment);
 float alignment=air_physics_dot(_mm_loadu_ps(p->transform+8),_mm_loadu_ps(p->surface_tangent));
 if(ssx3_native_original_compare_f32(alignment,limit)==SSX3_NUM_GREATER)*selection=0x15cu;
 else if(ssx3_native_original_compare_f32(ssx3_native_original_negate_f32(limit),alignment)==SSX3_NUM_GREATER)*selection=0x15du;
 return 0;
}

#include "player/animation/initial_animation.h"
/* 41940/419B0 share the live Rider selection owner and the two distinct
 * mutable threshold words. The compared PC24 products are not F32-stored. */
static int air_physics_landing_animation(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 float strength,int alternate)
{
 if(!p||!s||!s->module||!s->module->process||!s->render_world||!s->animations||!s->catalog||!s->random)return EINVAL;
 const struct ssx3_player_process *process=&s->module->process->player;
 double threshold=ssx3_native_pc24_mul_pair_extended(process->air_landing_thresholds[0],-0x1.bc71c8p+4f);
 int hard=ssx3_native_pc24_compare_registers(threshold,ssx3_native_pc24_load_extended(strength))==SSX3_NUM_GREATER;
 uint32_t selection;
 if(hard)selection=alternate?0x3fu:0x41u;
 else if(!alternate)selection=0x40u;
 else if(ssx3_native_original_compare_f32(p->rotation_348,-0x1.921fb6p+1f)==SSX3_NUM_LESS)selection=0x42u;
 else if(ssx3_native_original_compare_f32(p->rotation_348,0x1.921fb6p+1f)==SSX3_NUM_GREATER)selection=0x43u;
 else {
  threshold=ssx3_native_pc24_mul_pair_extended(process->air_landing_thresholds[1],-0x1.bc71c8p+4f);
  selection=ssx3_native_pc24_compare_registers(threshold,ssx3_native_pc24_load_extended(strength))==SSX3_NUM_GREATER?0x3eu:0x3du;
 }
 int e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,
  p->load_prefix.character_mask,selection,s->render_world->identity_transform);if(e)return e;
 if(hard)p->rotation_348=0.0f;
 return 0;
}

#include "physics/contacts/impact.h"
static __m128 air_physics_normalize(__m128 value,const struct ssx3_render_world *w)
{
 __m128 square=_mm_mul_ps(value,value);square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
 __m128 reciprocal=_mm_rsqrt_ps(square);
 __m128 factor=_mm_sub_ps(_mm_loadu_ps(w->normalization_refinement),_mm_mul_ps(_mm_mul_ps(square,reciprocal),reciprocal));
 return _mm_mul_ps(_mm_mul_ps(_mm_mul_ps(factor,reciprocal),_mm_loadu_ps(w->normalization_half)),value);
}
/* 41A90: source's gated Rider-body collision and conditional impact. The
 * output normal is published only after 29EF0 has actually succeeded. */
static int air_physics_collision(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 float output_normal[4],int *handled)
{
 if(!p||!s||!handled||!output_normal||!s->module||!s->module->process||!s->world||!s->render_world||!p->motion.rider)return EINVAL;
 *handled=0;if(p->physics.submode==9)return 0;
 const float *zero=s->module->process->player.impact_zero_direction;
 struct ssx3_world_contact hit;int found=0;
 int e=ssx3_player_nearby_select_contact(&p->nearby,p->motion.rider,s->world,zero,
  (uint8_t)!ssx3_player_view_icon_class(p),p->board_transform+8,p->intersect_hints.wall,&hit,&found);
 if(e||!found)return e;
 if(ssx3_native_original_compare_f32(hit.distance,0.0f)==SSX3_NUM_LESS)return 0;
 __m128 normal=_mm_loadu_ps(hit.normal);
 __m128 movement=_mm_mul_ps(_mm_mul_ps(normal,_mm_set1_ps(0x1.19999ap+0f)),_mm_set1_ps(hit.distance));
 float delta[4];_mm_storeu_ps(delta,movement);e=ssx3_player_motion_displace(&p->motion,delta);if(e)return e;
 __m128 velocity=_mm_loadu_ps(p->velocity);
 float incoming=air_physics_dot(_mm_sub_ps(_mm_loadu_ps(zero),normal),velocity);
 if(ssx3_native_original_compare_f32(incoming,0.0f)==SSX3_NUM_LESS)return 0;
 struct ssx3_player_impact impact;memcpy(impact.point,hit.point,16);
 _mm_storeu_ps(impact.origin,air_physics_normalize(velocity,s->render_world));
 memcpy(impact.axis,hit.normal,16);impact.strength=incoming;
 float extra=ssx3_native_original_mul_f32(incoming,0x1.99999ap-5f);
 if(ssx3_native_original_compare_f32(0x1.bc71c8p+4f,extra)==SSX3_NUM_GREATER)extra=0x1.bc71c8p+4f;
 float amount=ssx3_native_original_add_f32(incoming,extra);
 _mm_storeu_ps(p->velocity,_mm_add_ps(velocity,_mm_mul_ps(normal,_mm_set1_ps(amount))));
 e=ssx3_player_update_transform(p,s->render_world->normalization_refinement,s->render_world->normalization_half);if(e)return e;
 e=ssx3_player_impact_surface_response(p,s,&impact,hit.material);if(e)return e;
 memcpy(output_normal,hit.normal,16);*handled=1;return 0;
}

#include "player/physics/bounds.h"
#include "physics/contacts/collision_response.h"
#include "physics/contacts/pair_response.h"
/* 4273E / 42995: common second-phase collision tail. An effectful failure
 * leaves the same temporary selector at the point where native execution
 * stopped; this operation is not retried as though it had not run. */
static int air_physics_collision_tail(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->module||!s->module->process||!p->motion.rider||!p->scene_lifetime)return EINVAL;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);if(!scene)return ENODATA;
 ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 p->motion.rider->selection_mask=s->module->process->player.air_collision_selector;
 float normal[4];int handled=0;
 int e=air_physics_collision(p,s,normal,&handled);if(e)return e;
 p->motion.rider->selection_mask=UINT32_MAX;
 e=ssx3_player_collision_frame(p,scene,s,handled?normal:NULL);if(e)return e;
 return ssx3_player_pair_frame(p,s);
}

#include "player/state/transition.h"
#include "physics/air/recovery.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/grid_cache.h"
/* Live, operation-scoped locals across the 41D80 landing branch. */
static float air_physics_length(__m128 value)
{
 __m128 square=_mm_mul_ps(value,value);square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));return _mm_cvtss_f32(_mm_sqrt_ss(square));
}
/* 41D80..42009. 'landing' means the original ordered sweep and incoming
 * predicates reached the remaining landing body; 'returned' means the real
 * 2E2D0 handoff has already returned from 41D80. */
static int air_physics_landing_prefix(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 struct air_landing_contact *local,int *landing,int *returned)
{
 if(!p||!s||!local||!landing||!returned||!p->contact_physics)return EINVAL;
 *landing=*returned=0;int found=0;
 int e=air_physics_sweep(p,s,&local->hit,&found);if(e||!found)return e;
 enum ssx3_numeric_order fraction=ssx3_native_original_compare_f32(local->hit.distance,0.5f);
 if(fraction==SSX3_NUM_LESS||fraction==SSX3_NUM_UNORDERED)return 0;
 __m128 relative=_mm_sub_ps(_mm_loadu_ps(p->velocity),_mm_loadu_ps(local->hit.auxiliary0));
 local->incoming=air_physics_dot(relative,_mm_loadu_ps(local->hit.normal));
 if(ssx3_native_original_compare_f32(local->incoming,0.0f)!=SSX3_NUM_LESS)return 0;
 local->speed=air_physics_length(_mm_loadu_ps(p->velocity));
 if(p->physics.submode==5){e=ssx3_player_physics_change_submode(p,s,13);if(e)return e;}
 /* 146E0 writes the actual ContactPhysics depth, regardless of its arguments. */
 p->contact_physics->depth=0.0f;
 int32_t material=local->hit.material;
 if(!s->surfaces||!s->surfaces->rows||material<0||material>=SSX3_SURFACE_PROPERTY_COUNT)return ENODATA;
 const struct ssx3_surface_properties *surface=&s->surfaces->rows[material];
 if(surface->flag44||(local->hit.patch&&((local->hit.patch->spatial.kind>>16)&2u))){
  int taken=0;e=ssx3_player_recovery_handoff(p,s,0,1,&taken);if(e)return e;
  *returned=1;return 0;
 }
 __m128 normal=_mm_loadu_ps(local->hit.normal);
 __m128 offset=_mm_sub_ps(_mm_loadu_ps(local->hit.point),_mm_loadu_ps(p->motion.position));
 float penetration=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(
  ssx3_native_pc24_load_extended(air_physics_dot(offset,normal)),surface->parameter18));
 if(ssx3_native_original_compare_f32(penetration,0.0f)==SSX3_NUM_GREATER){
  float delta[4];_mm_storeu_ps(delta,_mm_mul_ps(normal,_mm_set1_ps(penetration)));
  e=ssx3_player_motion_displace(&p->motion,delta);if(e)return e;
 }
 memcpy(p->surface_normal,local->hit.normal,16);memcpy(p->reset.vector_430,local->hit.auxiliary0,16);
 p->crash_sound_strength_740=ssx3_native_original_negate_f32(local->incoming);
 memcpy(p->surface_previous_normal,p->surface_normal,16);
 if(local->hit.patch){
  p->surface_patch_key=(int32_t)local->hit.patch->resource_key;
  memcpy(p->surface_patch_coordinates,local->hit.coordinates,sizeof p->surface_patch_coordinates);
 }else p->surface_patch_key=-1;
 *landing=1;return 0;
}

/* 42009..4221D: real landing impulse, actor reaction and contact frame.
 * This remains an internal portion of the not-yet-admitted 41D80 body. */
static int air_physics_landing_surface(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct air_landing_contact *local)
{
 if(!p||!s||!local||!s->surfaces||!s->surfaces->rows||!s->module||!s->module->process||!s->render_world)return EINVAL;
 int32_t material=local->hit.material;
 if(material<0||material>=SSX3_SURFACE_PROPERTY_COUNT)return ERANGE;
 const struct ssx3_surface_properties *surface=&s->surfaces->rows[material];
 __m128 normal=_mm_loadu_ps(p->surface_normal);
 float approach=ssx3_native_original_negate_f32(local->incoming);
 __m128 applied=_mm_mul_ps(_mm_mul_ps(normal,_mm_set1_ps(approach)),_mm_set1_ps(surface->parameter3c));
 __m128 velocity=_mm_add_ps(_mm_loadu_ps(p->velocity),applied);
 _mm_storeu_ps(p->velocity,velocity);
 float perpendicular=ssx3_native_original_negate_f32(air_physics_dot(velocity,normal));
 if(ssx3_native_original_compare_f32(perpendicular,surface->parameter40)==SSX3_NUM_GREATER){
  float delta=ssx3_native_original_sub_f32(perpendicular,surface->parameter40);
  velocity=_mm_add_ps(velocity,_mm_mul_ps(normal,_mm_set1_ps(delta)));_mm_storeu_ps(p->velocity,velocity);
 }
 if(local->hit.object&&local->hit.object->actor){
  int32_t frequency;int e=ssx3_native_game_process_frequency(s->module->process,&frequency);if(e)return e;
  __m128 force=_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(s->module->process->player.impact_zero_direction),applied),
   _mm_set1_ps(ssx3_native_original_i32_f32(frequency)));
  float impulse[4];_mm_storeu_ps(impulse,force);
  struct ssx3_player_ground_contact contact={.object=local->hit.object,.material_part=local->hit.part,.segment=local->hit.triangle};
  memcpy(contact.point,local->hit.point,16);memcpy(contact.normal,local->hit.normal,16);
  memcpy(contact.auxiliary0,local->hit.auxiliary0,16);memcpy(contact.auxiliary1,local->hit.auxiliary1,16);
  struct ssx3_player_step_time time;e=ssx3_player_step_time_read(s,&time);if(e)return e;
  e=ssx3_grid_actor_contact_time(local->hit.object->actor,&contact,impulse,SSX3_GRID_CONTACT_IMPULSE,&time);if(e)return e;
 }
 __m128 basis=_mm_loadu_ps(p->transform+4);
 __m128 tangent=air_physics_normalize(_mm_sub_ps(basis,_mm_mul_ps(normal,_mm_set1_ps(air_physics_dot(basis,normal)))),s->render_world);
 _mm_storeu_ps(p->surface_tangent,tangent);
 __m128 sh=_mm_shuffle_ps(tangent,tangent,0xc9),cross=_mm_mul_ps(normal,sh);
 cross=_mm_sub_ps(_mm_shuffle_ps(cross,cross,0xc9),_mm_mul_ps(sh,_mm_shuffle_ps(normal,normal,0xd2)));
 _mm_storeu_ps(p->surface_lateral,cross);
 p->surface_material_index=material;
 memcpy(p->surface_contact_position,local->hit.point,16);
 p->surface_plane_offset_4b4=air_physics_dot(
  _mm_sub_ps(_mm_loadu_ps(p->motion.position),_mm_loadu_ps(local->hit.point)),normal);
 return 0;
}

#include "physics/air/bailout.h"
#include "physics/air/landing.h"
#include "player/state/transition.h"
#include "scripts/world/process.h"
/* 42675..42976, effectful landing after the authentic sweep and impulse. */
static int air_physics_landing_finish(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct air_landing_contact *local,uint32_t selection)
{
 if(selection){
  struct ssx3_player_bailout_contact bailout;
  memcpy(bailout.point,local->hit.point,16);
  _mm_storeu_ps(bailout.normal,air_physics_normalize(_mm_loadu_ps(p->velocity),s->render_world));
  /* 2F5B0 consumes impact axis (+20), not the normalized origin (+10). */
  memcpy(bailout.normal,local->hit.normal,16);
  bailout.strength=air_physics_absolute(local->incoming);
  return ssx3_player_bailout(p,s,selection,0,p->surface_material_index,&bailout);
 }
 struct ssx3_player_ground_contact contact={.object=local->hit.object,
  .material_part=local->hit.part,.surface_index=local->hit.material,.segment=local->hit.triangle};
 memcpy(contact.point,local->hit.point,16);memcpy(contact.normal,local->hit.normal,16);
 memcpy(contact.auxiliary0,local->hit.auxiliary0,16);memcpy(contact.auxiliary1,local->hit.auxiliary1,16);
 int first=ssx3_native_original_compare_f32(p->surface_normal[2],0.7f)==SSX3_NUM_LESS;
 int e=ssx3_player_finish_landing(p,s,&s->module->process->player,first,0,p->animation_state_398,&contact,local->speed);
 if(e)return e;
 e=ssx3_player_physics_change_mode(p,s,0);if(e)return e;
 if(p->physics.submode!=12){
  if(p->physics.submode==2){
   e=ssx3_player_finish_posture(p,s);if(e)return e;
   if(ssx3_native_original_compare_f32(local->incoming,-0x1.5b38e4p+10f)==SSX3_NUM_LESS){
    e=air_physics_landing_animation(p,s,local->incoming,1);if(e)return e;
   }
  }else if(p->animation_state_398){
   if(p->physics.submode!=1){
    uint32_t id=p->animation_state_398==1?0x1au:0x22u;
    e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,
     p->load_prefix.character_mask,id,s->render_world->identity_transform);if(e)return e;
    e=ssx3_player_physics_change_submode(p,s,1);if(e)return e;
   }
  }else{
   e=ssx3_player_finish_posture(p,s);if(e)return e;
   e=ssx3_player_physics_change_submode(p,s,0);if(e)return e;
   int taken=0;e=ssx3_player_reverse_stance(p,s->render_world,&taken);if(e)return e;
   e=air_physics_landing_animation(p,s,local->incoming,!taken);if(e)return e;
  }
 }
 __m128 velocity=_mm_loadu_ps(p->velocity);
 __m128 unit=air_physics_normalize(velocity,s->render_world);
 float alignment=air_physics_absolute(air_physics_dot(_mm_loadu_ps(p->transform+4),unit));
 float floor=ssx3_native_original_sub_f32(1.0f,s->module->process->player.air_landing_speed_reduction);
 if(ssx3_native_original_compare_f32(alignment,floor)==SSX3_NUM_LESS)alignment=floor;
 else if(ssx3_native_original_compare_f32(alignment,1.0f)==SSX3_NUM_GREATER)alignment=1.0f;
 _mm_storeu_ps(p->velocity,_mm_mul_ps(velocity,_mm_set1_ps(alignment)));
 if(!s->scripts)return ENODATA;
 return ssx3_wscript_process_enqueue_land(s->scripts);
}

/* 41D80 complete component operation; enclosing Player scheduling remains
 * separately guarded. All non-recovery paths share the 4273E tail. */
int ssx3_player_air_physics_second(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!p->scene_lifetime)return EINVAL;
 struct air_landing_contact local;int landing=0,returned=0;
 int e=air_physics_landing_prefix(p,s,&local,&landing,&returned);if(e||returned)return e;
 if(!landing)return air_physics_collision_tail(p,s);
 e=air_physics_landing_surface(p,s,&local);if(e)return e;
 uint32_t selection;e=air_physics_landing_choice(p,s,&local,&selection);if(e)return e;
 e=air_physics_landing_finish(p,s,&local,selection);if(e)return e;
 return air_physics_collision_tail(p,s);
}
