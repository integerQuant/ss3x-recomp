#include "native_player_manager_frame.h"
#include "native_player_manager_state3_pose_frame.h"
#include "native_player_manager_state3_animation.h"
#include "native_player_manager.h"
#include "native_player_owner.h"
#include "native_player_reset.h"
#include "native_player_physics_frame.h"
#include "native_menu_animation_update.h"
#include "native_menu_animation_owner.h"
#include "native_menu_scene_lifetime.h"
#include "native_menu_mesh_scene.h"
#include "native_mesh_hierarchy_asset.h"
#include "native_menu_scene_pose.h"
#include "native_gameplay_owner.h"
#include "native_renderer_numeric.h"
#include <xmmintrin.h>
#include "native_renderer_owner.h"
#include <errno.h>
#include <string.h>

/* 20BD30 translates each real scene group's live world pose and matrices. */
static int translate_scene(struct ssx3_menu_mesh_scene *scene,const float delta[4])
{
 if(!scene||!scene->groups||!scene->bone_transforms||!scene->pose_current||!scene->scaled_pose)return ENODATA;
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
/* Preserve Source's phase-major order: both 1F390, both 1F3A0, then
 * both 24CC0. Any native failure latches the continuation, since replaying
 * an already-consumed animation callback would advance the real nodes twice. */
int ssx3_player_manager_state3_through_pose(struct ssx3_player_manager *m,int *completed)
{
 if(!m||!completed||!m->constructed)return EINVAL;*completed=0;
 if(m->populated_init.stage||m->mission_construct.stage)return EBUSY;
 if(ssx3_player_manager_cancellation_busy(m))return EBUSY;
 if(m->state3_pose_frame.error)return m->state3_pose_frame.error;
 if(!m->state3_pose_frame.stage)m->state3_pose_frame.stage=1;
 if(m->state3_pose_frame.stage==1){int done=0;int e=ssx3_player_manager_state3_through_animation(m,&done);
  if(done)m->state3_pose_frame.stage=2;if(e){m->state3_pose_frame.error=e;return e;}if(!done)return EBUSY;}
 while(m->state3_pose_frame.stage<=6){
  while(m->state3_pose_frame.index<ssx3_player_manager_frame_count(m)){unsigned i=m->state3_pose_frame.index;
   struct ssx3_player *p=ssx3_player_manager_frame_player(m,i);
   if(!ssx3_player_manager_frame_owns(m,i,p)){m->state3_pose_frame.error=ENODATA;return ENODATA;}
   struct ssx3_player_reset_services s={0};int e=ssx3_player_manager_course_reset_inputs(m,&s);
   if(!e&&m->state3_pose_frame.stage==2)e=ssx3_player_physics_first_phase(p,&s);
   if(!e&&m->state3_pose_frame.stage==3&&!p->effect_owner_active){
    if(!p->load_prefix.animation.animation||!s.render_world)e=ENODATA;
    else e=ssx3_player_animation_update(p->load_prefix.animation.animation,s.animations,s.catalog,s.random,
     p->load_prefix.character_mask,p->animation_filter,p->reset.value_36c,s.render_world->identity_transform,p);
   }
   if(!e&&m->state3_pose_frame.stage==4&&!p->effect_owner_active){
    struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
    if(!scene||!s.render_world)e=ENODATA;else e=ssx3_player_compose_pose(p,scene,s.render_world);
   }
   if(!e&&m->state3_pose_frame.stage==5){ /* 1F3C0: 2FEC0 then 20BD30. */
    e=ssx3_player_physics_second_phase(p,&s);
    if(!e){
     if(!s.render_world)e=ENODATA;
     else {int differs=0;for(unsigned k=0;k<4;k++)
      if(ssx3_native_original_compare_f32(p->motion.position_990[k],s.render_world->particle_zero_37e0a0[k])!=SSX3_NUM_EQUAL)differs=1;
      if(differs)e=translate_scene(ssx3_menu_scene_lifetime_scene(p->scene_lifetime),p->motion.position_990);
     }
    }
   }
   if(!e&&m->state3_pose_frame.stage==6){ /* 1F430 -> 20BC20. */
    struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
    if(!scene)e=ENODATA;else if(!ssx3_menu_scene_update_pose_matrices(scene))e=EIO;
   }
   if(e){m->state3_pose_frame.error=e;return e;}++m->state3_pose_frame.index;
  }
  ++m->state3_pose_frame.stage;m->state3_pose_frame.index=0;
 }
 while(m->state3_pose_frame.index<ssx3_player_manager_frame_count(m)){
  unsigned i=m->state3_pose_frame.index;struct ssx3_player *p=ssx3_player_manager_frame_player(m,i);
  if(!ssx3_player_manager_frame_owns(m,i,p)){m->state3_pose_frame.error=ENODATA;return ENODATA;}
  int e=ssx3_player_nearby_complete(&p->nearby,m->gameplay->dynamic_objects);if(e){m->state3_pose_frame.error=e;return e;}
  ++m->state3_pose_frame.index;
 }
 memset(&m->state3_pose_frame,0,sizeof m->state3_pose_frame);*completed=1;return 0;
}
int ssx3_player_manager_state3_through_pose_abort_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m)return EINVAL;
 struct ssx3_runtime_cancel *c=&m->cancellations.pose;
 ssx3_runtime_cancel_begin(c,m->state3_pose_frame.error);
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_state3_through_animation_abort_continue(m,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);}
 for(unsigned i=0;i<6;i++){struct ssx3_player *player=m->players[i];
  if(player&&player->manager_owner==m&&player->nearby.functional_active){
   if(!m->gameplay)return ssx3_runtime_cancel_pending(c,out,ENODATA);
   int e=ssx3_player_nearby_complete(&player->nearby,m->gameplay->dynamic_objects);
   ssx3_runtime_cancel_cleanup(c,e);
   if(e)return ssx3_runtime_cancel_pending(c,out,e);
  }
 }
 memset(&m->state3_pose_frame,0,sizeof m->state3_pose_frame);
 return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_manager_state3_through_pose_abort(struct ssx3_player_manager *m)
{
 if(!m||!m->state3_pose_frame.stage)return EINVAL;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_player_manager_state3_through_pose_abort_continue(m,&out);return out.operation_error?out.operation_error:e;
}
