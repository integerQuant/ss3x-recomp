#include "player/state/owner.h"
#include "player/state/process.h"
#include <errno.h>
#include <xmmintrin.h>
#include "scene/mesh/palette_asset.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/owner.h"
#include "scripts/actions/math.h"
#include "player/animation/pose_math.h"
#include "player/physics/transform.h"
#include "frontend/animation/owner.h"
#include "frontend/animation/evaluate.h"
#include "frontend/animation/update.h"
#include "frontend/scenes/scene_pose.h"
#include "frontend/scenes/mesh_scene.h"
#include "player/physics/bounds.h"
#include "player/state/service_scale.h"
#include "scene/spatial/spatial_query.h"
#include "physics/triggers/placement_shape.h"
#include "physics/triggers/placement_query.h"
#include "physics/world/world_contact.h"
#include "grid/world/course_progress.h"
#include "player/state/focus.h"
#include "player/state/reset_route.h"
#include "gameplay/metrics/metrics.h"
#include <string.h>
/* These operate on the actual Player view; constructor 24320 writes the
 * initial zero before the Player can be published. */
/* 172D0: the real Player byte is shared with 14000/14225/2BD3C. */
void ssx3_player_mark_excluded(struct ssx3_player *player)
{player->excluded_845=1;}
uint8_t ssx3_player_view_icon_class(const struct ssx3_player *player)
{return player->view_icon_class;}
void ssx3_player_view_set_icon_class(struct ssx3_player *player)
{player->view_icon_class=1;}

int ssx3_player_prepare_focus(struct ssx3_player *player,struct ssx3_player_focus_list *list)
{if(!player)return EINVAL;return ssx3_player_focus_open(list,&player->focus_box);}
void ssx3_player_publish_focus(struct ssx3_player *player)
{ssx3_player_focus_update(player->focus_box,player->motion.position);}
int ssx3_player_retire_focus(struct ssx3_player *player,struct ssx3_player_focus_list *list)
{if(!player)return EINVAL;return ssx3_player_focus_close(list,&player->focus_box);}

int ssx3_player_prepare_metrics(struct ssx3_player *player)
{
 if(!player||player->metrics)return EINVAL;
 int error=ssx3_rider_metrics_create(&player->metrics);if(error)return error;
 return ssx3_rider_metrics_bind(player->metrics,player,player->local_human_index);
}
int ssx3_player_reset_metrics(struct ssx3_player *player)
{
 if(!player||!player->metrics)return EINVAL;
 ssx3_rider_metrics_reset(player->metrics);return 0;
}
void ssx3_player_retire_metrics(struct ssx3_player *player)
{if(player)ssx3_rider_metrics_destroy(&player->metrics);}

/* 35630(0): the two real Player cursors and both borrowed paths are
 * rebound using the current Player position and actual selection index. */
int ssx3_player_reset_track(struct ssx3_player *player,
 const struct ssx3_player_track_data *data,const struct ssx3_player_process *t,int reposition)
{
 if(!player||!data||!t)return EINVAL;
 if(reposition)return ENOTSUP;
 return ssx3_player_track_attach(&player->track,data,player->selection_index,player->motion.position,t->recovery_track_ahead);
}

int ssx3_player_update_transform(struct ssx3_player *player,const float refinement[4],const float half[4])
{
 if(!player||!refinement||!half)return EINVAL;
 __m128 q=_mm_loadu_ps(player->orientation),sum=_mm_mul_ps(q,q);
 sum=_mm_add_ps(sum,_mm_shuffle_ps(sum,sum,0xb1));
 sum=_mm_add_ps(sum,_mm_shuffle_ps(sum,sum,0x4e));
 __m128 inverse=_mm_rsqrt_ps(sum);
 __m128 scale=_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(refinement),
  _mm_mul_ps(_mm_mul_ps(sum,inverse),inverse)),inverse),_mm_loadu_ps(half));
 _mm_storeu_ps(player->orientation,_mm_mul_ps(scale,q));
 ssx3_native_mesh_local_transform(player->transform,player->motion.position,player->orientation);
 return 0;
}

