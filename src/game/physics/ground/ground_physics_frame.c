#include "physics/ground/ground_physics_frame.h"
#include "player/physics/step_time.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "player/state/reset.h"
#include "physics/ground/ground_contact.h"
#include "physics/contacts/nearby_impact.h"
#include "physics/contacts/collision_response.h"
#include "physics/contacts/impact.h"
#include "grid/actors/actor_binding.h"
#include "grid/objects/object.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "physics/sound/player_ground.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static float ground_frame_dot(__m128 a,__m128 b)
{__m128 q=_mm_mul_ps(a,b);q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));return _mm_cvtss_f32(_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e)));}
static __m128 normalize_axis(__m128 a,const float refinement[4],const float half[4])
{
 __m128 q=_mm_mul_ps(a,a);q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));
 __m128 r=_mm_rsqrt_ps(q),factor=_mm_sub_ps(_mm_loadu_ps(refinement),_mm_mul_ps(_mm_mul_ps(q,r),r));
 return _mm_mul_ps(_mm_mul_ps(_mm_mul_ps(factor,r),_mm_loadu_ps(half)),a);
}
static __m128 ground_frame_normalize(__m128 a,const struct ssx3_render_world *w)
{return normalize_axis(a,w->normalization_refinement,w->normalization_half);}
int ssx3_player_ground_filter_due(const struct ssx3_player_step_time *time,uint64_t sequence,int *due)
{
 if(!due)return EINVAL;
 int e=ssx3_player_step_time_validate(time);if(e)return e;
 if((time->rate==90)!=!!sequence)return EINVAL;
 *due=time->rate==60||sequence%3!=1;return 0;
}
void ssx3_player_ground_filter_axis(float axis[4],const float normal[4],const float refinement[4],const float half[4])
{
 __m128 v=_mm_add_ps(_mm_loadu_ps(axis),_mm_mul_ps(_mm_loadu_ps(normal),_mm_set1_ps(0.5f)));
 _mm_storeu_ps(axis,normalize_axis(v,refinement,half));
}
/* 45410: retained body query and actual surface impact. Its non-Human
 * early gates read the existing 36290 track separation and nearest point. */
static int ground_frame_contact(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(p->physics.submode==9)return 0;
 if(!p->view_icon_class){
  float difference=ssx3_native_original_sub_f32(p->track.other_nearest[2],p->motion.position[2]);
  uint32_t bits;memcpy(&bits,&difference,4);bits&=0x7fffffffu;memcpy(&difference,&bits,4);
  if(ssx3_native_original_compare_f32(p->track.other_separation,50.0f)==SSX3_NUM_LESS&&
     ssx3_native_original_compare_f32(difference,50.0f)==SSX3_NUM_LESS)return 0;
 }
 if(!p->motion.rider||!s->world||!s->module||!s->module->process||!s->render_world)return ENODATA;
 const struct ssx3_render_world *w=s->render_world;
 struct ssx3_world_contact hit;int found=0;
 int e=ssx3_player_nearby_select_contact(&p->nearby,p->motion.rider,s->world,
  s->module->process->player.impact_zero_direction,(uint8_t)!ssx3_player_view_icon_class(p),
  p->surface_normal,p->intersect_hints.wall,&hit,&found);
 if(e||!found)return e;
 if(ssx3_native_original_compare_f32(hit.distance,0.0f)==SSX3_NUM_LESS)return 0;
 if(hit.object&&hit.object->actor){
  struct ssx3_player_ground_contact c={.object=hit.object,.material_part=hit.part,.segment=hit.triangle};
  memcpy(c.point,hit.point,16);memcpy(c.normal,hit.normal,16);memcpy(c.auxiliary0,hit.auxiliary0,16);memcpy(c.auxiliary1,hit.auxiliary1,16);
  e=ssx3_grid_actor_surface_velocity(hit.object->actor,&c);if(e)return e;
  memcpy(hit.point,c.point,16);memcpy(hit.normal,c.normal,16);
  memcpy(hit.auxiliary0,c.auxiliary0,16);memcpy(hit.auxiliary1,c.auxiliary1,16);
 }
 __m128 axis=_mm_loadu_ps(p->surface_normal),normal=_mm_loadu_ps(hit.normal);
 float alignment=ground_frame_dot(axis,normal);
 if(ssx3_native_original_compare_f32(alignment,-0x1.fff2e4p-1f)==SSX3_NUM_LESS)return 0;
 if(ssx3_native_original_compare_f32(alignment,0.0f)==SSX3_NUM_LESS){
  normal=ground_frame_normalize(_mm_sub_ps(normal,_mm_mul_ps(axis,_mm_set1_ps(alignment))),w);
  _mm_storeu_ps(hit.normal,normal);
 }
 float delta[4];_mm_storeu_ps(delta,_mm_mul_ps(_mm_mul_ps(normal,_mm_set1_ps(0x1.19999ap+0f)),_mm_set1_ps(hit.distance)));
 e=ssx3_player_motion_displace(&p->motion,delta);if(e)return e;
 __m128 relative=_mm_sub_ps(_mm_loadu_ps(p->velocity),_mm_loadu_ps(hit.auxiliary0));
 float incoming=ground_frame_dot(_mm_sub_ps(_mm_loadu_ps(s->module->process->player.impact_zero_direction),normal),relative);
 if(ssx3_native_original_compare_f32(incoming,0.0f)==SSX3_NUM_LESS)return 0;
 struct ssx3_player_impact impact;memcpy(impact.point,hit.point,16);
 _mm_storeu_ps(impact.origin,ground_frame_normalize(relative,w));memcpy(impact.axis,hit.normal,16);impact.strength=incoming;
 float extra=ssx3_native_original_mul_f32(incoming,0x1.99999ap-5f);
 if(ssx3_native_original_compare_f32(0x1.bc71c8p+4f,extra)==SSX3_NUM_GREATER)extra=0x1.bc71c8p+4f;
 float amount=ssx3_native_original_add_f32(incoming,extra);
 _mm_storeu_ps(p->velocity,_mm_add_ps(_mm_loadu_ps(p->velocity),_mm_mul_ps(normal,_mm_set1_ps(amount))));
 e=ssx3_player_collision_align(p,w,&hit);if(e)return e;
 e=ssx3_player_update_transform(p,w->normalization_refinement,w->normalization_half);if(e)return e;
 e=ssx3_player_impact_surface_response(p,s,&impact,hit.material);if(e)return e;
 return ssx3_sound_player_ground_impact(p,s);
}

