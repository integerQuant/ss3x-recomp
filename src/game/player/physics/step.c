#include "player/manager/frame.h"
#include "player/physics/step.h"
#include "player/manager/state3_animation.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "player/state/reset.h"
#include "physics/control/physics_frame.h"
#include "frontend/animation/update.h"
#include "frontend/animation/owner.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include "scene/mesh/hierarchy_asset.h"
#include "frontend/scenes/scene_pose.h"
#include "gameplay/session/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "platform/common/frame_profile.h"
#include <xmmintrin.h>
#include "rendering/renderer/owner.h"
#include <errno.h>
#include <string.h>


static int translate_scene(struct ssx3_menu_mesh_scene *scene,const float delta[4])
{
 if(!scene||!scene->groups||!scene->bone_transforms||!scene->pose_current||!scene->scaled_pose)return ENODATA;
 scene->pose_pending=1;
 for(size_t g=0;g<scene->group_count;g++){
  const struct ssx3_menu_mesh_scene_group *group=&scene->groups[g];
  if(!group->hierarchy||group->first_matrix>scene->pose_count||group->hierarchy->count>scene->pose_count-group->first_matrix)return ENODATA;
  for(size_t j=0;j<group->hierarchy->count;j++){
   size_t i=group->first_matrix+j;__m128 v=_mm_loadu_ps(delta);
   _mm_storeu_ps(scene->bone_transforms[i],_mm_add_ps(_mm_loadu_ps(scene->bone_transforms[i]),v));
   _mm_storeu_ps(scene->pose_current[i]+12,_mm_add_ps(_mm_loadu_ps(scene->pose_current[i]+12),v));
   _mm_storeu_ps(scene->scaled_pose[i]+12,_mm_add_ps(_mm_loadu_ps(scene->scaled_pose[i]+12),v));
  }
 }
 return 0;
}
int ssx3_player_step_admit(const struct ssx3_player_manager *m,const struct ssx3_player_step *owner)
{
 if(!m)return EINVAL;if(m->contact_dispatching)return EBUSY;
 if(!m->state3_pose_frame.stage){
  if(m->state3_pose_frame.executing)return owner==&m->state3_pose_frame?0:EBUSY;
  return owner||m->cancellations.pose.active?EBUSY:0;
 }
 return owner==&m->state3_pose_frame&&owner->executing?0:EBUSY;
}
int ssx3_player_step_bind(struct ssx3_player_manager *m)
{
 if(!m||m->state3_pose_frame.stage)return EINVAL;
 struct ssx3_player_step *step=&m->state3_pose_frame;
 if(step->executing||m->contact_dispatching||m->cancellations.pose.active||m->state3_prefix_stage||m->state3_prefix_error||m->state3_preframe.stage||m->state3_preframe.error||
    m->state3_input.stage||m->state3_input.error||m->state3_control.stage||m->state3_control.error||
    m->state3_animation.stage||m->state3_animation.error)return EBUSY;
 for(unsigned i=0;i<6;i++)if(step->inputs[i].binding||step->inputs[i].snapshot)return EBUSY;
 for(unsigned i=0;i<6;i++)if(step->poses[i].pose||step->pose_scenes[i])return EBUSY;
 unsigned count=ssx3_player_manager_frame_count(m);
 if(count>6)return ERANGE;
 for(unsigned i=0;i<count;i++){
  struct ssx3_player *p=ssx3_player_manager_frame_player(m,i);
  if(!ssx3_player_manager_frame_owns(m,i,p))return ENODATA;
 }
 for(unsigned i=0;i<6;i++)if(m->players[i]&&ssx3_player_impact_pending(&m->players[i]->impact_publication)){
  unsigned found=0;for(unsigned j=0;j<count;j++)if(ssx3_player_manager_frame_player(m,j)==m->players[i])found=1;
  if(!found)return EBUSY;
 }
 if(m->contact_sequence==UINT64_MAX)return EOVERFLOW;
 if(m->physics_steps==UINT64_MAX||!m->physics_epoch||!m->physics_generation)return EOVERFLOW;
 unsigned rate=m->frame.domain&&m->frame.step_rate?m->frame.step_rate:60;
 if(rate==60&&m->domain_timing.owner)return EBUSY;
 if(rate==90){if(!m->domain_timing.world_ready)return EBUSY;int e=ssx3_player_domain_timing_validate(m,m->domain_timing.cutoff_ns,m->domain_timing.sequence);if(e)return e;}
 int e=ssx3_player_step_time_init(&step->time,rate);if(e)return e;
 if(rate==90){step->cutoff_ns=m->domain_timing.cutoff_ns;step->deadline_sequence=m->domain_timing.sequence;}
 step->stamp=(struct ssx3_native_physics_stamp){m->physics_generation,m->physics_epoch,m->physics_steps+1,step->time.rate,m->tick};
 step->fresh_queries=m->physics_tick_present&&m->last_physics_tick==m->tick;
 step->manager=m;step->tick=m->tick;step->count=count;step->frame_active=m->frame.active;
 for(unsigned i=0;i<count;i++)step->roster[i]=ssx3_player_manager_frame_player(m,i);
 for(unsigned i=0;i<6;i++)step->players[i]=m->players[i];
 for(unsigned i=0;i<2;i++)step->humans[i]=m->humans[i];
 for(unsigned i=0;i<5;i++){step->computers[i]=m->computers[i];step->computer_actors[i]=m->computer_actors[i];}
 step->mission=m->mission_riders[0];step->player_count=m->player_count;step->human_count=m->human_count;
 step->computer_count=m->computer_count;step->computer_actor_count=m->computer_actor_count;step->mission_count=m->mission_count;
 e=ssx3_player_step_inputs_bind(step);
 if(e){memset(step,0,sizeof *step);return e;}
 step->contact_sequence=++m->contact_sequence;
 step->stage=1;return 0;
}
int ssx3_player_step_validate(const struct ssx3_player_manager *m)
{
 if(!m)return EINVAL;
 const struct ssx3_player_step *step=&m->state3_pose_frame;
 int stamp_error=ssx3_native_physics_stamp_validate(&step->stamp);if(stamp_error)return stamp_error;
 if(m->physics_steps==UINT64_MAX||step->stamp.owner!=m->physics_generation||step->stamp.epoch!=m->physics_epoch||
    step->stamp.step!=m->physics_steps+1||step->stamp.rate!=step->time.rate||step->stamp.legacy_tick!=m->tick)return EBUSY;
 struct ssx3_player_step_time expected;
 int e=ssx3_player_step_time_init(&expected,step->time.rate);if(e)return e;
 if(expected.seconds!=step->time.seconds||expected.legacy_frames!=step->time.legacy_frames)return EINVAL;
 if(step->time.rate==90){e=ssx3_player_domain_timing_validate(m,step->cutoff_ns,step->deadline_sequence);if(e)return e;}
 else if(step->cutoff_ns||step->deadline_sequence)return EINVAL;
 if(step->manager!=m||!step->stage||!step->contact_sequence||step->contact_sequence!=m->contact_sequence||step->contact_sequence<=m->contact_completed||step->tick!=m->tick||
    step->frame_active!=m->frame.active||step->count!=ssx3_player_manager_frame_count(m)||step->count>6)return EBUSY;
 if(step->frame_active&&m->frame.tick!=step->tick)return EBUSY;
 if(step->mission!=m->mission_riders[0]||step->player_count!=m->player_count||step->human_count!=m->human_count||
    step->computer_count!=m->computer_count||step->computer_actor_count!=m->computer_actor_count||step->mission_count!=m->mission_count)return EBUSY;
 for(unsigned i=0;i<step->count;i++)
  if(!ssx3_player_manager_frame_owns(m,i,step->roster[i]))return EBUSY;
 for(unsigned i=0;i<6;i++)if(step->players[i]!=m->players[i])return EBUSY;
 for(unsigned i=0;i<2;i++)if(step->humans[i]!=m->humans[i])return EBUSY;
 for(unsigned i=0;i<5;i++)if(step->computers[i]!=m->computers[i]||step->computer_actors[i]!=m->computer_actors[i])return EBUSY;
 return ssx3_player_step_inputs_validate(step);
}
int ssx3_player_step_run(struct ssx3_player_manager *m,int *completed)
{
 if(!m||!completed)return EINVAL;*completed=0;
 if(!m->state3_pose_frame.executing)return EBUSY;
 int validation=ssx3_player_step_validate(m);if(validation)return validation;
 if(m->state3_pose_frame.stage<2||m->state3_pose_frame.stage>7)return EINVAL;
 while(m->state3_pose_frame.stage<=6){
  while(m->state3_pose_frame.index<m->state3_pose_frame.count){unsigned i=m->state3_pose_frame.index;
   struct ssx3_player *p=m->state3_pose_frame.roster[i];
   struct ssx3_menu_pose_anchor *anchor=&m->state3_pose_frame.poses[i].anchor;
   int valid=ssx3_player_step_validate(m);if(valid)return valid;
   struct ssx3_player_reset_services s={0};int e=ssx3_player_manager_course_reset_inputs(m,&s);
   if(!e&&m->state3_pose_frame.stage==2)e=ssx3_player_physics_first_phase(p,&s);
   if(!e&&m->state3_pose_frame.stage==3&&!p->effect_owner_active){
    if(!p->load_prefix.animation.animation||!s.render_world)e=ENODATA;
    else {float delta;
     e=ssx3_player_step_elapsed(&s,p->reset.value_36c,&delta);
     if(!e)e=ssx3_player_animation_update_timed(p->load_prefix.animation.animation,s.animations,s.catalog,s.random,
      p->load_prefix.character_mask,p->animation_filter,p->reset.value_36c,delta,s.render_world->identity_transform,p);
    }
   }
   if(!e&&m->state3_pose_frame.stage==4&&!p->effect_owner_active){
    struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
    if(!scene||!s.render_world)e=ENODATA;else e=ssx3_player_compose_pose(p,scene,s.render_world);
    if(!e){
     memcpy(anchor->position,p->motion.position,sizeof anchor->position);
     memcpy(anchor->orientation,p->orientation,sizeof anchor->orientation);
     anchor->valid=1;anchor->submode=p->physics.submode;anchor->stance=p->current_stance;
     anchor->trick_phase=p->physics.rotation_pose.trick_phase;
     int32_t hips=p->load_prefix.binding.hips;
     if(hips>=0&&(size_t)hips<scene->pose_count)anchor->hips_index_plus_one=(unsigned)hips+1;
     if(!i&&anchor->submode==5&&ssx3_frame_profile_enabled()){
      const struct ssx3_player_rotation_pose *spin=&p->physics.rotation_pose;
      ssx3_frame_profile_log("NATIVE_AIR_SPIN step=%llu state=%d stance=%u goal=%.6f,%.6f angle=%.6f,%.6f offset=%.6f,%.6f\n",
       (unsigned long long)m->state3_pose_frame.stamp.step,(int)spin->state,anchor->stance,spin->angle_goal[1],spin->angle_goal[0],
       spin->angle_current[0],spin->angle_current[1],spin->angle_offset[0],spin->angle_offset[1]);
     }
     const struct ssx3_menu_animation_owner *animation=p->load_prefix.animation.animation;
     if(animation)anchor->clip=animation->current[2];
     if(!i&&animation&&animation->lists&&ssx3_frame_profile_enabled()&&
        (animation->current[1]==0x143u||animation->current[1]==0x144u)){
      const struct ssx3_menu_animation_node *arm=animation->lists[1].head;
      const struct ssx3_native_physics_stamp *stamp=&m->state3_pose_frame.stamp;
      if(arm)ssx3_frame_profile_log("NATIVE_PUNCH_SAMPLE physics=%u step=%llu mode=%d submode=%d arm=%u base=%u time=%.6f charge=%.6f\n",
       stamp->rate,(unsigned long long)stamp->step,p->physics.mode,p->physics.submode,animation->current[1],
       animation->current[0],arm->channel[0].time,p->effect_intensity_3b0);
     }
     anchor->trick_motion=anchor->submode==5&&ssx3_animation_has_trick_motion(s.animations,animation);
     if(!i&&anchor->trick_motion&&ssx3_frame_profile_enabled()){
      const struct ssx3_native_physics_stamp *stamp=&m->state3_pose_frame.stamp;
      for(unsigned list=1;list<=2;list++)
       for(const struct ssx3_menu_animation_node *n=animation->lists[list].head;n;n=n->next)
        ssx3_frame_profile_log("NATIVE_AIR_LAYER physics=%u step=%llu trick=%u list=%u clip=%u time=%.6f gain=%.6f target=%.6f remaining=%.6f\n",
         stamp->rate,(unsigned long long)stamp->step,anchor->trick_phase,list,n->identifier,
         n->channel[0].time,n->gain,n->target_gain,n->transition_remaining);
     }
    }
   }
   if(!e&&m->state3_pose_frame.stage==5){
    e=ssx3_player_physics_second_phase(p,&s);
    if(!e){
     if(!s.render_world)e=ENODATA;
     else {int differs=0;for(unsigned k=0;k<4;k++)
      if(ssx3_native_original_compare_f32(p->motion.position_990[k],s.render_world->particle_zero_37e0a0[k])!=SSX3_NUM_EQUAL)differs=1;
      if(differs){
       e=translate_scene(ssx3_menu_scene_lifetime_scene(p->scene_lifetime),p->motion.position_990);
       if(!e&&anchor->valid)_mm_storeu_ps(anchor->position,_mm_add_ps(_mm_loadu_ps(anchor->position),_mm_loadu_ps(p->motion.position_990)));
      }
     }
    }
   }
   if(!e&&m->state3_pose_frame.stage==6){
    struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
    if(!scene)e=ENODATA;else if(!ssx3_menu_scene_update_pose_matrices(scene))e=scene->pose_error?scene->pose_error:EIO;
    if(!e){
     struct ssx3_menu_pose_anchor composed=*anchor;
     e=ssx3_menu_scene_physics_prepare(scene,&m->state3_pose_frame.stamp,&m->state3_pose_frame.poses[i]);
     if(!e){*anchor=composed;m->state3_pose_frame.pose_scenes[i]=scene;}
    }
   }
   if(e)return e;
   valid=ssx3_player_step_validate(m);if(valid)return valid;
   ++m->state3_pose_frame.index;
  }
  ++m->state3_pose_frame.stage;m->state3_pose_frame.index=0;
 }
 while(m->state3_pose_frame.index<m->state3_pose_frame.count){
  unsigned i=m->state3_pose_frame.index;struct ssx3_player *p=m->state3_pose_frame.roster[i];
  int valid=ssx3_player_step_validate(m);if(valid)return valid;
  int e=ssx3_player_nearby_complete(&p->nearby,m->gameplay->dynamic_objects);if(e)return e;
  e=ssx3_player_impact_step_complete(&p->impact_publication);if(e)return e;
  valid=ssx3_player_step_validate(m);if(valid)return valid;
  ++m->state3_pose_frame.index;
 }
 int e=ssx3_player_step_poses_complete(m);if(e)return e;
 *completed=1;return 0;
}
