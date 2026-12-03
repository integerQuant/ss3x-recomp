#include "native_audio_master_gain.h"
#include "native_audio_voice_pool.h"
#include <errno.h>
#include <stddef.h>
#include <string.h>

static int component_index(const struct ssx3_audio_voice_group *group,size_t slot)
{
 for(unsigned i=0;i<group->count;i++)if(group->slots[i]==slot)return (int)i;
 return -1;
}
int ssx3_audio_actor_set_master_gain(struct ssx3_audio_channel_actor *actor,int8_t volume)
{
 if(!actor)return EINVAL;
 int error=ssx3_native_audio_actor_lock(actor);if(error)return error;
 /* Establish all backing and supported software families once while holding
  * the same actual actor lock used by the source traversal. */
 if(actor->mix_pending||actor->render_pending){error=EBUSY;goto done;}
 for(size_t i=0;i<actor->slot_count;i++){
  struct ssx3_audio_channel_slot *slot=&actor->slots[i];
  if(slot->state!=1)continue;
  if(slot->kind==SSX3_AUDIO_CHANNEL_MUSIC){
   if(!slot->music){error=ENOTSUP;goto done;}
   continue;
  }
  struct ssx3_audio_voice_group *group=slot->group;
  if(slot->kind!=SSX3_AUDIO_CHANNEL_OTHER||!group){error=ENOTSUP;goto done;}
  /* 19196D gives only the root a nonnegative source handle; 1919E3
   * assigns -1 to secondary physical channels. */
  if(group->slots[0]!=i)continue;
  if(!group->mixer_ready||group->external_effects||
     (i<actor->hardware_count+actor->alternate_count&&!group->hardware_family)){error=ENOTSUP;goto done;}
  int n=component_index(group,i);
  if(n<0||!group->component[n].gain_channel_ready){error=ENOTSUP;goto done;}
  for(unsigned j=0;j<group->count;j++)if(!group->component[j].active){error=ENOTSUP;goto done;}
 }
 actor->master_volume=volume;
 for(size_t i=0;i<actor->slot_count;i++){
  struct ssx3_audio_channel_slot *slot=&actor->slots[i];
  if(slot->state!=1)continue;
  if(slot->kind==SSX3_AUDIO_CHANNEL_MUSIC){
   if(ssx3_native_music_voice_is_primary(slot->music,i)){
    error=ssx3_native_music_voice_refresh_gain(slot->music);
    if(error)break;
   }
   continue;
  }
  struct ssx3_audio_voice_group *group=slot->group;
  if(group->slots[0]!=i)continue;
  int n=component_index(group,i);
  struct ssx3_audio_software_component *component=&group->component[n];
  struct ssx3_audio_gain_channel *channel=&component->gain_channel;
  uint16_t volume_bits=(uint16_t)((uint32_t)group->event_volume_q16>>16);
  uint16_t envelope_bits=(uint16_t)((uint32_t)group->envelope_level>>16);
  int16_t channel_volume,channel_envelope;
  memcpy(&channel_volume,&volume_bits,sizeof channel_volume);
  memcpy(&channel_envelope,&envelope_bits,sizeof channel_envelope);
  error=ssx3_audio_gain_channel_recalculate(channel,channel_volume,channel_envelope,
   group->layer_volume,volume,&group->source_amplitude);
  if(error)break;
  if(group->hardware_family)error=ssx3_audio_voice_pool_apply_gain_locked(actor->effect_pool,group);
  else for(unsigned j=0;j<group->count;j++){
   error=ssx3_audio_gain_channel_apply_software(group->source_amplitude,&group->component[j],group->event_velocity,actor->pan_channels);
   if(error)break;
  }
  if(error)break;
 }
 done: {
  int unlock=ssx3_native_audio_actor_unlock(actor);
  return error?error:unlock;
 }
}