#include "player/physics/bounds.h"
#include "physics/air/bailout.h"
#include "physics/air/recovery.h"
#include "player/state/transition.h"
#include "physics/contacts/pair_response.h"
#include "player/state/lifecycle.h"
#include "physics/sound/player_jump.h"
#include "frontend/scenes/mesh_scene.h"
#include "frontend/scenes/scene_lifetime.h"
#include "physics/world/surface_properties.h"
/* 45880: original second phase. The outer Player frame remains separately guarded. */
int ssx3_player_ground_physics_second(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->module||!s->module->process||!s->render_world||!p->scene_lifetime||!p->motion.rider)return EINVAL;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);if(!scene)return ENODATA;
 struct ssx3_player_step_time time;int due;
 int e=ssx3_player_step_time_read(s,&time);if(e)return e;
 e=ssx3_player_ground_filter_due(&time,s->physics_step?s->physics_step->deadline_sequence:0,&due);if(e)return e;
 if(!p->physics.ground.flag){
  int32_t material=p->surface_material_index;
  if(material==0x12){
   struct ssx3_player_bailout_contact impact;memcpy(impact.point,p->motion.position,16);
   memcpy(impact.normal,p->surface_normal,16);impact.strength=0.0f;
   e=ssx3_player_bailout(p,s,0x168u,0,material,&impact);if(e)return e;
  }else{
   if(!s->surfaces||!s->surfaces->rows||material<0||material>=SSX3_SURFACE_PROPERTY_COUNT)return ENODATA;
   if(s->surfaces->rows[material].flag44||(p->surface_patch_flags&2u)){
    int taken=0;e=ssx3_player_recovery_handoff(p,s,0,1,&taken);if(e)return e;
   }
  }
 }else{e=ssx3_player_launch(p,-1.0f);if(e)return e;}
 ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 p->motion.rider->selection_mask=s->module->process->player.ground_collision_selector;
 e=ground_frame_contact(p,s);if(e)return e;
 p->motion.rider->selection_mask=UINT32_MAX;
 e=ssx3_player_collision_frame(p,scene,s,NULL);if(e)return e;
 e=ssx3_player_pair_frame(p,s);if(e)return e;
 if(p->physics.ground.flag&&p->physics.mode==0){
  e=ssx3_player_physics_change_mode(p,s,1);if(e)return e;
  struct ssx3_native_sound_context *sound;e=ssx3_player_sound_binding(p,&sound);if(e)return e;
  e=ssx3_sound_player_jump(sound,p,s);if(e)return e;
 }
 if(due)ssx3_player_ground_filter_axis(p->pose_twist_axis_3f0,p->surface_normal,s->render_world->normalization_refinement,s->render_world->normalization_half);
 __m128 velocity=_mm_loadu_ps(p->velocity),square=_mm_mul_ps(velocity,velocity);
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
 float speed=_mm_cvtss_f32(_mm_sqrt_ss(square));
 if(ssx3_native_original_compare_f32(speed,p->speed_limit_350)==SSX3_NUM_GREATER){
  float scale=ssx3_native_original_div_f32(p->speed_limit_350,speed);
  _mm_storeu_ps(p->velocity,_mm_mul_ps(velocity,_mm_set1_ps(scale)));
 }
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(speed,0.0f);
 if(order==SSX3_NUM_LESS)p->vertical_speed=0.0f;
 else if(ssx3_native_original_compare_f32(speed,0x1.a0aaacp+11f)==SSX3_NUM_GREATER)p->vertical_speed=1.0f;
 else p->vertical_speed=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_registers(
  ssx3_native_pc24_sub_extended(speed,0.0f),ssx3_native_pc24_sub_extended(0x1.a0aaacp+11f,0.0f)));
 uint32_t bits;memcpy(&bits,&p->channels[SSX3_PLAYER_BEND_260].current,4);bits&=0x7fffffffu;memcpy(&p->ground_sound_side_724,&bits,4);
 memcpy(&bits,&p->channels[SSX3_PLAYER_BEND_284].current,4);bits&=0x7fffffffu;memcpy(&p->ground_sound_turn_720,&bits,4);
 return 0;
}

#include "physics/world/world_query.h"
#include "physics/triggers/placement_shape.h"
#include "rendering/renderer/grid_cache.h"
/* 43580: use all real 1F3F40 placement records; preference is based on the
 * previous live normal before distance and the original 28E50 tie order. */
static int ground_frame_surface(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 struct ssx3_world_contact *selected,float *perpendicular,int *found)
{
 if(!p||!s||!s->world||!s->render_world||!p->scene_lifetime||!selected||!perpendicular||!found)return EINVAL;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);if(!scene)return ENODATA;
 const struct ssx3_render_world *w=s->render_world;
 memcpy(p->surface_previous_normal,p->surface_normal,16);
 double offset=ssx3_native_pc24_mul_pair_extended(scene->scale[0],p->channels[SSX3_PLAYER_BEND_260].current);
 float displacement=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(offset,45.0f));
 __m128 normal=_mm_loadu_ps(p->surface_normal);
 __m128 center=_mm_add_ps(_mm_loadu_ps(p->motion.position),_mm_mul_ps(_mm_loadu_ps(p->surface_lateral),_mm_set1_ps(displacement)));
 float start[4],end[4];_mm_storeu_ps(start,_mm_add_ps(center,_mm_mul_ps(normal,_mm_set1_ps(-100.0f))));
 _mm_storeu_ps(end,_mm_add_ps(center,_mm_mul_ps(normal,_mm_set1_ps(200.0f))));
 struct ssx3_player_placement_shape shape;int e=ssx3_player_placement_shape_init(&shape,start,end,0.5f,2);if(e)return e;
 struct ssx3_player_world_query q;e=ssx3_player_nearby_collect_placement(&p->nearby,&shape,s->world,p->intersect_hints.line,&q);if(e)return e;
 *found=0;*perpendicular=0.0f;
 if(q.count){
  size_t chosen=0;float best=ssx3_native_original_sub_f32(q.records[0].distance,0.5f);uint32_t bits;
  memcpy(&bits,&best,4);bits&=0x7fffffffu;memcpy(&best,&bits,4);
  enum ssx3_numeric_order initial=ssx3_native_original_compare_f32(ground_frame_dot(_mm_loadu_ps(q.records[0].normal),normal),0.3f);
  int preferred=initial!=SSX3_NUM_LESS&&initial!=SSX3_NUM_UNORDERED;
  for(size_t i=1;i<q.count;i++){
   enum ssx3_numeric_order alignment=ssx3_native_original_compare_f32(ground_frame_dot(_mm_loadu_ps(q.records[i].normal),normal),0.3f);
   float d=ssx3_native_original_sub_f32(q.records[i].distance,0.5f);memcpy(&bits,&d,4);bits&=0x7fffffffu;memcpy(&d,&bits,4);
   int promote=!preferred&&(alignment==SSX3_NUM_EQUAL||alignment==SSX3_NUM_GREATER);
   int compare=preferred?alignment!=SSX3_NUM_LESS:!promote;
   int choose=promote;
   if(compare){
    enum ssx3_numeric_order order=ssx3_native_original_compare_f32(d,best);
    if(order==SSX3_NUM_LESS)choose=1;
    else if(order==SSX3_NUM_EQUAL&&ssx3_world_contact_precedes(&q.records[i],&q.records[chosen]))choose=1;
   }
   if(choose){chosen=i;best=d;if(promote)preferred=1;}
  }
  *selected=q.records[chosen];*found=1;
  if(selected->patch){
   p->surface_patch_key=(int32_t)selected->patch->resource_key;
   memcpy(p->surface_patch_coordinates,selected->coordinates,sizeof p->surface_patch_coordinates);
   p->surface_patch_flags=(uint16_t)(selected->patch->spatial.kind>>16);
  }else p->surface_patch_key=-1;
  if(selected->object&&selected->object->actor){
   struct ssx3_player_ground_contact c={.object=selected->object,.material_part=selected->part,.segment=selected->triangle};
   memcpy(c.point,selected->point,16);memcpy(c.normal,selected->normal,16);
   memcpy(c.auxiliary0,selected->auxiliary0,16);memcpy(c.auxiliary1,selected->auxiliary1,16);
   e=ssx3_grid_actor_surface_velocity(selected->object->actor,&c);if(e)return e;
   memcpy(selected->point,c.point,16);memcpy(selected->normal,c.normal,16);
   memcpy(selected->auxiliary0,c.auxiliary0,16);memcpy(selected->auxiliary1,c.auxiliary1,16);
  }
  p->surface_material_index=selected->material==-1?0:selected->material;
  memcpy(p->surface_normal,selected->normal,16);memcpy(p->surface_contact_position,selected->point,16);
  memcpy(p->reset.vector_430,selected->auxiliary0,16);
 }else{
  memcpy(p->surface_normal,w->unit_axes[2],16);memcpy(p->reset.vector_430,w->zero_vector,16);
  p->surface_material_index=0;
 }
 normal=_mm_loadu_ps(p->surface_normal);
 __m128 forward=_mm_loadu_ps(p->transform+4);
 __m128 tangent=ground_frame_normalize(_mm_sub_ps(forward,_mm_mul_ps(normal,_mm_set1_ps(ground_frame_dot(forward,normal)))),w);
 _mm_storeu_ps(p->surface_tangent,tangent);
 __m128 sh=_mm_shuffle_ps(tangent,tangent,0xc9),cross=_mm_mul_ps(normal,sh);
 cross=_mm_sub_ps(_mm_shuffle_ps(cross,cross,0xc9),_mm_mul_ps(sh,_mm_shuffle_ps(normal,normal,0xd2)));
 _mm_storeu_ps(p->surface_lateral,cross);
 if(*found){
  __m128 delta=_mm_sub_ps(center,_mm_loadu_ps(selected->point));
  p->surface_plane_offset_4b4=ground_frame_dot(delta,normal);
  delta=_mm_sub_ps(delta,_mm_mul_ps(normal,_mm_set1_ps(p->surface_plane_offset_4b4)));
  __m128 square=_mm_mul_ps(delta,delta);square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
  square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));*perpendicular=_mm_cvtss_f32(_mm_sqrt_ss(square));
 }
 return 0;
}

#include "player/state/service_scale.h"
/* 43430: opposite-sign input and side velocity drive the selected 36A00
 * curve. All stat arithmetic remains in retained PC24 until Source stores. */
