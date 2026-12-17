#include "gameplay/ui/screen9.h"
#include "gameplay/session/owner.h"
#include "gameplay/session/production_game_module.h"
#include "gameplay/awards/progress.h"
#include "frontend/riders/character_process.h"
#include <stdlib.h>
#include "gameplay/world/world.h"
#include "player/manager/manager.h"
#include "services/modes/game_mode_selection.h"
#include <errno.h>
#include <stdio.h>

static int layout(int category,int session,int riders,int rows,int head_to_head)
{
 struct ssx3_game_mode_selection selection={.category=category,.session=session};
 struct ssx3_player_manager players={.player_count=riders};
 struct ssx3_final_standings_layout result={0};
 int error=ssx3_gameplay_final_standings_layout(&selection,&players,&result);
 return !error&&result.rows==rows&&result.head_to_head==head_to_head;
}

static int finish_shutdown(void)
{
 struct ssx3_native_gameplay_state *g=calloc(1,sizeof *g);
 if(!g)return 0;
 g->state_service.current_present=1;
 g->state_service.current=5;
 g->state_five.active=1;
 int ok=!ssx3_gameplay_state_ready_to_stop(g);
 g->state_five.active=0;g->cancellations.five.active=1;
 ok=ok&&!ssx3_gameplay_state_ready_to_stop(g);
 g->cancellations.five.active=0;
 ok=ok&&ssx3_gameplay_state_ready_to_stop(g);
 g->state_service.current=7;g->state_seven.script_owned=1;
 ok=ok&&!ssx3_gameplay_state_ready_to_stop(g);
 g->state_seven.script_owned=0;
 ok=ok&&ssx3_gameplay_state_ready_to_stop(g);
 g->state_service.current=12;g->state_twelve.entry_stage=1;
 ok=ok&&!ssx3_gameplay_state_ready_to_stop(g);
 g->state_twelve.entry_stage=0;
 ok=ok&&ssx3_gameplay_state_ready_to_stop(g);
 g->state_service.entry_incomplete=1;
 ok=ok&&!ssx3_gameplay_state_ready_to_stop(g);
 g->state_service.entry_incomplete=0;g->state_service.current=11;
 ok=ok&&!ssx3_gameplay_state_ready_to_stop(g);
 g->course_phase.transport_loan=1;
 ok=ok&&ssx3_gameplay_state_ready_to_stop(g);
 g->state_service.current=17;
 ok=ok&&!ssx3_gameplay_state_ready_to_stop(g);
 free(g);return ok;
}

static int award_balance(void)
{
 struct ssx3_character_process *riders=calloc(1,sizeof *riders);
 if(!riders)return 0;
 uint32_t *progress=riders->profiles[0][4].progress;
 progress[0]=INT32_MAX-1;
 int ok=!ssx3_rider_award_progress_add(riders,0,4,3)&&progress[0]==INT32_MAX&&progress[1]==3;
 progress[0]-=500;
 ok=ok&&!ssx3_rider_award_progress_add(riders,0,4,2)&&progress[0]==INT32_MAX-498&&progress[1]==5;
 free(riders);return ok;
}

#define CHECK(test) do {if(!(test)){fprintf(stderr,"Results return check failed at %d: %s\n",__LINE__,#test);return 0;}}while(0)
int ssx3_test_results_return(void)
{
 CHECK(finish_shutdown());
 CHECK(award_balance());
 CHECK(layout(0,1,6,6,0));
 CHECK(layout(0,0,6,6,0));
 CHECK(layout(0,2,2,2,1));
 CHECK(layout(0,2,6,6,0));
 CHECK(layout(1,1,1,6,0));
 CHECK(layout(2,2,2,2,1));
 CHECK(layout(5,0,2,2,0));
 CHECK(layout(6,1,2,2,0));
 struct ssx3_game_mode_selection race={.category=0,.session=1};
 struct ssx3_final_standings_layout result={0};
 struct ssx3_player_manager players={0};
 CHECK(ssx3_gameplay_final_standings_layout(&race,NULL,&result)==ENODATA);
 CHECK(ssx3_gameplay_final_standings_layout(&race,&players,&result)==ENODATA);
 players.player_count=7;
 CHECK(ssx3_gameplay_final_standings_layout(&race,&players,&result)==ERANGE);

 struct ssx3_grid_retirement_outcome close={0};
 CHECK(!ssx3_gameplay_world_close_diagnostic(EAGAIN,&close));
 CHECK(ssx3_gameplay_world_close_diagnostic(EBUSY,&close)==EBUSY);
 CHECK(ssx3_gameplay_world_close_diagnostic(EIO,&close)==EIO);
 close.operation_error=EINVAL;
 CHECK(ssx3_gameplay_world_close_diagnostic(EAGAIN,&close)==EINVAL);
 close.operation_error=0;
 close.cleanup_error=EIO;
 CHECK(ssx3_gameplay_world_close_diagnostic(EAGAIN,&close)==EIO);
 close.cleanup_error=0;
 close.completed=1;
 CHECK(ssx3_gameplay_world_close_diagnostic(EAGAIN,&close)==EAGAIN);
 CHECK(!ssx3_gameplay_world_close_diagnostic(0,&close));
 return 1;
}
