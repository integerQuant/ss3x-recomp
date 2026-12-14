#include "physics/contacts/impact.h"
#include "grid/actors/actor_binding.h"
#include "grid/class4/owner.h"
#include "grid/class4/attachments.h"
#include "physics/contacts/contact_physics.h"
#include "physics/ground/ground_contact.h"
#include "physics/air/landing.h"
#include "frontend/animation/owner.h"
#include "player/state/owner.h"
#include "player/manager/manager.h"
#include "player/manager/contacts.h"
#include "player/manager/frame.h"
#include "player/state/reset.h"
#include "player/state/transition.h"
#include "player/animation/initial_animation.h"
#include "player/animation/process.h"
#include "player/state/lifecycle.h"
#include "physics/sound/player_jump.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "services/numeric/game_random.h"
#include "grid/objects/object.h"
#include "grid/objects/dynamic_object_pool.h"
#include "grid/resources/record12.h"
#include "physics/world/surface_properties.h"
#include "physics/air/recovery.h"
#include "physics/contacts/collision_response.h"
#include "physics/air/bailout.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include "scripts/world/process.h"
#include <xmmintrin.h>
static float magnitude(float x)
{uint32_t b;memcpy(&b,&x,4);b&=0x7fffffffu;memcpy(&x,&b,4);return x;}
static float dot(const float a[4],const float b[4])
{
 __m128 q=_mm_mul_ps(_mm_loadu_ps(a),_mm_loadu_ps(b));
 q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));
 return _mm_cvtss_f32(q);
}
int ssx3_player_impact_construct(const struct ssx3_player *p,const struct ssx3_render_world *w,
 const float zero_direction[4],const struct ssx3_world_contact *contact,struct ssx3_player_impact *out)
{
 if(!p||!w||!zero_direction||!contact||!out)return EINVAL;
 __m128 velocity=_mm_loadu_ps(p->velocity),normal=_mm_loadu_ps(contact->normal);
 __m128 opposite=_mm_sub_ps(_mm_loadu_ps(zero_direction),normal);
 __m128 relative=_mm_sub_ps(velocity,_mm_loadu_ps(contact->auxiliary0));
 __m128 product=_mm_mul_ps(opposite,relative);
 product=_mm_add_ps(product,_mm_shuffle_ps(product,product,0xb1));
 product=_mm_add_ps(product,_mm_shuffle_ps(product,product,0x4e));
 float strength=_mm_cvtss_f32(product);
 if(ssx3_native_original_compare_f32(strength,0.0f)==SSX3_NUM_LESS)strength=0.0f;
 memcpy(out->point,contact->point,16);
 __m128 square=_mm_mul_ps(velocity,velocity);
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
 __m128 reciprocal=_mm_rsqrt_ps(square);
 __m128 factor=_mm_sub_ps(_mm_loadu_ps(w->normalization_refinement),
  _mm_mul_ps(_mm_mul_ps(square,reciprocal),reciprocal));
 factor=_mm_mul_ps(_mm_mul_ps(factor,reciprocal),_mm_loadu_ps(w->normalization_half));
 _mm_storeu_ps(out->origin,_mm_mul_ps(factor,velocity));
 memcpy(out->axis,contact->normal,16);out->strength=strength;return 0;
}
/*29910: collision reaction after a real caller has produced its impact record. */
int ssx3_player_impact_reaction(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_player_impact *hit,uint8_t sound)
{
 if(!p||!s||!hit||!s->render_world||!s->animations||!s->catalog||!s->random||p->load_state!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 if(p->physics.mode!=0&&p->physics.mode!=4)return 0;
 if(p->physics.submode==1){int e=ssx3_player_ground_lean_end(p,s);if(e)return e;}
 else if(p->physics.submode!=0&&p->physics.submode!=2&&p->physics.submode!=7)return 0;
 float side=dot(p->transform+4,hit->axis),forward;uint32_t selection;uint8_t voice=0;
 if(ssx3_native_original_compare_f32(side,0x1.6a09e6p-1f)==SSX3_NUM_GREATER)selection=0x37u;
 else if(ssx3_native_original_compare_f32(side,-0x1.6a09e6p-1f)==SSX3_NUM_LESS)selection=0x38u;
 else{
  forward=dot(p->transform,hit->axis);if(p->current_stance)forward=ssx3_native_original_negate_f32(forward);
  __m128 velocity=_mm_loadu_ps(p->velocity),q=_mm_mul_ps(velocity,velocity);
  q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));
  float speed=_mm_cvtss_f32(_mm_sqrt_ps(q));
  if(ssx3_native_original_compare_f32(hit->strength,0x1.15c71cp+10f)==SSX3_NUM_LESS&&
     ssx3_native_original_compare_f32(speed,0x1.5b38e4p+10f)==SSX3_NUM_GREATER&&p->physics.mode!=4){
   if(ssx3_native_original_compare_f32(magnitude(p->rotation_348),0x1.921fb6p+2f)==SSX3_NUM_LESS){
    enum ssx3_numeric_order order=ssx3_native_original_compare_f32(p->rotation_348,0.0f);
    int32_t turns;
    uint32_t random=ssx3_game_random_next(s->random);
    if(order==SSX3_NUM_LESS)turns=-(int32_t)(random%3u);
    else if(order==SSX3_NUM_GREATER)turns=(int32_t)(random%3u);
    else turns=(int32_t)(random%5u)-2;
    double step=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(turns),0x1.921fb6p+1f);
    p->rotation_348=ssx3_native_pc24_add_store(step,p->rotation_348);
   }
   selection=ssx3_native_original_compare_f32(forward,0.0f)==SSX3_NUM_LESS?0x3au:0x3cu;voice=1;
  }else selection=ssx3_native_original_compare_f32(forward,0.0f)==SSX3_NUM_LESS?0x39u:0x3bu;
 }
 int e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,
  p->load_prefix.character_mask,selection,s->render_world->identity_transform);if(e)goto done;
 if(sound){struct ssx3_native_sound_context *owner;e=ssx3_player_sound_binding(p,&owner);
  if(!e)e=ssx3_sound_player_collision_reaction(owner,p,s,voice);if(e)goto done;
 }
 e=ssx3_player_physics_change_submode(p,s,3);
