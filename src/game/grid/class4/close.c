#include "grid/class4/owner.h"
#include "grid/actors/actor_process.h"
#include "grid/class4/attachments.h"
#include "grid/motion/spline_instance.h"
#include "grid/class4/controller.h"
#include "grid/objects/dynamic_object_pool.h"
#include "grid/objects/object.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_music.h"
#include "gameplay/session/owner.h"
#include "grid/effects/surface_effect_manager.h"
#include "audio/process/sound_process.h"
#include "audio/world/sound_object_records.h"
#include <stdio.h>
#include <errno.h>
#include <stdlib.h>
static void class4_retire_failure(struct ssx3_grid_class4_actor *a,struct ssx3_grid_class4_controller *c,const char *stage,int error)
{
 static unsigned reports;if(reports++>=16)return;
 fprintf(stderr,"BASIC_RETIRE_FAILURE stage=%s error=%d class=%u id=%u controller=%p objects=%zu pool_danger=%u\n",stage,error,(unsigned)a->actor.source_class,a->actor.source_id,(void *)c,c?c->object_count:0,c&&c->pool?c->pool->danger_frame_borrowers:0);
 if(!c||!c->objects)return;
 struct ssx3_native_gameplay_state *g=a->process?a->process->gameplay:NULL;
 struct ssx3_native_sound_context *sound=a->process&&a->process->frontend&&a->process->frontend->audio?a->process->frontend->audio->owner:NULL;
 for(size_t i=0;i<c->object_count;i++){struct ssx3_grid_object *o=c->objects[i];if(!o)continue;
  size_t sounds=0,scopes=0,surfaces=0;int observe=sound?ssx3_sound_object_observe(sound,o,&sounds,&scopes):ENODATA;
  if(g&&g->surface_effects)for(unsigned j=0;j<15;j++)for(size_t k=0;k<g->surface_effects->entries[j].object_count;k++)if(g->surface_effects->entries[j].objects[k]==o)++surfaces;
  fprintf(stderr,"BASIC_RETIRE_OBJECT index=%zu object=%p actor=%p query=%zu property=%zu registered=%u source_loans=%zu surface=%zu sound=%zu sound_scope=%zu sound_observe=%d follow_self=%u\n",i,(void *)o,(void *)o->actor,o->query_readers,o->property_readers,o->registered,ssx3_grid_dynamic_object_source_loans(c->pool,o),surfaces,sounds,scopes,observe,c->follow_object==o);
 }
}
int ssx3_grid_class4_controller_before_retire(struct ssx3_grid_class4_actor *);
int ssx3_grid_class4_controller_close(struct ssx3_grid_class4_controller **);
/* 1E26E0 / 1D6A10: retire real spline children before the class-4 owner.
 * Controller retirement preserves its actual owner and retryable loans. */
int ssx3_grid_class4_close(struct ssx3_grid_class4_actor **slot)
{
 if(!slot||!*slot)return EINVAL;
 struct ssx3_grid_class4_actor *a=*slot;a->actor.retire_pending=0;int admission=ssx3_grid_actor_retire_admit(&a->actor);if(admission)return admission;
 if(a->attachments)ssx3_grid_attachment_close_extra(a->attachments);
 if(a->pending_controller){if(!a->actor.retire_operation_error)a->actor.retire_operation_error=a->pending_controller->retire_operation_error;if(!a->actor.retire_cleanup_error)a->actor.retire_cleanup_error=a->pending_controller->retire_cleanup_error;int e=ssx3_grid_class4_controller_close(&a->pending_controller);if(e){a->actor.retire_pending=a->pending_controller->retire_pending;if(!a->actor.retire_operation_error)a->actor.retire_operation_error=a->pending_controller->retire_operation_error;if(!a->actor.retire_cleanup_error)a->actor.retire_cleanup_error=a->pending_controller->retire_cleanup_error;class4_retire_failure(a,a->pending_controller,"pending",e);return e;}}
 if(a->attachments&&a->attachments->controller){
  int e=0;if(a->retire_restored_controller!=a->attachments->controller){e=ssx3_grid_class4_controller_before_retire(a);if(e){class4_retire_failure(a,a->attachments->controller,"restore",e);return e;}a->retire_restored_controller=a->attachments->controller;}
  if(!a->actor.retire_operation_error)a->actor.retire_operation_error=a->attachments->controller->retire_operation_error;if(!a->actor.retire_cleanup_error)a->actor.retire_cleanup_error=a->attachments->controller->retire_cleanup_error;
   e=ssx3_grid_class4_controller_close(&a->attachments->controller);if(e){a->actor.retire_pending=a->attachments->controller->retire_pending;if(!a->actor.retire_operation_error)a->actor.retire_operation_error=a->attachments->controller->retire_operation_error;if(!a->actor.retire_cleanup_error)a->actor.retire_cleanup_error=a->attachments->controller->retire_cleanup_error;class4_retire_failure(a,a->attachments->controller,"controller",e);return e;}a->retire_restored_controller=NULL;
 }
 if(a->attachments){
  ssx3_grid_particle_close(a->attachments);
  while(a->attachments->splines){
   struct ssx3_grid_spline_instance *current=a->attachments->splines;
   struct ssx3_grid_spline_instance *next=current->next;
   int e=ssx3_grid_spline_instance_close(&current);if(e)return e;
   a->attachments->splines=next;
  }
  free(a->attachments);a->attachments=NULL;
 }
 ssx3_grid_actor_process_detach(&a->actor);
 ssx3_grid_actor_destroy_binding(&a->actor);
 struct ssx3_grid_object *object=a->object;a->object=NULL;ssx3_grid_object_query_release(object);
 *slot=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return 0;
}
