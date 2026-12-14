#include "audio/mixer/manual_voice_query.h"
#include "audio/mixer/voice_pool.h"
#include "scripts/sound/script_sound_bank.h"
#include <errno.h>
#include <string.h>
static int32_t signed_bits(uint32_t bits){int32_t result;memcpy(&result,&bits,sizeof result);return result;}
struct ssx3_manual_sample_rate_result ssx3_manual_sample_rate(
 struct ssx3_script_sound_registry *registry,int32_t slot,int32_t instrument)
{
 struct ssx3_manual_sample_rate_result out={.game_result=-8};
 if(!registry||!registry->actor||!registry->slots){out.native_error=EINVAL;return out;}
 int error=ssx3_native_audio_actor_lock(registry->actor);if(error){out.native_error=error;return out;}
 if(slot>=0&&(size_t)slot<registry->capacity&&instrument>=0){
  struct ssx3_script_sound_bank_slot *entry=&registry->slots[slot];
  if(entry->bank&&!entry->state){
   struct ssx3_script_sound_instrument *sample=ssx3_script_sound_bank_instrument(entry->bank,(size_t)instrument,&error);
   if(error)out.native_error=error;
   else if(sample){out.sample_rate=sample->sample.sample_rate;out.frames=sample->sample.frames;out.game_result=0;}
  }
 }
 error=ssx3_native_audio_actor_unlock(registry->actor);if(error&&!out.native_error)out.native_error=error;
 return out;
}
int ssx3_manual_voice_remaining_ms(int32_t length,int32_t cursor,uint16_t sample_rate,
 uint16_t pitch_q12,uint16_t time_q12,int32_t *result)
{
 if(!result)return EINVAL;
 if(pitch_q12<=16){*result=INT32_MAX;return 0;}
 if(!sample_rate||!time_q12)return EDOM;
 int32_t value=signed_bits(((uint32_t)length-(uint32_t)cursor)*100u);
 value/=sample_rate;
 value=signed_bits((uint32_t)value<<12);value/=pitch_q12;
 value=signed_bits((uint32_t)value<<12);value/=time_q12;
 *result=value;return 0;
}
struct ssx3_manual_voice_result ssx3_manual_voice_volume(struct ssx3_audio_voice_pool *pool,int32_t handle)
{
 struct ssx3_manual_voice_result out={.game_result=-8};
 if(!pool||!pool->actor){out.native_error=EINVAL;return out;}
 int error=ssx3_native_audio_actor_lock(pool->actor);if(error){out.native_error=error;return out;}
 if(handle>=0){
  size_t index=(uint32_t)handle&255u;
  struct ssx3_audio_voice_group *group=index<pool->count?pool->slots[index].group:NULL;
  if(group&&(!pool->slots[index].state||group->slots[0]!=index||group->handle!=(uint32_t)handle))group=NULL;
  if(group){
   uint16_t bits=(uint16_t)((uint32_t)group->event_volume_q16>>16);int16_t value;
   memcpy(&value,&bits,sizeof value);out.game_result=value;
  }
 }
 error=ssx3_native_audio_actor_unlock(pool->actor);if(error)out.native_error=error;
 return out;
}
struct ssx3_manual_voice_result ssx3_manual_software_voice_remaining(struct ssx3_audio_channel_actor *actor,int32_t handle)
{
 struct ssx3_manual_voice_result out={.game_result=-7};
 if(!actor){out.native_error=EINVAL;return out;}
 int error=ssx3_native_audio_actor_lock(actor);if(error){out.native_error=error;return out;}
 if(handle>=0){
  size_t index=(uint32_t)handle&255u;
  if(index<actor->slot_count&&actor->slots[index].state){
   struct ssx3_audio_channel_slot *slot=&actor->slots[index];
   if(slot->kind==SSX3_AUDIO_CHANNEL_MUSIC){
    /* The real 191B60 root lookup rejects stale handles. 194EA0 then
     * receives -1 from the software position callback and is skipped. */
    (void)ssx3_native_music_voice_lookup_locked(actor,(uint32_t)handle);
   }else if(slot->group&&slot->group->slots[0]==index&&slot->group->handle==(uint32_t)handle){
    /* The nonlooping code-10 bank constructor 19BFD0 installs 19BFA0,
     * unlike the streaming constructor. Read the same decoder-consumed
     * count, including its real lookahead, for each live event primary. */
    uint8_t tag=slot->event_tag;
    for(size_t i=tag?0:index;i<actor->slot_count;i++){
     struct ssx3_audio_channel_slot *member=&actor->slots[i];
     if(tag&&(member->event_tag!=tag||member->state!=1))continue;
     struct ssx3_audio_voice_group *group=member->group;
     if(!group||group->slots[0]!=i){if(!tag)out.native_error=EINVAL;if(!tag)break;continue;}
     if(group->external_effects||!group->mixer_ready||group->stopped||!group->rate[0].voice){out.native_error=ENOTSUP;break;}
     int32_t cursor,length;memcpy(&cursor,&group->rate[0].source_position,sizeof cursor);
     memcpy(&length,&group->source_frames,sizeof length);
     if(cursor>=0){
      int32_t remaining;int native_error=ssx3_manual_voice_remaining_ms(length,cursor,group->voice.sample_rate,
       group->final_pitch,group->time_scale,&remaining);
      if(native_error){out.native_error=native_error;break;}
      if(remaining>out.game_result)out.game_result=remaining;
     }
     if(!tag)break;
    }
   }
  }
 }
 error=ssx3_native_audio_actor_unlock(actor);if(error&&!out.native_error)out.native_error=error;
 return out;
}
struct ssx3_manual_voice_result ssx3_manual_actor_voice_volume(struct ssx3_audio_channel_actor *actor,int32_t handle)
{
 struct ssx3_manual_voice_result out={.game_result=-8};
 if(!actor){out.native_error=EINVAL;return out;}
 int error=ssx3_native_audio_actor_lock(actor);if(error){out.native_error=error;return out;}
 if(handle>=0){
  struct ssx3_native_music_voice *voice=ssx3_native_music_voice_lookup_locked(actor,(uint32_t)handle);
  if(voice){int32_t volume;error=ssx3_native_music_voice_live_volume(voice,&volume);
   if(error)out.native_error=error;else out.game_result=volume;}
  else if(actor->effect_pool){out=ssx3_manual_voice_volume(actor->effect_pool,handle);}
 }
 error=ssx3_native_audio_actor_unlock(actor);if(error&&!out.native_error)out.native_error=error;
 return out;
}