/* 1D7C0 builds a quaternion, keeping its actual FSINCOS and F32 stores. */
static int axis_quaternion(float q[4],const float axis[4],float angle)
{
 float sine,cosine,h=ssx3_native_original_mul_f32(angle,0.5f);
 if(!ssx3_native_original_sincos_f32(h,&cosine,&sine))return EDOM;
 float z=ssx3_native_original_mul_f32(sine,axis[2]);
 float y=ssx3_native_original_mul_f32(sine,axis[1]);
 float x=ssx3_native_original_mul_f32(sine,axis[0]);
 q[0]=x;q[1]=y;q[2]=z;q[3]=cosine;return 0;
}
int ssx3_player_turn_axis(struct ssx3_player *p,const struct ssx3_render_world *w,const float axis[4],float angle)
{
 if(!p||!w||!axis)return EINVAL;
 float q[4],result[4];int e=axis_quaternion(q,axis,angle);if(e)return e;
 ssx3_animation_quaternion_product(result,q,p->orientation);
 memcpy(p->orientation,result,sizeof result);
 return ssx3_player_update_transform(p,w->normalization_refinement,w->normalization_half);
}
int ssx3_player_lean_toggle_stance(struct ssx3_player *p,const struct ssx3_render_world *w)
{
 if(!p||!w)return EINVAL;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;if(!a||!a->lists)return ENODATA;
 p->current_stance=p->current_stance==0;
 memcpy(a->transform,w->homogeneous_origin,4*sizeof(float));
 int e=axis_quaternion(a->transform+4,w->unit_axes[2],p->current_stance?-0x1.921fb6p+1f:-0.0f);if(e)return e;
 a->transform_enabled=p->current_stance;
 if(p->reset.value_390==1)p->reset.value_390=2;else if(p->reset.value_390==2)p->reset.value_390=1;
 struct ssx3_player_channel *balance=&p->channels[SSX3_PLAYER_CHANNEL_12];
 balance->current=ssx3_native_original_negate_f32(balance->current);
 balance->target=ssx3_native_original_negate_f32(balance->target);return 0;
}
int ssx3_player_toggle_stance(struct ssx3_player *p,const struct ssx3_render_world *w)
{
 if(!p||!w)return EINVAL;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists)return ENODATA;
 float half_turn[8],stance_quaternion[4];
 const float minus_pi=-0x1.921fb6p+1f;
 int e=axis_quaternion(half_turn+4,w->unit_axes[2],minus_pi);if(e)return e;
 uint8_t next=p->current_stance==0;
 e=axis_quaternion(stance_quaternion,w->unit_axes[2],next?minus_pi:0.0f);if(e)return e;
 memcpy(half_turn,w->homogeneous_origin,4*sizeof(float));
 p->current_stance=next;
 /*20DB90 premultiplies every node, including outgoing and disabled
  * transforms. Their transform-enable bytes are NOT rewritten by2D710. */
 for(unsigned list=0;list<6;list++)for(struct ssx3_menu_animation_node *n=a->lists[list].head;n;n=n->next)
  ssx3_player_transform_multiply(n->transform,half_turn,n->transform,w->homogeneous_origin);
 memcpy(a->transform,w->homogeneous_origin,4*sizeof(float));
 memcpy(a->transform+4,stance_quaternion,sizeof stance_quaternion);
 a->transform_enabled=next;
 ssx3_native_sse_sub4(p->surface_tangent,w->zero_vector,p->surface_tangent);
 ssx3_native_sse_sub4(p->surface_lateral,w->zero_vector,p->surface_lateral);
 ssx3_player_channels_toggle_stance(p->channels);
 return 0;
}
int ssx3_player_reverse_stance(struct ssx3_player *p,const struct ssx3_render_world *w,int *taken)
{
 if(!taken)return EINVAL;*taken=0;
 if(!p||!w)return EINVAL;
 if(!ssx3_native_float_equal(p->channels[SSX3_PLAYER_BEND_284].current,0.0f))return 0;
 __m128 dot=_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_loadu_ps(p->surface_tangent));
 dot=_mm_add_ps(dot,_mm_shuffle_ps(dot,dot,0xb1));
 dot=_mm_add_ps(dot,_mm_shuffle_ps(dot,dot,0x4e));
 if(ssx3_native_original_compare_f32(_mm_cvtss_f32(dot),-0x1.bc71c8p+6f)==SSX3_NUM_GREATER)return 0;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists)return ENODATA;
 /*2E4B0's specialized half-turn has exact zero in quaternion W. */
 float current_up[4]={p->transform[8],p->transform[9],p->transform[10],0.0f};
 ssx3_animation_quaternion_product(p->orientation,current_up,p->orientation);
 int e=ssx3_player_update_transform(p,w->normalization_refinement,w->normalization_half);if(e)return e;
 e=ssx3_player_toggle_stance(p,w);if(e)return e;
 *taken=1;return 0;
}
int ssx3_player_start_physics_enter(struct ssx3_player *player,
 struct ssx3_animation_process *process,const struct ssx3_menu_animation_catalog *catalog,
 struct ssx3_game_random *random,const float identity[8],const float origin[4],const float up[4])
{
 if(!player||!process||!catalog||!random||!identity||!origin||!up||
    !player->load_prefix.animation.animation)return EINVAL;
 /* 30770 has no mode-13 exit; 31B30 publishes 6 before 30820 -> 39310. */
 player->physics.submode=6;
 struct ssx3_menu_animation_owner *anim=player->load_prefix.animation.animation;
 player->current_stance=player->spawn_stance;
 ssx3_menu_animation_owner_reset(anim,identity);
 anim->transform_enabled=player->current_stance;
 memcpy(anim->transform,origin,4*sizeof(float));
 float angle=player->current_stance?0x1.921fb6p+1f:0.0f;
 int error=axis_quaternion(anim->transform+4,up,ssx3_native_original_negate_f32(angle));
 if(error)return error;
 uint32_t selection=player->physics.animation_state.selection_state==2?1u:0u;
 error=ssx3_player_initial_animation_select(&player->load_prefix.animation,process,catalog,random,
  player->load_prefix.character_mask,selection,identity);
 if(error)return error;
 if(selection==0)player->physics.animation_state.selection_state=0;
 player->physics.animation_state.elapsed=player->physics.animation_state.low=
  player->physics.animation_state.high=player->physics.animation_state.current=0.0f;
 return 0;
}

