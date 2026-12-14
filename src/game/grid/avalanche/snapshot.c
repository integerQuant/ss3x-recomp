#include "grid/avalanche/snapshot.h"
#include "grid/avalanche/owner.h"
#include "grid/avalanche/sound.h"
#include "audio/process/sound_process.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "player/manager/manager.h"
#include <limits.h>
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <math.h>
#include <string.h>
/* 138AF0 reads each actual slot, preserving the elapsed float's raw bits. */
int ssx3_avalanche_snapshot_write(const struct ssx3_avalanche_owner *o,struct ssx3_avalanche_snapshot *image)
{
 if(!o||!o->constructed||!image)return EINVAL;
 if(o->restore_active||o->clear_active||o->install)return EBUSY;
 for(size_t i=0;i<16;i++){const struct ssx3_avalanche_active_instance *a=o->active_instances[i];
  if(a&&(a->retire_started||a->frame_active||!a->definition))return EBUSY;}
 for(size_t i=0;i<16;i++){
  const struct ssx3_avalanche_active_instance *a=o->active_instances[i];
  uint32_t key=a?a->definition->key:UINT32_MAX;float elapsed=a?a->elapsed:0.0f;
  memcpy(image->bytes+i*4,&key,4);memcpy(image->bytes+64+i*4,&elapsed,4);
 }
 return 0;
}
/* 139D00 restores the actual serialized image; positive particle seeks use
 * 138E50 catch-up only when finite clock progress is backed. */
int ssx3_avalanche_restore_begin(struct ssx3_avalanche_restore *op,struct ssx3_avalanche_owner *o,
 struct ssx3_native_gameplay_state *game,struct ssx3_render_world *render,
 struct ssx3_native_sound_context *sound,const struct ssx3_avalanche_snapshot *image)
{
 if(!op||!o||!o->constructed||!image||op->phase)return EINVAL;
 if(o->restore_active||o->clear_active||o->install)return EBUSY;
 if(!game||!game->constructed||!game->players||!game->players->constructed||!game->players->danger||!game->world||game->world->render!=render||!render||!sound||!sound->process||sound->process->world!=render)return ENODATA;
 if(game->players->danger->avalanche_borrowers==UINT_MAX||game->avalanche_borrowers==UINT_MAX)return EOVERFLOW;
 for(size_t i=0;i<16;i++){
  int32_t key;float elapsed;memcpy(&key,image->bytes+i*4,4);memcpy(&elapsed,image->bytes+64+i*4,4);
  if(key>=0){if(!isfinite(elapsed)||elapsed<0.0f||elapsed>7158278.0f)return ENOTSUP;
   if(elapsed!=0.0f){const struct ssx3_avalanche_definition_root *r=o->definitions;
    while(r&&r->key!=(uint32_t)key)r=r->next;
    for(const struct ssx3_avalanche_node_definition *n=r?r->nodes:NULL;n;n=n->next)
     if(n->particle_present){float speed;memcpy(&speed,&n->source_flags,4);
      float step=ssx3_native_original_mul_f32(ssx3_avalanche_process_tuning()->playback_step,speed);
      /* Every F32 increment must advance even at the largest catch-up
       * clock. A whole ULP at duration/30 bounds rounding at every
       * earlier nonnegative clock; Source uses a mutable step. */
      float maxclock=ssx3_native_original_div_f32(n->duration,30.0f);
      float ulp=nextafterf(maxclock,INFINITY)-maxclock;
      if(!isfinite(step)||!isfinite(maxclock)||!isfinite(ulp)||maxclock<=0.0f||step<ulp||step<=0.0f)return ENOTSUP;}}}
 }
 int e=ssx3_native_gameplay_acquire_avalanche(game);if(e)return e;
 e=ssx3_native_sound_context_acquire_avalanche(sound);if(e){ssx3_native_gameplay_release_avalanche(game);return e;}
 ++game->players->danger->avalanche_borrowers;op->danger=game->players->danger;op->loans=7;op->error=0;op->cancel=(struct ssx3_sound_cancel_outcome){0};op->cancelling=0;op->donation_cursor=0;o->restore_active=1;
 op->image=*image;op->owner=o;op->game=game;op->render=render;op->sound=sound;op->cursor=0;op->phase=1;return 0;
}
static int restore_release(struct ssx3_avalanche_restore *op,int *done)
{
 if(op->loans&1){int e=ssx3_native_sound_context_release_avalanche(op->sound);if(e)return e;op->loans&=~1u;}
 if(op->loans&2){--op->danger->avalanche_borrowers;op->loans&=~2u;}
 if(op->loans&4){int e=ssx3_native_gameplay_release_avalanche(op->game);if(e)return e;op->loans&=~4u;}
 op->owner->restore_active=0;op->phase=0;op->owner=NULL;*done=1;return 0;
}
/* 139D00 retires all 16 old slots before reading the keys in wire order.
 * Native operations can suspend at a real owner failure; do not replay one. */