done:if(e)p->physics.input_failure=e;return e;
}

int ssx3_player_impact_object_response(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_world_contact *contact,const struct ssx3_player_impact *impact,float distance)
{
 if(!p||!s||!contact||!impact||!contact->object)return EINVAL;
 if(p->physics.submode==9)return 0;
 const struct ssx3_grid_material_state *material=contact->object->material;
 if(!material||!material->parts||contact->part<0||(size_t)contact->part>=material->part_count)return ENODATA;
 if(ssx3_native_float_equal(material->parts[contact->part].factor,0.0f))
  return ssx3_player_impact_reaction(p,s,impact,1);
 float response=material->parts[contact->part].response;
 if(ssx3_native_original_compare_f32(response,0.0f)==SSX3_NUM_LESS)response=0.0f;
 else if(ssx3_native_original_compare_f32(response,1.0f)==SSX3_NUM_GREATER)response=1.0f;
 __m128 relative=_mm_sub_ps(_mm_loadu_ps(contact->auxiliary0),_mm_loadu_ps(p->velocity));
 __m128 normal=_mm_loadu_ps(contact->normal),product=_mm_mul_ps(normal,relative);
 product=_mm_add_ps(product,_mm_shuffle_ps(product,product,0xb1));
 product=_mm_add_ps(product,_mm_shuffle_ps(product,product,0x4e));
 float approach=_mm_cvtss_f32(product);
 if(ssx3_native_original_compare_f32(approach,0.0f)==SSX3_NUM_LESS)approach=0.0f;
 int skip=1;
 if(contact->object->actor){
  int e=ssx3_grid_actor_impact_skip(contact->object->actor,&skip);if(e)return e;
 }
 float adjustment;int e;
 if(!skip){
  /* 2AE14: the material factor is also the original divisor. Each named
   * intermediate is an x87 F32 store; the divide's denominator stays PC24. */
  float ratio=ssx3_native_original_div_f32(100.0f,material->parts[contact->part].factor);
  double denominator=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(ratio),1.0f);
  float weight=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_registers(
   ssx3_native_pc24_load_extended(1.0f),denominator));
  float scaled=ssx3_native_original_mul_f32(weight,approach);
  float term=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(
   ssx3_native_pc24_sub_extended(1.0f,response),weight));
  float radicand=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(
   ssx3_native_pc24_mul_pair_extended(scaled,scaled),term));
  if(ssx3_native_original_compare_f32(radicand,0.0f)==SSX3_NUM_LESS)radicand=0.0f;
  float root=ssx3_native_original_sqrt_f32(radicand);
  adjustment=ssx3_native_original_sub_f32(root,scaled);
 }else{
  float scale=ssx3_native_original_mul_f32(distance,0x1.19999ap+0f),offset[4];
  _mm_storeu_ps(offset,_mm_mul_ps(normal,_mm_set1_ps(scale)));
  e=ssx3_player_motion_displace(&p->motion,offset);if(e)return e;
  if(ssx3_native_original_compare_f32(approach,0.0f)==SSX3_NUM_LESS)approach=0.0f;
  adjustment=ssx3_native_original_mul_f32(approach,response);
  if(ssx3_native_original_compare_f32(adjustment,0x1.bc71c8p+5f)==SSX3_NUM_LESS)adjustment=0x1.bc71c8p+5f;
  else if(ssx3_native_original_compare_f32(adjustment,0x1.5b38e4p+10f)==SSX3_NUM_GREATER)adjustment=0x1.5b38e4p+10f;
  adjustment=ssx3_native_original_add_f32(adjustment,approach);
  if(p->physics.mode==0){e=ssx3_player_collision_align(p,s->render_world,contact);if(e)return e;}
  e=ssx3_player_update_transform(p,s->render_world->normalization_refinement,s->render_world->normalization_half);
  if(e)return e;
 }
 float board_alignment=dot(p->board_transform+8,contact->normal);
 if(p->physics.mode==1||(p->physics.mode==2&&p->physics.board.state==1)){
  __m128 velocity=_mm_loadu_ps(p->velocity),square=_mm_mul_ps(velocity,velocity);
  square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
  square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
  if(ssx3_native_original_compare_f32(_mm_cvtss_f32(_mm_sqrt_ps(square)),0x1.a0aaacp+9f)==SSX3_NUM_LESS){
   float z=contact->normal[2];
   if(ssx3_native_original_compare_f32(0.2f,z)==SSX3_NUM_GREATER)z=0.2f;
   float accumulated=p->reset.value_454;
   double value=ssx3_native_pc24_sub_extended(2.5f,board_alignment);
   value=ssx3_native_pc24_mul_extended(value,z);
   p->reset.value_454=ssx3_native_pc24_add_store(value,accumulated);
  }
 }
 if(p->physics.mode>=0&&p->physics.mode<=5){
  uint32_t category;
  if(!s->animations||!p->load_prefix.animation.animation||
     !ssx3_animation_process_category(s->animations,p->load_prefix.animation.animation,2,&category))return ENODATA;
  if(p->physics.mode==1&&(category==9||category==2||category==11||category==1)&&
     ssx3_native_original_compare_f32(board_alignment,0.3f)==SSX3_NUM_GREATER){
   __m128 surface_velocity=_mm_loadu_ps(contact->auxiliary0);
   __m128 tangent=_mm_add_ps(_mm_sub_ps(_mm_loadu_ps(p->velocity),surface_velocity),
    _mm_mul_ps(_mm_loadu_ps(contact->normal),_mm_set1_ps(approach)));
   __m128 square=_mm_mul_ps(tangent,tangent);square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
   square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
   float length=_mm_cvtss_f32(_mm_sqrt_ps(square));
   float impulse=ssx3_native_original_sub_f32(adjustment,approach);
   if(ssx3_native_original_compare_f32(impulse,0x1.15c71cp+8f)!=SSX3_NUM_GREATER)impulse=0x1.15c71cp+8f;
   float divisor=ssx3_native_original_compare_f32(length,0x1.bc71c8p+4f)==SSX3_NUM_GREATER?length:0x1.bc71c8p+4f;
   double factor=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(length),0x1.15c71cp+9f);
   factor=ssx3_native_pc24_mul_extended(factor,0.5f);
   float scaled=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(factor,divisor));
   tangent=_mm_mul_ps(tangent,_mm_set1_ps(scaled));
   _mm_storeu_ps(p->velocity,_mm_add_ps(tangent,_mm_mul_ps(_mm_loadu_ps(contact->normal),_mm_set1_ps(impulse))));
   if(!p->player_class||!p->player_class->observe_maximum)return ENODATA;
   p->player_class->observe_maximum(p,approach);
   struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
   if(!a||!a->lists||!a->lists[2].head)return ENODATA;
   int land=a->current[2]!=0x10cu;
   if(!land){
    struct ssx3_menu_animation_node *node=a->lists[2].head;
    double progress=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(node->channel[0].time),node->channel[0].end_time);
    land=ssx3_native_pc24_compare_registers(progress,ssx3_native_pc24_load_extended(0.2f))==SSX3_NUM_GREATER;
   }
   if(land){
    struct ssx3_player_ground_contact ground={0};
    memcpy(ground.point,contact->point,16);memcpy(ground.normal,contact->normal,16);
    memcpy(ground.auxiliary0,contact->auxiliary0,16);memcpy(ground.auxiliary1,contact->auxiliary1,16);
    ground.kind=contact->kind;ground.surface_index=contact->material;ground.object=contact->object;
    ground.material_part=contact->part;ground.segment=contact->triangle;
    p->surface_material_index=0;
    e=ssx3_player_finish_landing(p,s,&s->module->process->player,0,0,0,&ground,length);if(e)return e;
    float discarded;e=ssx3_player_finish_jump_score(p,p->current_stance!=p->spawn_stance,0,&discarded);if(e)return e;
    e=ssx3_player_physics_change_submode(p,s,13);if(e)return e;
    e=ssx3_player_physics_change_submode(p,s,5);if(e)return e;
    e=ssx3_player_initial_animation_select_restart(&p->load_prefix.animation,s->animations,s->catalog,s->random,
     p->load_prefix.character_mask,0x10cu,1,s->render_world->identity_transform);if(e)return e;
   }
   if(!p->contact_physics||!s->render_world)return ENODATA;
   const struct ssx3_render_world *w=s->render_world;
   ssx3_player_contact_physics_configure(p->contact_physics,p->motion.position,p->velocity,p->speed_limit_350,
    w->zero_vector,w->unit_axes[2],w->contact_coordinates_default);
   return 0;
  }
  __m128 push=_mm_mul_ps(_mm_loadu_ps(contact->normal),_mm_set1_ps(adjustment));
  _mm_storeu_ps(p->velocity,_mm_add_ps(_mm_loadu_ps(p->velocity),push));
  return ssx3_player_impact_surface_response(p,s,impact,contact->material);
 }
 return ENOTSUP; /* Other Physics modes retain their own response boundary. */
}