static float source_asin(float value)
{
 double v=ssx3_native_pc24_load_extended(value);
 double square=ssx3_native_pc24_mul_registers(v,v);
 double root=ssx3_native_pc24_sqrt_extended(ssx3_native_pc24_sub_registers(1.0,square));
 float out;__asm__ volatile("flds %1; fldl %2; fpatan; fstps %0"
  :"=m"(out):"m"(value),"m"(root):"st","st(1)");return out;
}
int ssx3_player_place_orientation(struct ssx3_player *player,const float position[4],
 float heading,const float normal[4],const float up[4],
 const float refinement[4],const float half[4])
{
 if(!player||!position||!normal||!up||!refinement||!half)return EINVAL;
 /* 25610 stores FPATAN before its PC24 subtraction. */
 float angle=ssx3_native_original_sub_f32(heading,0x1.921fb6p+0f);
 memcpy(player->motion.position,position,sizeof player->motion.position);
 int error=axis_quaternion(player->orientation,up,angle);if(error)return error;
 player->pose_override=0;
 __m128 a=_mm_loadu_ps(up),b=_mm_loadu_ps(normal);
 __m128 p=_mm_mul_ps(a,_mm_shuffle_ps(b,b,0xc9));
 __m128 v=_mm_sub_ps(_mm_shuffle_ps(p,p,0xc9),
  _mm_mul_ps(_mm_shuffle_ps(b,b,0xc9),_mm_shuffle_ps(a,a,0xd2)));
 __m128 square=_mm_mul_ps(v,v);square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
 __m128 root=_mm_sqrt_ps(square);float length=_mm_cvtss_f32(root);
 if(ssx3_native_original_compare_f32(length,0.001f)==SSX3_NUM_GREATER){
  __m128 r=_mm_rcp_ps(_mm_set1_ps(length));
  __m128 inverse=_mm_sub_ps(_mm_add_ps(r,r),_mm_mul_ps(_mm_mul_ps(_mm_set1_ps(length),r),r));
  float axis[4],tilt[4],combined[4];_mm_storeu_ps(axis,_mm_mul_ps(v,inverse));
  float clamped=ssx3_native_original_compare_f32(1.0f,length)==SSX3_NUM_LESS?1.0f:length;
  error=axis_quaternion(tilt,axis,source_asin(clamped));if(error)return error;
  ssx3_animation_quaternion_product(combined,tilt,player->orientation);
  memcpy(player->orientation,combined,sizeof combined);
 }
 error=ssx3_player_update_transform(player,refinement,half);if(error)return error;
 /* 2593C projects the Player's live second pose axis onto the contact
  * plane, normalizes with the original RSQRTPS stages, then crosses it. */
 __m128 n=_mm_loadu_ps(normal),axis=_mm_loadu_ps(player->transform+4);
 _mm_storeu_ps(player->surface_normal,n);
 __m128 dot=_mm_mul_ps(axis,n);dot=_mm_add_ps(dot,_mm_shuffle_ps(dot,dot,0xb1));
 dot=_mm_add_ps(dot,_mm_shuffle_ps(dot,dot,0x4e));
 __m128 tangent=_mm_sub_ps(axis,_mm_mul_ps(n,dot));
 __m128 sq=_mm_mul_ps(tangent,tangent);sq=_mm_add_ps(sq,_mm_shuffle_ps(sq,sq,0xb1));
 sq=_mm_add_ps(sq,_mm_shuffle_ps(sq,sq,0x4e));
 __m128 inv=_mm_rsqrt_ps(sq);
 __m128 factor=_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(refinement),
  _mm_mul_ps(_mm_mul_ps(sq,inv),inv)),inv),_mm_loadu_ps(half));
 tangent=_mm_mul_ps(factor,tangent);_mm_storeu_ps(player->surface_tangent,tangent);
 __m128 cross=_mm_mul_ps(n,_mm_shuffle_ps(tangent,tangent,0xc9));
 cross=_mm_sub_ps(_mm_shuffle_ps(cross,cross,0xc9),
  _mm_mul_ps(_mm_shuffle_ps(n,n,0xd2),_mm_shuffle_ps(tangent,tangent,0xc9)));
 _mm_storeu_ps(player->surface_lateral,cross);return 0;
}

