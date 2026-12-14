#include "player/physics/step.h"
#include "player/manager/frame.h"
#include "player/manager/preframe24.h"
#include "player/manager/state3_prefix.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "player/state/lifecycle.h"
#include "scripts/player/player_script.h"
#include "player/state/reset.h"
#include "physics/triggers/placement_shape.h"
#include "physics/contacts/nearby_impact.h"
#include "physics/world/world_contact.h"
#include "player/spray/spray.h"
#include "rendering/renderer/grid_cache.h"
#include <xmmintrin.h>
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "gameplay/course/course_input.h"
#include "services/process/game_process_context.h"
#include "scene/lighting/region.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>

/* 237D0: source placement and contact response. Each step uses the actual
 * retained nearby set and the live Script/Scene/Physics owners. */
static float projection_dot(__m128 a,__m128 b)
{__m128 v=_mm_mul_ps(a,b);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));return _mm_cvtss_f32(_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e)));}
static float projection_length(__m128 a)
{return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(projection_dot(a,a))));}
static int effect_projection(struct ssx3_player_manager *m,struct ssx3_player *p)
{
 struct ssx3_player_script *script=NULL;int e=ssx3_player_script_owned(p,&script);if(e)return e;
 struct ssx3_player_reset_services s={0};e=ssx3_player_manager_course_reset_inputs(m,&s);if(e)return e;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 if(!scene||!s.world||!s.render_world)return ENODATA;
 const float *origin=p->motion.position;
 if(p->effect_flag_aac){int32_t bone=p->load_prefix.binding.board_root;
  if(bone<0||(size_t)bone>=scene->pose_count||!scene->bone_transforms)return ENODATA;
  origin=scene->bone_transforms[bone];}
 float speed=projection_length(_mm_loadu_ps(p->velocity));
 double offset=ssx3_native_pc24_mul_pair_extended(scene->scale[0],p->channels[SSX3_PLAYER_BEND_260].current);
 float side=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(offset,45.0f));
 __m128 old_normal=_mm_loadu_ps(p->surface_normal);
 __m128 center=_mm_add_ps(_mm_loadu_ps(origin),_mm_mul_ps(_mm_loadu_ps(p->surface_lateral),_mm_set1_ps(side)));
 float start[4],end[4];_mm_storeu_ps(start,_mm_add_ps(center,_mm_mul_ps(old_normal,_mm_set1_ps(-100.0f))));
 _mm_storeu_ps(end,_mm_add_ps(center,_mm_mul_ps(old_normal,_mm_set1_ps(200.0f))));
 struct ssx3_player_placement_shape shape;e=ssx3_player_placement_shape_init(&shape,start,end,0.5f,2);if(e)return e;
 struct ssx3_world_contact hit;int found=0;
 e=ssx3_player_nearby_select_placement(&p->nearby,&shape,s.world,NULL,&hit,&found);if(e)return e;
 float fraction=found?hit.distance:-1.0f;
 enum ssx3_numeric_order fraction_order=ssx3_native_original_compare_f32(fraction,0.0f);
 memcpy(p->surface_previous_normal,p->surface_normal,sizeof p->surface_normal);
 if(found&&fraction_order==SSX3_NUM_GREATER&&hit.patch){
  p->surface_patch_key=(int32_t)hit.patch->resource_key;
  memcpy(p->surface_patch_coordinates,hit.coordinates,sizeof p->surface_patch_coordinates);
  p->surface_patch_flags=(uint16_t)(hit.patch->spatial.kind>>16);
 }else p->surface_patch_key=-1;
 if(!found||fraction_order==SSX3_NUM_LESS){
  p->effect_flag_aad=0;memcpy(p->surface_normal,s.render_world->unit_axes[2],sizeof p->surface_normal);
  memcpy(p->reset.vector_430,s.render_world->particle_zero_37e0a0,sizeof p->reset.vector_430);
  p->surface_material_index=0;p->ground_sound_turn_720=0.0f;p->ground_sound_pressure_728=0.0f;p->vertical_speed=0.0f;
 }else{
  if(p->effect_flag_aac&&!p->effect_flag_aad){int accepted=0;
   float strength=projection_length(_mm_loadu_ps(hit.auxiliary0));
   e=ssx3_player_spray_impact(&p->physics.effects.spray,p,hit.point,hit.normal,strength,hit.material,0,&accepted);if(e)return e;
  }
  p->effect_flag_aad=1;p->surface_material_index=hit.material==-1?0:hit.material;
  memcpy(p->surface_normal,hit.normal,sizeof p->surface_normal);
  memcpy(p->surface_contact_position,hit.point,sizeof p->surface_contact_position);
  memcpy(p->reset.vector_430,hit.auxiliary0,sizeof p->reset.vector_430);
  p->surface_plane_offset_4b4=projection_dot(_mm_sub_ps(center,_mm_loadu_ps(hit.point)),_mm_loadu_ps(hit.normal));
  float previous;memcpy(&previous,&script->event_state_ab0,sizeof previous);
  float diff=ssx3_native_original_sub_f32(previous,speed);p->ground_sound_turn_720=0.0f;
  if(ssx3_native_original_compare_f32(diff,0.0f)==SSX3_NUM_LESS){
   float value=ssx3_native_original_mul_f32(diff,-0x1.d7dbf6p-9f);
   p->ground_sound_turn_720=ssx3_native_original_compare_f32(value,1.0f)==SSX3_NUM_GREATER?1.0f:value;
  }
  float value=ssx3_native_original_mul_f32(speed,0x1.797cc4p-11f);
  p->vertical_speed=ssx3_native_original_compare_f32(value,1.0f)==SSX3_NUM_GREATER?1.0f:value;
  p->ground_sound_pressure_728=0.3f;
 }
 __m128 normal=_mm_loadu_ps(p->surface_normal),forward=_mm_loadu_ps(p->transform+4);
 __m128 tangent=_mm_sub_ps(forward,_mm_mul_ps(normal,_mm_set1_ps(projection_dot(forward,normal))));
 __m128 q=_mm_mul_ps(tangent,tangent);q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));
 __m128 root=_mm_rsqrt_ps(q),factor=_mm_sub_ps(_mm_loadu_ps(s.render_world->normalization_refinement),_mm_mul_ps(_mm_mul_ps(q,root),root));
 tangent=_mm_mul_ps(_mm_mul_ps(_mm_mul_ps(factor,root),_mm_loadu_ps(s.render_world->normalization_half)),tangent);
 _mm_storeu_ps(p->surface_tangent,tangent);
 __m128 shuffled=_mm_shuffle_ps(tangent,tangent,0xc9),cross=_mm_mul_ps(normal,shuffled);
 cross=_mm_sub_ps(_mm_shuffle_ps(cross,cross,0xc9),_mm_mul_ps(shuffled,_mm_shuffle_ps(normal,normal,0xd2)));
 _mm_storeu_ps(p->surface_lateral,cross);
 p->ground_sound_side_724=0.0f;memcpy(&script->event_state_ab0,&speed,sizeof speed);return 0;
}

