#include "native_replay_restore.h"
#include "native_gameplay_owner.h"
#include "native_gameplay_actor_registry.h"
#include "native_gameplay_world.h"
#include "native_game_process_context.h"
#include "native_first_state_owner.h"
#include "native_game_services.h"
#include "native_player_manager.h"
#include "native_player_owner.h"
#include "native_player_nearby_query.h"
#include "native_player_manager_replay.h"
#include "native_player_manager_replay.h"
#include "native_player_manager_replay.h"
#include "native_renderer_internal.h"
#include "native_renderer_owner.h"
#include "native_renderer_owner.h"
#include "native_replay_frames.h"
#include "native_grid_crowd3d.h"
#include "native_grid_effect_groups.h"
#include <errno.h>
#include <stdio.h>
#include <limits.h>
#include <string.h>
static int failed(struct ssx3_replay_restore *o,int e)
{o->error=e;return e;}
static void release(struct ssx3_replay_restore *o)
{
 if(o->frame_loan)--o->frame->reference_borrowers;
 o->game->replay_restore_active=0;
 memset(o,0,sizeof *o);
}
int ssx3_replay_restore_continue(struct ssx3_replay_restore *o,struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *f,struct ssx3_renderer *renderer,struct ssx3_native_sound_context *sound,int *done)
{
 if(!o||!g||!g->constructed||!f||!renderer||!sound||!done)return EINVAL;
 *done=0;
 if(o->stage&&(o->game!=g||o->frame!=f||o->renderer!=renderer||o->sound!=sound))return EBUSY;
 if(o->aborting)return EBUSY;
 if(o->error)return o->error;
 if(!o->stage){
  if(f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return ENOTSUP;
  if(!g->process||!g->process->frontend||!g->process->frontend->services||!g->process->frontend->renderer_owner||!g->process->frontend->renderer_owner||!g->world||!g->players||!g->actor_registry||!g->actor_registry->script_loan||!g->crowd2d||!g->crowd3d||!g->effect_groups||!g->players->focus)return ENODATA;
  if(g->replay_restore_active||g->state_service.module_snapshot_active||g->world->closing)return EBUSY;
  if(f->reference_borrowers==UINT_MAX)return EOVERFLOW;
  struct ssx3_replay_frame scan=*f;ssx3_replay_frame_rewind_read(&scan);
  int preflight=ssx3_game_services_replay_scan(g->process->frontend->services,&scan);if(preflight){fprintf(stderr,"REPLAY_RESTORE_PREFLIGHT_FAILURE phase=services error=%d cursor=%zu bytes=%u\n",preflight,(size_t)(scan.read_cursor-scan.payload),scan.bytes);return preflight;}
  preflight=ssx3_gameplay_module_replay_preflight(g,&scan);if(preflight){fprintf(stderr,"REPLAY_RESTORE_PREFLIGHT_FAILURE phase=module error=%d cursor=%zu bytes=%u\n",preflight,(size_t)(scan.read_cursor-scan.payload),scan.bytes);return preflight;}
  o->game=g;o->frame=f;o->renderer=renderer;o->sound=sound;o->stage=1;
  ++f->reference_borrowers;o->frame_loan=1;g->replay_restore_active=1;
 }
 struct ssx3_gameplay_actor_registry *a=g->actor_registry;
 struct ssx3_game_services_owner *services=g->process->frontend->services;
 int e,ready=0;
 if(o->stage==1){if(g->players->player_count<0||g->players->player_count>6)return failed(o,ERANGE);
  for(int32_t i=0;i<g->players->player_count;i++){struct ssx3_player *p=g->players->players[i];if(!p||p->nearby.scene!=&g->world->spatial)return failed(o,ENODATA); }
  for(int32_t i=0;i<g->players->player_count;i++){struct ssx3_player *p=g->players->players[i];ssx3_player_nearby_close(&p->nearby);e=ssx3_player_nearby_open(&p->nearby,&g->world->spatial);if(e)return failed(o,e); }
  e=ssx3_grid_actor_process_flush(&a->actors,1);if(e)return e;o->stage=2;}
 if(o->stage==2){e=ssx3_grid_actor_process_retire_all(&a->actors,1);if(e)return e;o->stage=3;}
 if(o->stage==3){e=ssx3_grid_actor_process_retire_all(&a->actors,8);if(e)return e;o->stage=4;}
 if(o->stage==4){e=ssx3_native_grid_actor_activate_objects(&g->world->parent.grid);if(e)return e;ssx3_replay_frame_rewind_read(f);o->stage=5;}
 if(o->stage==5){e=ssx3_game_services_replay_process_restore(services,f);if(e)return failed(o,e);ssx3_scene_setting_world_invalidate_queries(&g->process->scene_settings);o->stage=6;}
 if(o->stage==6){e=ssx3_game_services_replay_restore(services,f);if(e)return failed(o,e);o->stage=7;}
 if(o->stage==7){e=ssx3_gameplay_module_replay_restore(&o->module,g,f,&ready);if(e){if(o->module.error)return failed(o,o->module.error);return e;}if(!ready)return EBUSY;o->stage=8;}
 if(o->stage==8){e=ssx3_player_manager_replay_restore(g->players,f,renderer,&g->world->render->player_effects_tuning);if(e)return failed(o,e);o->stage=9;}
 if(o->stage==9){struct ssx3_avalanche_snapshot image;e=ssx3_replay_frame_read(f,image.bytes,sizeof image.bytes);if(e)return failed(o,e);
  e=ssx3_avalanche_restore_begin(&o->avalanche,&g->process->avalanche,g,g->world->render,sound,&image);if(e)return failed(o,e);o->stage=10;}
 if(o->stage==10){e=ssx3_avalanche_restore_continue(&o->avalanche,&ready);if(e){if(o->avalanche.error)return failed(o,o->avalanche.error);return e;}if(!ready)return EBUSY;o->stage=11;}
 if(o->stage==11){e=ssx3_game_services_wscript_replay_restore(services,a->script_loan,f);if(e)return failed(o,e);o->stage=12;}
 if(o->stage==12){e=ssx3_grid_crowd2d_snapshot_restore(&o->crowd,g->crowd2d,&g->world->parent.grid.world,f,&ready);if(e){if(o->crowd.error)return failed(o,o->crowd.error);return e;}if(!ready)return EBUSY;o->stage=13;}
 if(o->stage==13){o->crowd3d_started=1;e=ssx3_grid_crowd3d_snapshot_restore(g->crowd3d,f);if(e)return failed(o,e);o->stage=14;}
 if(o->stage==14){o->effects_started=1;e=ssx3_grid_effect_groups_snapshot_restore(g->effect_groups,f);if(e)return failed(o,e);o->stage=15;}
 if(o->stage==15){e=ssx3_grid_actor_snapshot_restore(&o->actors,&a->services,1,f,&ready);if(e)return failed(o,e);if(!ready)return EBUSY;o->stage=16;}
 if(o->stage==16){e=ssx3_grid_actor_snapshot_bucket8_restore(&o->actors,&a->services,f,&ready);if(e)return failed(o,e);if(!ready)return EBUSY;o->stage=17;}
 if(o->stage==17){e=ssx3_player_focus_replay_restore(&o->focus,g->players->focus,&a->changes,&a->services,f,&ready);if(e){if(o->focus.error)return failed(o,o->focus.error);return e;}if(!ready)return EBUSY;o->stage=18;}
 if(o->stage==18){e=ssx3_replay_snapshot_refresh(&o->refresh,g,&ready);if(e)return failed(o,e);if(!ready)return EBUSY;}
 g->replay_restore_damaged=0;release(o);*done=1;return 0;
}
int ssx3_replay_restore_abort(struct ssx3_replay_restore *o,int *done)
{
 if(!o||!o->stage||!done)return EINVAL;*done=0;o->aborting=1;
 int e,ready=0;
 if(o->module.stage){e=ssx3_gameplay_module_replay_abort(&o->module);if(o->module.stage)return e?e:EBUSY;if(e&&!o->error)o->error=e;}
 if(o->avalanche.phase){e=ssx3_avalanche_restore_cancel(&o->avalanche,&ready);if(!ready)return e?e:EBUSY;if(e&&!o->error)o->error=e;}
 if(o->crowd.stage){e=ssx3_grid_crowd2d_snapshot_abort(&o->crowd);if(o->crowd.stage)return e?e:EBUSY;if(e&&!o->error)o->error=e;}
 if(o->crowd3d_started){e=ssx3_grid_crowd3d_snapshot_abort(o->game->crowd3d);o->crowd3d_started=0;if(e&&!o->error)o->error=e;}
 if(o->effects_started){e=ssx3_grid_effect_groups_snapshot_abort(o->game->effect_groups);o->effects_started=0;if(e&&!o->error)o->error=e;}
 if(o->actors.stage){e=ssx3_grid_actor_snapshot_abort(&o->actors);if(o->actors.stage)return e?e:EBUSY;if(e&&!o->error)o->error=e;}
 if(o->focus.stage){e=ssx3_player_focus_replay_abort(&o->focus);if(o->focus.stage)return e?e:EBUSY;if(e&&!o->error)o->error=e;}
 if(o->refresh.stage){e=ssx3_replay_snapshot_refresh_abort(&o->refresh);if(e&&!o->error)o->error=e;}
 o->game->replay_restore_damaged=1;e=o->error;release(o);*done=1;return e;
}