static int ground_frame_side_force(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_surface_properties *material,float side,float forward,float bend,float *out)
{
 if(!p||!s||!material||!out||!s->module||!s->module->process)return EINVAL;
 enum ssx3_numeric_order side_order=ssx3_native_original_compare_f32(side,0.0f);
 enum ssx3_numeric_order bend_order=ssx3_native_original_compare_f32(bend,0.0f);
 double signed_force;
 if(side_order==SSX3_NUM_LESS&&bend_order==SSX3_NUM_GREATER)
  signed_force=ssx3_native_pc24_mul_pair_extended(side,bend);
 else if(side_order==SSX3_NUM_GREATER&&bend_order==SSX3_NUM_LESS)
  signed_force=-ssx3_native_pc24_mul_pair_extended(side,bend);
 else {*out=0.0f;return 0;}
 float signed_stored=ssx3_native_pc24_store_extended(signed_force);
 struct ssx3_player_process *t=&s->module->process->player;
 if(!t->ground_curve_cells[6]||!s->characters||!s->service_data||p->selection_index<0)return ENODATA;
 uint32_t bits;memcpy(&bits,&forward,4);bits&=0x7fffffffu;float magnitude;memcpy(&magnitude,&bits,4);
 float input=ssx3_native_original_mul_f32(magnitude,0x1.26e978p-5f);
 double curve=ssx3_player_curve4_evaluate(t->ground_curve_cells[6]->point,input);
 float product=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(curve,signed_stored));
 float force=ssx3_native_original_negate_f32(ssx3_native_original_mul_f32(product,material->parameter08));
 double ratio;int e=ssx3_player_service_ground(s->characters,s->service_data,(unsigned)p->selection_index,p->speed_stat_override_adc,&ratio);if(e)return e;
 double coefficient=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(t->ground_tuning_05b8[15]),1.0f);
 coefficient=ssx3_native_pc24_mul_registers(coefficient,ratio);
 coefficient=ssx3_native_pc24_add_memory_extended(coefficient,1.0f);
 float gain=ssx3_native_pc24_store_extended(coefficient);
 force=ssx3_native_original_mul_f32(gain,force);
 if(ssx3_native_original_compare_f32(p->camera_scalar_368,0.0f)==SSX3_NUM_GREATER){
  double denominator=ssx3_native_pc24_mul_pair_extended(t->ground_tuning_05b8[3],p->camera_scalar_368);
  denominator=ssx3_native_pc24_add_memory_extended(denominator,1.0f);
  double result=ssx3_native_pc24_divide_reverse_memory(denominator,1.0f);
  *out=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(result,force));
 }else *out=force;
 return 0;
}

#include "physics/air/air_physics.h"
#include "physics/contacts/contact_force.h"
/* Live locals spanning the original 43D00 operation; no separate Player
 * state is introduced for the values kept in the source stack frame. */
struct ground_frame_work {
 const struct ssx3_surface_properties *material;
 struct ssx3_player_step_time time;int filter_due;
 float elapsed,speed,relative[4],normal_speed,forward_speed,side_speed,bend,normal_force;
 float reaction[4],position_projection;
};
/* 43D00..43EF6. This prefix is not independently dispatched: the whole
 * 43D00 operation remains guarded until its following force/body is joined. */
static int ground_frame_begin(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 struct ground_frame_work *work)
{
 if(!p||!s||!work||!s->render_world||!p->scene_lifetime)return EINVAL;
 int e=ssx3_player_step_elapsed(s,p->reset.value_36c,&work->elapsed);if(e)return e;
 e=ssx3_player_step_time_read(s,&work->time);if(e)return e;
 e=ssx3_player_ground_filter_due(&work->time,s->physics_step?s->physics_step->deadline_sequence:0,&work->filter_due);if(e)return e;
 e=ssx3_player_environment_impulse(p,s);if(e)return e;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);if(!scene)return ENODATA;
 __m128 velocity=_mm_loadu_ps(p->velocity),square=_mm_mul_ps(velocity,velocity);
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
 work->speed=_mm_cvtss_f32(_mm_sqrt_ss(square));
 if(ssx3_native_original_compare_f32(p->speed_limit_350,work->speed)==SSX3_NUM_LESS){
  float factor=ssx3_native_original_div_f32(p->speed_limit_350,work->speed);
  velocity=_mm_mul_ps(velocity,_mm_set1_ps(factor));_mm_storeu_ps(p->velocity,velocity);
 }
 int32_t index=p->surface_material_index;
 if(!s->surfaces||!s->surfaces->rows||index<0||index>=SSX3_SURFACE_PROPERTY_COUNT)return ENODATA;
 work->material=&s->surfaces->rows[index];
 float step=ssx3_native_original_mul_f32(work->elapsed,100.0f);
 p->physics.ground.material_min=ssx3_player_channel_approach(p->physics.ground.material_min,
  ssx3_native_original_mul_f32(scene->scale[0],work->material->parameter14),step);
 p->physics.ground.material_max=ssx3_player_channel_approach(p->physics.ground.material_max,
  ssx3_native_original_mul_f32(scene->scale[0],work->material->parameter18),step);
 __m128 relative=_mm_sub_ps(velocity,_mm_loadu_ps(p->reset.vector_430));_mm_storeu_ps(work->relative,relative);
 work->normal_speed=ground_frame_dot(relative,_mm_loadu_ps(p->surface_normal));
 work->forward_speed=ground_frame_dot(relative,_mm_loadu_ps(p->surface_tangent));
 work->side_speed=ground_frame_dot(relative,_mm_loadu_ps(p->surface_lateral));
 work->bend=ssx3_native_original_negate_f32(p->channels[SSX3_PLAYER_BEND_260].current);
 return ssx3_player_contact_force(p,p->physics.ground.material_min,p->physics.ground.material_max,
  work->material->parameter00,work->material->parameter1c,p->surface_plane_offset_4b4,work->normal_speed,&work->normal_force);
}

#include "scripts/actions/math.h"
#include "frontend/animation/owner.h"
/* 42CF0 shares the current track heading, live Rider selection and stat
 * owners. This component remains private until 36290 and 43D00 are joined. */
