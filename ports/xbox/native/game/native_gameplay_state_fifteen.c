#include "native_gameplay_state_transition.h"
#include "native_gameplay_owner.h"
#include "native_gameplay_actor_registry.h"
#include "native_gameplay_course_input.h"
#include "native_game_process_context.h"
#include "native_first_state_owner.h"
#include "native_game_services.h"
#include "native_game_mode.h"
#include "native_player_manager.h"
#include "native_player_reset.h"
#include "native_player_owner.h"
#include "native_wscript_missions.h"
#include "native_transition_manager.h"
#include <errno.h>
#include <string.h>

int ssx3_gameplay_state_enter_fifteen(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->process||!g->process->frontend||!g->process->frontend->services||!g->players||!g->actor_registry||!g->actor_registry->script_loan)return ENODATA;
 if(!g->state_service.current_present||g->state_service.current!=15||!g->state_service.entry_incomplete)return EINVAL;
 if(g->state_fifteen.error)return g->state_fifteen.error;int e=0,present=0;
 struct ssx3_game_services_owner *services=g->process->frontend->services;
 if(!g->state_fifteen.entry_stage){g->state_fifteen.active=1;g->state_fifteen.entry_stage=1;}
 if(g->state_fifteen.entry_stage==1){e=ssx3_wscript_missions_reset_selection(g->actor_registry->script_loan);if(e)goto failed;g->state_fifteen.entry_stage=2;}
 if(g->state_fifteen.entry_stage==2){struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
  e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)goto failed;
  e=ssx3_game_mode_select_event12(&g->process->game_mode,services,characters,data);if(e)goto failed;g->state_fifteen.entry_stage=3;}
 if(g->state_fifteen.entry_stage==3){e=ssx3_game_services_kind_access(services,10,&present);if(e)goto failed;if(!present){e=ENODATA;goto failed;}g->state_fifteen.entry_stage=4;}
 if(g->state_fifteen.entry_stage==4){e=ssx3_gameplay_course_restart(g);if(e)return e;memset(&g->course_restart,0,sizeof g->course_restart);g->state_fifteen.entry_stage=5;}
 if(g->state_fifteen.entry_stage==5){e=ssx3_game_services_kind10_get_flag8(services,&g->state_fifteen.spawn_index);if(e)goto failed;if(!g->players->humans[0]){e=ENODATA;goto failed;}struct ssx3_player_reset_services reset;
  e=ssx3_player_manager_course_reset_inputs(g->players,&reset);if(e)goto failed;
  e=ssx3_player_restart_event_spawn_index(g->players->humans[0],&reset,g->state_fifteen.spawn_index);if(e)goto failed;g->state_fifteen.entry_stage=6;}
 if(g->state_fifteen.entry_stage==6){struct ssx3_player_reset_services reset;e=ssx3_player_manager_course_reset_inputs(g->players,&reset);if(e)goto failed;
  e=ssx3_player_resume_course(g->players->humans[0],&reset,1);if(e)goto failed;g->state_fifteen.entry_stage=7;}
 if(g->state_fifteen.entry_stage==7){struct ssx3_transition_manager *m=g->transition[0];if(!m||!m->pool){e=ENODATA;goto failed;}
  if(!g->state_fifteen.shape){const float white[4]={1,1,1,1};g->state_fifteen.shape=ssx3_transition_shape_solid(m->pool,white);}
  e=ssx3_transition_manager_start_plain(m,1,NULL,g->state_fifteen.shape,0.0f,0.0f,1.0f,NULL);if(e)goto failed;
  g->state_fifteen.shape=NULL;g->state_fifteen.entry_stage=8;g->state_service.entry_incomplete=0;}
 return 0;
failed: if(!g->state_fifteen.error)g->state_fifteen.error=e;return e;
}
int ssx3_gameplay_state_update_fifteen(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->state_fifteen.active||g->state_fifteen.entry_stage!=8||!g->state_service.current_present||g->state_service.current!=15||g->state_service.entry_incomplete)return EINVAL;
 return ssx3_gameplay_state_request_deferred(g,1,0);
}
int ssx3_gameplay_state_exit_fifteen(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->state_fifteen.active||g->state_fifteen.entry_stage!=8||g->state_service.current!=15)return EINVAL;
 unsigned selection=g->state_fifteen.select_stage;memset(&g->state_fifteen,0,sizeof g->state_fifteen);g->state_fifteen.select_stage=selection;return 0;
}
int ssx3_gameplay_state_abort_fifteen(struct ssx3_native_gameplay_state *g,int *consumed)
{
 if(!g||!consumed||!g->process)return EINVAL;*consumed=0;
 if(g->state_fifteen.select_stage==1&&(g->state_two.active||g->state_fourteen.active))return EBUSY;
 int first=g->state_fifteen.abort_error?g->state_fifteen.abort_error:g->state_fifteen.error,e=0;
 if(first&&!g->state_fifteen.abort_error)g->state_fifteen.abort_error=first;
 if(g->course_restart.stage){e=ssx3_gameplay_course_restart_abort(g);if(e&&e!=EBUSY&&e!=EAGAIN&&!first){first=e;g->state_fifteen.abort_error=e;}if(g->course_restart.stage)return e?e:EBUSY;if(e&&!first)first=e;if(first&&!g->state_fifteen.abort_error)g->state_fifteen.abort_error=first;}
 if(g->state_fifteen.shape){struct ssx3_transition_manager *m=g->transition[0];if(!m||!m->pool)return ENODATA;e=ssx3_transition_shape_release(m->pool,&g->state_fifteen.shape);if(e)return e;}
 if(g->players&&g->players->humans[0]&&g->players->humans[0]->reset.failure){struct ssx3_player_reset_services reset;int done=0;
  e=ssx3_player_manager_course_reset_inputs(g->players,&reset);if(e)return e;e=ssx3_player_reset_attempt(g->players->humans[0],&reset,&done);if(!done)return e?e:EBUSY;if(e&&!first)first=e;if(first&&!g->state_fifteen.abort_error)g->state_fifteen.abort_error=first;}
 memset(&g->state_fifteen,0,sizeof g->state_fifteen);if(g->state_service.current_present&&g->state_service.current==15)g->state_service.entry_incomplete=0;*consumed=1;return first;
}
