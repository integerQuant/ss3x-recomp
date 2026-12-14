#include "replay/replay_snapshot.h"
#include "replay/replay_frames.h"
#include "replay/gameplay_module_replay.h"
#include "gameplay/gameplay_owner.h"
#include "replay/replay_restore.h"
#include "services/actor.h"
#include "services/process_callbacks.h"
#include "rendering/gameplay_actor_registry.h"
#include "gameplay/gameplay_world.h"
#include "services/game_process_context.h"
#include "frontend/first_state_owner.h"
#include "services/game_services.h"
#include "player/player_manager.h"
#include "player/player_focus.h"
#include "replay/player_manager_replay.h"
#include "grid/avalanche_snapshot.h"
#include "rendering/grid_crowd2d.h"
#include "rendering/grid_crowd3d.h"
#include "rendering/grid_effect_groups.h"
#include "grid/grid_actor_snapshot.h"
#include "replay/player_focus_replay.h"
#include <errno.h>
#include <stdio.h>
static int snapshot(struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *f,uint32_t *split)
{
 if(!g||!g->constructed||!g->process||!g->process->frontend||!g->process->frontend->services||!g->world||!g->players||!g->actor_registry||!g->actor_registry->script_loan||!g->crowd2d||!g->crowd3d||!g->effect_groups||!g->players->focus||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 if(f->timing==SSX3_FRAME_RECOVERY){
  if(split||!ssx3_replay_restore_scope_current(g))return EBUSY;
 }else if(f->timing!=SSX3_FRAME_STANDARD)return EINVAL;
 if(split){
  if(g->schedule.checkpoint_writer!=f||g->players->domain_timing.owner!=&g->schedule||
     g->actor_registry->actors.physics_owner!=&g->schedule||!g->schedule.suffix_complete||
     !g->schedule.checkpoint_due||!g->players->domain_timing.clock.paused)return EBUSY;
 }else if(g->schedule.checkpoint_writer||g->update_frame.handoff_generation||g->actor_registry->actors.physics_rate||g->players->domain_timing.owner)return EBUSY;
 if(!g->process->callbacks||!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 int admission=ssx3_replay_restore_admit_frame(g);if(admission)return admission;
 if(g->replay_restore_scope&&g->replay_restore_scope->restore_users)return EBUSY;
 if(g->module_stop_active||g->module_runtime_unpublished||g->players->frame.active||g->players->frame_executing)return EBUSY;
 struct ssx3_game_services_owner *services=g->process->frontend->services;struct ssx3_gameplay_actor_registry *a=g->actor_registry;
 int e;const char *stage;
#define SNAPSHOT_STEP(label,call) do {stage=label;e=(call);if(e)goto failed;} while(0)
 if(!split)SNAPSHOT_STEP("rewind",ssx3_replay_frame_rewind_write(f));
 SNAPSHOT_STEP("process",ssx3_game_services_replay_process_write(services,f));
 SNAPSHOT_STEP("services",ssx3_game_services_replay_write(services,f));
 SNAPSHOT_STEP("module",ssx3_gameplay_module_replay_write(g,f));
 SNAPSHOT_STEP("players",ssx3_player_manager_replay_write(g->players,f));
 struct ssx3_avalanche_snapshot avalanche;SNAPSHOT_STEP("avalanche",ssx3_avalanche_snapshot_write(&g->process->avalanche,&avalanche));
 SNAPSHOT_STEP("avalanche_bytes",ssx3_replay_frame_write(f,avalanche.bytes,sizeof avalanche.bytes));
 SNAPSHOT_STEP("wscript",ssx3_game_services_wscript_replay_write(services,a->script_loan,f));
 SNAPSHOT_STEP("crowd2d",ssx3_grid_crowd2d_snapshot_write(g->crowd2d,f));
 SNAPSHOT_STEP("crowd3d",ssx3_grid_crowd3d_snapshot_write(g->crowd3d,f));
 SNAPSHOT_STEP("effect_groups",ssx3_grid_effect_groups_snapshot_write(g->effect_groups,f));
 if(split)*split=f->bytes;
 else {uint32_t written=0;SNAPSHOT_STEP("bucket1",ssx3_grid_actor_snapshot_write(&a->actors,1,f,&written));
 SNAPSHOT_STEP("bucket8",ssx3_grid_actor_snapshot_bucket8_write(&a->actors,f,&written));}
 SNAPSHOT_STEP("focus",ssx3_player_focus_replay_write(g->players->focus,&a->changes,f));
#undef SNAPSHOT_STEP
 return 0;
failed:
 fprintf(stderr,"REPLAY_SNAPSHOT_FAILURE stage=%s error=%d bytes=%u encoding=%d state=%d current=%d current_phase=%d players=%d human=%d computer=%d computer_actor=%d focus_count=%zu focus_objects=%u\n",stage,e,f->bytes,(int)f->encoding,g->state_service.current,g->players->state,g->players->current_phase,g->players->player_count,g->players->human_count,g->players->computer_count,g->players->computer_actor_count,g->players->focus->count,g->players->focus->state);
 return e;
}

int ssx3_replay_snapshot_write(struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *f)
{return snapshot(g,f,NULL);}
int ssx3_replay_snapshot_split(struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *f,uint32_t *split)
{return split?snapshot(g,f,split):EINVAL;}

#include "player/player_owner.h"
#include "physics/player_nearby_query.h"
#include "scene/scene_spatial_query.h"
#include "frontend/menu_scene_lifetime.h"
#include "frontend/menu_mesh_scene.h"
#include "gameplay/game_view_layout.h"
#include "gameplay/game_view.h"
#include "gameplay/game_view_controller.h"
#include <string.h>
int ssx3_replay_snapshot_refresh(struct ssx3_replay_snapshot_refresh *o,struct ssx3_native_gameplay_state *g,int *done)
{
 if(!o||!g||!g->actor_registry||!g->players||!g->world||!g->views||!done)return EINVAL;*done=0;
 if(g->update_frame.handoff_generation||g->actor_registry->actors.physics_rate||g->players->domain_timing.owner)return EBUSY;
 if(o->stage&&o->game!=g)return EBUSY;if(o->cancelling)return EBUSY;if(o->error)return o->error;
 if(!o->stage){o->game=g;o->stage=1;}
 int e;
 if(o->stage==1){e=ssx3_grid_actor_process_update_spatial(&g->actor_registry->actors,1);if(e)return o->error=e;o->stage=2;}
 if(o->stage==2){if(g->players->player_count<0||g->players->player_count>6)return o->error=ERANGE;
  while(o->index<(unsigned)g->players->player_count){struct ssx3_player *p=g->players->players[o->index];
   if(!p||p->manager_owner!=g->players||p->nearby.scene!=&g->world->spatial)return o->error=ENODATA;
   struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);int32_t hips=p->load_prefix.binding.hips;
   if(!scene||!scene->bone_transforms||hips<0||(size_t)hips>=scene->pose_count)return o->error=ENODATA;
   struct ssx3_scene_spatial_box bounds;memcpy(bounds.minimum,p->motion.pose_460,16);memcpy(bounds.maximum,p->motion.pose_470,16);
   if(o->nearby_owner&&o->nearby_owner!=p)return EBUSY;
   if(!o->nearby_owner){e=ssx3_player_nearby_refresh(&p->nearby,&bounds);if(e)return o->error=e;o->nearby_owner=p;}
   e=ssx3_player_nearby_select_lights(&p->nearby,scene->bone_transforms[hips],p->load_prefix.lights);if(e)return o->error=e;
   e=ssx3_player_nearby_complete(&p->nearby,g->dynamic_objects);if(e)return o->error=e;o->nearby_owner=NULL;++o->index;
  }o->index=0;o->stage=3;
 }
 if(o->stage==3){if(g->views->active_count>2)return o->error=ERANGE;
  while(o->index<g->views->active_count){struct ssx3_game_view *view=g->views->owned_views[o->index];if(!view)return o->error=ENODATA;
   if(o->view_owner&&o->view_owner!=view)return EBUSY;
   if(!o->view_owner){if(view->controller&&view->controller->frame_replay_op.stage)return EBUSY;o->view_owner=view;}
   e=ssx3_game_view_update(view);if(view->controller&&view->controller->frame_replay_op.stage)o->view_started=1;
   if(e)return o->error=e;o->view_owner=NULL;o->view_started=0;++o->index;}
 }
 memset(o,0,sizeof *o);*done=1;return 0;
}
int ssx3_replay_snapshot_refresh_abort_continue(struct ssx3_replay_snapshot_refresh *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o||!o->stage)return EINVAL;
 if(o->cancel_running)return EBUSY;o->cancel_running=1;o->cancelling=1;if(!o->cancel.operation_error)o->cancel.operation_error=o->error;int error=0;
 if(o->view_started&&o->view_owner&&o->view_owner->controller&&o->view_owner->controller->frame_replay_op.stage){struct ssx3_sound_cancel_outcome child={0};
  error=ssx3_game_view_controller_replay_abort_continue(&o->view_owner->controller->frame_replay_op,&child);
  if(child.operation_error&&!o->cancel.operation_error)o->cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!o->cancel.cleanup_error)o->cancel.cleanup_error=child.cleanup_error;if(!child.completed)goto pending;}
 o->view_started=0;o->view_owner=NULL;
 if(o->nearby_owner){struct ssx3_player *player=o->nearby_owner;
  if(player->manager_owner!=o->game->players||player->nearby.scene!=&o->game->world->spatial){error=EINVAL;goto pending;}
  ssx3_player_nearby_close(&player->nearby);o->nearby_owner=NULL;error=ssx3_player_nearby_open(&player->nearby,&o->game->world->spatial);
  if(error&&!o->cancel.cleanup_error)o->cancel.cleanup_error=error;}
 *out=o->cancel;out->completed=1;memset(o,0,sizeof *o);return out->cleanup_error;
pending:o->cancel_running=0;*out=o->cancel;return error?error:EBUSY;
}
int ssx3_replay_snapshot_refresh_abort(struct ssx3_replay_snapshot_refresh *o)
{
 struct ssx3_sound_cancel_outcome out={0};int error=ssx3_replay_snapshot_refresh_abort_continue(o,&out);
 return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):error;
}
