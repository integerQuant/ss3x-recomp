#include "native_hud_draw.h"
#include "native_gameplay_owner.h"
#include "native_game_process_context.h"
#include "native_game_view_layout.h"
#include "native_first_state_owner.h"
#include "native_game_services.h"
#include "native_process_startup.h"
#include "native_renderer_process.h"
#include "native_player_manager.h"
#include "native_player_owner.h"
#include <errno.h>
#include <stdint.h>

int ssx3_hud_notice_draw_course(struct ssx3_hud_notice *h,unsigned index,uint32_t flags,
 struct ssx3_player *player,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks,const struct ssx3_hud_draw_scope *scope)
{
 if(!scope||!scope->layouts||!h||!h->game||!h->game->process||!h->game->players||!h->game->views||index>=2||!player||!renderer||!banks)return EINVAL;
 struct ssx3_native_game_process_context *process=h->game->process;
 if(!process->frontend||!process->frontend->services)return ENODATA;
 int present=0,e=ssx3_game_services_kind_access(process->frontend->services,7,&present);if(e)return e;
 if(process->game_mode.replay_active&&player->animation_events_enabled&&!(flags&UINT32_C(0x40)))return 0;
 if(!process->startup||!process->startup->renderer_process||process->startup->renderer_process->renderer!=renderer->owner)return ENODATA;
 struct ssx3_player_manager *players=h->game->players;
 if(players->player_count<0||players->player_count>6)return ERANGE;
 if(scope->active_views>=2)return ssx3_course_hud_draw_split(&h->course[index],&h->process->course,&process->course_progress,
  player,players->players,(size_t)players->player_count,&process->game_mode,&process->frontend->frontend_rules,
  renderer,banks,&process->startup->renderer_process->view,index!=0);
 return ssx3_course_hud_draw(&h->course[index],&h->process->course,&process->course_progress,
  player,players->players,(size_t)players->player_count,&process->game_mode,&process->frontend->frontend_rules,
  renderer,banks,&process->startup->renderer_process->view);
}
