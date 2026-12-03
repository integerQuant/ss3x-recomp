#include "native_player_manager_frame.h"
#include "native_player_manager_state3_prefix.h"
#include "native_player_manager_countdown.h"
#include "native_player_manager.h"
#include "native_player_proximity.h"
#include "native_player_reset.h"
#include "native_gameplay_owner.h"
#include "native_game_process_context.h"
#include <errno.h>

int ssx3_player_manager_state3_prefix(struct ssx3_player_manager *m,int *completed)
{
 if(!m||!completed||!m->constructed||!m->gameplay||!m->gameplay->process)return EINVAL;*completed=0;
 if(m->populated_init.stage||m->mission_construct.stage)return EBUSY;
 if(m->frame.active){if(!m->frame.prefix_done||m->frame.stage!=3)return EBUSY;*completed=1;return 0;}
 struct ssx3_native_gameplay_state *g=m->gameplay;
 if(!g->state_service.current_present||g->state_service.current!=3||g->state_service.entry_incomplete||
    g->process->game_mode.selection.session!=1||g->process->game_mode.selection.category!=3||g->process->game_mode.selection.event!=1)return ENOTSUP;
 if(m->state3_prefix_error)return m->state3_prefix_error;
 if(!m->state3_prefix_stage){
  if(m->player_count!=2||m->human_count!=2||m->computer_count||m->computer_actor_count||m->mission_count)return ENOTSUP;
  m->state3_prefix_stage=1;
 }
 if(m->state3_prefix_stage==1){int e=ssx3_player_manager_dispatch_countdown(m);if(e)return e;m->state3_prefix_stage=2;}
 if(m->state3_prefix_stage==2){struct ssx3_player_reset_services s={0};
  int e=ssx3_player_manager_course_reset_inputs(m,&s);if(e)return e;
  e=ssx3_player_manager_update_proximity(m,&s);
  if(e){m->state3_prefix_error=e;return e;}m->state3_prefix_stage=0;*completed=1;
 }
 return 0;
}
int ssx3_player_manager_state3_prefix_abort(struct ssx3_player_manager *m)
{
 if(!m||!m->state3_prefix_stage)return EINVAL;
 int error=m->state3_prefix_error;
 if(m->proximity_failure||m->proximity_rank_launch){int done=0;int e=ssx3_player_manager_proximity_abort(m,&done);
  if(!done)return e?e:EBUSY;if(e&&!error)error=e;}
 m->state3_prefix_stage=0;m->state3_prefix_error=0;return error;
}