static int ground_frame_drive(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_surface_properties *material,float *out)
{
 if(!p||!s||!material||!out||!s->module||!s->module->process)return EINVAL;
 struct ssx3_player_process *t=&s->module->process->player;
 float control=p->channels[SSX3_PLAYER_BEND_284].current;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(control,0.0f);
 if(order!=SSX3_NUM_EQUAL||ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f)==SSX3_NUM_GREATER||
    ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f)==SSX3_NUM_EQUAL){*out=0.0f;return 0;}
 int high=p->surface_kind>16;
 float kind_scale=high?t->ground_tuning_05b8[7]:1.0f;
 float directional=0.0f,enabled=0.0f,angle=0.0f;
 if(p->surface_patch_flags&0x10u){directional=1.0f;enabled=1.0f;}
 else {
  float yaw=ssx3_action_atan2(p->transform[5],p->transform[4]);
  angle=ssx3_action_wrap_angle(ssx3_native_original_sub_f32(yaw,p->track.other_heading));
  uint32_t bits;memcpy(&bits,&angle,4);bits&=0x7fffffffu;float magnitude;memcpy(&magnitude,&bits,4);
  if(ssx3_native_original_compare_f32(magnitude,0x1.921fb6p+0f)==SSX3_NUM_LESS){
   double gain=ssx3_native_pc24_mul_pair_extended(magnitude,0x1.45f306p-1f);
   directional=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(gain,1.0f));
   if(ssx3_native_original_compare_f32(directional,0.0f)==SSX3_NUM_GREATER)enabled=1.0f;
   else {angle=0.0f;if(!high)enabled=1.0f;}
  }else {angle=0.0f;if(!high)enabled=1.0f;}
 }
 (void)angle;
 float accumulator=ssx3_native_original_mul_f32(t->ground_tuning_05b8[8],p->camera_scalar_368);
 if(ssx3_native_original_compare_f32(p->effect_intensity_354,0.0f)==SSX3_NUM_GREATER){
  float minimum=ssx3_native_original_mul_f32(directional,5.5f);
  if(ssx3_native_original_compare_f32(accumulator,minimum)!=SSX3_NUM_GREATER)accumulator=minimum;
 }
 float base=0.0f;
 if(ssx3_native_original_compare_f32(accumulator,0.0f)==SSX3_NUM_GREATER){
  float bend=p->channels[SSX3_PLAYER_BEND_260].current;uint32_t bits;memcpy(&bits,&bend,4);bits&=0x7fffffffu;memcpy(&bend,&bits,4);
  double remaining=ssx3_native_pc24_sub_extended(1.0f,t->ground_tuning_05b8[4]);
  float room=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(remaining,bend));
  if(ssx3_native_original_compare_f32(room,0.0f)==SSX3_NUM_GREATER){
   float slope=p->surface_tangent[2];if(ssx3_native_original_compare_f32(0.0f,slope)==SSX3_NUM_GREATER)slope=0.0f;
   double force=ssx3_native_pc24_mul_pair_extended(slope,t->ground_tuning_05b8[2]);
   force=ssx3_native_pc24_add_memory_extended(force,t->ground_tuning_05b8[1]);
   force=ssx3_native_pc24_mul_extended(force,room);force=ssx3_native_pc24_mul_extended(force,accumulator);
   base=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(force,0.0f));
  }
 }
 float target=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(
  ssx3_native_pc24_mul_pair_extended(kind_scale,material->parameter20),0x1.bc71c8p+4f));
 __m128 v=_mm_loadu_ps(p->velocity),q=_mm_mul_ps(v,v);q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));
 float speed=_mm_cvtss_f32(_mm_sqrt_ss(q));
 double difference=ssx3_native_pc24_sub_extended(target,speed);
 float gap=ssx3_native_pc24_compare_registers(difference,ssx3_native_pc24_load_extended(0x1.15c71cp+10f))==SSX3_NUM_LESS?
  ssx3_native_pc24_store_extended(difference):0x1.15c71cp+10f;
 if(ssx3_native_original_compare_f32(gap,0.0f)==SSX3_NUM_GREATER){
  if(!s->characters||!s->service_data||p->selection_index<0||!p->load_prefix.animation.animation)return ENODATA;
  double ratio;int e=ssx3_player_service_rotation(s->characters,s->service_data,(unsigned)p->selection_index,p->speed_stat_override_adc,&ratio);if(e)return e;
  double coefficient=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(t->ground_tuning_05b8[11]),1.0f);
  coefficient=ssx3_native_pc24_mul_registers(coefficient,ratio);
  float stat=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(coefficient,1.0f));
  float bonus=p->load_prefix.animation.animation->current[2]==0x16u?0.2f:0.0f;
  if(p->surface_kind>=11&&p->surface_kind<=13){uint32_t bits;float z=p->surface_normal[2];memcpy(&bits,&z,4);bits&=0x7fffffffu;memcpy(&z,&bits,4);gap=ssx3_native_original_mul_f32(gap,z);}
  bonus=ssx3_native_original_mul_f32(t->ground_tuning_05b8[9],bonus);
  float other=ssx3_native_original_mul_f32(t->ground_tuning_05b8[10],directional);
  if(ssx3_native_original_compare_f32(bonus,other)!=SSX3_NUM_GREATER)bonus=other;
  double force=ssx3_native_pc24_mul_pair_extended(bonus,stat);
  force=ssx3_native_pc24_mul_extended(force,gap);base=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(force,base));
 }
 float channel=ssx3_native_original_mul_f32(t->ground_tuning_05b8[6],p->channels[SSX3_PLAYER_CAMERA_290].current);
 double result=ssx3_native_pc24_mul_pair_extended(base,material->parameter24);
 result=ssx3_native_pc24_mul_extended(result,kind_scale);result=ssx3_native_pc24_add_memory_extended(result,channel);
 *out=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(result,enabled));return 0;
}

/* 430D0: the real three-stat, material-curve and stance-dependent
 * longitudinal force. Stores match the original x87 spill boundaries. */
static int ground_frame_forward_force(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_surface_properties *material,float forward,float normal_ratio,float *out)
{
 if(!p||!s||!material||!out||!s->module||!s->module->process||!s->characters||!s->service_data||p->selection_index<0)return EINVAL;
 struct ssx3_player_process *t=&s->module->process->player;double r0,r1,r3;int e;
 e=ssx3_player_service_speed(s->characters,s->service_data,(unsigned)p->selection_index,p->speed_stat_override_adc,&r0);if(e)return e;
 double d=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(t->ground_tuning_05b8[13]),1.0f);
 d=ssx3_native_pc24_mul_registers(d,r0);d=ssx3_native_pc24_add_memory_extended(d,1.0f);
 float speed_stat=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_reverse_memory(d,1.0f));
 e=ssx3_player_service_rotation(s->characters,s->service_data,(unsigned)p->selection_index,p->speed_stat_override_adc,&r1);if(e)return e;
 d=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(t->ground_tuning_05b8[12]),1.0f);
 d=ssx3_native_pc24_mul_registers(d,r1);d=ssx3_native_pc24_add_memory_extended(d,1.0f);
 float rotation_stat=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_reverse_memory(d,1.0f));
 e=ssx3_player_service_ground(s->characters,s->service_data,(unsigned)p->selection_index,p->speed_stat_override_adc,&r3);if(e)return e;
 d=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(t->ground_tuning_05b8[14]),1.0f);
 d=ssx3_native_pc24_mul_registers(d,r3);
 float ground_stat=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(d,1.0f));
 uint32_t bits;float control=p->channels[SSX3_PLAYER_BEND_284].current;memcpy(&bits,&control,4);bits&=0x7fffffffu;memcpy(&control,&bits,4);
 memcpy(&bits,&forward,4);bits&=0x7fffffffu;float magnitude;memcpy(&magnitude,&bits,4);
 float argument=ssx3_native_original_mul_f32(magnitude,0x1.26e978p-5f);
 float curve=ssx3_native_pc24_store_extended(ssx3_player_curve4_evaluate(material->curve,argument));
 float fraction=ssx3_native_original_div_f32(magnitude,0x1.a0aaacp+10f);
 if(ssx3_native_original_compare_f32(fraction,0.0f)==SSX3_NUM_LESS)fraction=0.0f;
 else if(ssx3_native_original_compare_f32(fraction,1.0f)==SSX3_NUM_GREATER)fraction=1.0f;
 double blend=ssx3_native_pc24_sub_extended(1.0f,fraction);
 blend=ssx3_native_pc24_mul_extended(blend,rotation_stat);
 blend=ssx3_native_pc24_add_registers(blend,ssx3_native_pc24_mul_pair_extended(fraction,speed_stat));
 float blend_stored=ssx3_native_pc24_store_extended(blend);
 float curve_force=ssx3_native_original_mul_f32(blend_stored,curve);
 float slope=p->surface_normal[2];
 if(ssx3_native_original_compare_f32(slope,0.1f)==SSX3_NUM_LESS)slope=0.0f;
 else if(ssx3_native_original_compare_f32(slope,0.2f)==SSX3_NUM_GREATER)slope=1.0f;
 else slope=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_sub_extended(slope,0.1f),0.1f));
 double term=ssx3_native_pc24_mul_pair_extended(t->ground_tuning_04bc[0],slope);
 term=ssx3_native_pc24_mul_extended(term,ground_stat);term=ssx3_native_pc24_mul_extended(term,control);
 float slope_force=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(term,control));
 term=ssx3_native_pc24_mul_pair_extended(t->ground_tuning_04bc[3],slope);
 float slope_sub=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(term,control));
 int32_t kind=p->surface_material_index;float depth_scale=1.0f;
 if(kind==2||kind==3||kind==13){
  term=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(p->surface_plane_offset_4b4),p->physics.ground.material_max);
  depth_scale=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(term,0.5f));
 }
 double relative_z=ssx3_native_pc24_sub_extended(p->velocity[2],p->reset.vector_430[2]);
 int upward=ssx3_native_pc24_compare_registers(relative_z,ssx3_native_pc24_load_extended(0.0f))==SSX3_NUM_GREATER;
 float rise_scale=upward?t->ground_tuning_04bc[1]:1.0f;
 float stance_scale=(p->current_stance!=p->spawn_stance&&ssx3_native_original_compare_f32(p->camera_scalar_368,0.0f)==SSX3_NUM_EQUAL)?t->ground_tuning_04bc[2]:1.0f;
 float extra_scale=ssx3_native_original_compare_f32(forward,0.0f)==SSX3_NUM_GREATER&&upward&&kind==13?t->ground_tuning_04bc[5]:1.0f;
 float animation_scale=p->animation_state_398==1&&(kind==2||kind==3)?t->ground_tuning_04bc[6]:1.0f;
 d=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(slope_force),curve_force);
 d=ssx3_native_pc24_mul_extended(d,animation_scale);d=ssx3_native_pc24_mul_extended(d,stance_scale);
 d=ssx3_native_pc24_mul_extended(d,rise_scale);d=ssx3_native_pc24_mul_extended(d,depth_scale);
 d=ssx3_native_pc24_mul_extended(d,forward);d=-d;d=ssx3_native_pc24_sub_memory_extended(d,slope_sub);
 *out=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(d,extra_scale));
 (void)normal_ratio;return 0;
}

