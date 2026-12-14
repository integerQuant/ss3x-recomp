#include "scripts/player/effect_event.h"
#include "scripts/player/player_script.h"
#include "player/state/owner.h"
#include "scripts/runtime/script_event_value.h"
#include "audio/speech/player_entity.h"
#include "audio/process/sound_process.h"
#include "audio/process/sound_context.h"
#include "audio/process/sound_inherited.h"
#include "audio/world/sound_spatial.h"
#include "audio/process/event.h"
#include "services/process/game_process_context.h"
#include "gameplay/session/sound_view.h"
#include "services/numeric/renderer_numeric.h"
#include "services/process/process_callbacks.h"
#include <errno.h>
#include <string.h>
static int start_event(struct ssx3_player_script *o,struct ssx3_native_sound_context *sound,const struct ssx3_native_script_event_item *event)
{
 if(event->slot>=4||!event->extra||event->extra_bytes<1)return EINVAL;
 int32_t instrument;memcpy(&instrument,&event->kind,sizeof instrument);int32_t effect,resolved;
 int error=ssx3_player_script_sound_id(o,instrument,&effect,&resolved);if(error)return error;
 if(effect<0||(size_t)effect>=sound->inherited.effects.count||resolved<0)return ERANGE;
 struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(o->player);if(!entity)return ENODATA;
 int8_t volume;memcpy(&volume,event->extra,1);int32_t handle=-1;
 error=ssx3_player_position_sound_start(sound,o->player,entity,effect,resolved,volume,
  &sound->settings.effect_gains[0],NULL,&o->sound_launch,&handle);
 if(!error)o->sound_handles[event->slot]=handle;
 return error;
}
int ssx3_player_script_effect_events(struct ssx3_player_script *o,struct ssx3_native_sound_context *sound,
 const struct ssx3_native_script_event_item *events,float time,uint32_t changed)
{
 if(!o||!o->player||!sound||!sound->process||!sound->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 unsigned cursor=0;int error=ssx3_player_script_sound_reap(o,sound,&cursor);if(error)return error;
 if(changed&1u){
  for(const struct ssx3_native_script_event_item *event=events;event;event=event->next){
   float start=ssx3_native_original_i32_f32((int32_t)event->start);
   if(!ssx3_native_float_equal(start,time))break;
   error=start_event(o,sound,event);if(error)return error;
  }
 }else if(changed&2u){cursor=0;int pending=0;
  error=ssx3_player_script_sound_retire_inactive(o,sound,events,&cursor,&pending);if(error)return error;
 }
 return 0;
}
