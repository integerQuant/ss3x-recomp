#include "player/player_step.h"
#include "replay/player_causal_input.h"
#include "player/player_manager_frame.h"
#include "player/player_manager_state3_input.h"
#include "player/player_manager_preframe24.h"
#include "player/player_manager.h"
#include "player/player_owner.h"
#include "physics/player_human.h"
#include "player/player_lifecycle.h"
#include "physics/player_start_input.h"
#include "player/player_reset.h"
#include "gameplay/gameplay_owner.h"
#include "services/game_process_context.h"
#include <errno.h>
#include <string.h>

int ssx3_player_manager_state3_through_input(struct ssx3_player_manager *m,int *completed)
{return ssx3_player_manager_state3_through_input_owned(m,completed,NULL);}
int ssx3_player_manager_state3_through_input_owned(struct ssx3_player_manager *m,int *completed,const struct ssx3_player_step *owner)
{
 if(!m||!completed||!m->constructed||!m->gameplay||!m->gameplay->process)return EINVAL;*completed=0;
 if(ssx3_player_step_admit(m,owner))return EBUSY;
 if(ssx3_player_manager_cancellation_busy(m))return EBUSY;
 if(m->populated_init.stage||m->mission_construct.stage)return EBUSY;
 struct ssx3_native_gameplay_state *g=m->gameplay;
 if(m->state3_input.error)return m->state3_input.error;
 if(!m->frame.active&&(!g->state_service.current_present||g->state_service.current!=3||g->state_service.entry_incomplete||
    g->process->game_mode.selection.session!=1||g->process->game_mode.selection.category!=3||g->process->game_mode.selection.event!=1))return ENOTSUP;
 if(!m->state3_input.stage){
  if(!m->frame.active&&(m->human_count!=2||m->player_count!=2||m->computer_count||m->computer_actor_count||m->mission_count))return ENOTSUP;
  m->state3_input.stage=1;
 }
 if(m->state3_input.stage==1){int done=0;int e=ssx3_player_manager_state3_preframe24_owned(m,&done,owner);
  if(done)m->state3_input.stage=2;if(e){m->state3_input.error=e;return e;}if(!done)return EBUSY;}
 if(m->state3_input.stage==2){
  while(m->state3_input.index<ssx3_player_manager_frame_count(m)){unsigned i=m->state3_input.index;
   struct ssx3_player *player=ssx3_player_manager_frame_player(m,i);
   if(!ssx3_player_manager_frame_owns(m,i,player)){m->state3_input.error=ENODATA;return ENODATA;}
   struct ssx3_player_reset_services shared={0};int e=ssx3_player_manager_course_reset_inputs(m,&shared);
   if(e){m->state3_input.error=e;return e;}
   if(!m->frame.active){
    struct ssx3_player_human *human=m->owned_humans[i];
    if(!human||&human->player!=player){m->state3_input.error=ENODATA;return ENODATA;}
    struct ssx3_native_file_channel *files=NULL;const struct ssx3_player_reset_services *own=NULL;
    e=ssx3_player_human_load_inputs_borrow(human,&files,&own);
    if(e||!own||!files||own->module!=g||own->players!=m||own->world!=shared.world||
       own->characters!=shared.characters||own->service_data!=shared.service_data||own->scripts!=shared.scripts){
     m->state3_input.error=e?e:ENODATA;return m->state3_input.error;
    }
   }
   /* 1F360 obtains the real virtual packet and 30900 consumes it. The
    * typed Player class supplies the packet to its actual submode consumer. */
   e=ssx3_player_update_input(player,&shared,&g->process->player);
   if(e){m->state3_input.error=e;return e;}
   ++m->state3_input.index;
  }
  if(owner&&owner->time.rate==90){
   int e=m->domain_timing.playback?(m->domain_timing.packet_mask==(1u<<owner->count)-1u?0:ENODATA):
    ssx3_player_causal_inputs_commit(m,m->domain_timing.inputs);if(e){m->state3_input.error=e;return e;}}
  memset(&m->state3_input,0,sizeof m->state3_input);*completed=1;
 }
 return 0;
}
int ssx3_player_manager_state3_through_input_abort_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{return ssx3_player_manager_state3_through_input_abort_continue_owned(m,out,NULL);}
int ssx3_player_manager_state3_through_input_abort_continue_owned(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out,const struct ssx3_player_step *owner)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m)return EINVAL;
 if(ssx3_player_step_admit(m,owner))return EBUSY;
 struct ssx3_runtime_cancel *c=&m->cancellations.input;
 ssx3_runtime_cancel_begin(c,m->state3_input.error);
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_state3_preframe24_abort_continue_owned(m,&child,owner);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);}
 memset(&m->state3_input,0,sizeof m->state3_input);
 return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_manager_state3_through_input_abort(struct ssx3_player_manager *m)
{
 if(!m||!m->state3_input.stage)return EINVAL;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_player_manager_state3_through_input_abort_continue(m,&out);return out.operation_error?out.operation_error:e;
}