int ssx3_player_impact_surface_response(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_player_impact *impact,int32_t surface)
{
 if(!p||!s||!impact)return EINVAL;
 if(p->physics.submode==9)return 0;
 float alignment=dot(impact->axis,p->reset.vector_440);
 if(ssx3_native_original_compare_f32(alignment,0.0f)!=SSX3_NUM_GREATER)alignment=0.0f;
 float accumulated=p->reset.value_450;
 accumulated=ssx3_native_pc24_add_store(ssx3_native_pc24_sub_extended(1.0f,alignment),accumulated);
 p->reset.value_450=accumulated;memcpy(p->reset.vector_440,impact->axis,16);
 if(surface!=-1){
  if(!s->surfaces||!s->surfaces->rows||surface<0||surface>=SSX3_SURFACE_PROPERTY_COUNT)return ENODATA;
  if(s->surfaces->rows[surface].flag44){int taken;return ssx3_player_recovery_handoff(p,s,0,1,&taken);}
 }
 if(!p->player_class||!p->player_class->observe_maximum)return ENODATA;
 p->player_class->observe_maximum(p,impact->strength);
 /* 29EF0 mode 2: configure the existing trajectory only for Board state 1,
  * then the inlined 28ED0 publishes the live Player velocity to bailout. */
 if(p->physics.mode==2){
  if(p->physics.board.state==1){
   if(!p->contact_physics||!s->render_world)return ENODATA;
   const struct ssx3_render_world *w=s->render_world;
   ssx3_player_contact_physics_configure(p->contact_physics,p->motion.position,p->velocity,p->speed_limit_350,
    w->zero_vector,w->unit_axes[2],w->contact_coordinates_default);
  }
  p->physics.bailout.flag_54=1;memcpy(p->physics.bailout.impact_velocity_60,p->velocity,4*sizeof(float));
  return 0;
 }
 if(p->physics.mode==1){
  if(!p->contact_physics||!s->render_world)return ENODATA;
  const struct ssx3_render_world *w=s->render_world;
  ssx3_player_contact_physics_configure(p->contact_physics,p->motion.position,p->velocity,p->speed_limit_350,
   w->zero_vector,w->unit_axes[2],w->contact_coordinates_default);
 }
 float direction[3]={dot(p->board_transform,impact->axis),dot(p->board_transform+4,impact->axis),
  dot(p->board_transform+8,impact->axis)};
 float delta[4];_mm_storeu_ps(delta,_mm_sub_ps(_mm_loadu_ps(impact->point),_mm_loadu_ps(p->board_transform+12)));
 float height=dot(delta,p->board_transform+8);
 uint32_t category;
 if(!s->animations||!p->load_prefix.animation.animation||
    !ssx3_animation_process_category(s->animations,p->load_prefix.animation.animation,2,&category))return ENODATA;
 if(p->physics.submode==11)return ssx3_player_impact_reaction(p,s,impact,1);
 if(p->physics.mode<0||p->physics.mode>5)return ENOTSUP;
 if(!s->module||!s->module->process||!s->random)return ENODATA;
 const struct ssx3_player_process *t=&s->module->process->player;
 if(p->physics.mode==1){
  float ax=magnitude(direction[0]),ay=magnitude(direction[1]),az=magnitude(direction[2]);
  uint32_t selected;
  if(ssx3_native_original_compare_f32(impact->axis[2],0.8f)==SSX3_NUM_GREATER){
   if(category==0x14u||category==0x15u)selected=0x169u;
   else if(ssx3_native_original_compare_f32(ay,ax)==SSX3_NUM_GREATER&&ssx3_native_original_compare_f32(ay,az)==SSX3_NUM_GREATER)
    selected=ssx3_native_original_compare_f32(direction[1],0.0f)==SSX3_NUM_LESS?0x162u:0x163u;
   else if(ssx3_native_original_compare_f32(az,ax)==SSX3_NUM_GREATER&&ssx3_native_original_compare_f32(az,ay)==SSX3_NUM_GREATER){
    if(ssx3_native_original_compare_f32(direction[2],0.0f)==SSX3_NUM_LESS)selected=0x15eu;
    else if(category==0x12u||category==0x13u)selected=0x15fu;
    else return ssx3_player_impact_reaction(p,s,impact,1);
   }else selected=ssx3_native_original_compare_f32(direction[0],0.0f)==SSX3_NUM_LESS?0x165u:0x164u;
  }else{
   if(ssx3_native_original_compare_f32(ay,ax)==SSX3_NUM_GREATER&&ssx3_native_original_compare_f32(ay,az)==SSX3_NUM_GREATER){
    double threshold=ssx3_native_pc24_mul_pair_extended(t->impact_mode1_side_limit,0x1.bc71c8p+4f);
    if(ssx3_native_pc24_compare_registers(ssx3_native_pc24_load_extended(impact->strength),threshold)!=SSX3_NUM_GREATER)
     return ssx3_player_impact_reaction(p,s,impact,1);
    if(ssx3_native_original_compare_f32(direction[1],0.0f)!=SSX3_NUM_LESS)
     selected=0x154u|(ssx3_game_random_next(s->random)&1u);
    else{
     __m128 v=_mm_loadu_ps(p->velocity),square=_mm_mul_ps(v,v);
     square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
     int fast=ssx3_native_original_compare_f32(_mm_cvtss_f32(_mm_sqrt_ps(square)),t->impact_speed_limit)==SSX3_NUM_GREATER;
     if(ssx3_native_original_compare_f32(height,60.0f)==SSX3_NUM_LESS&&fast)selected=0x156u;
     else{static const uint32_t table[6]={0x15bu,0x157u,0x158u,0x15au,0x159u,0x159u};
      unsigned count=ssx3_native_original_compare_f32(height,60.0f)!=SSX3_NUM_LESS&&fast?6u:3u;
      selected=table[ssx3_game_random_next(s->random)%count];}
    }
   }else if(ssx3_native_original_compare_f32(az,ax)==SSX3_NUM_GREATER&&ssx3_native_original_compare_f32(az,ay)==SSX3_NUM_GREATER){
    if(ssx3_native_original_compare_f32(direction[2],0.0f)==SSX3_NUM_LESS)selected=0x15eu;
    else if(category>=0x12u&&category<=0x15u)selected=0x15fu;
    else return ssx3_player_impact_reaction(p,s,impact,1);
   }else{
    double threshold=ssx3_native_pc24_mul_pair_extended(t->impact_mode1_forward_limit,0x1.bc71c8p+4f);
    if(ssx3_native_pc24_compare_registers(ssx3_native_pc24_load_extended(impact->strength),threshold)!=SSX3_NUM_GREATER)
     return ssx3_player_impact_reaction(p,s,impact,1);
    selected=ssx3_native_original_compare_f32(direction[0],0.0f)==SSX3_NUM_LESS?0x153u:0x152u;
   }
   if(category==0x14u||category==0x15u)selected=0x169u;
  }
  struct ssx3_player_bailout_contact bailout={.strength=impact->strength};
  memcpy(bailout.point,impact->point,16);memcpy(bailout.normal,impact->axis,16);
  return ssx3_player_bailout(p,s,selected,0,surface,&bailout);
 }
 double scale_work=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(p->transform[10]),1.0f);
 float scale=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(scale_work,magnitude(impact->axis[2])));
 if(ssx3_native_original_compare_f32(scale,0.2f)==SSX3_NUM_LESS)scale=0.2f;
 else if(ssx3_native_original_compare_f32(scale,1.4f)==SSX3_NUM_GREATER)scale=1.4f;
 float ax=magnitude(direction[0]),ay=magnitude(direction[1]),az=magnitude(direction[2]);
 uint32_t selection;
 if(ssx3_native_original_compare_f32(ay,ax)==SSX3_NUM_GREATER&&
    ssx3_native_original_compare_f32(ay,az)==SSX3_NUM_GREATER){
  double limit=ssx3_native_pc24_mul_pair_extended(t->impact_side_limit,scale);
  limit=ssx3_native_pc24_mul_extended(limit,0x1.bc71c8p+4f);
  if(ssx3_native_pc24_compare_registers(limit,ssx3_native_pc24_load_extended(impact->strength))!=SSX3_NUM_LESS)
   return ssx3_player_impact_reaction(p,s,impact,1);
  if(ssx3_native_original_compare_f32(direction[1],0.0f)!=SSX3_NUM_LESS){
   selection=0x14au|(ssx3_game_random_next(s->random)&1u);
  }else{
   __m128 velocity=_mm_loadu_ps(p->velocity),square=_mm_mul_ps(velocity,velocity);
   square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
   float speed=_mm_cvtss_f32(_mm_sqrt_ps(square));
   int fast=ssx3_native_original_compare_f32(speed,t->impact_speed_limit)==SSX3_NUM_GREATER;
   if(ssx3_native_original_compare_f32(height,60.0f)==SSX3_NUM_LESS&&fast)selection=0x14cu;
   else{
    uint32_t choices=(ssx3_native_original_compare_f32(height,60.0f)!=SSX3_NUM_LESS&&fast)?6u:3u;
    static const uint32_t table[6]={0x14eu,0x14fu,0x151u,0x14du,0x150u,0x150u};
    selection=table[ssx3_game_random_next(s->random)%choices];
   }
  }
 }else{
  if(ssx3_native_original_compare_f32(az,ax)==SSX3_NUM_GREATER&&
     ssx3_native_original_compare_f32(az,ay)==SSX3_NUM_GREATER)
   return ssx3_player_impact_reaction(p,s,impact,1);
  double limit=ssx3_native_pc24_mul_pair_extended(t->impact_forward_limit,scale);
  limit=ssx3_native_pc24_mul_extended(limit,0x1.bc71c8p+4f);
  if(ssx3_native_pc24_compare_registers(limit,ssx3_native_pc24_load_extended(impact->strength))!=SSX3_NUM_LESS)
   return ssx3_player_impact_reaction(p,s,impact,1);
  selection=ssx3_native_original_compare_f32(direction[0],0.0f)==SSX3_NUM_LESS?0x149u:0x148u;
 }
 struct ssx3_player_bailout_contact bailout={.strength=impact->strength};
 memcpy(bailout.point,impact->point,16);memcpy(bailout.normal,impact->axis,16);
 return ssx3_player_bailout(p,s,selection,0,surface,&bailout);
}