/* 43EF9..44158: all three genuine force owners, steering curves and
 * material gravity. Further 43D00 integration is intentionally not admitted. */
static int ground_frame_acceleration(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 struct ground_frame_work *work,float acceleration[4])
{
 if(!p||!s||!work||!acceleration||!s->module||!s->module->process)return EINVAL;
 struct ssx3_player_process *t=&s->module->process->player;
 float drive,forward,side;int e=ground_frame_drive(p,s,work->material,&drive);if(e)return e;
 float normal_ratio=ssx3_native_original_div_f32(work->normal_force,work->material->parameter00);
 e=ground_frame_forward_force(p,s,work->material,work->forward_speed,normal_ratio,&forward);if(e)return e;
 e=ground_frame_side_force(p,s,work->material,work->side_speed,work->forward_speed,work->bend,&side);if(e)return e;
 if(ssx3_native_original_compare_f32(p->surface_normal[2],0.0f)==SSX3_NUM_LESS&&
    ssx3_native_original_compare_f32(work->normal_force,0.0f)==SSX3_NUM_LESS)work->normal_force=0.0f;
 p->ground_forward_force_458=forward;
 if(!t->ground_curve_cells[8]||!t->ground_curve_cells[10]||!s->characters||!s->service_data||p->selection_index<0)return ENODATA;
 float argument=ssx3_native_original_mul_f32(work->speed,0x1.26e978p-5f);
 float low=ssx3_native_pc24_store_extended(ssx3_player_curve4_evaluate(t->ground_curve_cells[8]->point,argument));
 float high=ssx3_native_pc24_store_extended(ssx3_player_curve4_evaluate(t->ground_curve_cells[10]->point,argument));
 double ratio;e=ssx3_player_service_ground(s->characters,s->service_data,(unsigned)p->selection_index,p->speed_stat_override_adc,&ratio);if(e)return e;
 double gain=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(t->ground_tuning_05b8[16]),1.0f);
 gain=ssx3_native_pc24_mul_registers(gain,ratio);gain=ssx3_native_pc24_add_memory_extended(gain,1.0f);
 double blend=ssx3_native_pc24_sub_extended(high,low);blend=ssx3_native_pc24_mul_registers(blend,gain);
 float steering=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(blend,low));
 double angle=ssx3_native_pc24_mul_pair_extended(steering,work->material->parameter0c);
 angle=ssx3_native_pc24_mul_extended(angle,work->bend);angle=ssx3_native_pc24_mul_extended(angle,0x1.1df46ap-6f);
 float stored_angle=ssx3_native_pc24_store_extended(angle),cosine,sine;
 if(!ssx3_native_original_sincos_f32(stored_angle,&cosine,&sine))return EDOM;
 float twice=ssx3_native_original_add_f32(work->material->parameter00,work->material->parameter00);
 float capped=ssx3_native_original_compare_f32(twice,work->normal_force)==SSX3_NUM_LESS?twice:work->normal_force;
 float curved=ssx3_native_original_div_f32(capped,cosine);
 float remainder=ssx3_native_original_sub_f32(work->normal_force,curved);
 float longitudinal=ssx3_native_original_add_f32(forward,drive);
 __m128 normal=_mm_loadu_ps(p->surface_normal),lateral=_mm_loadu_ps(p->surface_lateral);
 __m128 rotated=_mm_add_ps(_mm_mul_ps(normal,_mm_set1_ps(cosine)),_mm_mul_ps(lateral,_mm_set1_ps(sine)));
 __m128 value=_mm_add_ps(_mm_mul_ps(normal,_mm_set1_ps(remainder)),_mm_mul_ps(rotated,_mm_set1_ps(curved)));
 value=_mm_add_ps(value,_mm_mul_ps(_mm_loadu_ps(p->surface_tangent),_mm_set1_ps(longitudinal)));
 value=_mm_add_ps(value,_mm_mul_ps(lateral,_mm_set1_ps(side)));
 float gravity=ssx3_native_original_negate_f32(work->material->parameter00);
 value=_mm_add_ps(value,_mm_set_ps(0.0f,gravity,0.0f,0.0f));
 if(!p->effect_flag_374)value=_mm_add_ps(value,_mm_mul_ps(normal,_mm_set1_ps(-1000.0f)));
 _mm_storeu_ps(acceleration,value);return 0;
}

/* 44158..444CA: penetration, original static-friction branch and integration.
 * The original writes +180 directly here, not the 29400 displacement owner. */
static int ground_frame_integrate(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 struct ground_frame_work *work,float acceleration[4])
{
 if(!p||!s||!s->module||!s->module->process||!s->render_world||!work||!acceleration)return EINVAL;
 const struct ssx3_render_world *w=s->render_world;const struct ssx3_player_process *t=&s->module->process->player;
 __m128 normal=_mm_loadu_ps(p->surface_normal),value=_mm_loadu_ps(acceleration),relative=_mm_loadu_ps(work->relative);
 float correction=ssx3_native_original_add_f32(p->surface_plane_offset_4b4,p->physics.ground.material_max);
 if(ssx3_native_original_compare_f32(-10.0f,correction)==SSX3_NUM_GREATER)correction=-10.0f;
 if(ssx3_native_original_compare_f32(correction,0.0f)==SSX3_NUM_LESS){
  _mm_storeu_ps(p->motion.position,_mm_sub_ps(_mm_loadu_ps(p->motion.position),_mm_mul_ps(normal,_mm_set1_ps(correction))));
  p->surface_plane_offset_4b4=ssx3_native_original_sub_f32(p->surface_plane_offset_4b4,correction);
  if(ssx3_native_original_compare_f32(work->normal_speed,0.0f)==SSX3_NUM_LESS){
   relative=_mm_sub_ps(relative,_mm_mul_ps(normal,_mm_set1_ps(work->normal_speed)));
   _mm_storeu_ps(p->velocity,_mm_add_ps(relative,_mm_loadu_ps(p->reset.vector_430)));
  }
  float projection=ground_frame_dot(value,normal);
  if(ssx3_native_original_compare_f32(projection,0.0f)==SSX3_NUM_LESS)value=_mm_sub_ps(value,_mm_mul_ps(normal,_mm_set1_ps(projection)));
 }
 enum ssx3_numeric_order offset=ssx3_native_original_compare_f32(p->surface_plane_offset_4b4,0.0f);
 if(!p->effect_flag_374&&(offset==SSX3_NUM_EQUAL||offset==SSX3_NUM_GREATER)){
  _mm_storeu_ps(p->motion.position,_mm_sub_ps(_mm_loadu_ps(p->motion.position),_mm_mul_ps(normal,_mm_set1_ps(p->surface_plane_offset_4b4))));
  p->surface_plane_offset_4b4=0.0f;
 }
 work->position_projection=ground_frame_dot(_mm_loadu_ps(p->motion.position),_mm_loadu_ps(p->pose_twist_axis_3f0));
 float squared=ground_frame_dot(relative,relative);uint32_t bits;float control=p->channels[SSX3_PLAYER_BEND_284].current;
 memcpy(&bits,&control,4);bits&=0x7fffffffu;memcpy(&control,&bits,4);
 double threshold=ssx3_native_pc24_mul_pair_extended(t->ground_tuning_04bc[4],t->ground_tuning_04bc[4]);
 if(ssx3_native_original_compare_f32(control,0.5f)==SSX3_NUM_GREATER&&
    ssx3_native_pc24_compare_registers(threshold,ssx3_native_pc24_load_extended(squared))==SSX3_NUM_GREATER&&
    ssx3_native_original_compare_f32(p->surface_normal[2],0x1.bb7176p-1f)==SSX3_NUM_GREATER){
  float factor=0.0f;
  if(ssx3_native_original_compare_f32(squared,2.0f)!=SSX3_NUM_LESS){
   int e=ssx3_player_step_time_decay(&work->time,0x1.ccccccp-1f,&factor);if(e)return e;
  }
  _mm_storeu_ps(p->velocity,_mm_add_ps(_mm_loadu_ps(p->reset.vector_430),_mm_mul_ps(relative,_mm_set1_ps(factor))));
  value=_mm_loadu_ps(w->zero_vector);
 }
 __m128 gravity=_mm_set_ps(0.0f,ssx3_native_original_negate_f32(work->material->parameter00),0.0f,0.0f);
 _mm_storeu_ps(work->reaction,_mm_sub_ps(gravity,value));
 __m128 dt=_mm_set1_ps(work->elapsed);
 _mm_storeu_ps(p->motion.position,_mm_add_ps(_mm_loadu_ps(p->motion.position),_mm_mul_ps(_mm_loadu_ps(p->velocity),dt)));
 _mm_storeu_ps(p->velocity,_mm_add_ps(_mm_loadu_ps(p->velocity),_mm_mul_ps(value,dt)));
 _mm_storeu_ps(work->relative,_mm_sub_ps(_mm_loadu_ps(p->velocity),_mm_loadu_ps(p->reset.vector_430)));
 _mm_storeu_ps(acceleration,value);return 0;
}