#include "player/player_control22140.h"
int ssx3_player_manager_state3_through_control(struct ssx3_player_manager *m,int *completed)
{return ssx3_player_manager_state3_through_control_owned(m,completed,NULL);}
int ssx3_player_manager_state3_through_control_owned(struct ssx3_player_manager *m,int *completed,const struct ssx3_player_step *owner)
{
 if(!m||!completed||!m->constructed||!m->gameplay||!m->gameplay->process)return EINVAL;*completed=0;
 if(ssx3_player_step_admit(m,owner))return EBUSY;
 if(ssx3_player_manager_cancellation_busy(m))return EBUSY;
 if(m->populated_init.stage||m->mission_construct.stage)return EBUSY;
 if(m->state3_control.error)return m->state3_control.error;
 if(!m->state3_control.stage)m->state3_control.stage=1;
 if(m->state3_control.stage==1){int done=0;int e=ssx3_player_manager_state3_through_input_owned(m,&done,owner);
  if(done)m->state3_control.stage=2;if(e){m->state3_control.error=e;return e;}if(!done)return EBUSY;}
 if(m->state3_control.stage==2){
  while(m->state3_control.index<ssx3_player_manager_frame_count(m)){unsigned i=m->state3_control.index;
   struct ssx3_player *p=ssx3_player_manager_frame_player(m,i);if(!ssx3_player_manager_frame_owns(m,i,p)){m->state3_control.error=ENODATA;return ENODATA;}
   struct ssx3_player_reset_services s={0};int e=ssx3_player_manager_course_reset_inputs(m,&s);
   if(!e)e=ssx3_player_control22140(p,&s);
   if(e){m->state3_control.error=e;return e;}++m->state3_control.index;
  }
  memset(&m->state3_control,0,sizeof m->state3_control);*completed=1;
 }
 return 0;
}
int ssx3_player_manager_state3_through_control_abort_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{return ssx3_player_manager_state3_through_control_abort_continue_owned(m,out,NULL);}
int ssx3_player_manager_state3_through_control_abort_continue_owned(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out,const struct ssx3_player_step *owner)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m)return EINVAL;
 if(ssx3_player_step_admit(m,owner))return EBUSY;
 struct ssx3_runtime_cancel *c=&m->cancellations.control;
 ssx3_runtime_cancel_begin(c,m->state3_control.error);
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_state3_through_input_abort_continue_owned(m,&child,owner);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);}
 memset(&m->state3_control,0,sizeof m->state3_control);
 return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_manager_state3_through_control_abort(struct ssx3_player_manager *m)
{
 if(!m||!m->state3_control.stage)return EINVAL;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_player_manager_state3_through_control_abort_continue(m,&out);return out.operation_error?out.operation_error:e;
}