int ssx3_player_compose_placement_pose(struct ssx3_player *player,
 struct ssx3_menu_mesh_scene *scene,const struct ssx3_render_world *world,int32_t physics_submode)
{
 if(!player||physics_submode!=player->physics.submode)return EINVAL;
 return ssx3_player_compose_pose(player,scene,world);
}

int ssx3_player_place_geometry(struct ssx3_player *player,struct ssx3_player_world_owner *world,
 const float source_position[4],const float direction[4],float lift,float query_radius,
 const float up[4],const float zero[4],const float refinement[4],const float half[4])
{
 if(!player||!world||!source_position||!direction||!up||!zero||!refinement||!half||
    !player->intersect_hints.line||!player->intersect_hints.wall)return EINVAL;
 float position[4],normal[4],start[4],end[4];
 /* 25610 clears both hints before copying position and computing heading. */
 ssx3_player_intersect_hints_reset(&player->intersect_hints);
 memcpy(position,source_position,sizeof position);
 /* FPATAN occurs before the synchronous world query in 25610. */
 float heading=ssx3_action_atan2(direction[1],direction[0]);
 player->collision_object_keys[0]=-1; /* Source Player +614. */
 memcpy(normal,up,sizeof normal);
 enum ssx3_numeric_order lift_order=ssx3_native_original_compare_f32(lift,0.0f);
 int error=0;
 if(lift_order!=SSX3_NUM_LESS&&lift_order!=SSX3_NUM_UNORDERED){
  __m128 upv=_mm_loadu_ps(up),p=_mm_loadu_ps(position);
  _mm_storeu_ps(start,_mm_add_ps(p,_mm_mul_ps(upv,_mm_set1_ps(-7000.0f))));
  _mm_storeu_ps(end,_mm_add_ps(p,_mm_mul_ps(upv,_mm_set1_ps(200.0f))));
  struct ssx3_player_placement_shape shape;
  error=ssx3_player_placement_shape_init(&shape,start,end,query_radius,2);if(error)return error;
  struct ssx3_world_contact contact;float result;
  error=ssx3_player_world_placement(world,&shape,&contact,&result);if(error)return error;
  enum ssx3_numeric_order hit=ssx3_native_original_compare_f32(result,0.0f);
  if(hit!=SSX3_NUM_LESS&&hit!=SSX3_NUM_UNORDERED){
   memcpy(position,contact.point,sizeof position);memcpy(normal,contact.normal,sizeof normal);
  }
  /* 257B2 adds the actual lift along the process up vector after the query. */
  _mm_storeu_ps(position,_mm_add_ps(_mm_loadu_ps(position),_mm_mul_ps(upv,_mm_set1_ps(lift))));
 }
 error=ssx3_player_place_orientation(player,position,heading,normal,up,refinement,half);
 if(error)return error;
 /* Source 25610 publishes these live fields before RiderAnim and 24630.
  * The zero vector is the real process constant, not an invented pose. */
 memcpy(player->velocity,zero,sizeof player->velocity);
 player->surface_material_index=0;player->vertical_speed=0.0f;player->surface_plane_offset_4b4=0.0f;
 memcpy(player->surface_contact_position,player->motion.position,sizeof player->surface_contact_position);
 /* Real zero stores in 25610 precede the submode-13 24630 call. */
 ssx3_player_channels_reset(player->channels);
 player->rotation_348=player->rotation_34c=0.0f;
 player->pose_feet_weight_384=1.0f;player->pose_twist_lift_388=0.0f;
 player->camera_scalar_368=0.0f;
 player->animation_state_398=0;
 return 0;
}

