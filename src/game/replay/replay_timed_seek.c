#include "replay/replay_timed_seek.h"
#include "replay/replay_timed_state.h"
#include "replay/replay_owner.h"
#include "replay/replay_restore.h"
#include "replay/replay_snapshot.h"
#include "replay/player_ai_timing.h"
#include "replay/player_impact_replay.h"
#include "player/manager/manager.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

struct ssx3_replay_timed_return {
 struct ssx3_replay_frame frame;
 struct ssx3_player_ai_image ai;
 struct ssx3_player_impact_backup *impacts;
 struct ssx3_player_manager *manager;
 uint64_t generation;
 uint32_t tick;
};
struct ssx3_replay_timed_seek {
 struct ssx3_replay_timed_return *returning;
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
 if(!o||o->game!=g||held(o))return 0;
 const struct ssx3_replay_frame *source=o->scope->timed_frame;
 if(!source||source->payload!=frame->payload||source->bytes!=frame->bytes||source->timing!=frame->timing||
    source->encoding!=frame->encoding||source->tick!=frame->tick||source->timed_source!=frame->timed_source)return 0;
 if(source==&o->before)return o->aborting==2&&o->dirty&&source->timing==SSX3_FRAME_RECOVERY;
 if(o->returning)return o->running&&!o->aborting&&o->returning==o->replay->timed_return&&
  source==&o->returning->frame&&source==o->replay->saved_frame&&o->replay->saved_restore;
 if(!o->target||source!=&o->target->frame||frame->timed_source!=o->target||o->aborting||!o->running||still_selected(o)||
    source->timing!=SSX3_FRAME_ASSEMBLED||o->replay->timed_request!=o->target->loan.reference_owner)return 0;
 const struct ssx3_replay_frame *p=o->replay->frames.recorded.first;
 for(unsigned i=0;p&&i<o->replay->frames.recorded.count&&i<16;i++,p=p->next)
  if(p==o->target->loan.reference_owner&&p!=o->replay->saved_frame&&p->timing==SSX3_FRAME_SPLIT)return 1;
 return 0;
}
static int capture_before(struct ssx3_replay_timed_seek *o)
{
 struct ssx3_native_gameplay_state *g=o->game;
 int e=ssx3_player_ai_snapshot(g->players,&o->ai);if(e)return e;
 ssx3_replay_frame_initialize(&o->before);
 e=ssx3_replay_frame_allocate(&o->before,SSX3_REPLAY_TIMED_FRAME_CAPACITY);if(e)return e;
 o->before.timing=SSX3_FRAME_RECOVERY;
 o->scope->timed_seek=o;o->scope->timed_frame=&o->before;
 e=ssx3_player_impact_backup_park(g->players,&o->impacts);if(e)return e;
 e=ssx3_replay_snapshot_write(g,&o->before);if(e)return e;
 if(o->returning){
  if(g->replay->timed_return!=o->returning||g->replay->physical_inputs.cursor!=o->cursor)return ESTALE;
 }else {e=still_selected(o);if(e)return e;}
 return ssx3_player_impact_backup_retire(o->impacts);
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
 e=capture_before(o);if(e)goto fail;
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
 if(!o->aborting){
  o->aborting=o->returning&&o->stage==3?5:1;
  o->cancel.operation_error=o->error;
 }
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

int ssx3_replay_timed_return_close(struct ssx3_native_replay *r)
{
 if(!r)return EINVAL;
 struct ssx3_replay_timed_return *v=r->timed_return;if(!v)return 0;
 if(v->frame.reference_borrowers)return EBUSY;
 if(r->saved_frame&&r->saved_frame!=&v->frame)return ESTALE;
 int e=ssx3_player_impact_backup_close(&v->impacts);if(e)return e;
 e=ssx3_replay_frame_close(&v->frame);if(e)return e;
 if(r->selected_frame==&v->frame)r->selected_frame=NULL;
 r->saved_frame=NULL;r->timed_return=NULL;free(v);return 0;
}
int ssx3_replay_timed_return_capture(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->replay||!g->players||!g->actor_registry)return EINVAL;
 struct ssx3_native_replay *r=g->replay;
 struct ssx3_replay_restore_scope *scope=g->replay_restore_scope;
 if(!ssx3_replay_restore_scope_current(g)||scope->views_only||scope->restore_users||scope->cancelling||
    scope->timed_seek||scope->timed_frame||g->replay_restore_damaged||g->update_frame.handoff_generation||
    g->players->physics_since_legacy||g->players->domain_timing.owner||g->actor_registry->actors.physics_rate||
    r->input_gate_601||r->saved_frame||r->saved_restore||r->timed_position||r->timed_return||
    r->physical_writer||r->physical_inputs.cursor||r->physical_generation!=g->players->physics_generation)return EBUSY;
 int e=ssx3_replay_timing_layout(&r->physical_inputs,r->reset_3c8);if(e)return e;
 unsigned index=0;
 for(struct ssx3_replay_frame *f=r->frames.recorded.first;f;f=f->next){
  e=ssx3_replay_timed_state_validate(f,&r->physical_inputs,index++);if(e)return e;
 }
 if(index!=r->physical_inputs.checkpoint_count)return EILSEQ;
 struct ssx3_replay_timed_return *v=calloc(1,sizeof *v);if(!v)return ENOMEM;
 r->timed_return=v;v->manager=g->players;v->generation=v->manager->physics_generation;v->tick=v->manager->tick;
 ssx3_replay_frame_initialize(&v->frame);
 e=ssx3_replay_frame_allocate(&v->frame,SSX3_REPLAY_TIMED_FRAME_CAPACITY);if(e)goto fail;
 v->frame.timing=SSX3_FRAME_RECOVERY;v->frame.flags=1;
 e=ssx3_player_ai_snapshot(v->manager,&v->ai);if(e)goto fail;
 e=ssx3_player_impact_backup_park(v->manager,&v->impacts);if(e)goto fail;
 e=ssx3_replay_snapshot_write(g,&v->frame);if(e)goto fail;
 e=ssx3_player_impact_backup_resume(v->impacts);if(e)goto fail;
 memcpy(&v->frame.tick,&r->reset_3c4,sizeof v->frame.tick);
 r->saved_frame=&v->frame;return 0;
fail:
 {int closed=ssx3_replay_timed_return_close(r);if(closed){r->recording_frame_error=e;return closed;}return e;}
}
static int start_return(struct ssx3_replay_timed_seek **out,struct ssx3_native_gameplay_state *g,
 struct ssx3_renderer *renderer,struct ssx3_native_sound_context *sound)
{
 struct ssx3_native_replay *r=g->replay;
 struct ssx3_replay_timed_return *v=r->timed_return;
 struct ssx3_replay_restore_scope *scope=g->replay_restore_scope;
 if(!v||r->saved_frame!=&v->frame||!r->saved_restore||v->frame.reference_borrowers!=1||
    v->manager!=g->players||v->generation!=g->players->physics_generation)return ESTALE;
 if(!ssx3_replay_restore_scope_current(g)||scope->timed_seek||scope->timed_frame||scope->views_only||
    scope->restore_users||g->replay_restore_damaged||g->update_frame.handoff_generation||
    g->players->domain_timing.owner||g->actor_registry->actors.physics_rate||r->seek||r->physical_writer||
    r->physical_inputs.pending_active||r->physical_inputs.read_mask||(r->timed_position&&r->timed_position->domain))return EBUSY;
 int e=ssx3_player_ai_apply(g->players,&v->ai,0);if(e)return e;
 struct ssx3_replay_timed_seek *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 o->game=g;o->manager=g->players;o->generation=v->generation;o->replay=r;o->scope=scope;
 o->renderer=renderer;o->sound=sound;o->returning=v;o->cursor=r->physical_inputs.cursor;
 e=capture_before(o);if(e)goto fail;
 scope->timed_frame=&v->frame;o->stage=1;*out=o;return 0;
fail:
 {int closed=drop(&o);if(closed){o->error=e;*out=o;return closed;}return e;}
}
int ssx3_replay_timed_seek_pending(const struct ssx3_replay_timed_seek *o)
{
 return o&&!o->aborting&&!o->running&&!o->error&&o->stage==1&&o->scope&&o->scope->timed_seek==o&&
  ssx3_replay_restore_pending(&o->transfer);
}
int ssx3_replay_timed_return_continue(struct ssx3_replay_timed_seek **owner,struct ssx3_native_gameplay_state *g,
 struct ssx3_renderer *renderer,struct ssx3_native_sound_context *sound,int *done)
{
 if(!owner||!g||!g->players||!g->replay||!g->actor_registry||!renderer||!sound||!done)return EINVAL;
 *done=0;
 if(!*owner){int e=start_return(owner,g,renderer,sound);if(e)return e;}
 struct ssx3_replay_timed_seek *o=*owner;int e=held(o);if(e)return e;
 if(o->running||o->aborting)return EBUSY;
 if(o->error)return o->error;
 struct ssx3_replay_timed_return *v=o->returning;
 if(o->game!=g||o->renderer!=renderer||o->sound!=sound||!v||v!=g->replay->timed_return||
    g->replay->saved_frame!=&v->frame||o->scope->timed_frame!=&v->frame||
    o->cursor!=g->replay->physical_inputs.cursor)return o->error=ESTALE;
 if(o->stage==1){
  int ready=0;o->running=1;
  e=ssx3_replay_restore_continue_scoped(&o->transfer,g,&v->frame,renderer,sound,o->scope,&ready);
  o->running=0;
  if(o->transfer.stage||ready)o->dirty=1;
  if(e){if(o->transfer.error||(e!=EBUSY&&e!=EAGAIN))o->error=e;return e;}
  if(!ready)return EBUSY;
  o->stage=2;
 }
 if(o->stage==2){
  if(g->players->tick!=v->tick)return o->error=ESTALE;
  e=ssx3_player_ai_apply(g->players,&v->ai,1);
  if(!e)e=ssx3_player_impact_backup_restore(v->impacts);
  if(e)return o->error=e;
  o->stage=3;
 }
 if(o->stage!=3)return EINVAL;
 e=drop(owner);if(e)return e;
 *done=1;return 0;
}