/* 24BA0, one Player at a time in the actual Manager-selected Human order. */
static int update_player(struct ssx3_player_manager *m,struct ssx3_player *p,const struct ssx3_player_step *owner)
{
 struct ssx3_native_gameplay_state *g=m->gameplay;
 if(!p||p->manager_owner!=m||p->load_state!=7||p->load_reset_pending||!g||!g->world||!g->world->render)return ENODATA;
 if(!p->nearby.scene||p->nearby.scene!=&g->world->spatial)return ENODATA;
 if(m->state3_preframe.phase==0){p->frame_flag_45c=0;p->frame_flag_a64=0;m->state3_preframe.phase=1;}
 if(m->state3_preframe.phase==1){
  int32_t tick;memcpy(&tick,&m->tick,4);
  int refresh=tick%3==p->selection_index%3;
  if(!refresh&&p->nearby.revision!=p->nearby.scene->revision)refresh=1;
  if(!refresh){int32_t mode=0;int e=ssx3_native_gameplay_course_input_mode(g,&mode);if(e)return e;
   if(mode==1||mode==3)refresh=1;}
  struct ssx3_scene_spatial_box bounds;
  memcpy(bounds.minimum,p->motion.pose_460,16);memcpy(bounds.maximum,p->motion.pose_470,16);
  struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
  int32_t hips=p->load_prefix.binding.hips;
  if(!scene||!scene->bone_transforms||hips<0||(size_t)hips>=scene->pose_count)return ENODATA;
  int fresh=owner&&owner->fresh_queries;
  if(refresh&&!fresh){int e=ssx3_player_nearby_refresh(&p->nearby,&bounds);if(e)return e;}
  int rebuilt=0,e=0;
  if(fresh){e=ssx3_player_nearby_begin_fresh(&p->nearby,g->dynamic_objects,&bounds);rebuilt=!e;}
  else e=ssx3_player_nearby_begin(&p->nearby,g->dynamic_objects,&bounds,&rebuilt);
  if(e)return e;
  if(refresh||rebuilt){
   e=ssx3_player_nearby_select_lights(&p->nearby,scene->bone_transforms[hips],p->load_prefix.lights);if(e)return e;
  }
  m->state3_preframe.phase=2;
 }
 if(m->state3_preframe.phase==2){
  if(p->effect_owner_active){int e=effect_projection(m,p);if(e)return e;}
  m->state3_preframe.phase=3;
 }
 if(m->state3_preframe.phase==3){
  memcpy(p->motion.position_990,g->world->render->particle_zero_37e0a0,sizeof p->motion.position_990);
  /* +9F0 is the retained contact object; preserve its other payload. */
  int e=0;
  if(p->impact_publication.notification_error)e=p->impact_publication.notification_error;
  else if(owner)e=ssx3_player_impact_step_begin_ordered(&p->impact_publication,m,owner->contact_sequence,m->state3_preframe.index);
  else if(p->impact_publication.first||p->impact_publication.step_open||
   (p->impact_publication.sealed&&ssx3_player_impact_pending(&p->impact_publication)))e=EBUSY;
  else e=ssx3_player_impact_clear(&p->impact_publication);
  if(e)return e;
  p->collision_object_keys[0]=-1;m->state3_preframe.phase=4;
 }
 if(m->state3_preframe.phase==4){int e=ssx3_player_update_speed_limit(p);if(e)return e;m->state3_preframe.phase=5;}
 if(m->state3_preframe.phase==5){
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
  if(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER){
   float seconds=owner?owner->time.seconds:0x1.111112p-6f;
   p->contact_elapsed_4d0=ssx3_native_original_add_f32(p->contact_elapsed_4d0,seconds);
  }
  m->state3_preframe.phase=0;return 0;
 }
 return EINVAL;
}
int ssx3_player_manager_state3_preframe24(struct ssx3_player_manager *m,int *completed)
{return ssx3_player_manager_state3_preframe24_owned(m,completed,NULL);}
int ssx3_player_manager_state3_preframe24_owned(struct ssx3_player_manager *m,int *completed,const struct ssx3_player_step *owner)
{
 if(!m||!completed||!m->constructed||!m->gameplay||!m->gameplay->process)return EINVAL;*completed=0;
 if(ssx3_player_step_admit(m,owner))return EBUSY;
 if(m->populated_init.stage||m->mission_construct.stage)return EBUSY;
 if(ssx3_player_manager_cancellation_busy(m))return EBUSY;
 struct ssx3_native_gameplay_state *g=m->gameplay;
 if(m->state3_preframe.error)return m->state3_preframe.error;
 if(!m->state3_preframe.stage){
  if(!m->frame.active&&(!g->state_service.current_present||g->state_service.current!=3||g->state_service.entry_incomplete||
     g->process->game_mode.selection.session!=1||g->process->game_mode.selection.category!=3||g->process->game_mode.selection.event!=1||
     m->player_count!=2||m->human_count!=2||m->computer_count||m->computer_actor_count||m->mission_count))return ENOTSUP;
  m->state3_preframe.stage=1;
 }
 if(!m->frame.active&&(!g->state_service.current_present||g->state_service.current!=3||g->state_service.entry_incomplete||
    g->process->game_mode.selection.session!=1||g->process->game_mode.selection.category!=3||g->process->game_mode.selection.event!=1))return EBUSY;
 if(m->state3_preframe.stage==1){int done=0;int e=ssx3_player_manager_state3_prefix_owned(m,&done,owner);
  if(done)m->state3_preframe.stage=2;if(e){m->state3_preframe.error=e;return e;}if(!done)return EBUSY;}
 if(m->state3_preframe.stage==2){
  /* Source's paused branch calls 24B70, not 24BA0. */
  if(g->process->camera.frame_flags&1u){m->state3_preframe.error=ENOTSUP;return ENOTSUP;}
  m->state3_preframe.stage=3;
 }
 if(m->state3_preframe.stage==3){
  while(m->state3_preframe.index<ssx3_player_manager_frame_count(m)){unsigned i=m->state3_preframe.index;
   if(!ssx3_player_manager_frame_owns(m,i,ssx3_player_manager_frame_player(m,i))){m->state3_preframe.error=ENODATA;return ENODATA;}
   int e=update_player(m,ssx3_player_manager_frame_player(m,i),owner);if(e){m->state3_preframe.error=e;return e;}
   ++m->state3_preframe.index;
  }
  m->state3_preframe.stage=0;m->state3_preframe.index=0;*completed=1;
 }
 return 0;
}
int ssx3_player_manager_state3_preframe24_abort_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{return ssx3_player_manager_state3_preframe24_abort_continue_owned(m,out,NULL);}
int ssx3_player_manager_state3_preframe24_abort_continue_owned(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out,const struct ssx3_player_step *owner)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m)return EINVAL;
 if(ssx3_player_step_admit(m,owner))return EBUSY;
 struct ssx3_runtime_cancel *c=&m->cancellations.preframe;
 ssx3_runtime_cancel_begin(c,m->state3_preframe.error);
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_state3_prefix_abort_continue_owned(m,&child,owner);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);}
 for(unsigned i=0;i<6;i++){struct ssx3_player *player=m->players[i];
  if(player&&player->manager_owner==m&&player->nearby.functional_active){
   if(!m->gameplay)return ssx3_runtime_cancel_pending(c,out,ENODATA);
   int e=ssx3_player_nearby_complete(&player->nearby,m->gameplay->dynamic_objects);
   ssx3_runtime_cancel_cleanup(c,e);
   if(e)return ssx3_runtime_cancel_pending(c,out,e);
  }
  if(player&&player->manager_owner==m){int e=ssx3_player_impact_clear(&player->impact_publication);
   ssx3_runtime_cancel_cleanup(c,e);if(e)return ssx3_runtime_cancel_pending(c,out,e);}
 }
 memset(&m->state3_preframe,0,sizeof m->state3_preframe);
 return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_manager_state3_preframe24_abort(struct ssx3_player_manager *m)
{
 if(!m||!m->state3_preframe.stage)return EINVAL;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_player_manager_state3_preframe24_abort_continue(m,&out);return out.operation_error?out.operation_error:e;
}
