#include "native_replay_timed_seek.h"
#include "native_replay_timed_state.h"
#include "native_replay_owner.h"
#include "native_replay_restore.h"
#include "native_replay_snapshot.h"
#include "native_player_ai_timing.h"
#include "native_player_impact_replay.h"
#include "native_player_manager.h"
#include "native_gameplay_owner.h"
#include "native_gameplay_world.h"
#include "native_gameplay_actor_registry.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

struct ssx3_replay_timed_seek {
 struct ssx3_native_gameplay_state *game;
 struct ssx3_native_replay *replay;
 struct ssx3_player_manager *manager;
 struct ssx3_renderer *renderer;
 struct ssx3_native_sound_context *sound;
 struct ssx3_replay_restore_scope *scope;
 struct ssx3_replay_timed_state *target;
 struct ssx3_replay_frame before;
 struct ssx3_player_ai_image ai;
 struct ssx3_player_impact_backup *impacts;
 struct ssx3_replay_restore transfer;
 struct ssx3_sound_cancel_outcome cancel;
 uint64_t generation;
 size_t cursor;
 unsigned stage,dirty,aborting,running;
 int error;
};
static int held(struct ssx3_replay_timed_seek *o)
{
 if(!o||!o->game||!o->scope||o->game->replay_restore_scope!=o->scope||o->scope->timed_seek!=o||
    !ssx3_replay_restore_scope_current(o->game))return EBUSY;
 if(o->game->players!=o->manager||o->game->replay!=o->replay||o->manager->physics_generation!=o->generation)return ESTALE;
 return 0;
}
static int drop(struct ssx3_replay_timed_seek **owner)
{
 struct ssx3_replay_timed_seek *o=*owner;
 int e=ssx3_player_impact_backup_close(&o->impacts);if(e)return e;
 e=ssx3_replay_frame_close(&o->before);if(e)return e;
 e=ssx3_replay_timed_state_close(&o->target);if(e)return e;
 if(o->scope->timed_seek==o){o->scope->timed_seek=NULL;o->scope->timed_frame=NULL;}
 free(o);*owner=NULL;return 0;
}
static int still_selected(const struct ssx3_replay_timed_seek *o)
{
 const struct ssx3_replay_timing_stream *s=&o->replay->physical_inputs;
 const struct ssx3_replay_timed_state *t=o->target;
 if(o->replay->physical_writer||s->pending_active||s->read_mask||s->cursor!=o->cursor)return EBUSY;
 if(!t||!t->cursor||t->cursor>s->count||!s->steps||s->count>s->capacity||
    !t->loan.reference_owner||t->loan.reference_owner->tick!=t->frame.tick)return ESTALE;
 const struct ssx3_replay_timing_step *live=s->steps+t->cursor-1;
 if(live->epoch!=t->step.epoch||live->step!=t->step.step||live->world_step!=t->step.world_step||
    live->paused_ns!=t->step.paused_ns||live->legacy_tick!=t->step.legacy_tick||
    live->roster!=t->step.roster||memcmp(live->input,t->step.input,sizeof live->input))return ESTALE;
 return 0;
}
int ssx3_replay_timed_seek_owns(const struct ssx3_native_gameplay_state *g,const struct ssx3_replay_frame *frame)
{
 if(!g||!frame||!g->replay_restore_scope||!ssx3_replay_restore_scope_current(g))return 0;
 struct ssx3_replay_timed_seek *o=g->replay_restore_scope->timed_seek;
 if(!o||o->game!=g||held(o)||!o->target)return 0;
 const struct ssx3_replay_frame *source=o->scope->timed_frame;
 if(!source||source->payload!=frame->payload||source->bytes!=frame->bytes||source->timing!=frame->timing||
    source->encoding!=frame->encoding||source->tick!=frame->tick||source->timed_source!=frame->timed_source)return 0;
 if(source==&o->before)return o->aborting==2&&o->dirty&&source->timing==SSX3_FRAME_RECOVERY;
 if(source!=&o->target->frame||frame->timed_source!=o->target||o->aborting||!o->running||still_selected(o)||
    source->timing!=SSX3_FRAME_ASSEMBLED||o->replay->timed_request!=o->target->loan.reference_owner)return 0;
 const struct ssx3_replay_frame *p=o->replay->frames.recorded.first;
 for(unsigned i=0;p&&i<o->replay->frames.recorded.count&&i<16;i++,p=p->next)
  if(p==o->target->loan.reference_owner&&p!=o->replay->saved_frame&&p->timing==SSX3_FRAME_SPLIT)return 1;
 return 0;
}
int ssx3_replay_timed_seek_start(struct ssx3_replay_timed_seek **out,struct ssx3_native_gameplay_state *g,
 struct ssx3_replay_frame *f,struct ssx3_renderer *renderer,struct ssx3_native_sound_context *sound,uint64_t anchor)
{
 if(!out||*out||!g||!g->players||!g->world||!g->actor_registry||!g->replay||!f||!renderer||!sound)return EINVAL;
 if(!ssx3_replay_restore_scope_current(g)||g->replay_restore_damaged||g->replay_restore_scope->views_only||g->replay_restore_scope->restore_users||
    g->replay_restore_scope->timed_seek||g->replay_restore_scope->timed_frame||g->replay_restore_scope->cancelling||
    g->update_frame.handoff_generation||g->actor_registry->actors.physics_rate||g->players->domain_timing.owner)return EBUSY;
 struct ssx3_native_replay *r=g->replay;
 if(!r->constructed||r->physical_writer||r->recording_pending||r->file_capture||r->saved_restore)return EBUSY;
 unsigned index=0;struct ssx3_replay_frame *it=r->frames.recorded.first;
 while(it&&it!=f){if(it!=r->saved_frame)++index;it=it->next;}
 if(!it||f==r->saved_frame)return ENOENT;
 int e=ssx3_replay_timed_state_validate(f,&r->physical_inputs,index);if(e)return e;
 struct ssx3_replay_timed_seek *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 o->game=g;o->replay=r;o->manager=g->players;o->scope=g->replay_restore_scope;o->renderer=renderer;o->sound=sound;
 o->cursor=r->physical_inputs.cursor;o->generation=g->players->physics_generation;
 e=ssx3_replay_timed_state_open(&o->target,f,&r->physical_inputs,anchor,g->world->parent.grid.world.collision_cache);if(e)goto fail;
 e=ssx3_replay_timed_state_preflight(g,&o->target->frame);if(e)goto fail;
 e=ssx3_player_ai_snapshot(g->players,&o->ai);if(e)goto fail;
 ssx3_replay_frame_initialize(&o->before);
 e=ssx3_replay_frame_allocate(&o->before,SSX3_REPLAY_TIMED_FRAME_CAPACITY);if(e)goto fail;
 o->before.timing=SSX3_FRAME_RECOVERY;
 o->scope->timed_seek=o;o->scope->timed_frame=&o->before;
 e=ssx3_player_impact_backup_park(g->players,&o->impacts);if(e)goto fail;
 e=ssx3_replay_snapshot_write(g,&o->before);if(e)goto fail;
 e=still_selected(o);if(e)goto fail;
 e=ssx3_player_impact_backup_retire(o->impacts);if(e)goto fail;
 o->scope->timed_frame=&o->target->frame;o->stage=1;*out=o;return 0;
fail:
 {int closed=drop(&o);if(closed){*out=o;o->error=e;return closed;}return e;}
}
int ssx3_replay_timed_seek_continue(struct ssx3_replay_timed_seek *o,int *prepared)
{
 if(!prepared)return EINVAL;*prepared=0;
 int e=held(o);if(e)return e;
 if(o->running||o->aborting)return EBUSY;if(o->error)return o->error;
 e=still_selected(o);if(e)return e;
 if(o->stage==1){
  int done=0;o->running=1;
  e=ssx3_replay_restore_continue_scoped(&o->transfer,o->game,&o->target->frame,o->renderer,o->sound,o->scope,&done);
  o->running=0;
  if(o->transfer.stage||done)o->dirty=1;
  if(e){if(o->transfer.error||(e!=EBUSY&&e!=EAGAIN))o->error=e;return e;}
  if(!done)return EBUSY;
  if(!o->target->rebuilt||!o->target->transaction)return o->error=EILSEQ;
  o->stage=2;
 }
 *prepared=o->stage==2;return *prepared?0:EINVAL;
}
int ssx3_replay_timed_seek_error(const struct ssx3_replay_timed_seek *o)
{return o?o->error:EINVAL;}
int ssx3_replay_timed_seek_accept(struct ssx3_replay_timed_seek **owner,struct ssx3_replay_timed_state **position)
{
 if(!owner||!*owner||!position||*position)return EINVAL;
 struct ssx3_replay_timed_seek *o=*owner;int e=held(o);if(e)return e;
 if(o->aborting||o->running||o->stage!=2||o->transfer.stage||o->scope->restore_users||o->error)return EBUSY;
 e=still_selected(o);if(e)return e;
 struct ssx3_replay_timed_state *t=o->target;
 e=ssx3_grid_timing_rebuilt(&o->game->actor_registry->actors,&t->step,&t->grid);if(e)return e;
 e=ssx3_player_impact_replay_finish(t->transaction);if(e)return e;
 e=ssx3_player_impact_replay_close(&t->transaction);if(e)return e;
 struct ssx3_replay_frame *selected=t->loan.reference_owner;
 e=ssx3_replay_frame_close(&t->loan);if(e)return e;
 t->ai=t->impacts=NULL;t->ai_size=t->impact_size=0;
 o->replay->physical_inputs.cursor=t->cursor;o->replay->selected_frame=selected;
 o->replay->reset_480=(uint32_t)t->frame.tick+1u;
 *position=t;o->target=NULL;return drop(owner);
}
static int wait_for_abort(struct ssx3_replay_timed_seek *o,struct ssx3_sound_cancel_outcome *out,int e)
{
 o->running=0;*out=o->cancel;out->pending=1;return e?e:EBUSY;
}
static void damaged(struct ssx3_replay_timed_seek *o,int e)
{
 o->game->replay_restore_damaged=1;
 if(!o->cancel.cleanup_error)o->cancel.cleanup_error=e?e:EIO;
}
int ssx3_replay_timed_seek_abort_continue(struct ssx3_replay_timed_seek **owner,struct ssx3_sound_cancel_outcome *out)
{
 if(!out||!owner)return EINVAL;
 *out=(struct ssx3_sound_cancel_outcome){0};struct ssx3_replay_timed_seek *o=*owner;
 if(!o){out->completed=1;return 0;}
 int e=held(o);if(e)return e;
 if(o->running)return EBUSY;o->running=1;
 if(!o->aborting){o->aborting=1;o->cancel.operation_error=o->error;}
 if(o->aborting==1){
  if(o->target){e=ssx3_player_impact_replay_close(&o->target->transaction);if(e)return wait_for_abort(o,out,e);}
  if(o->transfer.stage){
   struct ssx3_sound_cancel_outcome child={0};e=ssx3_replay_restore_abort_continue(&o->transfer,&child);
   if(!o->cancel.operation_error)o->cancel.operation_error=child.operation_error;
   if(!o->cancel.cleanup_error)o->cancel.cleanup_error=child.cleanup_error;
   if(!child.completed)return wait_for_abort(o,out,e);
  }
  o->scope->timed_frame=&o->before;
  o->aborting=!o->stage?5:o->dirty?2:3;
 }
 if(o->aborting==2){
  int done=0;
  e=ssx3_replay_restore_continue_scoped(&o->transfer,o->game,&o->before,o->renderer,o->sound,o->scope,&done);
  if(!done&&!o->transfer.error&&(!e||e==EBUSY||e==EAGAIN))return wait_for_abort(o,out,e);
  if(!done||e){damaged(o,e);o->aborting=4;}
  else o->aborting=3;
 }
 if(o->aborting==3){
  e=ssx3_player_ai_apply(o->manager,&o->ai,1);
  if(!e)e=ssx3_player_impact_backup_restore(o->impacts);
  if(e==EAGAIN||e==EBUSY)return wait_for_abort(o,out,e);
  if(e)damaged(o,e);
  else o->game->replay_restore_damaged=0;
  o->aborting=5;
 }
 if(o->aborting==4){
  if(o->transfer.stage){
   struct ssx3_sound_cancel_outcome child={0};e=ssx3_replay_restore_abort_continue(&o->transfer,&child);
   if(!child.completed)return wait_for_abort(o,out,e);
  }
  o->aborting=5;
 }
 struct ssx3_sound_cancel_outcome result=o->cancel;
 e=drop(owner);if(e)return wait_for_abort(o,out,e);
 *out=result;out->completed=1;return out->cleanup_error;
}
