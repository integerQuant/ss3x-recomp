#include "grid/resources/sound_resource.h"
#include "services/io/owned_archive.h"
#include "services/process/process_callbacks.h"
#include "audio/process/sound_process.h"
#include "audio/gameplay/sound_gameplay_frame.h"
#include "rendering/renderer/owner.h"
#include "rendering/frames/source.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
/* 1A6CFE/1088F0 -> FDCB0/FDA20 publishes the real BNKl bank in effect
 * slot index+8. The resource and bank retain the same immutable allocation. */
struct sound_resource_call {
 struct ssx3_grid_sound_resource *resource;
 const struct ssx3_native_archive_node *node;
 int validate,error;
};
/* Sound publication and bank mutation remain on the actual Source actor. The
 * worker retains both this call and the archive until the rendezvous returns. */
static void sound_resource_on_source(void *argument)
{
 struct sound_resource_call *call=argument;struct ssx3_grid_sound_resource *o=call->resource;
 struct ssx3_native_sound_process *sound=o->sound;
 if(!sound->published||!sound->callbacks||!ssx3_process_callbacks_is_actor(sound->callbacks)){call->error=EPERM;return;}
 if(sound->closing||sound->retiring||sound->published->source_stopped){call->error=EBUSY;return;}
 struct ssx3_native_sound_context *c=sound->published;
 if(!c->inherited.effects.states||c->inherited.effects.count<=o->index+8){call->error=ENODATA;return;}
 if(call->validate)return;
 if(c->surface.phase||c->surface.launch_active){call->error=EBUSY;return;}
 o->attach_started=1;int error=0;
 if(!ssx3_script_sound_effects_attach(&c->inherited.effects,o->index+8,o->archive,call->node,&error)){
  call->error=error?error:EIO;return;
 }
 c->inherited.effects.states[o->index+8].source_size=0x20000;
 c->world_resource_bank[o->index].loaded=1;c->world_resource_bank[o->index].category=(uint8_t)o->selector;
 o->ready=1; /* The real bank must retire even if the rendezvous fails. */
}
static int sound_resource_call(struct sound_resource_call *call)
{
 struct ssx3_native_sound_process *sound=call->resource->sound;
 if(ssx3_process_callbacks_is_actor(sound->callbacks)){sound_resource_on_source(call);return call->error;}
 if(!sound->world||!sound->world->renderer)return EPERM;int error=0;
 if(!ssx3_renderer_source_call(sound->world->renderer,sound_resource_on_source,call,&error))return error?error:EIO;
 return call->error;
}
int ssx3_grid_sound_resource_open(struct ssx3_grid_sound_resource **out,struct ssx3_native_sound_process *sound,uint32_t selector,const void *data,size_t size)
{
 if(!out||*out||!sound||!sound->published||!sound->callbacks||(size&&!data))return EINVAL;
 unsigned index=selector>>8;if(index>=2)return ENOTSUP;
 struct ssx3_grid_sound_resource *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 o->sound=sound;o->selector=selector;o->index=index;
 struct sound_resource_call call={.resource=o,.validate=1};int e=sound_resource_call(&call);
 if(e){free(o);return e;}*out=o;
 /* Zero records still own a retirement operation, without attaching a bank. */
 if(!size){o->ready=1;return 0;}
 unsigned char *copy=malloc(size);if(!copy)return o->error=ENOMEM;memcpy(copy,data,size);
 e=ssx3_native_owned_archive_open(&o->archive,&copy,size);free(copy);if(e)return o->error=e;
 const struct ssx3_native_archive_node *node=ssx3_native_owned_archive_root(o->archive);if(!node||node->collection)return o->error=EINVAL;
 call=(struct sound_resource_call){.resource=o,.node=node};e=sound_resource_call(&call);
 if(e)return o->error=e;o->ready=1;return 0;
}
/* 1A66D0/10A610: only the currently matching category receives the real
 * stop/reset. The Source actor preserves this operation across native errors. */
int ssx3_grid_sound_resource_close(struct ssx3_grid_sound_resource **slot)
{
 if(!slot||!*slot)return EINVAL;struct ssx3_grid_sound_resource *o=*slot;struct ssx3_native_sound_process *sound=o->sound;
 if(!sound||!sound->published||!sound->callbacks||!ssx3_process_callbacks_is_actor(sound->callbacks))return EBUSY;
 struct ssx3_native_sound_context *c=sound->published;struct ssx3_script_sound_effects *effects=&c->inherited.effects;
 if(!effects->states||effects->count<=o->index+8)return ENODATA;
 struct ssx3_script_sound_effect *effect=&effects->states[o->index+8];int error=0;
 /* Both slots participate in the FF320 scan. A bank cannot be detached
  * or reused underneath its retained physical cursor. On teardown cancel
  * the native continuation and leave its Source frame explicitly failed. */
 int affects=(!o->ready&&o->attach_started&&effect->source_archive==o->archive)||
  (o->ready&&c->world_resource_bank[o->index].category==(int32_t)(uint8_t)o->selector);
 if(affects&&(c->surface.phase||c->surface.launch_active)){int done=0;
  error=ssx3_sound_surface_abort(c,&done);
  if(c->surface.cleanup_error&&!o->retire_error)o->retire_error=c->surface.cleanup_error;
  if(!done)return error?error:EBUSY;
  c->gameplay_frame_error=ECANCELED;if(error){if(!o->retire_error)o->retire_error=error;return error;}
 }
 if(!o->ready){if(o->attach_started&&o->retire_phase<2&&
   (effect->source_archive==o->archive||effect->reset_active||o->retire_phase==1)){int done=0;o->retire_phase=1;
   error=ssx3_script_sound_effects_reset_continue(effects,o->index+8,&done);
   if(effect->reset_error&&!o->retire_error)o->retire_error=effect->reset_error;
   if(!done)return error?error:EBUSY;if(error&&!o->retire_error)o->retire_error=error;o->retire_phase=2;
  }}
 else if(c->world_resource_bank[o->index].category==(int32_t)(uint8_t)o->selector){
  if(o->retire_phase==0){
   if(o->index){struct ssx3_sound_monitor_outcome out={0};error=ssx3_sound_surface_stop_continue(c,0.0f,&out);
    if(out.consumed_error&&!o->retire_error)o->retire_error=out.consumed_error;
    if(!out.backend_completed)return error?error:EBUSY;if(error&&!o->retire_error)o->retire_error=error;}
   o->retire_phase=1;
  }
  if(o->retire_phase==1){int32_t bank=effect->state==1?effect->bank_slot:-1;
   int done=0;error=ssx3_sound_inherited_stop_bank_continue(&c->inherited,bank,&o->bank_stop,&done);
   if(o->bank_stop.first_error&&!o->retire_error)o->retire_error=o->bank_stop.first_error;
   if(!done)return error?error:EBUSY;if(error&&!o->retire_error)o->retire_error=error;o->retire_phase=2;}
  if(o->retire_phase==2){if(c->world_resource_bank[o->index].loaded){
    int done=0;error=ssx3_script_sound_effects_reset_continue(effects,o->index+8,&done);
    if(effect->reset_error&&!o->retire_error)o->retire_error=effect->reset_error;
    if(!done)return error?error:EBUSY;if(error&&!o->retire_error)o->retire_error=error;
    c->world_resource_bank[o->index].loaded=0;c->world_resource_bank[o->index].category=-1;}
   o->retire_phase=3;}
 }
 error=o->retire_error;ssx3_native_owned_archive_release(&o->archive);free(o);*slot=NULL;return error;
}