static void publication_release(struct ssx3_grid_object *object,struct ssx3_grid_record12 *definition,
 unsigned query_owned,struct ssx3_scene_spatial_lifetime *object_lifetime,struct ssx3_scene_spatial_lifetime *actor_lifetime)
{
 if(definition)ssx3_grid_record12_read_release(definition);
 if(query_owned&&object)ssx3_grid_object_query_release(object);
 if(object_lifetime)ssx3_scene_spatial_lifetime_release(object_lifetime);
 if(actor_lifetime)ssx3_scene_spatial_lifetime_release(actor_lifetime);
}
int ssx3_player_impact_publish(struct ssx3_player_impact_publication *owner,
 const struct ssx3_world_contact *contact,const struct ssx3_player_impact *impact)
{
 if(!owner||!contact||!impact||!contact->object)return EINVAL;
 if(owner->dispatching)return EBUSY;
 if(owner->notification_error)return owner->notification_error;
 if(!owner->step_open&&(owner->first||(owner->sealed&&owner->contact.object&&owner->notification!=2)))return EBUSY;
 if(!!contact->collision_actor!=!!contact->collision_definition)return EINVAL;
 if(contact->collision_definition){const struct ssx3_grid_record12_output *definition=ssx3_grid_record12_output(contact->collision_definition);
  if(!definition||definition->subtype!=3||!definition->value.actors)return EINVAL;size_t i=0;while(i<definition->count&&contact->collision_actor!=&definition->value.actors[i])++i;if(i==definition->count)return EINVAL;
  int e=ssx3_grid_record12_read_retain(contact->collision_definition);if(e)return e;}
 if(!ssx3_grid_object_query_retain(contact->object)){if(contact->collision_definition)ssx3_grid_record12_read_release(contact->collision_definition);return EBUSY;}
 struct ssx3_scene_spatial_lifetime *object_lifetime=NULL,*actor_lifetime=NULL;
 if(contact->object==owner->contact.object&&owner->object_lifetime){
  object_lifetime=owner->object_lifetime;actor_lifetime=owner->actor_lifetime;
  if(!ssx3_scene_spatial_lifetime_retain(object_lifetime)){publication_release(contact->object,contact->collision_definition,1,NULL,NULL);return EOVERFLOW;}
  if(actor_lifetime&&!ssx3_scene_spatial_lifetime_retain(actor_lifetime)){publication_release(contact->object,contact->collision_definition,1,object_lifetime,NULL);return EOVERFLOW;}
 }
 struct ssx3_grid_object *old=owner->contact.object;struct ssx3_grid_record12 *old_definition=owner->contact.collision_definition;
 struct ssx3_scene_spatial_lifetime *old_object_lifetime=owner->object_lifetime,*old_actor_lifetime=owner->actor_lifetime;unsigned old_query=owner->query_owned;
 struct ssx3_world_contact next_contact=*contact;struct ssx3_player_impact next_impact=*impact;
 owner->contact=next_contact;owner->impact=next_impact;owner->query_owned=1;owner->object_lifetime=object_lifetime;owner->actor_lifetime=actor_lifetime;
 owner->notification=0;owner->notification_error=0;owner->sealed=0;
 if(!owner->step_open)owner->order=(struct ssx3_player_contact_order){0};
 publication_release(old,old_definition,old_query,old_object_lifetime,old_actor_lifetime);return 0;
}
int ssx3_player_impact_complete(struct ssx3_player_impact_publication *owner,struct ssx3_grid_dynamic_object_pool *pool)
{
 if(!owner)return EINVAL;if(!owner->contact.object||!owner->query_owned)return 0;
 struct ssx3_grid_object *object=owner->contact.object;
 if(!pool||ssx3_grid_dynamic_object_find(pool,object->draw.lighting_subject.handle)!=object)return 0;
 struct ssx3_scene_spatial_lifetime *object_lifetime=object->spatial.lifetime,*actor_lifetime=object->actor?object->actor->lifetime:NULL;
 if(!object_lifetime||(object->actor&&!actor_lifetime))return 0;
 if(!ssx3_scene_spatial_lifetime_retain(object_lifetime))return EOVERFLOW;
 if(actor_lifetime&&!ssx3_scene_spatial_lifetime_retain(actor_lifetime)){ssx3_scene_spatial_lifetime_release(object_lifetime);return EOVERFLOW;}
 struct ssx3_scene_spatial_lifetime *old_object_lifetime=owner->object_lifetime,*old_actor_lifetime=owner->actor_lifetime;
 owner->object_lifetime=object_lifetime;owner->actor_lifetime=actor_lifetime;owner->query_owned=0;
 ssx3_grid_object_query_release(object);
 if(old_object_lifetime)ssx3_scene_spatial_lifetime_release(old_object_lifetime);
 if(old_actor_lifetime)ssx3_scene_spatial_lifetime_release(old_actor_lifetime);
 return 0;
}
struct ssx3_player_impact_event {
 struct ssx3_player_impact_publication value;
 struct ssx3_player_impact_event *next;
};
int ssx3_player_impact_replay_get(const struct ssx3_player_impact_publication *owner,unsigned index,
 const struct ssx3_player_impact_publication **out)
{
 if(!owner||!out)return EINVAL;*out=NULL;
 if(owner->dispatching||owner->step_open||owner->reset_pending||owner->notification_error)return EBUSY;
 const struct ssx3_player_impact_event *entry=owner->first;
 while(entry&&index){entry=entry->next;--index;}
 if(entry){*out=&entry->value;return 0;}
 if(index)return ERANGE;
 if(owner->contact.object&&owner->notification!=2){*out=owner;return 0;}
 return ENOENT;
}
int ssx3_player_impact_replay_append(struct ssx3_player_impact_publication *owner,
 const struct ssx3_world_contact *contact,const struct ssx3_player_impact *impact,
 const struct ssx3_player_contact_order *order,unsigned notification,unsigned tail)
{
 if(!owner||!contact||!impact||!order||!order->manager||!order->step||order->player>=6||notification>1||tail>1)return EINVAL;
 if(owner->dispatching||owner->step_open||owner->reset_pending||owner->contact.object||owner->queued>=64)return EBUSY;
 struct ssx3_player_impact_publication temp={0},*value=&temp;struct ssx3_player_impact_event *entry=NULL;
 if(!tail){entry=calloc(1,sizeof *entry);if(!entry)return ENOMEM;value=&entry->value;}
 int e=ssx3_player_impact_publish(value,contact,impact);
 if(e){free(entry);return e;}
 value->order=*order;value->notification=notification;value->sealed=1;
 if(entry){if(owner->last)owner->last->next=entry;else owner->first=entry;owner->last=entry;++owner->queued;}
 else {struct ssx3_player_impact_event *first=owner->first,*last=owner->last;unsigned queued=owner->queued;*owner=temp;owner->first=first;owner->last=last;owner->queued=queued;}
 return 0;
}
int ssx3_player_impact_replay_swap(struct ssx3_player_impact_publication *live,struct ssx3_player_impact_publication *staged)
{
 if(!live||!staged||live==staged)return EINVAL;
 if(live->dispatching||live->step_open||live->reset_pending||staged->dispatching||staged->step_open||staged->reset_pending)return EBUSY;
 struct ssx3_player_impact_publication old=*live;*live=*staged;*staged=old;return 0;
}
static int impact_transferable(const struct ssx3_player_impact_publication *v,const struct ssx3_player_manager *m,unsigned slot,uint64_t previous)
{
 if(v->notification_error)return v->notification_error;
 if(v->dispatching||v->step_open||v->reset_pending||v->notification>1)return EBUSY;
 if(v->order.manager!=m||v->order.player!=slot||v->order.step<=previous||v->order.step>m->contact_completed)return ESTALE;
 const struct ssx3_grid_object *object=v->contact.object;
 if(!object||object->retired)return ESTALE;
 if(v->query_owned){if(!object->query_readers)return ESTALE;}
 else if(!v->object_lifetime||v->object_lifetime!=object->spatial.lifetime||
    (object->actor&&(!v->actor_lifetime||v->actor_lifetime!=object->actor->lifetime)))return ESTALE;
 if((v->object_lifetime&&!v->object_lifetime->references)||(v->actor_lifetime&&!v->actor_lifetime->references))return ESTALE;
 if(v->contact.collision_definition&&!v->contact.collision_definition->metadata_readers)return ESTALE;
 if(!!v->contact.collision_actor!=!!v->contact.collision_definition)return ESTALE;
 return 0;
}
int ssx3_player_manager_contact_handoff(const struct ssx3_player_manager *m)
{
 if(!m||!m->constructed)return EINVAL;
 if(m->contact_dispatching||m->state3_pose_frame.stage||m->state3_pose_frame.executing||m->state3_course_progress.stage||
    m->cancellations.pose.active||m->frame.active||m->contact_sequence!=m->contact_completed)return EBUSY;
 struct ssx3_player *roster[6]={0};unsigned count=0;
 int e=ssx3_player_manager_select_update_roster(m,roster,&count);if(e)return e;
 for(unsigned i=0;i<6;i++)if(m->players[i]&&ssx3_player_impact_pending(&m->players[i]->impact_publication)){
  unsigned slot=0;while(slot<count&&roster[slot]!=m->players[i])++slot;
  if(slot==count)return EBUSY;
 }
 for(unsigned slot=0;slot<count;slot++){
  const struct ssx3_player *p=roster[slot];if(p->manager_owner!=m)return ESTALE;
  for(unsigned j=0;j<slot;j++)if(roster[j]==p)return EEXIST;
  const struct ssx3_player_impact_publication *v=&p->impact_publication;
  if(v->notification_error)return v->notification_error;
  if(v->dispatching||v->step_open||v->reset_pending)return EBUSY;
  if(v->queued>64)return ERANGE;
  unsigned seen=0;uint64_t previous=0;
  const struct ssx3_player_impact_event *last=NULL;
  for(const struct ssx3_player_impact_event *entry=v->first;entry;entry=entry->next){
   if(++seen>v->queued)return ESTALE;
   e=impact_transferable(&entry->value,m,slot,previous);if(e)return e;
   previous=entry->value.order.step;last=entry;
  }
  if(seen!=v->queued||last!=v->last)return ESTALE;
  if(v->contact.object&&v->notification!=2){
   if(!v->sealed)return EBUSY;
   e=impact_transferable(v,m,slot,previous);if(e)return e;
   if(seen==64)return ENOBUFS;
  }
 }
 return 0;
}
static void publication_forget(struct ssx3_player_impact_publication *owner)
{
 owner->contact.object=NULL;owner->contact.collision_actor=NULL;owner->contact.collision_definition=NULL;
 owner->object_lifetime=NULL;owner->actor_lifetime=NULL;owner->query_owned=0;
 owner->notification=0;owner->notification_error=0;owner->sealed=0;owner->order=(struct ssx3_player_contact_order){0};
}
static void publication_clear(struct ssx3_player_impact_publication *owner)
{
 struct ssx3_grid_object *object=owner->contact.object;struct ssx3_grid_record12 *definition=owner->contact.collision_definition;
 struct ssx3_scene_spatial_lifetime *object_lifetime=owner->object_lifetime,*actor_lifetime=owner->actor_lifetime;unsigned query_owned=owner->query_owned;
 publication_forget(owner);
 publication_release(object,definition,query_owned,object_lifetime,actor_lifetime);
}
int ssx3_player_impact_clear(struct ssx3_player_impact_publication *owner)
{
 if(!owner)return 0;if(owner->dispatching)return EBUSY;
 while(owner->first){struct ssx3_player_impact_event *entry=owner->first;
  owner->first=entry->next;publication_clear(&entry->value);free(entry);
 }
 owner->last=NULL;owner->queued=0;owner->step_open=0;owner->reset_pending=0;
 publication_clear(owner);return 0;
}
int ssx3_player_impact_reset(struct ssx3_player_impact_publication *owner)
{
 if(!owner)return EINVAL;if(owner->dispatching){owner->reset_pending=1;return 0;}
 unsigned step_open=owner->step_open;struct ssx3_player_contact_order order=owner->order;
 int e=ssx3_player_impact_clear(owner);if(e)return e;
 owner->step_open=step_open;if(step_open)owner->order=order;return 0;
}
static int step_begin(struct ssx3_player_impact_publication *owner)
{
 if(!owner)return EINVAL;if(owner->step_open||owner->dispatching)return EBUSY;
 if(owner->notification_error)return owner->notification_error;
 if(owner->first&&owner->first->value.notification_error)return owner->first->value.notification_error;
 if(owner->sealed&&owner->contact.object&&owner->notification!=2){
  if(owner->queued>=64)return ENOBUFS;
  struct ssx3_player_impact_event *entry=calloc(1,sizeof *entry);if(!entry)return ENOMEM;
  entry->value.contact=owner->contact;entry->value.impact=owner->impact;entry->value.order=owner->order;
  entry->value.object_lifetime=owner->object_lifetime;entry->value.actor_lifetime=owner->actor_lifetime;
  entry->value.query_owned=owner->query_owned;entry->value.notification=owner->notification;
  if(owner->last)owner->last->next=entry;else owner->first=entry;
  owner->last=entry;++owner->queued;publication_forget(owner);
 }else publication_clear(owner);
 owner->step_open=1;return 0;
}
int ssx3_player_impact_step_begin(struct ssx3_player_impact_publication *owner)
{
 if(!owner)return EINVAL;
 if(ssx3_player_impact_pending(owner)&&(owner->order.manager||(owner->first&&owner->first->value.order.manager)))return EBUSY;
 return step_begin(owner);
}
int ssx3_player_impact_step_begin_ordered(struct ssx3_player_impact_publication *owner,const struct ssx3_player_manager *manager,uint64_t sequence,unsigned player)
{
 if(!owner||!manager||!sequence||player>=6)return EINVAL;
 const struct ssx3_player_step *step=&manager->state3_pose_frame;
 if(!step->executing||step->stage!=1||step->manager!=manager||step->contact_sequence!=sequence||player>=step->count||
    !step->roster[player]||owner!=&step->roster[player]->impact_publication)return EBUSY;
 if(owner->order.manager&&owner->order.manager!=manager&&ssx3_player_impact_pending(owner))return EBUSY;
 int e=step_begin(owner);if(e)return e;
 owner->order=(struct ssx3_player_contact_order){manager,sequence,player};return 0;
}
int ssx3_player_impact_order_peek(const struct ssx3_player_impact_publication *owner,struct ssx3_player_contact_order *order,int *present)
{
 if(!owner||!order||!present)return EINVAL;*present=0;
 if(owner->step_open||owner->dispatching)return EBUSY;
 if(owner->notification_error)return owner->notification_error;
 const struct ssx3_player_impact_publication *value=owner->first?&owner->first->value:owner;
 if(value->notification_error)return value->notification_error;
 if(value->contact.object&&value->notification!=2){*order=value->order;*present=1;}
 return 0;
}
int ssx3_player_impact_step_complete(struct ssx3_player_impact_publication *owner)
{
 if(!owner)return EINVAL;if(!owner->step_open||owner->dispatching)return EBUSY;
 owner->step_open=0;owner->sealed=1;return 0;
}
int ssx3_player_impact_pending(const struct ssx3_player_impact_publication *owner)
{
 return owner&&(owner->first||owner->step_open||owner->dispatching||owner->notification_error||
  (owner->contact.object&&(owner->notification!=2||owner->notification_error)));
}
int ssx3_player_impact_borrows(const struct ssx3_player_impact_publication *owner,const struct ssx3_grid_object *object)
{
 if(!owner||!object)return 0;
 if(owner->query_owned&&owner->contact.object==object)return 1;
 for(const struct ssx3_player_impact_event *entry=owner->first;entry;entry=entry->next)
  if(entry->value.query_owned&&entry->value.contact.object==object)return 1;
 return 0;
}
static int publication_dispatch(struct ssx3_player_impact_publication *value,struct ssx3_player *p,
 const struct ssx3_player_reset_services *s)
{
 if(value->notification_error)return value->notification_error;
 if(!value->contact.object)return 0;
 if(!value->notification){
  int e=value->contact.object->actor?ssx3_grid_actor_collision_notify(value->contact.object->actor,p,&value->contact,&value->impact):
   ssx3_wscript_object_collision(s->scripts,p,&value->contact,&value->impact,s->module);
  if(e){value->notification_error=e;return e;}
  value->notification=1;
 }
 if(value->notification==1){int e=ssx3_player_impact_complete(value,s->module->dynamic_objects);if(e)return e;value->notification=2;}
 return 0;
}
int ssx3_player_impact_dispatch(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->module||!s->scripts)return EINVAL;
 struct ssx3_player_impact_publication *owner=&p->impact_publication;
 if(owner->dispatching||owner->step_open)return EBUSY;
 if(owner->notification_error)return owner->notification_error;
 struct ssx3_player_contact_order order={0};int present=0;
 int e=ssx3_player_impact_order_peek(owner,&order,&present);if(e)return e;if(present&&order.manager)return EBUSY;
 owner->dispatching=1;
 while(owner->first){struct ssx3_player_impact_event *entry=owner->first;
  e=publication_dispatch(&entry->value,p,s);if(e||owner->reset_pending)goto out;
  owner->first=entry->next;if(!owner->first)owner->last=NULL;
  --owner->queued;publication_clear(&entry->value);free(entry);
 }
 e=publication_dispatch(owner,p,s);