int ssx3_player_spawn_geometry_after_hints(struct ssx3_player *player,
 const struct ssx3_player_track_data *data,struct ssx3_player_world_owner *world,
 float service_scale,float query_radius,const float up[4],const float zero[4],const float refinement[4],const float half[4])
{
 if(!player||!data||!world||!up||!zero||!refinement||!half)return EINVAL;
 const struct ssx3_player_track_spawn *spawn=ssx3_player_track_find(data,1,player->selection_index);
 if(!spawn)return ENODATA;
 /* 2C580 returns its retained PC24 expression; 35630 stores it to F32. */
 double offset=ssx3_native_pc24_mul_pair_extended(service_scale,90.0f);
 float distance=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(offset,90.0f));
 __m128 d=_mm_set_ps(0.0f,spawn->direction[2],spawn->direction[1],spawn->direction[0]);
 __m128 p=_mm_set_ps(1.0f,spawn->position[2],spawn->position[1],spawn->position[0]);
 float position[4],direction[4];_mm_storeu_ps(direction,d);
 _mm_storeu_ps(position,_mm_add_ps(p,_mm_mul_ps(d,_mm_set1_ps(distance))));
 return ssx3_player_place_geometry(player,world,position,direction,0.0f,query_radius,up,zero,refinement,half);
}

int ssx3_player_course_geometry(struct ssx3_player *player,const struct ssx3_player_track_data *data,
 struct ssx3_player_world_owner *world,const struct ssx3_player_reset_route *route,float service_scale,
 float special_lift,float query_radius,const float up[4],const float zero[4],
 const float refinement[4],const float half[4])
{
 if(!player||!data||!world||!route||!up||!zero||!refinement||!half)return EINVAL;
 int group,index;float lift;
 if(route->kind==SSX3_PLAYER_RESET_SPECIAL){group=2;index=player->selection_index;lift=special_lift;}
 else if(route->kind==SSX3_PLAYER_RESET_COURSE){group=route->spawn_group;index=route->spawn_player;lift=0.0f;}
 else return EINVAL;
 if(index<0)return EINVAL;
 const struct ssx3_player_track_spawn *spawn=ssx3_player_track_find(data,group,index);
 if(!spawn)return ENODATA;
 float position[4]={spawn->position[0],spawn->position[1],spawn->position[2],1.0f};
 float direction[4]={spawn->direction[0],spawn->direction[1],spawn->direction[2],
                     route->kind==SSX3_PLAYER_RESET_SPECIAL?0.0f:1.0f};
 if(route->kind==SSX3_PLAYER_RESET_SPECIAL){
  double offset=ssx3_native_pc24_mul_pair_extended(service_scale,90.0f);
  float distance=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(offset,90.0f));
  _mm_storeu_ps(position,_mm_add_ps(_mm_loadu_ps(position),_mm_mul_ps(_mm_loadu_ps(direction),_mm_set1_ps(distance))));
 }
 return ssx3_player_place_geometry(player,world,position,direction,lift,query_radius,up,zero,refinement,half);
}