int ssx3_avalanche_restore_continue(struct ssx3_avalanche_restore *op,int *done)
{
 if(!op||!done||!op->phase||!op->owner)return EINVAL;*done=0;op->pending_io=0;
 if(op->phase==3)return EBUSY;
 if(op->error)return op->error;
 if(op->phase==1){
  while(op->cursor<16){int retired=0;struct ssx3_avalanche_active_instance *before=op->owner->active_instances[op->cursor];
   if(before&&before->sound)before->sound->pending_io=0;if(before&&before->nodes)before->nodes->retire_pending=0;op->owner->restore_internal=1;
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_avalanche_retire_instance_outcome(op->owner,op->cursor,&child);retired=child.completed;op->owner->restore_internal=0;
   if(child.operation_error&&!op->cancel.operation_error)op->cancel.operation_error=child.operation_error;
   if(child.cleanup_error&&!op->cancel.cleanup_error)op->cancel.cleanup_error=child.cleanup_error;
   struct ssx3_avalanche_active_instance *a=op->owner->active_instances[op->cursor];
   if(a&&a->retire_error&&!op->error)op->error=a->retire_error;
   if(!retired){op->pending_io=child.pending&&!op->cancel.operation_error&&!op->cancel.cleanup_error;return e?e:EBUSY;}++op->cursor;if(e||child.operation_error||child.cleanup_error){op->error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;return op->error;}}
  op->cursor=0;op->phase=2;
 }
 while(op->cursor<16){int32_t key;memcpy(&key,op->image.bytes+op->cursor*4,4);
  if(key>=0){if(!op->sound){op->error=ENODATA;return op->error;}
   int32_t result;op->owner->restore_internal=1;int e=ssx3_avalanche_start_live(op->owner,(uint32_t)key,op->game,op->render,op->sound,&op->sound->avalanche,&result);op->owner->restore_internal=0;
   if(e){op->error=e;return e;}
   if(result>=0){struct ssx3_avalanche_active_instance *a=op->owner->active_instances[result];
    memcpy(&a->elapsed,op->image.bytes+64+op->cursor*4,4);
    if(a->elapsed!=0.0f){for(struct ssx3_avalanche_node *n=a->nodes;n;n=n->next_active){
      int expired=0;if(n->definition->particle_present)n->seek_restore=1;
      e=ssx3_avalanche_node_fade(n,a->elapsed);
      if(!e)e=ssx3_avalanche_node_pose_at(a,n,a->elapsed,0,0,&expired);
      if(e){op->error=e;return e;}}
     /* Restore uses unscaled seconds here; 139960 uses seconds*30. */
     while(a->threshold_cursor<a->definition->threshold_count){
      float at=(float)a->definition->thresholds[a->threshold_cursor].low;
      enum ssx3_numeric_order order=ssx3_native_original_compare_f32(a->elapsed,at);
      if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED)break;++a->threshold_cursor;
     }
    }
   }}
  ++op->cursor;
 }
 return restore_release(op,done);
}

/* Cancel retires real partial instances before releasing operation loans. */
static void avalanche_prior(struct ssx3_avalanche_restore *op,int *diagnostic)
{if(*diagnostic&&!op->cancel.operation_error)op->cancel.operation_error=*diagnostic;*diagnostic=0;}
static int avalanche_handoff(struct ssx3_avalanche_restore *op,struct ssx3_avalanche_active_instance *a)
{
 if(!a)return 0;if(a->frame_active)return EBUSY;
 avalanche_prior(op,&a->retire_error);
 for(struct ssx3_avalanche_node *n=a->nodes;n;n=n->next_active)avalanche_prior(op,&n->retire_error);
 struct ssx3_avalanche_sound *s=a->sound;if(!s||!s->sound)return 0;
 if(s->launch_error&&!op->cancel.operation_error)op->cancel.operation_error=s->launch_error;
 avalanche_prior(op,&s->launch_cleanup_error);avalanche_prior(op,&s->retirement_error);
 int diagnostic=0,e=ssx3_sound_inherited_handoff_callback_error(&s->sound->inherited,&s->callback_reset,&diagnostic);
 if(e)return e;avalanche_prior(op,&diagnostic);
 if(s->start_committed){e=ssx3_sound_inherited_handoff_stop_error(&s->sound->inherited,1,s->handle,&diagnostic);if(e)return e;avalanche_prior(op,&diagnostic);}
 if(s->launch_monitor){e=ssx3_sound_inherited_handoff_stop_error(&s->sound->inherited,1,s->launch_handle,&diagnostic);if(e)return e;avalanche_prior(op,&diagnostic);}
 if(s->launch_retained.pool){e=ssx3_audio_event_retained_handoff_error(s->launch_retained.pool,&s->launch_retained,&diagnostic);if(e)return e;avalanche_prior(op,&diagnostic);}
 return 0;
}
int ssx3_avalanche_restore_cancel_continue(struct ssx3_avalanche_restore *op,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!op||!op->phase||!op->owner)return EINVAL;
 if(!op->cancelling){if(op->error&&!op->cancel.operation_error)op->cancel.operation_error=op->error;
  while(op->donation_cursor<16){int e=avalanche_handoff(op,op->owner->active_instances[op->donation_cursor]);*out=op->cancel;if(e)return e;++op->donation_cursor;}
  op->cancelling=1;op->phase=3;op->cursor=0;}
 while(op->cursor<16){int retired=0;op->owner->restore_internal=1;
  struct ssx3_sound_cancel_outcome child={0};int e=ssx3_avalanche_retire_instance_outcome(op->owner,op->cursor,&child);retired=child.completed;op->owner->restore_internal=0;
  if(child.operation_error&&!op->cancel.operation_error)op->cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!op->cancel.cleanup_error)op->cancel.cleanup_error=child.cleanup_error;
  struct ssx3_avalanche_active_instance *a=op->owner->active_instances[op->cursor];
  if(a&&a->retire_error&&!op->cancel.cleanup_error)op->cancel.cleanup_error=a->retire_error;
  if(!retired){*out=op->cancel;return e?e:EBUSY;}
  if(e&&!op->cancel.cleanup_error)op->cancel.cleanup_error=e;++op->cursor;
 }
 int done=0,e=restore_release(op,&done);*out=op->cancel;if(!done)return e?e:EBUSY;
 out->completed=1;return out->cleanup_error;
}
int ssx3_avalanche_restore_cancel(struct ssx3_avalanche_restore *op,int *done)
{if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_avalanche_restore_cancel_continue(op,&out);*done=out.completed;return out.operation_error?out.operation_error:e;}
