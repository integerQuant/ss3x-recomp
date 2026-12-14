#include "grid/avalanche/owner.h"
#include "grid/avalanche/sound.h"
#include "audio/process/sound_process.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "player/manager/manager.h"
#include "grid/objects/object.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include "player/effects/effect_process.h"
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Admit the complete ordinary lifetime before publishing an instance. The
 * other Source event/threshold and serialized-seek domains remain guarded. */
static int admit_root(const struct ssx3_avalanche_owner *o,const struct ssx3_avalanche_definition_root *r,
 const struct ssx3_native_gameplay_state *game,const struct ssx3_render_world *render)
{
 if(r->event_count||!r->nodes)return ENOTSUP;
 size_t nodes=0;for(const struct ssx3_avalanche_node_definition *d=r->nodes;d;d=d->next)++nodes;
 if(r->threshold_count>r->threshold_capacity||(r->threshold_count&&!r->thresholds))return ENODATA;
 /* 135C30 reverses the two wire words: high is the Source +2 node
  * index, low the Source +0 time. An invalid Source index has no native
  * pointer backing and is rejected before publishing an instance. */
 for(size_t i=0;i<r->threshold_count;i++)if(r->thresholds[i].high>=nodes)return ENOTSUP;
 const struct ssx3_avalanche_tuning *t=ssx3_avalanche_process_tuning();
 if(!isfinite(t->playback_step)||t->playback_step<0.0f||!isfinite(t->particle_color_scale))return ENOTSUP;
 for(const struct ssx3_avalanche_node_definition *d=r->nodes;d;d=d->next){
  float speed;memcpy(&speed,&d->source_flags,4);
  if(!d->object||d->object->retired||!d->object_loan||!d->samples)return ENODATA;
  if(!isfinite(d->duration)||d->duration<2.0f||d->duration>214748352.0f||
     !isfinite(d->fade_in)||!isfinite(d->fade_out)||!isfinite(speed)||speed<0.0f)return ENOTSUP;
  if(!d->samples_owned){uintptr_t begin=(uintptr_t)o->resource,at=(uintptr_t)d->samples;
   size_t bytes=(size_t)(int32_t)d->duration*10u;
   if(!o->resource||at<begin||at-begin>o->resource_size||o->resource_size-(at-begin)<bytes)return ENODATA;}
  if(d->particle_present){
   if(!render->renderer||!render->renderer->globals||!game->effect_settings||!game->effect_settings->constructed||
      !game->effect_settings->records[0].settings[8]||!game->effect_settings->records[0].settings[8]->world||
      game->effect_settings->records[0].settings[8]->kind!=12)return ENODATA;
   const struct ssx3_particle_emitter_parameters *p=&d->particle;
   if(!isfinite(p->duration)||!isfinite(p->phase_width)||!isfinite(p->phase_center))return ENOTSUP;
   float track=p->duration<0.0f?ssx3_native_original_mul_add_f32(p->phase_width,0.5f,p->phase_center):p->duration;
   float frames=ssx3_native_original_mul_f32(track,60.0f);
   if(!isfinite(frames)||frames<=0.0f||frames>214748352.0f||p->count<=0)return ENOTSUP;
   int32_t count=ssx3_native_original_ceil_i32_f32(frames);
   if(count<=0||(uint32_t)count>UINT32_MAX/16u||(uint64_t)(uint32_t)p->count*(uint32_t)count>INT32_MAX)return ENOTSUP;
  }
 }
 return 0;
}

/* 1386A0's pool-exhaustion path only unlinks definitions. Configured tracks
 * remain in their process-lifetime slots, as they do in the original. */
