#include "player/player_step.h"
#include "player/player_manager_frame.h"
#include "player/player_manager_state3_prefix.h"
#include "player/player_manager_countdown.h"
#include "player/player_manager.h"
#include "physics/player_proximity.h"
#include "player/player_reset.h"
#include "gameplay/gameplay_owner.h"
#include "services/game_process_context.h"
#include <errno.h>

int ssx3_player_manager_state3_prefix(struct ssx3_player_manager *m,int *completed)
{return ssx3_player_manager_state3_prefix_owned(m,completed,NULL);}
int ssx3_player_manager_state3_prefix_owned(struct ssx3_player_manager *m,int *completed,const struct ssx3_player_step *owner)
{
 if(!m||!completed||!m->constructed||!m->gameplay||!m->gameplay->process)return EINVAL;*completed=0;
 if(ssx3_player_step_admit(m,owner))return EBUSY;
 if(m->populated_init.stage||m->mission_construct.stage)return EBUSY;
 if(ssx3_player_manager_cancellation_busy(m))return EBUSY;
 if(m->frame.active){if(m->frame.stage!=3||(!m->frame.prefix_done&&
    !(m->frame.physics_only&&owner==&m->state3_pose_frame&&owner->executing&&owner->time.rate==90)))return EBUSY;*completed=1;return 0;}
 struct ssx3_native_gameplay_state *g=m->gameplay;
 if(!g->state_service.current_present||g->state_service.current!=3||g->state_service.entry_incomplete||
    g->process->game_mode.selection.session!=1||g->process->game_mode.selection.category!=3||g->process->game_mode.selection.event!=1)return ENOTSUP;
 if(m->state3_prefix_error)return m->state3_prefix_error;
 if(!m->state3_prefix_stage){
  if(m->player_count!=2||m->human_count!=2||m->computer_count||m->computer_actor_count||m->mission_count)return ENOTSUP;
  m->state3_prefix_stage=1;
 }
 if(m->state3_prefix_stage==1){int e=ssx3_player_manager_dispatch_countdown_owned(m,owner);if(e)return e;m->state3_prefix_stage=2;}
 if(m->state3_prefix_stage==2){struct ssx3_player_reset_services s={0};
  int e=ssx3_player_manager_course_reset_inputs(m,&s);if(e)return e;
  e=ssx3_player_manager_update_proximity_owned(m,&s,owner);
  if(e){m->state3_prefix_error=e;return e;}m->state3_prefix_stage=0;*completed=1;
 }
 return 0;
}
int ssx3_player_manager_state3_prefix_abort_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{return ssx3_player_manager_state3_prefix_abort_continue_owned(m,out,NULL);}
int ssx3_player_manager_state3_prefix_abort_continue_owned(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out,const struct ssx3_player_step *owner)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m)return EINVAL;
 if(ssx3_player_step_admit(m,owner))return EBUSY;
 struct ssx3_runtime_cancel *c=&m->cancellations.prefix;
 ssx3_runtime_cancel_begin(c,m->state3_prefix_error);
 if(m->proximity_failure||m->proximity_rank_launch||m->proximity_queue_evict||m->cancellations.proximity.active){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_proximity_abort_continue_owned(m,&child,owner);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);}
 m->state3_prefix_stage=0;m->state3_prefix_error=0;
 return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_manager_state3_prefix_abort(struct ssx3_player_manager *m)
{
 if(!m||!m->state3_prefix_stage)return EINVAL;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_player_manager_state3_prefix_abort_continue(m,&out);return out.operation_error?out.operation_error:e;
}
