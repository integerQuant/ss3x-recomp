#include "audio/device/sound_device.h"
#include "audio/device/output_owner.h"
#include "audio/mixer/voice_pool.h"
#include "audio/music/voice.h"
#include <errno.h>
#include <string.h>

static float source_float(uint32_t bits)
{
 float value;
 memcpy(&value,&bits,sizeof value);
 return value;
}

/* 1956B0(0,0,0,-1,-1), as called by 190E20. 197850's kind-zero
 * table entry selects preset 1, whose values are the actual 3089A8 data.
 * The hardware refresh is outside the audio lock: the engine's render
 * transaction acquires the engine before the same audio lock. */
int ssx3_sound_device_reset_effects(struct ssx3_sound_device *device)
{
 if(!device || !device->output || !device->effect_graph.engine)return EINVAL;
 struct ssx3_audio_channel_actor *actor=ssx3_audio_output_owner_actor(device->output);
 if(!actor)return EINVAL;
 /* The last failure is diagnostic; retry the uncommitted physical slot
  * after the actual render or mixer operation has completed. */
 if(device->shutdown_effect_phase==0){device->software_effect.kind=0;
  device->software_effect.first=-1;device->software_effect.second=-1;}
 int error=ssx3_native_audio_actor_lock(actor);
 if(error)return error;
 /* 198CC0's empty-effect branch has no allocation to release.  A live
  * software effect still requires its real 1986B0 retirement. */
 int active=actor->effects_active;
 error=ssx3_native_audio_actor_unlock(actor);
 if(error)return error;
 if(active)return ENOTSUP;
 if(device->shutdown_effect_phase==0){device->hardware_effect.kind=0;
  device->hardware_effect.first=-1;device->hardware_effect.second=-1;}
 struct ssx3_sound_effect_listener listener={0};
 listener.room=-1000;listener.room_hf=-6000;
 listener.room_rolloff=0.0f;
 listener.decay_time=source_float(0x3e2e147b);
 listener.decay_hf_ratio=source_float(0x3dcccccd);
 listener.reflections=-1204;
 listener.reflections_delay=source_float(0x3a83126f);
 listener.reverb=207;
 listener.reverb_delay=source_float(0x3b03126f);
 listener.diffusion=source_float(0x42c80000);
 listener.density=source_float(0x42c80000);
 listener.hf_reference=source_float(0x459c4000);
 if(device->shutdown_effect_phase==0){
  error=ssx3_sound_effect_graph_refresh(&device->effect_graph,&listener);if(error)return error;
  device->shutdown_effect_phase=1;
 }
 /* 195620 publishes the two send bytes before taking the actor lock. */
 if(device->shutdown_effect_phase==1){device->software_effect.send=0;device->hardware_effect.send=0;}
 error=ssx3_native_audio_actor_lock(actor);
 if(error)return error;
 /* Graph refresh ran without the actor lock; a live effect installed in
  * that interval still needs the genuine software-effect retirement. */
 if(actor->effects_active){
  int unlock_error=ssx3_native_audio_actor_unlock(actor);
  return unlock_error?unlock_error:ENOTSUP;
 }
 if(device->shutdown_effect_phase==1){actor->software_send_scale=0;device->shutdown_effect_phase=2;}
 /* 195620 visits the live physical slots; only each primary has the
  * nonnegative handle accepted by 190870. Preserve source order. */
 for(size_t i=device->shutdown_effect_slot;i<actor->slot_count;i++){
  struct ssx3_audio_channel_slot *slot=&actor->slots[i];
  if(slot->kind==SSX3_AUDIO_CHANNEL_FREE)continue;
  if(slot->kind==SSX3_AUDIO_CHANNEL_MUSIC){
   if(!slot->music){error=EINVAL;break;}
   if(ssx3_native_music_voice_is_primary(slot->music,i))error=ssx3_native_music_voice_refresh_send(slot->music);
  }else if(slot->kind==SSX3_AUDIO_CHANNEL_OTHER){
   if(!slot->group||!actor->effect_pool){error=EINVAL;break;}
   if(slot->group->slots[0]==i)error=ssx3_audio_voice_pool_update_send(actor->effect_pool,slot->group);
  }else error=ENOTSUP;
  if(error){device->shutdown_effect_error=error;break;}
  device->shutdown_effect_slot=i+1;
 }
 {int unlock_error=ssx3_native_audio_actor_unlock(actor);if(unlock_error&&!error)device->shutdown_effect_error=unlock_error;return error?error:unlock_error;}
}