static void unlink_exhausted(struct ssx3_avalanche_active_instance *a)
{
 for(struct ssx3_avalanche_node *n=a->nodes;n;n=n->next_active){
  if(n->definition)n->definition->active_node=NULL;
  n->definition=NULL;
 }
}
int ssx3_avalanche_start_live(struct ssx3_avalanche_owner *o,uint32_t key,
 struct ssx3_native_gameplay_state *game,struct ssx3_render_world *render,
 struct ssx3_native_sound_context *sound,struct ssx3_avalanche_sound *audio,int32_t *result)
{
 if(!o||!o->constructed||!result)return EINVAL;
 if(game&&game->players&&game->players->danger&&game->players->danger->frame_stage)return EBUSY;
 if(o->clear_active||o->install||(o->restore_active&&!o->restore_internal))return EBUSY;
 int e=ssx3_avalanche_bind_resource(o);if(e)return e;
 *result=INT32_MIN;
 for(struct ssx3_avalanche_definition_root *r=o->definitions;r;r=r->next){
  if(r->key!=key)continue;
  for(size_t i=0;i<16;i++)if(o->active_instances[i]&&o->active_instances[i]->definition==r)return 0;
  size_t slot=0;while(slot<16&&o->active_instances[slot])++slot;if(slot==16)continue;
  if(!game||!game->constructed||!game->players||!game->players->constructed||!game->players->danger||
     !render||!game->world||game->world->render!=render||!sound||!sound->process||sound->process->world!=render||!audio||audio!=&sound->avalanche)return ENODATA;
  e=admit_root(o,r,game,render);if(e)return e;
  if(game->players->danger->avalanche_borrowers==UINT_MAX)return EOVERFLOW;
  struct ssx3_avalanche_active_instance *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
  e=ssx3_native_gameplay_acquire_avalanche(game);if(e){free(a);return e;}
  e=ssx3_native_sound_context_acquire_avalanche(sound);if(e){ssx3_native_gameplay_release_avalanche(game);free(a);return e;}
  ++game->players->danger->avalanche_borrowers;a->owner_loans=7;
  a->game=game;a->definition=r;a->sound=audio;a->sound_context=sound;a->danger=game->players->danger;a->render=render;o->active_instances[slot]=a;
  size_t cursor=0;
  for(struct ssx3_avalanche_node_definition *d=r->nodes;d;d=d->next){
   while(cursor<64&&(o->nodes[cursor].definition||o->nodes[cursor].reset_pending||o->nodes[cursor].retire_error))++cursor;
   if(cursor==64){unlink_exhausted(a);a->definition=NULL;a->nodes=NULL;a->retire_started=1;
    e=ssx3_avalanche_retire_instance(o,slot);if(e)return e;return 0;}
   struct ssx3_avalanche_node *n=&o->nodes[cursor];
   n->definition=d;d->active_node=n;n->next_active=a->nodes;a->nodes=n;++a->node_count;
   memcpy(n->position,d->position,sizeof n->position);memcpy(n->matrix,render->identity_matrix,sizeof n->matrix);
   n->reset_pending=0;n->seek_restore=0;n->sample_index=0;memcpy(n->sound_position,d->object->draw.lighting_subject.transform+12,sizeof n->sound_position);
   memcpy(n->sound_matrix,render->identity_matrix,sizeof n->sound_matrix);
   for(unsigned i=0;i<4;i++)n->sound_color[i]=1.0f;
   e=ssx3_avalanche_node_fade(n,0.0f);if(e)return e;
   if(d->particle_present){e=ssx3_avalanche_node_start_particle(n,render,game->effect_settings);if(e)return e;}
  }
  if(a->node_count){a->node_order=malloc(a->node_count*sizeof *a->node_order);if(!a->node_order)return ENOMEM;
   size_t i=0;for(struct ssx3_avalanche_node *n=a->nodes;n;n=n->next_active)a->node_order[i++]=n;}
  int32_t previous=audio->count;e=ssx3_avalanche_sound_begin(audio,sound,o);
  if(audio->count!=previous)a->sound_counted=1;
  if(e)return e;
  ++a->danger->avalanche_count;a->danger_counted=1;*result=(int32_t)slot;return 0;
 }
 return 0;
}

/* 137970: the ordered array retires first, then each real node/actor and
 * its particle tracks, then Sound and finally the gameplay counter. */
