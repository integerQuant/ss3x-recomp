#include "audio/banks/bank_remove.h"
#include "audio/banks/bank_notify.h"
#include "audio/mixer/voice_pool.h"
#include "scripts/sound/script_sound_bank.h"
#include <errno.h>
#include <limits.h>
static struct ssx3_audio_bank_remove_result one(struct ssx3_script_sound_registry *r,struct ssx3_audio_voice_pool *p,struct ssx3_audio_bank_notifications *n,int32_t slot)
{
 struct ssx3_audio_bank_remove_result result={0};
 if(slot<0||(size_t)slot>=r->capacity||slot>INT16_MAX){result.native_error=EINVAL;return result;}
 int e=ssx3_native_audio_actor_lock(r->actor);if(e){result.native_error=e;return result;}
 struct ssx3_script_sound_bank *captured=r->slots[slot].bank;
 if(r->native_error)e=r->native_error;
 else if(!captured){result.absent=1;result.game_result=-8;}
 else if(r->slots[slot].state)result.game_result=-8;
 else if(!ssx3_script_sound_bank_operation_retain(captured))e=EOVERFLOW;
 else {
  ++r->active_removals;
  /* Validate the retained encoded callback data before any irreversible stop;
   * this does not decode or require the playback codec. */
  e=ssx3_audio_bank_notify_validate_locked(n,captured);
  if(!e){
   result.partial=1;
   e=ssx3_audio_voice_pool_retire_bank_locked(p,(int16_t)slot);
   if(e)r->native_error=e;
   else {
    e=ssx3_audio_bank_notify_removal_locked(n,captured);
    if(e)r->native_error=e;
    else {
     /* Original reloads the live table after callbacks, even if reentry
      * removed or replaced the captured slot. */
     struct ssx3_script_sound_bank *live=r->slots[slot].bank;
     r->slots[slot].bank=NULL;r->slots[slot].state=0;
     ssx3_script_sound_bank_detach_slot(live);result.committed=1;result.partial=0;
    }
   }
  }
  --r->active_removals;ssx3_script_sound_bank_operation_release(captured);
 }
 int unlock=ssx3_native_audio_actor_unlock(r->actor);result.native_error=e?e:unlock;return result;
}
struct ssx3_audio_bank_remove_result ssx3_audio_bank_remove(struct ssx3_script_sound_registry *r,struct ssx3_audio_voice_pool *p,struct ssx3_audio_bank_notifications *n,int32_t slot)
{
 struct ssx3_audio_bank_remove_result out={0};
 if(!r||!r->actor||!p||!n||p->actor!=r->actor||n->actor!=r->actor){out.native_error=EINVAL;return out;}
 if(slot!=-1)return one(r,p,n,slot);
 unsigned any=0;
 for(size_t i=0;i<r->capacity;i++){out=one(r,p,n,(int32_t)i);if(out.native_error){out.partial|=any;return out;}if(out.game_result<0)continue;any|=out.committed;}
 out.committed=1;out.partial=0;out.absent=0;out.game_result=0;return out;
}
