#include "player/player_manager_frame.h"
#include "player/player_manager_state3_pose_frame.h"
#include "player/player_manager_state3_animation.h"
#include "player/player_step.h"
#include "player/player_manager.h"
#include "player/player_owner.h"
#include "player/player_reset.h"
#include "physics/player_physics_frame.h"
#include "frontend/menu_animation_update.h"
#include "frontend/menu_animation_owner.h"
#include "frontend/menu_scene_lifetime.h"
#include "frontend/menu_mesh_scene.h"
#include "scene/mesh_hierarchy_asset.h"
#include "frontend/menu_scene_pose.h"
#include "gameplay/gameplay_owner.h"
#include "services/renderer_numeric.h"
#include <xmmintrin.h>
#include "rendering/renderer_owner.h"
#include <errno.h>
#include <string.h>

int ssx3_player_manager_state3_through_pose(struct ssx3_player_manager *m,int *completed)
{
 if(!m||!completed||!m->constructed)return EINVAL;*completed=0;
 if(m->populated_init.stage||m->mission_construct.stage)return EBUSY;
 if(ssx3_player_manager_cancellation_busy(m))return EBUSY;
 struct ssx3_player_step *step=&m->state3_pose_frame;
 if(step->executing)return EBUSY;
 if(step->error)return step->error;
 if(!step->stage){int e=ssx3_player_step_bind(m);if(e)return e;}
 int e=ssx3_player_step_validate(m);if(e){step->error=e;return e;}
 step->executing=1;
 if(step->stage==1){
  int done=0;e=ssx3_player_manager_state3_through_animation_owned(m,&done,step);
  if(done)step->stage=2;
  if(e){step->error=e;goto out;}
  if(!done){e=EBUSY;goto out;}
 }
 e=ssx3_player_step_run(m,completed);
 if(*completed&&step->time.rate==90){int joined=ssx3_player_domain_timing_complete(m);if(joined&&!e)e=joined;}
 if(e)step->error=e;
out:
 step->executing=0;
 if(*completed){m->contact_completed=step->contact_sequence;m->last_physics_tick=step->tick;m->physics_tick_present=1;
  ssx3_player_step_inputs_release(step);ssx3_player_step_poses_release(step);memset(step,0,sizeof *step);}
 return e;
}
int ssx3_player_manager_state3_through_pose_abort_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m)return EINVAL;
 if(m->state3_pose_frame.executing||m->contact_dispatching)return EBUSY;
 m->state3_pose_frame.executing=1;
 struct ssx3_runtime_cancel *c=&m->cancellations.pose;
 int result=0;
 ssx3_runtime_cancel_begin(c,m->state3_pose_frame.error);
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_state3_through_animation_abort_continue_owned(m,&child,&m->state3_pose_frame);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed){result=ssx3_runtime_cancel_pending(c,out,e);goto pending;}}
 for(unsigned i=0;i<m->state3_pose_frame.count;i++){struct ssx3_player *player=m->state3_pose_frame.roster[i];
  if(!player||player->manager_owner!=m){result=ssx3_runtime_cancel_pending(c,out,EBUSY);goto pending;}
  if(player->nearby.functional_active){
   if(!m->gameplay){result=ssx3_runtime_cancel_pending(c,out,ENODATA);goto pending;}
   int e=ssx3_player_nearby_complete(&player->nearby,m->gameplay->dynamic_objects);
   ssx3_runtime_cancel_cleanup(c,e);
   if(e){result=ssx3_runtime_cancel_pending(c,out,e);goto pending;}
  }
  {int e=ssx3_player_impact_clear(&player->impact_publication);ssx3_runtime_cancel_cleanup(c,e);
   if(e){result=ssx3_runtime_cancel_pending(c,out,e);goto pending;}}
 }
 for(unsigned i=0;i<6;i++){struct ssx3_player *player=m->players[i];
  if(player&&player->manager_owner==m&&player->nearby.functional_active){
   if(!m->gameplay){result=ssx3_runtime_cancel_pending(c,out,ENODATA);goto pending;}
   int e=ssx3_player_nearby_complete(&player->nearby,m->gameplay->dynamic_objects);
   ssx3_runtime_cancel_cleanup(c,e);
   if(e){result=ssx3_runtime_cancel_pending(c,out,e);goto pending;}
  }
  if(player&&player->manager_owner==m){int e=ssx3_player_impact_clear(&player->impact_publication);ssx3_runtime_cancel_cleanup(c,e);
   if(e){result=ssx3_runtime_cancel_pending(c,out,e);goto pending;}}
 }
 result=ssx3_runtime_cancel_complete(c,out);
 ssx3_player_step_inputs_release(&m->state3_pose_frame);
 ssx3_player_step_poses_release(&m->state3_pose_frame);
 memset(&m->state3_pose_frame,0,sizeof m->state3_pose_frame);
 return result;
pending:
 m->state3_pose_frame.executing=0;
 return result;
}
int ssx3_player_manager_state3_through_pose_abort(struct ssx3_player_manager *m)
{
 if(!m||!m->state3_pose_frame.stage)return EINVAL;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_player_manager_state3_through_pose_abort_continue(m,&out);return out.operation_error?out.operation_error:e;
}
