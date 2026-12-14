#include "replay/replay_restore.h"
#include "replay/replay_timed_state.h"
#include "replay/replay_owner.h"
#include "gameplay/gameplay_owner.h"
#include "gameplay/gameplay_course_input.h"
#include "services/startup_states.h"
#include "services/actor.h"
#include "rendering/gameplay_actor_registry.h"
#include "gameplay/gameplay_world.h"
#include "services/game_process_context.h"
#include "frontend/first_state_owner.h"
#include "services/game_services.h"
#include "player/player_manager.h"
#include "player/player_owner.h"
#include "physics/player_nearby_query.h"
#include "physics/player_impact.h"
#include "scripts/wscript_process.h"
#include "replay/player_manager_replay.h"
#include "replay/player_manager_replay.h"
#include "replay/player_manager_replay.h"
#include "rendering/renderer_internal.h"
#include "rendering/renderer_owner.h"
#include "rendering/renderer_owner.h"
#include "replay/replay_frames.h"
#include "rendering/grid_crowd3d.h"
#include "rendering/grid_effect_groups.h"
#include "grid/grid_surface_effect_snapshot.h"
#include "grid/grid_surface_effect_manager.h"
#include "grid/grid_actor_change_queue.h"
#include "player/player_focus.h"
#include <errno.h>
#include <stdio.h>
#include <limits.h>
#include <string.h>
static int scope_begin(struct ssx3_replay_restore_scope *o,struct ssx3_native_gameplay_state *g,const void *owner,int views)
{
 if(!o||o->game||o->actor||o->owner||o->cancel||o->cancel_context||o->timed_seek||o->timed_frame||o->restore_users||o->cancelling||!g||!g->constructed||!owner)return EINVAL;
 if(g->update_frame.handoff_generation||o->views_only)return EBUSY;
 if(views){
  const struct ssx3_gameplay_schedule *s=&g->schedule;
  if(!g->replay||!g->replay->timed_position||!g->players||!g->actor_registry||!g->replay_frame_operation||
     !s->active||!s->row_active||s->running||s->starting||s->stage||s->legacy||s->error||s->aborting||s->releasing||
     g->replay_restore_damaged||g->players->frame.active||g->players->contact_dispatching||g->players->state3_pose_frame.stage||
     g->replay->timeline||g->replay->seek||g->replay->physical_writer||g->replay->physical_inputs.read_mask||
     g->replay->physical_inputs.pending_active||g->replay->timed_request)return EBUSY;
  const struct ssx3_player_domain_timing *domain=&g->players->domain_timing;
  const struct ssx3_grid_actor_process *world=&g->actor_registry->actors;
  if(domain->owner!=s||!domain->clock.paused||domain->playback!=g->replay->timed_position||
     domain->playback->domain!=domain||domain->playback->recorded_cutoff||domain->clock.completed!=s->committed||
     domain->playback->stop_requested||domain->playback->retire||domain->playback->cursor!=g->replay->physical_inputs.cursor||
     domain->generation!=g->players->physics_generation||domain->epoch!=g->players->physics_epoch||
     domain->prepared||domain->closing||domain->packet_owner||domain->error||domain->world||
     world->physics_owner!=s||world->physics_rate!=90||world->physics_running||world->physics_stage||
     world->physics_aborting||world->physics_error)return ESTALE;
 }else if((g->actor_registry&&g->actor_registry->actors.physics_rate)||(g->players&&g->players->domain_timing.owner))return EBUSY;
 if(g->replay_restore_scope||g->replay_restore_active)return EBUSY;
 int restart_child=ssx3_native_gameplay_course_input_is_restart_child(g,owner);
 if(g->course_restart.owner&&!restart_child)return EBUSY;
 if(g->restart_request.owner){
  int admitted_parent=restart_child&&(g->restart_request.owner==g->course_restart.owner||
   (g->course_restart.owner==g&&g->restart_request.kind==13&&
    (g->state_thirteen.stage==7||(g->restart_request.branch==14&&g->state_fourteen.select_stage==4&&g->state_fourteen.stage==4))));
  if(!admitted_parent)return EBUSY;
 }
 if(!g->module_parent||!g->module_parent->source_actor){fprintf(stderr,"REPLAY_RESTORE_ADMISSION_FAILURE provider=source_actor parent=%u actor=%u\n",g->module_parent!=NULL,g->module_parent&&g->module_parent->source_actor!=NULL);return ENODATA;}
 struct ssx3_native_actor *actor=g->module_parent->source_actor;
 if(!ssx3_native_actor_is_current(actor))return EPERM;
 if(g->activation.stage||g->replay_draw_operation)return EBUSY;
 struct ssx3_native_actor_operation *operation=NULL;
 if(g->replay_frame_operation){
  if(!ssx3_native_actor_operation_current(actor,g->replay_frame_operation))return EBUSY;
  operation=g->replay_frame_operation->previous?g->replay_frame_operation->previous:g->replay_frame_operation;
 }else if(g->replay_update_operation){
  if(!ssx3_native_actor_operation_current(actor,g->replay_update_operation))return EBUSY;
  operation=g->replay_update_operation;
 }else if(g->update_frame.stage||g->stream_frame.stage||g->ui_frame.stage||g->simulation_frame.stage)return EBUSY;
 int e=operation?ssx3_native_actor_scope_begin_operation(actor,o,operation):ssx3_native_actor_scope_begin(actor,o);if(e)return e;
 o->game=g;o->actor=actor;o->owner=owner;o->views_only=views;g->replay_restore_scope=o;g->replay_restore_active=1;return 0;
}
int ssx3_replay_restore_scope_begin(struct ssx3_replay_restore_scope *o,struct ssx3_native_gameplay_state *g,const void *owner)
{return scope_begin(o,g,owner,0);}
int ssx3_replay_view_scope_begin(struct ssx3_replay_restore_scope *o,struct ssx3_native_gameplay_state *g,const void *owner)
{return scope_begin(o,g,owner,1);}
int ssx3_replay_restore_scope_current(const struct ssx3_native_gameplay_state *g)
{
 return g&&g->replay_restore_scope&&g->replay_restore_active&&
  ssx3_native_actor_scope_current(g->replay_restore_scope->actor,g->replay_restore_scope);
}
int ssx3_replay_restore_admit_frame(const struct ssx3_native_gameplay_state *g)
{
 if(!g)return EINVAL;
 if(g->replay_restore_active&&!ssx3_replay_restore_scope_current(g))return EBUSY;
 if(g->replay_restore_damaged&&!g->replay_restore_active)return ENOTRECOVERABLE;
 return 0;
}
int ssx3_replay_restore_frame_enter(struct ssx3_native_gameplay_state *g,struct ssx3_native_actor_operation *o,enum ssx3_replay_source_frame kind)
{
 if(!g||!o||!g->constructed||kind<SSX3_REPLAY_SOURCE_STREAM||kind>SSX3_REPLAY_SOURCE_SIMULATION)return EINVAL;
 if(!g->module_parent||!g->module_parent->source_actor)return ENODATA;
 struct ssx3_native_actor *actor=g->module_parent->source_actor;
 if(!ssx3_native_actor_is_current(actor))return EPERM;
 if(g->replay_frame_operation||g->replay_draw_operation||g->activation.stage)return EBUSY;
 int e=ssx3_replay_restore_admit_frame(g);if(e)return e;
 if(g->replay_update_operation&&!ssx3_native_actor_operation_current(actor,g->replay_update_operation)&&
    !(ssx3_replay_restore_scope_current(g)&&!g->update_frame.stage))return EBUSY;
 if((kind!=SSX3_REPLAY_SOURCE_STREAM&&g->stream_frame.stage)||
    (kind!=SSX3_REPLAY_SOURCE_UI&&g->ui_frame.stage)||(kind!=SSX3_REPLAY_SOURCE_SIMULATION&&g->simulation_frame.stage)||
    (!g->replay_update_operation&&g->update_frame.stage))return EBUSY;
 e=ssx3_native_actor_operation_begin(actor,o,NULL);if(e)return e;
 g->replay_frame_operation=o;return 0;
}
int ssx3_replay_restore_frame_leave(struct ssx3_native_gameplay_state *g,struct ssx3_native_actor_operation *o)
{
 if(!g||!o||g->replay_frame_operation!=o)return EINVAL;
 int e=ssx3_native_actor_operation_end(o);if(e)return e;g->replay_frame_operation=NULL;return 0;
}
int ssx3_replay_restore_scope_set_cancel(struct ssx3_replay_restore_scope *o,int (*cancel)(void *,struct ssx3_sound_cancel_outcome *),void *context)
{
 if(!o||!o->game||!cancel)return EINVAL;
 if(!ssx3_replay_restore_scope_current(o->game))return EBUSY;
 if(o->cancel||o->cancelling)return EBUSY;
 o->cancel=cancel;o->cancel_context=context;return 0;
}
struct scope_cancel_call {struct ssx3_replay_restore_scope *scope;int error;struct ssx3_sound_cancel_outcome out;};
static void scope_cancel_source(void *context)
{
 struct scope_cancel_call *call=context;struct ssx3_replay_restore_scope *o=call->scope;
 if(!o->game||!ssx3_replay_restore_scope_current(o->game)){call->error=EBUSY;return;}
 if(!o->cancel){call->error=ENODATA;return;}if(o->cancelling){call->error=EBUSY;return;}
 struct ssx3_native_gameplay_state *game=o->game;
 int (*cancel)(void *,struct ssx3_sound_cancel_outcome *)=o->cancel;void *value=o->cancel_context;
 o->cancelling=1;call->error=cancel(value,&call->out);
 if(game->replay_restore_scope==o)o->cancelling=0;
 if(call->out.completed&&game->replay_restore_scope==o){call->out.completed=0;if(!call->error)call->error=EBUSY;}
}
int ssx3_replay_restore_scope_cancel_continue(struct ssx3_replay_restore_scope *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o||!o->actor||!o->game)return EINVAL;
 struct scope_cancel_call call={.scope=o};int error=0;
 if(!ssx3_native_actor_call_scoped(o->actor,o,scope_cancel_source,&call,&error))return error?error:EIO;
 *out=call.out;return out->completed?out->cleanup_error:call.error;
}
int ssx3_replay_restore_scope_cancel(struct ssx3_replay_restore_scope *o,int *done)
{
 if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};int error=ssx3_replay_restore_scope_cancel_continue(o,&out);
 *done=out.completed;return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):error;
}
int ssx3_replay_restore_scope_end(struct ssx3_replay_restore_scope *o)
{
 if(!o||!o->game||!o->actor||!o->owner)return EINVAL;
 if(o->game->replay_restore_scope!=o||!o->game->replay_restore_active)return EINVAL;
 if(o->restore_users||o->timed_seek||o->timed_frame)return EBUSY;
 int e=ssx3_native_actor_scope_end(o->actor,o);if(e)return e;
 o->game->replay_restore_scope=NULL;o->game->replay_restore_active=0;memset(o,0,sizeof *o);return 0;
}
int ssx3_replay_restore_scope_call(struct ssx3_replay_restore_scope *o,void (*operation)(void *),void *context,int *error)
{
 if(!error)return 0;*error=0;
 if(!o||!o->actor||!o->game||o->game->replay_restore_scope!=o){*error=EINVAL;return 0;}
 return ssx3_native_actor_call_scoped(o->actor,o,operation,context,error);
}
static int failed(struct ssx3_replay_restore *o,int e)
{
 if(!o->error)fprintf(stderr,"REPLAY_RESTORE_FAILURE stage=%u error=%d timing=%d tick=%d player_tick=%u\n",
  o->stage,e,o->frame?(int)o->frame->timing:-1,o->frame?o->frame->tick:-1,
  o->game&&o->game->players?o->game->players->tick:0);
 o->error=e;return e;
}
static int restore_cancel(void *context,struct ssx3_sound_cancel_outcome *out)
{return ssx3_replay_restore_abort_continue(context,out);}
static int release(struct ssx3_replay_restore *o)
{
 if(!o->scope_loan||o->scope_loan->restore_users!=1||!ssx3_replay_restore_scope_current(o->game))return EINVAL;
 if(o->frame_loan&&!o->frame->reference_borrowers)return EINVAL;
 --o->scope_loan->restore_users;
 if(o->scope_loan==&o->scope){int e=ssx3_replay_restore_scope_end(&o->scope);if(e){++o->scope_loan->restore_users;return e;}}
 if(o->frame_loan)--o->frame->reference_borrowers;
 memset(o,0,sizeof *o);return 0;
}
int ssx3_replay_restore_continue(struct ssx3_replay_restore *o,struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *f,struct ssx3_renderer *renderer,struct ssx3_native_sound_context *sound,int *done)
{
 struct ssx3_replay_restore_scope *scope=o&&o->stage?o->scope_loan:(g?g->replay_restore_scope:NULL);
 return ssx3_replay_restore_continue_scoped(o,g,f,renderer,sound,scope,done);
}
int ssx3_replay_restore_continue_scoped(struct ssx3_replay_restore *o,struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *f,struct ssx3_renderer *renderer,struct ssx3_native_sound_context *sound,struct ssx3_replay_restore_scope *scope,int *done)
{
 if(!o||!g||!g->constructed||!f||!renderer||!sound||!done)return EINVAL;
 *done=0;if(scope&&scope->views_only)return ENOTSUP;
 if(g->update_frame.handoff_generation||(g->actor_registry&&g->actor_registry->actors.physics_rate)||(g->players&&g->players->domain_timing.owner))return EBUSY;
 if(!g->module_parent||!g->module_parent->source_actor){fprintf(stderr,"REPLAY_RESTORE_ADMISSION_FAILURE provider=source_actor parent=%u actor=%u\n",g->module_parent!=NULL,g->module_parent&&g->module_parent->source_actor!=NULL);return ENODATA;}
 if(!ssx3_native_actor_is_current(g->module_parent->source_actor))return EPERM;
 if(o->stage&&(o->game!=g||o->frame!=f||o->renderer!=renderer||o->sound!=sound))return EBUSY;
 if(o->stage&&(scope!=o->scope_loan||!ssx3_replay_restore_scope_current(g)))return EBUSY;
 if(o->aborting)return EBUSY;
 if(o->error)return o->error;o->pending=0;
 if(!o->stage&&(f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||f->timing==SSX3_FRAME_SPLIT))return ENOTSUP;
 struct ssx3_native_first_state_process *front=g->process?g->process->frontend:NULL;
 if(!front||!front->services||!front->renderer_owner||!g->world||!g->world->render||!g->players||
    !g->actor_registry||!g->actor_registry->script_loan||!g->crowd2d||!g->crowd3d||
    !g->effect_groups||!g->players->focus||!g->surface_effects){
  fprintf(stderr,"REPLAY_RESTORE_ADMISSION_FAILURE process=%u frontend=%u services=%u renderer_owner=%u world=%u render=%u players=%u registry=%u script=%u crowd2d=%u crowd3d=%u effects=%u focus=%u surface=%u\n",g->process!=NULL,front!=NULL,front&&front->services!=NULL,front&&front->renderer_owner!=NULL,g->world!=NULL,g->world&&g->world->render!=NULL,g->players!=NULL,g->actor_registry!=NULL,g->actor_registry&&g->actor_registry->script_loan!=NULL,g->crowd2d!=NULL,g->crowd3d!=NULL,g->effect_groups!=NULL,g->players&&g->players->focus!=NULL,g->surface_effects!=NULL);
  return o->stage?failed(o,ESTALE):ENODATA;
 }
 if(!o->stage){
  if(scope){if(scope!=g->replay_restore_scope||scope->game!=g||scope->restore_users||!ssx3_replay_restore_scope_current(g))return EBUSY;}
  else if(g->replay_restore_active||g->replay_restore_scope)return EBUSY;
  if(g->state_service.module_snapshot_active||g->world->closing||g->module_stop_active||g->module_runtime_unpublished)return EBUSY;
  struct ssx3_wscript_process *script=g->actor_registry->script_loan;
  if(g->players->contact_dispatching||g->players->frame.active||g->players->frame_executing||g->actor_registry->actors.danger_frame_borrowers||
     script->vm_depth||script->vm_continuation||script->current_contact||script->current_impact||
     g->players->focus->snapshot_active||g->players->focus->frame.stage||g->surface_effects->snapshot_active||g->surface_effects->retiring||
     g->crowd2d->snapshot_active||ssx3_grid_crowd3d_snapshot_active(g->crowd3d)||ssx3_grid_effect_groups_snapshot_active(g->effect_groups)||
     g->actor_registry->actors.retirement_owned_active||g->actor_registry->actors.buckets[1].retirement_kind||g->actor_registry->actors.buckets[8].retirement_kind||
     g->actor_registry->actors.buckets[1].merge_running||g->actor_registry->actors.buckets[8].merge_running)return EBUSY;
  for(unsigned i=0;i<6;i++)if(g->players->players[i]&&ssx3_player_impact_pending(&g->players->players[i]->impact_publication))return EBUSY;
  if(f->reference_borrowers==UINT_MAX)return EOVERFLOW;
  if(scope&&scope->timed_seek&&scope->timed_frame!=f)return EBUSY;
  if(f->timing!=SSX3_FRAME_STANDARD&&(!scope||!scope->timed_seek||scope->timed_frame!=f))return ENOTSUP;
  if(f->timing==SSX3_FRAME_ASSEMBLED){
   if(!scope)return ENOTSUP;
   int admitted=ssx3_replay_timed_state_preflight(g,f);if(admitted)return admitted;
  }
  struct ssx3_replay_frame scan=*f;ssx3_replay_frame_rewind_read(&scan);
  int preflight=ssx3_game_services_replay_scan(g->process->frontend->services,&scan);if(preflight){fprintf(stderr,"REPLAY_RESTORE_PREFLIGHT_FAILURE phase=services error=%d cursor=%zu bytes=%u\n",preflight,(size_t)(scan.read_cursor-scan.payload),scan.bytes);return preflight;}
  preflight=ssx3_gameplay_module_replay_preflight(g,&scan);if(preflight){fprintf(stderr,"REPLAY_RESTORE_PREFLIGHT_FAILURE phase=module error=%d cursor=%zu bytes=%u\n",preflight,(size_t)(scan.read_cursor-scan.payload),scan.bytes);return preflight;}
  if(!scope){int e=ssx3_replay_restore_scope_begin(&o->scope,g,o);if(e)return e;
   e=ssx3_replay_restore_scope_set_cancel(&o->scope,restore_cancel,o);if(e){int released=ssx3_replay_restore_scope_end(&o->scope);return released?released:e;}scope=&o->scope;}
  o->scope_loan=scope;++scope->restore_users;
  o->game=g;o->frame=f;o->renderer=renderer;o->sound=sound;o->stage=1;
  ++f->reference_borrowers;o->frame_loan=1;
 }
 struct ssx3_gameplay_actor_registry *a=g->actor_registry;
 struct ssx3_game_services_owner *services=g->process->frontend->services;
 int e,ready=0;
 if(o->stage==1){
  if(!o->queries_retired){
   if(g->players->player_count<0||g->players->player_count>6)return failed(o,ERANGE);
   for(int32_t i=0;i<g->players->player_count;i++){struct ssx3_player *p=g->players->players[i];if(!p||p->nearby.scene!=&g->world->spatial)return failed(o,ENODATA);}
   for(int32_t i=0;i<g->players->player_count;i++){struct ssx3_player *p=g->players->players[i];
    e=ssx3_player_impact_clear(&p->impact_publication);if(e)return failed(o,e);
    ssx3_player_nearby_close(&p->nearby);e=ssx3_player_nearby_open(&p->nearby,&g->world->spatial);if(e)return failed(o,e);
   }
   struct ssx3_player_focus_list *focus=g->players->focus;
   if(a->changes.focus!=focus||focus->state>512||focus->state>a->changes.capacity||(focus->state&&!a->changes.objects))return failed(o,ENODATA);
   for(uint32_t i=0;i<focus->state;i++)if(!a->changes.objects[i])return failed(o,ENODATA);
   ssx3_grid_actor_change_reset(&a->changes);o->queries_retired=1;
  }
  e=ssx3_surface_effect_snapshot_retire_members(g->surface_effects,&o->surface_retire,&ready);if(e)return failed(o,e);if(!ready)return failed(o,EIO);
  e=ssx3_grid_crowd2d_snapshot_clear(g->crowd2d);if(e)return failed(o,e);
  e=ssx3_grid_crowd3d_snapshot_abort(g->crowd3d);if(e)return failed(o,e);
  e=ssx3_grid_effect_groups_snapshot_abort(g->effect_groups);if(e)return failed(o,e);
  o->stage=2;
 }
 if(o->stage==2){struct ssx3_sound_cancel_outcome child={0};e=ssx3_grid_actor_process_retire_owned_continue(&a->actors,&child);
  if(child.operation_error&&!o->cancel.operation_error)o->cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!o->cancel.cleanup_error)o->cancel.cleanup_error=child.cleanup_error;
  if(!child.completed){if(ssx3_grid_actor_process_retirement_owned_pending(&a->actors,e)){o->pending=1;return e?e:EBUSY;}return failed(o,e?e:EIO);}
  if(e||child.operation_error||child.cleanup_error)return failed(o,child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e);o->stage=3;}
 if(o->stage==3){o->actor_domain=1;o->stage=4;}
 if(o->stage==4){e=ssx3_native_grid_actor_activate_objects(&g->world->parent.grid);if(e)return failed(o,e);ssx3_replay_frame_rewind_read(f);o->stage=5;}
 if(o->stage==5){e=ssx3_game_services_replay_process_restore(services,f);if(e)return failed(o,e);ssx3_scene_setting_world_invalidate_queries(&g->process->scene_settings);o->stage=6;}
 if(o->stage==6){e=ssx3_game_services_replay_restore(services,f);if(e)return failed(o,e);o->stage=7;}
 if(o->stage==7){e=ssx3_gameplay_module_replay_prepare(&o->module,g,f,&ready);if(e){if(o->module.error)return failed(o,o->module.error);return failed(o,e);}if(!ready)return failed(o,EIO);o->stage=8;}
 if(o->stage==8){e=ssx3_player_manager_replay_restore(g->players,f,renderer,&g->world->render->player_effects_tuning);if(e)return failed(o,e);o->stage=9;}
 if(o->stage==9){struct ssx3_avalanche_snapshot image;e=ssx3_replay_frame_read(f,image.bytes,sizeof image.bytes);if(e)return failed(o,e);
  e=ssx3_avalanche_restore_begin(&o->avalanche,&g->process->avalanche,g,g->world->render,sound,&image);if(e)return failed(o,e);o->stage=10;}
 if(o->stage==10){e=ssx3_avalanche_restore_continue(&o->avalanche,&ready);
  if(o->avalanche.cancel.operation_error&&!o->cancel.operation_error)o->cancel.operation_error=o->avalanche.cancel.operation_error;
  if(o->avalanche.cancel.cleanup_error&&!o->cancel.cleanup_error)o->cancel.cleanup_error=o->avalanche.cancel.cleanup_error;
  if(e){if(o->avalanche.error)return failed(o,o->avalanche.error);if(o->avalanche.pending_io){o->pending=1;return e;}return failed(o,e);}if(!ready)return failed(o,EIO);o->stage=11;}
 if(o->stage==11){e=ssx3_game_services_wscript_replay_restore(services,a->script_loan,f);if(e)return failed(o,e);o->stage=12;}
 if(o->stage==12){o->crowd_started=1;e=ssx3_grid_crowd2d_snapshot_prepare(&o->crowd,g->crowd2d,&g->world->parent.grid.world,&g->dynamic_objects,f);if(e)return failed(o,e);o->stage=13;}
 if(o->stage==13){o->crowd3d_started=1;e=ssx3_grid_crowd3d_snapshot_prepare(g->crowd3d,f);if(e)return failed(o,e);o->stage=14;}
 if(o->stage==14){o->effects_started=1;e=ssx3_grid_effect_groups_snapshot_prepare(g->effect_groups,f);if(e)return failed(o,e);o->stage=15;}
 if(o->stage==15){e=ssx3_grid_actor_snapshot_restore_producers(&o->actors,&a->services,1,f,&ready);if(e){if(o->actors.error)return failed(o,o->actors.error);return failed(o,e);}if(!ready)return failed(o,EIO);o->stage=16;}
 if(o->stage==16){e=ssx3_gameplay_module_replay_finish(&o->module,&ready);if(e){if(o->module.error)return failed(o,o->module.error);return failed(o,e);}if(!ready)return failed(o,EIO);o->stage=17;}
 if(o->stage==17){e=ssx3_grid_crowd2d_snapshot_finish(&o->crowd,&ready);if(e)return failed(o,e);if(!ready)return failed(o,EIO);o->stage=18;}
 if(o->stage==18){e=ssx3_grid_crowd3d_snapshot_finish(g->crowd3d);if(e)return failed(o,e);o->stage=19;}
 if(o->stage==19){e=ssx3_grid_effect_groups_snapshot_finish(g->effect_groups);if(e)return failed(o,e);o->stage=20;}
 if(o->stage==20){e=ssx3_grid_actor_snapshot_restore(&o->actors,&a->services,1,f,&ready);
  if(o->actors.cancel.operation_error&&!o->cancel.operation_error)o->cancel.operation_error=o->actors.cancel.operation_error;
  if(o->actors.cancel.cleanup_error&&!o->cancel.cleanup_error)o->cancel.cleanup_error=o->actors.cancel.cleanup_error;
  if(e){if(o->actors.error)return failed(o,o->actors.error);if(o->actors.flush_pending){o->pending=1;return e;}return failed(o,e);}if(!ready)return failed(o,EIO);o->stage=21;}
 if(o->stage==21){e=ssx3_grid_actor_snapshot_bucket8_restore(&o->actors,&a->services,f,&ready);if(e)return failed(o,e);if(!ready)return failed(o,EIO);o->stage=22;}
 if(o->stage==22){e=ssx3_player_focus_replay_restore(&o->focus,g->players->focus,&a->changes,&a->services,f,&ready);if(e){if(o->focus.error)return failed(o,o->focus.error);return failed(o,e);}if(!ready)return failed(o,EIO);o->stage=23;}
 if(o->stage==23){e=ssx3_replay_snapshot_refresh(&o->refresh,g,&ready);if(e)return failed(o,e);if(!ready)return failed(o,EIO);o->stage=24;}

 if(o->stage==24&&f->timing==SSX3_FRAME_ASSEMBLED){
  e=ssx3_replay_timed_state_rebuilt(g,f);if(e)return failed(o,e);
  o->stage=25;
 }
 e=release(o);if(e)return failed(o,e);g->replay_restore_damaged=0;*done=1;return 0;
}
int ssx3_replay_restore_pending(const struct ssx3_replay_restore *o)
{return o&&o->pending&&!o->error&&!o->aborting&&!o->cancel_running;}
static void restore_join(struct ssx3_replay_restore *o,const struct ssx3_sound_cancel_outcome *child)
{
 if(child->operation_error&&!o->cancel.operation_error)o->cancel.operation_error=child->operation_error;
 if(child->cleanup_error&&!o->cancel.cleanup_error)o->cancel.cleanup_error=child->cleanup_error;
}
static int restore_wait(struct ssx3_replay_restore *o,struct ssx3_sound_cancel_outcome *out,int error)
{o->cancel_running=0;*out=o->cancel;return error?error:EBUSY;}
int ssx3_replay_restore_abort_continue(struct ssx3_replay_restore *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o||!o->stage)return EINVAL;
 if(!ssx3_replay_restore_scope_current(o->game))return EBUSY;if(o->cancel_running)return EBUSY;
 if(!o->game->actor_registry||(o->actor_domain&&(!o->game->players||!o->game->players->focus))||
    (o->crowd_started&&!o->game->crowd2d)||(o->crowd3d_started&&!o->game->crowd3d)||
    (o->effects_started&&!o->game->effect_groups))return ESTALE;
 o->cancel_running=1;
 if(!o->aborting){if(!o->cancel.operation_error)o->cancel.operation_error=o->error;
  if(o->stage==2&&o->game->actor_registry->actors.retirement_owned_active){int diagnostic=0,e=ssx3_grid_actor_process_retirement_owned_handoff_error(&o->game->actor_registry->actors,&diagnostic);
   if(diagnostic&&!o->cancel.operation_error)o->cancel.operation_error=diagnostic;if(e)return restore_wait(o,out,e);}
  o->aborting=1;o->surface_retire=0;}
 struct ssx3_sound_cancel_outcome child={0};int e=0,ready=0;
 if(o->module.stage){e=ssx3_gameplay_module_replay_abort_continue(&o->module,&child);restore_join(o,&child);if(!child.completed)return restore_wait(o,out,e);}
 if(o->game->surface_effects){e=ssx3_surface_effect_snapshot_retire_members(o->game->surface_effects,&o->surface_retire,&ready);
  if(!ready)return restore_wait(o,out,e);if(e&&!o->cancel.cleanup_error)o->cancel.cleanup_error=e;}
 if(o->avalanche.phase){e=ssx3_avalanche_restore_cancel_continue(&o->avalanche,&child);restore_join(o,&child);if(!child.completed)return restore_wait(o,out,e);}
 if(o->crowd.stage){e=ssx3_grid_crowd2d_snapshot_abort_continue(&o->crowd,&child);restore_join(o,&child);if(!child.completed)return restore_wait(o,out,e);}
 if(o->crowd_started){e=ssx3_grid_crowd2d_snapshot_clear(o->game->crowd2d);if(e)return restore_wait(o,out,e);o->crowd_started=0;}
 if(o->crowd3d_started){e=ssx3_grid_crowd3d_snapshot_abort_continue(o->game->crowd3d,&child);restore_join(o,&child);if(!child.completed)return restore_wait(o,out,e);o->crowd3d_started=0;}
 if(o->effects_started){e=ssx3_grid_effect_groups_snapshot_abort_continue(o->game->effect_groups,&child);restore_join(o,&child);if(!child.completed)return restore_wait(o,out,e);o->effects_started=0;}
 if(o->focus.stage){e=ssx3_player_focus_replay_abort_continue(&o->focus,&child);restore_join(o,&child);if(!child.completed)return restore_wait(o,out,e);}
 if(o->refresh.stage){e=ssx3_replay_snapshot_refresh_abort_continue(&o->refresh,&child);restore_join(o,&child);if(!child.completed)return restore_wait(o,out,e);}
 if(o->actor_domain){struct ssx3_grid_actor_change_queue *q=&o->game->actor_registry->changes;
  if(q->focus!=o->game->players->focus||q->focus->snapshot_active||q->focus->frame.stage||q->focus->state>512||q->focus->state>q->capacity||(q->focus->state&&!q->objects))return restore_wait(o,out,EBUSY);
  for(uint32_t i=0;i<q->focus->state;i++)if(!q->objects[i])return restore_wait(o,out,ENODATA);ssx3_grid_actor_change_reset(q);}
 if(o->actors.stage){e=ssx3_grid_actor_snapshot_abort_continue(&o->actors,&child);restore_join(o,&child);if(!child.completed)return restore_wait(o,out,e);}
 if(o->actor_domain||o->game->actor_registry->actors.retirement_owned_active){e=ssx3_grid_actor_process_retire_owned_continue(&o->game->actor_registry->actors,&child);restore_join(o,&child);if(!child.completed)return restore_wait(o,out,e);}
 o->game->replay_restore_damaged=1;struct ssx3_sound_cancel_outcome result=o->cancel;e=release(o);if(e)return restore_wait(o,out,e);
 *out=result;out->completed=1;return out->cleanup_error;
}
int ssx3_replay_restore_abort(struct ssx3_replay_restore *o,int *done)
{if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_replay_restore_abort_continue(o,&out);*done=out.completed;return out.operation_error?out.operation_error:e;}