static int avalanche_retire_instance(struct ssx3_avalanche_owner *o,size_t slot,int *done,struct ssx3_sound_cancel_outcome *out)
{
 if(!done)return EINVAL;*done=0;
 if(!o||!o->constructed||slot>=16)return EINVAL;
 if(o->restore_active&&!o->restore_internal)return EBUSY;
 struct ssx3_avalanche_active_instance *a=o->active_instances[slot];if(!a){*done=1;return 0;}
 if(a->danger&&a->danger->frame_stage)return EBUSY;
 if(!a->retire_started){free(a->node_order);a->node_order=NULL;a->retire_started=1;}
 while(a->nodes){struct ssx3_avalanche_node *n=a->nodes;int retired=0;
  int e=ssx3_avalanche_node_retire_continue(n,1,a->render,&retired);
  if(n->retire_error&&!a->retire_error)a->retire_error=n->retire_error;
  if(n->retire_operation_error&&!a->retire_operation_error)a->retire_operation_error=n->retire_operation_error;
  if(n->retire_cleanup_error&&!a->retire_cleanup_error)a->retire_cleanup_error=n->retire_cleanup_error;
  if(out){out->operation_error=a->retire_operation_error;out->cleanup_error=a->retire_cleanup_error;}
  if(!retired){if(out&&!out->operation_error&&!out->cleanup_error&&!a->retire_error)out->pending=n->retire_pending;return e?e:EBUSY;}if(e&&!a->retire_error)a->retire_error=e;n->retire_operation_error=n->retire_cleanup_error=0;n->retire_pending=0;a->nodes=n->next_active;}
 a->definition=NULL;
 if(a->sound_counted){int retired=0,e=ssx3_avalanche_sound_end_continue(a->sound,&retired);
  if(a->sound->retirement_error&&!a->retire_error)a->retire_error=a->sound->retirement_error;
  if(a->sound->retire_operation_error&&!a->retire_operation_error)a->retire_operation_error=a->sound->retire_operation_error;
  if(a->sound->retire_cleanup_error&&!a->retire_cleanup_error)a->retire_cleanup_error=a->sound->retire_cleanup_error;
  if(out){out->operation_error=a->retire_operation_error;out->cleanup_error=a->retire_cleanup_error;}
  if(!retired){if(out&&!out->operation_error&&!out->cleanup_error&&!a->retire_error)out->pending=a->sound->pending_io;return e?e:EBUSY;}a->sound_counted=0;a->sound->retire_operation_error=a->sound->retire_cleanup_error=0;if(e&&!a->retire_error)a->retire_error=e;}
 if(a->danger_counted){if(a->danger->avalanche_count)--a->danger->avalanche_count;a->danger_counted=0;}
 if(a->owner_loans&1){int e=ssx3_native_sound_context_release_avalanche(a->sound_context);if(e)return e;a->owner_loans&=~1u;}
 if(a->owner_loans&2){--a->danger->avalanche_borrowers;a->owner_loans&=~2u;}
 if(a->owner_loans&4){int e=ssx3_native_gameplay_release_avalanche(a->game);if(e)return e;a->owner_loans&=~4u;}
 int error=a->retire_error;if(out){out->operation_error=a->retire_operation_error;out->cleanup_error=a->retire_cleanup_error;if(!out->operation_error&&!out->cleanup_error)out->cleanup_error=error;}o->active_instances[slot]=NULL;free(a);*done=1;return error;
}
int ssx3_avalanche_retire_instance_continue(struct ssx3_avalanche_owner *o,size_t slot,int *done)
{if(!done)return EINVAL;struct ssx3_sound_cancel_outcome out={0};int e=avalanche_retire_instance(o,slot,done,&out);return *done?(out.operation_error?out.operation_error:out.cleanup_error):e;}
int ssx3_avalanche_retire_instance_outcome(struct ssx3_avalanche_owner *o,size_t slot,struct ssx3_sound_cancel_outcome *out)
{if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};int done=0,e=avalanche_retire_instance(o,slot,&done,out);out->completed=done;return e;}
int ssx3_avalanche_retire_instance(struct ssx3_avalanche_owner *o,size_t slot)
{int done=0;return ssx3_avalanche_retire_instance_continue(o,slot,&done);}