int ssx3_player_spawn_animation(struct ssx3_player *player,struct ssx3_animation_process *process,
 const struct ssx3_menu_animation_catalog *catalog,struct ssx3_game_random *random,
 uint32_t selection,const float identity[8],const float origin[4],const float up[4])
{
 if(!player||!process||!catalog||!random||!identity||!origin||!up||
    !player->load_prefix.animation.animation)return EINVAL;
 struct ssx3_menu_animation_owner *anim=player->load_prefix.animation.animation;
 player->current_stance=player->spawn_stance;
 ssx3_menu_animation_owner_reset(anim,identity);
 anim->transform_enabled=player->current_stance;
 memcpy(anim->transform,origin,4*sizeof(float));
 float angle=player->current_stance?0x1.921fb6p+1f:0.0f;
 int error=axis_quaternion(anim->transform+4,up,ssx3_native_original_negate_f32(angle));
 if(error)return error;
 error=ssx3_player_initial_animation_select(&player->load_prefix.animation,process,catalog,random,
  player->load_prefix.character_mask,selection,identity);if(error)return error;
 enum ssx3_menu_animation_eval_result evaluated=ssx3_menu_animation_evaluate(anim);
 if(evaluated!=SSX3_MENU_ANIMATION_EVAL_OK)return ssx3_menu_animation_eval_error(anim,evaluated,EIO,EIO);
 /* 1F0B0 calls 20E4F0(1, Player +AC5), followed by RiderAnim's 20E2E0. */
 return ssx3_player_animation_update(anim,process,catalog,random,player->load_prefix.character_mask,
                                     player->animation_filter,1.0f,identity,player);
}

int ssx3_player_finish_placement_pose(struct ssx3_player *player,
 struct ssx3_menu_mesh_scene *scene,const struct ssx3_render_world *world,int32_t physics_submode,
 struct ssx3_course_progress *course_progress)
{
 if(!player||!scene||!world||!course_progress||!player->player_class||
    !player->player_class->reset_after_placement)return EINVAL;
 int error=ssx3_player_compose_placement_pose(player,scene,world,physics_submode);if(error)return error;
 if(!ssx3_menu_scene_update_pose_matrices(scene))return scene->pose_error?scene->pose_error:EIO;
 ssx3_player_update_bounds(&player->motion,player->bounds_center,player->transform,
  player->transform+4,player->transform+8,NULL);
 struct ssx3_scene_spatial_box box;
 memcpy(box.minimum,player->motion.pose_460,16);memcpy(box.maximum,player->motion.pose_470,16);
 error=ssx3_player_nearby_refresh(&player->nearby,&box);if(error)return error;
 int32_t hips=player->load_prefix.binding.hips;
 if(hips<0||(size_t)hips>=scene->pose_count||!scene->bone_transforms)return ENODATA;
 error=ssx3_player_nearby_select_lights(&player->nearby,scene->bone_transforms[hips],player->load_prefix.lights);
 if(error)return error;
 /* 25610 calls 9D5C0 and then the actual concrete Player virtual +3C. */
 error=ssx3_course_progress_mark_dirty(course_progress,player->selection_index);
 if(error)return error;
 player->player_class->reset_after_placement(player);return 0;
}

int ssx3_player_rejoin_pose(struct ssx3_player *p,struct ssx3_menu_mesh_scene *scene,const struct ssx3_render_world *world)
{
 if(!p||!scene||!world||!scene->ready||!p->physics.constructed||p->load_state!=7)return EINVAL;
 if(p->load_error)return p->load_error;if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 if(p->load_reset_pending||p->reset.running||p->reset.aborting)return EBUSY;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||a->scene!=scene||!scene->bone_transforms||!p->motion.rider)return ENODATA;
 if(!p->effect_owner_active&&scene->pose_pending)return EBUSY;
 int e=ssx3_menu_scene_physics_cut(scene);if(e)return e;
 if(!p->effect_owner_active){
  enum ssx3_menu_animation_eval_result result=ssx3_menu_animation_evaluate_filtered(a,p->animation_filter);
  if(result!=SSX3_MENU_ANIMATION_EVAL_OK)return ssx3_menu_animation_eval_error(a,result,EIO,ENOTSUP);
  e=ssx3_player_compose_pose(p,scene,world);if(e)return e;
 }
 if(!ssx3_menu_scene_update_pose_matrices(scene))return scene->pose_error?scene->pose_error:EIO;
 return ssx3_player_rider_collision_refresh(&p->motion);
}

int ssx3_player_initial_physics_enter_six(struct ssx3_player *player,
 struct ssx3_animation_process *process,const struct ssx3_menu_animation_catalog *catalog,
 struct ssx3_game_random *random,const float identity[8],const float origin[4],const float up[4])
{
 if(!player||player->physics.mode!=3||player->physics.submode!=13)return EINVAL;
 return ssx3_player_start_physics_enter(player,process,catalog,random,identity,origin,up);
}

int ssx3_player_prepare_spawn_stance(struct ssx3_player *player,const struct ssx3_character_process *characters)
{
 if(!player||!characters||player->selection_index<0)return EINVAL;
 return ssx3_player_service_stance(characters,(unsigned)player->selection_index,&player->spawn_stance);
}