#include "player/animation/process.h"
/* 444CA..4463E: live suspension target and relative speed. The remainder of
 * the original 43D00 orientation/surface operation is not yet dispatched. */
static int ground_frame_suspension(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ground_frame_work *work,float *relative_speed)
{
 if(!p||!s||!work||!relative_speed||!s->animations||!p->scene_lifetime)return EINVAL;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);if(!scene)return ENODATA;
 float projected=ground_frame_dot(_mm_loadu_ps(p->motion.position),_mm_loadu_ps(p->pose_twist_axis_3f0));
 double rate=ssx3_native_pc24_sub_extended(work->position_projection,projected);
 rate=ssx3_native_pc24_mul_extended(rate,10.0f);
 float stored=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(rate,p->channels[SSX3_PLAYER_CHANNEL_18].current));
 rate=ssx3_native_pc24_mul_pair_extended(work->elapsed,20.0f);
 rate=ssx3_native_pc24_subtract_reverse_memory(rate,1.0f);
 float target=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(rate,stored));
 float channel=p->channels[SSX3_PLAYER_CAMERA_290].current;
 double lower=ssx3_native_pc24_sub_extended(1.0f,channel);
 float minimum=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(lower,-20.0f));
 float maximum=ssx3_native_original_mul_f32(channel,10.0f);
 if(ssx3_native_original_compare_f32(target,minimum)==SSX3_NUM_LESS)target=minimum;
 else if(ssx3_native_original_compare_f32(target,maximum)==SSX3_NUM_GREATER)target=maximum;
 struct ssx3_menu_animation_owner *animation=p->load_prefix.animation.animation;
 uint32_t category;if(!animation||!ssx3_animation_process_category(s->animations,animation,2,&category))return ENODATA;
 if(category==10||category==4||category==5||animation->current[2]==0x16u)target=0.0f;
 p->channels[SSX3_PLAYER_CHANNEL_18].target=ssx3_native_original_mul_f32(target,scene->scale[0]);
 float channel_elapsed=work->time.rate==60?work->elapsed:ssx3_native_original_mul_f32(p->reset.value_36c,0x1.111112p-6f);
 p->channels[SSX3_PLAYER_CHANNEL_18].step=ssx3_native_original_mul_f32(channel_elapsed,100.0f);
 *relative_speed=_mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(ground_frame_dot(_mm_loadu_ps(work->relative),_mm_loadu_ps(work->relative)))));
 return 0;
}

/* 44749's FPATAN receives the retained x87 sqrt directly. */
static float ground_frame_asin(float value)
{
 double square=ssx3_native_pc24_mul_pair_extended(value,value);
 double root=ssx3_native_pc24_sqrt_extended(ssx3_native_pc24_subtract_reverse_memory(square,1.0f));
 float out;
 __asm__ volatile("flds %1; fldl %2; fpatan; fstps %0"
  :"=m"(out):"m"(value),"m"(root):"st","st(1)");
 return out;
}
static __m128 ground_frame_cross(__m128 a,__m128 b)
{
 __m128 sh=_mm_shuffle_ps(b,b,0xc9),v=_mm_mul_ps(a,sh);
 return _mm_sub_ps(_mm_shuffle_ps(v,v,0xc9),_mm_mul_ps(sh,_mm_shuffle_ps(a,a,0xd2)));
}
static __m128 ground_frame_divide_vector(__m128 value,float denominator)
{
 __m128 d=_mm_set1_ps(denominator),r=_mm_rcp_ps(d);
 return _mm_mul_ps(value,_mm_sub_ps(_mm_add_ps(r,r),_mm_mul_ps(_mm_mul_ps(d,r),r)));
}
/* 4463E..44A9F: rate-limited physical turning; no outer frame is run. */
static int ground_frame_steering(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ground_frame_work *work,float speed,float *turn)
{
 if(!p||!s||!work||!turn||!s->module||!s->module->process||!s->render_world)return EINVAL;
 const struct ssx3_render_world *w=s->render_world;struct ssx3_player_process *t=&s->module->process->player;
 *turn=0.0f;
 if(p->physics.submode==2&&ssx3_native_original_compare_f32(p->surface_normal[2],0x1.4cccccp-1f)!=SSX3_NUM_GREATER)return 0;
 if(ssx3_native_original_compare_f32(speed,0x1.4f8b58p-17f)!=SSX3_NUM_GREATER)return 0;
 if(!t->ground_curve_cells[2]||!t->ground_curve_cells[4])return ENODATA;
 __m128 relative=_mm_loadu_ps(work->relative),normal=_mm_loadu_ps(p->surface_normal),tangent=_mm_loadu_ps(p->surface_tangent);
 __m128 crossed=ground_frame_divide_vector(ground_frame_cross(relative,tangent),speed);
 float alignment=ground_frame_dot(crossed,normal);
 if(ssx3_native_original_compare_f32(alignment,-1.0f)==SSX3_NUM_LESS)alignment=-1.0f;
 else if(ssx3_native_original_compare_f32(alignment,1.0f)==SSX3_NUM_GREATER)alignment=1.0f;
 float angle=ssx3_native_original_negate_f32(ground_frame_asin(alignment));
 float argument=ssx3_native_original_mul_f32(speed,0x1.26e978p-5f);
 double c=ssx3_player_curve4_evaluate(t->ground_curve_cells[2]->point,argument);
 float curve=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(c,0x1.1df46ap-6f));
 double scale=ssx3_native_pc24_mul_pair_extended(work->bend,work->bend);
 scale=ssx3_native_pc24_subtract_reverse_memory(scale,1.0f);
 scale=ssx3_native_pc24_mul_extended(scale,work->material->parameter30);
 scale=ssx3_native_pc24_mul_extended(scale,0x1.99999ap-2f);
 scale=ssx3_native_pc24_add_memory_extended(scale,0x1.19999ap+0f);
 scale=ssx3_native_pc24_mul_extended(scale,curve);scale=ssx3_native_pc24_mul_extended(scale,work->bend);
 float numerator=ssx3_native_pc24_store_extended(scale);
 double denominator=ssx3_native_pc24_mul_pair_extended(t->ground_steer_denominator,p->channels[SSX3_PLAYER_CAMERA_290].current);
 denominator=ssx3_native_pc24_add_memory_extended(denominator,1.0f);
 float steering=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_registers(ssx3_native_pc24_load_extended(numerator),denominator));
 c=ssx3_player_curve4_evaluate(t->ground_curve_cells[4]->point,argument);
 float addition=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(c,steering));
 angle=ssx3_native_original_add_f32(addition,angle);
 if(ssx3_native_original_compare_f32(ground_frame_dot(relative,tangent),0.0f)==SSX3_NUM_LESS)angle=ssx3_native_original_negate_f32(angle);
 scale=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(work->material->parameter34),1000000.0f);
 scale=ssx3_native_pc24_mul_extended(scale,speed);scale=ssx3_native_pc24_mul_extended(scale,speed);scale=ssx3_native_pc24_mul_extended(scale,work->elapsed);
 float amount=ssx3_native_pc24_store_extended(scale);
 if(ssx3_native_original_compare_f32(1.0f,amount)==SSX3_NUM_LESS)amount=1.0f;
 __m128 slope=ground_frame_cross(normal,_mm_loadu_ps(w->unit_axes[2]));
 float slope_length=_mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(ground_frame_dot(slope,slope))));
 __m128 direction=ssx3_native_original_compare_f32(slope_length,0x1.0624dep-10f)==SSX3_NUM_GREATER?
  ground_frame_cross(normal,ground_frame_divide_vector(slope,slope_length)):_mm_loadu_ps(p->transform+4);
 float across=ground_frame_dot(relative,direction);uint32_t bits;memcpy(&bits,&across,4);bits&=0x7fffffffu;memcpy(&across,&bits,4);
 float sideways=ssx3_native_original_div_f32(across,speed);
 float fast=ssx3_native_original_div_f32(speed,0x1.15c71cp+9f);
 if(ssx3_native_original_compare_f32(1.0f,fast)==SSX3_NUM_LESS)fast=1.0f;
 double influence=ssx3_native_pc24_sub_extended(0.5f,sideways);
 double material=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(work->material->parameter28),0.5f);
 influence=ssx3_native_pc24_mul_registers(material,influence);influence=ssx3_native_pc24_mul_extended(influence,fast);
 float limit=ssx3_native_pc24_store_extended(influence);
 if(ssx3_native_original_compare_f32(0.0f,limit)==SSX3_NUM_GREATER)limit=0.0f;
 limit=ssx3_native_original_add_f32(limit,work->material->parameter2c);
 if(ssx3_native_original_compare_f32(1.0f,limit)==SSX3_NUM_LESS)limit=1.0f;
 float signed_bend=ssx3_native_original_compare_f32(angle,0.0f)==SSX3_NUM_GREATER?work->bend:ssx3_native_original_negate_f32(work->bend);
 double candidate=ssx3_native_pc24_mul_pair_extended(signed_bend,0x1.ccccccp-1f);
 float bend_limit=ssx3_native_pc24_compare_registers(candidate,ssx3_native_pc24_load_extended(limit))==SSX3_NUM_LESS?
  limit:ssx3_native_pc24_store_extended(candidate);
 amount=ssx3_native_original_mul_f32(bend_limit,amount);
 if(ssx3_native_original_compare_f32(p->rotation_348,0.0f)!=SSX3_NUM_EQUAL)amount=0.0f;
 float desired=ssx3_native_original_mul_f32(amount,angle);
 float minimum=ssx3_native_original_mul_f32(work->elapsed,-0x1.921fb6p+2f);
 float maximum=ssx3_native_original_mul_f32(work->elapsed,0x1.921fb6p+2f);
 if(ssx3_native_original_compare_f32(desired,minimum)==SSX3_NUM_LESS)desired=minimum;
 else if(ssx3_native_original_compare_f32(desired,maximum)==SSX3_NUM_GREATER)desired=maximum;
 *turn=desired;return 0;
}

