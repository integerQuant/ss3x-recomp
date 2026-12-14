#include "gameplay/hud/draw.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "gameplay/views/layout.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "services/process/process_startup.h"
#include "rendering/startup/process.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "gameplay/hud/layout.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>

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
 const struct ssx3_hud_layout *layout=&scope->layouts[52];
 float viewport[4];
 for(unsigned j=0;j<2;j++){
  viewport[j]=ssx3_native_original_i32_f32(layout->position[j]);
  viewport[j+2]=ssx3_native_original_mul_f32(ssx3_native_original_i32_f32(layout->size[j]),layout->scale[j]);
  int alignment=j?layout->vertical:layout->horizontal;
  if(!j&&scope->active_views>=2&&(index&1u)){viewport[j]=ssx3_native_original_sub_f32(640.0f,viewport[j]);alignment=-alignment;}
  if(alignment>=0){double extent=ssx3_native_pc24_load_extended(viewport[j+2]);
   if(!alignment)extent=ssx3_native_pc24_mul_extended(extent,0.5f);
   viewport[j]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(extent,viewport[j]));}
 }
 if(process->course_progress.enabled&&!process->course_progress.reset_pending&&process->course_progress.geometry&&h->process->course.initialized&&
    memcmp(viewport,h->course[index].viewport,sizeof viewport)){
  e=ssx3_course_hud_layout(&h->course[index],&h->process->course,viewport);if(e)return e;
 }
 if(scope->active_views>=2)return ssx3_course_hud_draw_split(&h->course[index],&h->process->course,&process->course_progress,
  player,players->players,(size_t)players->player_count,&process->game_mode,&process->frontend->frontend_rules,
  renderer,banks,&process->startup->renderer_process->view,index!=0);
 return ssx3_course_hud_draw(&h->course[index],&h->process->course,&process->course_progress,
  player,players->players,(size_t)players->player_count,&process->game_mode,&process->frontend->frontend_rules,
  renderer,banks,&process->startup->renderer_process->view);
}