out:
 owner->dispatching=0;
 if(owner->reset_pending){int cleanup=ssx3_player_impact_clear(owner);if(!e)e=cleanup;owner->notification_error=e;}
 return e;
}
int ssx3_player_impact_dispatch_ordered(struct ssx3_player *p,const struct ssx3_player_reset_services *s,const struct ssx3_player_contact_order *expected)
{
 if(!p||!s||!s->module||!s->scripts||!expected||!expected->manager||p->manager_owner!=expected->manager)return EINVAL;
 struct ssx3_player_impact_publication *owner=&p->impact_publication;
 struct ssx3_player_contact_order order={0};int present=0;
 int e=ssx3_player_impact_order_peek(owner,&order,&present);if(e)return e;
 if(!present||order.manager!=expected->manager||order.step!=expected->step||order.player!=expected->player)return ESTALE;
 if(!order.manager->contact_dispatching||order.step>order.manager->contact_completed)return EBUSY;
 owner->dispatching=1;
 struct ssx3_player_impact_event *entry=owner->first;
 e=publication_dispatch(entry?&entry->value:owner,p,s);
 if(!e&&!owner->reset_pending&&entry){owner->first=entry->next;if(!owner->first)owner->last=NULL;
  --owner->queued;publication_clear(&entry->value);free(entry);}
 owner->dispatching=0;
 if(owner->reset_pending){int cleanup=ssx3_player_impact_clear(owner);if(!e)e=cleanup;owner->notification_error=e;}
 return e;
}