/* 44A9F..44E01: actual rotation correction and the selected 20DB0 turn. */
static int ground_frame_turn(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ground_frame_work *work,float speed,float *turn)
{
 if(!p||!s||!s->render_world||!s->module||!s->module->process||!work||!turn)return EINVAL;
 struct ssx3_player_process *t=&s->module->process->player;
 __m128 relative=_mm_loadu_ps(work->relative),normal=_mm_loadu_ps(p->surface_normal);
 if(ssx3_native_original_compare_f32(p->rotation_348,0.0f)!=SSX3_NUM_EQUAL){
  __m128 projected=_mm_sub_ps(relative,_mm_mul_ps(normal,_mm_set1_ps(ground_frame_dot(relative,normal))));
  float forward=ground_frame_dot(projected,_mm_loadu_ps(p->surface_tangent));
  float side=ground_frame_dot(projected,_mm_loadu_ps(p->surface_lateral));
  if(p->current_stance){forward=ssx3_native_original_negate_f32(forward);side=ssx3_native_original_negate_f32(side);}
  float angle=ssx3_action_atan2(side,forward);
  double product=ssx3_native_pc24_mul_pair_extended(angle,p->rotation_348);
  if(ssx3_native_pc24_compare_registers(product,ssx3_native_pc24_load_extended(0.0f))==SSX3_NUM_GREATER)
   angle=ssx3_action_wrap_angle(ssx3_native_original_sub_f32(0x1.921fb6p+1f,angle));
  else angle=ssx3_native_original_negate_f32(angle);
  uint32_t bits;float magnitude=p->rotation_348;memcpy(&bits,&magnitude,4);bits&=0x7fffffffu;memcpy(&magnitude,&bits,4);
  if(ssx3_native_original_compare_f32(magnitude,0x1.921fb6p+1f)==SSX3_NUM_GREATER){
   float shift=ssx3_native_original_compare_f32(angle,0.0f)==SSX3_NUM_LESS?-0x1.921fb6p+1f:0x1.921fb6p+1f;
   angle=ssx3_native_original_add_f32(angle,shift);
   p->rotation_348=ssx3_player_channel_approach(p->rotation_348,0.0f,ssx3_native_original_mul_f32(work->elapsed,0x1.067f5ep+3f));
  }
  memcpy(&bits,&angle,4);bits&=0x7fffffffu;memcpy(&magnitude,&bits,4);
  if(ssx3_native_original_compare_f32(magnitude,0x1.0c1524p-2f)==SSX3_NUM_LESS)p->rotation_348=0.0f;
  else {
   float rate=ssx3_native_original_mul_f32(angle,0x1.4e38e4p+3f);
   if(ssx3_native_original_compare_f32(rate,-0x1.067f5ep+3f)==SSX3_NUM_LESS)rate=-0x1.067f5ep+3f;
   else if(ssx3_native_original_compare_f32(rate,0x1.067f5ep+3f)==SSX3_NUM_GREATER)rate=0x1.067f5ep+3f;
   float correction=ssx3_native_pc24_store_extended(-ssx3_native_pc24_mul_pair_extended(rate,work->elapsed));
   enum ssx3_numeric_order a=ssx3_native_original_compare_f32(correction,0.0f),b=ssx3_native_original_compare_f32(*turn,0.0f);
   if(a==SSX3_NUM_LESS&&b==SSX3_NUM_LESS){if(ssx3_native_original_compare_f32(correction,*turn)==SSX3_NUM_LESS)*turn=correction;}
   else if(a==SSX3_NUM_GREATER&&b==SSX3_NUM_GREATER){if(ssx3_native_original_compare_f32(correction,*turn)==SSX3_NUM_GREATER)*turn=correction;}
   else *turn=ssx3_native_original_add_f32(correction,*turn);
  }
 }
 float projection=0.0f;
 if(ssx3_native_original_compare_f32(speed,0.0f)==SSX3_NUM_GREATER)
  projection=ssx3_native_original_div_f32(ground_frame_dot(relative,_mm_loadu_ps(p->transform+4)),speed);
 float excess=ssx3_native_original_sub_f32(projection,0.1f);
 if(ssx3_native_original_compare_f32(0.0f,excess)==SSX3_NUM_GREATER)excess=0.0f;
 if(!t->ground_curve_cells[12])return ENODATA;
 float argument=ssx3_native_original_mul_f32(speed,0x1.26e978p-5f);
 double adjustment=ssx3_player_curve4_evaluate(t->ground_curve_cells[12]->point,argument);
 adjustment=ssx3_native_pc24_mul_extended(adjustment,p->channels[SSX3_PLAYER_BEND_260].current);
 adjustment=ssx3_native_pc24_mul_extended(adjustment,excess);
 if(work->time.rate!=60)adjustment=ssx3_native_pc24_mul_extended(adjustment,work->time.legacy_frames);
 *turn=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(adjustment,*turn));
 if(ssx3_native_original_compare_f32(*turn,0.0f)!=SSX3_NUM_EQUAL)
  return ssx3_player_turn_axis(p,s->render_world,p->surface_normal,*turn);
 return 0;
}

/* 44E13..4538D: selected surface reaction, actual normal smoothing, channel
 * and Ground-phase publications. The final 1F050 remains in this operation. */
