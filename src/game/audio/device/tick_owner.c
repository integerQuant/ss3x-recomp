#include "audio/device/tick_owner.h"
#include "services/strm_owner.h"
#include "audio/device/output_owner.h"
#include "audio/mixer/voice_pool.h"
#include "services/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>

int ssx3_audio_tick_owner_initialize(struct ssx3_audio_tick_owner *t,
 struct ssx3_audio_channel_actor *actor,struct ssx3_audio_voice_pool *pool,
 struct ssx3_audio_output_owner *output,float interval)
{
 if(!t||!actor||!pool||pool->actor!=actor||!output||
    ssx3_audio_output_owner_actor(output)!=actor)return EINVAL;
 if(t->thread_owned||t->pending)return EBUSY;
 memset(t,0,sizeof *t);atomic_init(&t->error,0);t->actor=actor;t->pool=pool;t->output=output;
 t->interval=interval;t->accumulator=0.1f;
 ssx3_audio_tick_list_initialize(&t->listeners,actor);return 0;
}
int ssx3_audio_tick_pre_output(struct ssx3_audio_tick_owner *t)
{
 if(!t||!t->actor||!t->pool||!t->output||t->pending||t->error)return EINVAL;
 int e=ssx3_native_audio_actor_lock(t->actor);if(e)return e;
 /* The native mixer owns admitted bank voices in the selected hardware
  * range. Other hardware-family owners still need their real backend. */
 if(t->before.invoke)t->before.invoke(t->before.context);
 t->actor->time++;
 size_t hardware=t->actor->hardware_count+t->actor->alternate_count;
 if(hardware>t->actor->slot_count||t->periodic_count>17){e=EINVAL;goto fail;}
 for(size_t i=0;i<hardware;i++){struct ssx3_audio_channel_slot *slot=&t->actor->slots[i];
  if(slot->kind!=SSX3_AUDIO_CHANNEL_FREE&&
     !(i<t->actor->hardware_count&&slot->kind==SSX3_AUDIO_CHANNEL_OTHER&&slot->group&&slot->group->hardware_family&&slot->group->mixer_ready)){e=ENOTSUP;goto fail;}}
 for(unsigned i=0;i<t->periodic_count;i++){
  if(!t->periodic[i].invoke){e=EINVAL;goto fail;}
  t->periodic[i].invoke(t->periodic[i].context);
  if(t->error){e=t->error;goto fail;}
 }
 e=ssx3_audio_voice_pool_tick(t->pool);if(e)goto fail;
 t->accumulator=ssx3_native_original_add_f32(t->interval,t->accumulator);
 t->tick=_mm_cvtss_si32(_mm_set_ss(t->accumulator));
 if(ssx3_native_original_compare_f32(t->accumulator,30.0f)==SSX3_NUM_GREATER)
  t->accumulator=ssx3_native_original_sub_f32(t->accumulator,30.0f);
 e=ssx3_audio_tick_list_dispatch(&t->listeners,t->tick);if(e)goto fail;
 t->pending=1;return 0;
fail:
 {int expected=0;atomic_compare_exchange_strong(&t->error,&expected,e);}
 ssx3_native_audio_actor_unlock(t->actor);return e;
}
int ssx3_audio_tick_output(struct ssx3_audio_tick_owner *t,uint32_t write_position)
{
 if(!t||!t->pending)return EINVAL;
 int e=ssx3_audio_output_owner_service(t->output,write_position);
 if(!e&&t->after.invoke)t->after.invoke(t->after.context);
 t->pending=0;if(e){int expected=0;atomic_compare_exchange_strong(&t->error,&expected,e);}
 int unlock=ssx3_native_audio_actor_unlock(t->actor);return e?e:unlock;
}
int ssx3_audio_tick_fail(struct ssx3_audio_tick_owner *t,int error)
{
 if(!t||!t->pending||!error)return EINVAL;
 t->pending=0;{int expected=0;atomic_compare_exchange_strong(&t->error,&expected,error);}
 int unlock=ssx3_native_audio_actor_unlock(t->actor);return unlock?unlock:error;
}

int ssx3_audio_tick_register(struct ssx3_audio_tick_owner *t,struct ssx3_audio_tick_hook hook,int *committed)
{
 if(!t||!t->actor||!hook.invoke||!committed)return EINVAL;*committed=0;
 if(!t->actor->configured)return 0;
 int e=ssx3_native_audio_actor_lock(t->actor);if(e)return e;
 if(t->periodic_count>=17)e=ENOSPC;else {t->periodic[t->periodic_count++]=hook;*committed=1;}
 int unlock=ssx3_native_audio_actor_unlock(t->actor);return e?e:unlock;
}
int ssx3_audio_tick_unregister(struct ssx3_audio_tick_owner *t,struct ssx3_audio_tick_hook hook,int *committed)
{
 if(!t||!t->actor||!hook.invoke||!committed)return EINVAL;*committed=0;
 int e=ssx3_native_audio_actor_lock(t->actor);if(e)return e;
 *committed=1;
 for(unsigned i=0;i<t->periodic_count;i++)if(t->periodic[i].invoke==hook.invoke&&t->periodic[i].context==hook.context){
  --t->periodic_count;memmove(t->periodic+i,t->periodic+i+1,(t->periodic_count-i)*sizeof t->periodic[0]);break;
 }
 int unlock=ssx3_native_audio_actor_unlock(t->actor);return e?e:unlock;
}
int ssx3_audio_tick_shutdown_continue(struct ssx3_audio_tick_owner *t,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};if(!t||!t->actor)return EINVAL;
 out->operation_error=t->shutdown_out.operation_error;out->cleanup_error=t->shutdown_out.cleanup_error;
 int error=ssx3_native_audio_actor_lock(t->actor);if(error)return error;
 if(t->shutdown_active){int unlock=ssx3_native_audio_actor_unlock(t->actor);if(unlock&&!out->cleanup_error)out->cleanup_error=unlock;return unlock?unlock:EBUSY;}
 t->shutdown_active=1;
 struct ssx3_native_strm_retirement child={0};
 if(t->shutdown_continue)error=t->shutdown_continue(t->shutdown_context,&child);
 else if(t->shutdown)error=ENOTSUP;
 else child.completed=1;
 if(child.operation_error&&!t->shutdown_out.operation_error)t->shutdown_out.operation_error=child.operation_error;
 if(child.cleanup_error&&!t->shutdown_out.cleanup_error)t->shutdown_out.cleanup_error=child.cleanup_error;
 int unlock=ssx3_native_audio_actor_unlock(t->actor);if(unlock&&!t->shutdown_out.cleanup_error)t->shutdown_out.cleanup_error=unlock;
 t->shutdown_active=0;out->completed=child.completed;out->pending_io=child.pending_io;
 out->operation_error=t->shutdown_out.operation_error;out->cleanup_error=t->shutdown_out.cleanup_error;
 if(out->completed){t->shutdown_out=(struct ssx3_sound_cancel_outcome){0};return out->cleanup_error;}
 return error?error:unlock?unlock:EBUSY;
}
int ssx3_audio_tick_shutdown(struct ssx3_audio_tick_owner *t)
{
 if(t&&t->actor&&t->shutdown&&!t->shutdown_continue){
  int e=ssx3_native_audio_actor_lock(t->actor);if(e)return e;e=t->shutdown(t->shutdown_context);
  int unlock=ssx3_native_audio_actor_unlock(t->actor);return e?e:unlock;
 }
 struct ssx3_native_strm_retirement out={0};int e=ssx3_audio_tick_shutdown_continue(t,&out);
 return out.completed&&out.operation_error?out.operation_error:e;
}