void ssx3_player_ground_filter_velocity(float vector[4],const float surface[4])
{
  __m128 relative=_mm_loadu_ps(vector),normal=_mm_loadu_ps(surface);
  float old_speed=_mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(ground_frame_dot(relative,relative))));
  float coefficient=ssx3_native_original_mul_f32(ground_frame_dot(relative,normal),-0x1.99999ap-2f);
  __m128 correction=_mm_mul_ps(normal,_mm_set1_ps(coefficient));float lanes[4];_mm_storeu_ps(lanes,correction);
  if(ssx3_native_original_compare_f32(lanes[2],-40.0f)==SSX3_NUM_LESS)lanes[2]=-40.0f;
  relative=_mm_add_ps(relative,_mm_loadu_ps(lanes));
  float speed=_mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(ground_frame_dot(relative,relative))));
  if(ssx3_native_original_compare_f32(speed,0.0f)!=SSX3_NUM_EQUAL)
   relative=_mm_mul_ps(relative,_mm_set1_ps(ssx3_native_original_div_f32(old_speed,speed)));
  _mm_storeu_ps(vector,relative);
}
static int ground_frame_after_surface(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 struct ground_frame_work *work,const struct ssx3_world_contact *hit,float perpendicular,int found)
{
 if(!p||!s||!work||!hit||!s->module||!s->module->process||!s->render_world||!s->animations)return EINVAL;
 const struct ssx3_render_world *w=s->render_world;struct ssx3_player_process *t=&s->module->process->player;
 if(found&&hit->object&&hit->object->actor){
  struct ssx3_player_ground_contact c={.object=hit->object,.material_part=hit->part,.segment=hit->triangle};
  memcpy(c.point,hit->point,16);memcpy(c.normal,hit->normal,16);memcpy(c.auxiliary0,hit->auxiliary0,16);memcpy(c.auxiliary1,hit->auxiliary1,16);
  struct ssx3_player_step_time time;int e=ssx3_player_step_time_read(s,&time);if(e)return e;
  e=ssx3_grid_actor_contact_time(hit->object->actor,&c,work->reaction,SSX3_GRID_CONTACT_FORCE,&time);if(e)return e;
 }
 int32_t material=p->surface_material_index;
 if(work->filter_due&&material!=2&&material!=3&&material!=13){
  ssx3_player_ground_filter_velocity(work->relative,p->surface_normal);
  _mm_storeu_ps(p->velocity,_mm_add_ps(_mm_loadu_ps(p->reset.vector_430),_mm_loadu_ps(work->relative)));
 }
 if(!found||ssx3_native_original_compare_f32(work->material->parameter10,p->surface_plane_offset_4b4)==SSX3_NUM_LESS){
  if(!found||p->effect_flag_374)p->physics.ground.flag=1;
  return ssx3_player_update_transform(p,w->normalization_refinement,w->normalization_half);
 }
 if(ssx3_native_original_compare_f32(perpendicular,5.0f)==SSX3_NUM_LESS){
  __m128 normal=_mm_loadu_ps(p->surface_normal);
  float z=ssx3_native_original_mul_f32(p->surface_normal[2],0.5f);
  __m128 tilted=ground_frame_normalize(_mm_add_ps(normal,_mm_set_ps(0.0f,z,0.0f,0.0f)),w);
  __m128 axis=ground_frame_cross(tilted,_mm_loadu_ps(p->transform+8));
  float length=_mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(ground_frame_dot(axis,axis))));
  if(ssx3_native_original_compare_f32(length,0x1.0624dep-10f)==SSX3_NUM_GREATER){
   axis=ground_frame_divide_vector(axis,length);
   float input=ssx3_native_original_compare_f32(1.0f,length)==SSX3_NUM_LESS?1.0f:length;
   float arc=ground_frame_asin(input);
   double angle=work->time.rate==60?ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(work->material->parameter38),60.0f):
    ssx3_native_pc24_mul_pair_extended(work->material->parameter38,work->time.seconds);
   angle=ssx3_native_pc24_mul_extended(angle,arc);
   float stored=ssx3_native_pc24_store_extended(-angle),lanes[4];_mm_storeu_ps(lanes,axis);
   int e=ssx3_player_turn_axis(p,w,lanes,stored);if(e)return e;
  }
 }
 struct ssx3_menu_animation_owner *animation=p->load_prefix.animation.animation;
 uint32_t category;if(!animation||!ssx3_animation_process_category(s->animations,animation,2,&category))return ENODATA;
 uint32_t selection=animation->current[2];int special=p->physics.submode!=1&&(material==2||material==3);
 int enabled=!special&&category!=10&&category!=5&&selection!=0x16u&&selection!=2u;
 struct ssx3_player_channel *bend=&p->channels[SSX3_PLAYER_BEND_278],*twist=&p->channels[SSX3_PLAYER_TWIST_32C];
 float channel_elapsed=work->time.rate==60?work->elapsed:ssx3_native_original_mul_f32(p->reset.value_36c,0x1.111112p-6f);
 float step=ssx3_native_original_mul_f32(channel_elapsed,3.0f);
 if(special){
  if(!t->ground_curve_cells[0])return ENODATA;
  __m128 relative=_mm_loadu_ps(work->relative);float speed=_mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(ground_frame_dot(relative,relative))));
  float argument=ssx3_native_original_mul_f32(speed,0x1.26e978p-5f);
  bend->target=ssx3_native_pc24_store_extended(ssx3_player_curve4_evaluate(t->ground_curve_cells[0]->point,argument));
  float difference=ssx3_native_original_sub_f32(bend->current,bend->target);
  uint32_t difference_bits;memcpy(&difference_bits,&difference,4);difference_bits&=0x7fffffffu;memcpy(&difference,&difference_bits,4);
  double increment=ssx3_native_pc24_mul_pair_extended(difference,channel_elapsed);
  bend->step=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(increment,3.0f));
 }else {bend->target=0.0f;bend->step=step;}
 twist->target=enabled?1.0f:0.0f;twist->step=step;
 __m128 relative=_mm_loadu_ps(work->relative);float speed=_mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(ground_frame_dot(relative,relative))));
 float speed_factor=ssx3_native_original_mul_f32(speed,0x1.797cc4p-12f);
 if(ssx3_native_original_compare_f32(speed_factor,1.0f)==SSX3_NUM_GREATER)speed_factor=1.0f;
 uint32_t bits;float control=p->channels[SSX3_PLAYER_BEND_284].current,bend_value=work->bend;
 memcpy(&bits,&control,4);bits&=0x7fffffffu;memcpy(&control,&bits,4);
 memcpy(&bits,&bend_value,4);bits&=0x7fffffffu;memcpy(&bend_value,&bits,4);
 double intensity=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(control),bend_value);
 float sum=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(intensity,0.1f));
 float magnitude=ssx3_native_original_mul_f32(speed_factor,sum);
 double phase=ssx3_native_pc24_mul_pair_extended(magnitude,0x1.533334p+1f);
 if(work->time.rate!=60)phase=ssx3_native_pc24_mul_extended(phase,work->time.legacy_frames);
 p->physics.ground.value=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(phase,p->physics.ground.value));
 enum ssx3_numeric_order phase_order=ssx3_native_original_compare_f32(p->physics.ground.value,0x1.921fb6p+2f);
 if(phase_order==SSX3_NUM_GREATER||phase_order==SSX3_NUM_EQUAL)
  p->physics.ground.value=ssx3_native_original_sub_f32(p->physics.ground.value,0x1.921fb6p+2f);
 float cosine=ssx3_native_original_cos_f32(p->physics.ground.value);
 double lift=ssx3_native_pc24_mul_pair_extended(magnitude,cosine);
 p->pose_twist_lift_388=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(lift,7.5f));
 return ssx3_player_update_transform(p,w->normalization_refinement,w->normalization_half);
}

/* 43D00 component first phase. 36290 is its genuine preceding enclosing
 * Player operation and is not synthesized here. */
int ssx3_player_ground_physics_first(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s)return EINVAL;
 struct ground_frame_work work;float acceleration[4],speed=0.0f,turn=0.0f,perpendicular=0.0f;
 struct ssx3_world_contact hit={0};int found=0;
 int e=ground_frame_begin(p,s,&work);if(e)return e;
 e=ground_frame_acceleration(p,s,&work,acceleration);if(e)return e;
 e=ground_frame_integrate(p,s,&work,acceleration);if(e)return e;
 e=ground_frame_suspension(p,s,&work,&speed);if(e)return e;
 e=ground_frame_steering(p,s,&work,speed,&turn);if(e)return e;
 e=ground_frame_turn(p,s,&work,speed,&turn);if(e)return e;
 e=ground_frame_surface(p,s,&hit,&perpendicular,&found);if(e)return e;
 return ground_frame_after_surface(p,s,&work,&hit,perpendicular,found);
}
