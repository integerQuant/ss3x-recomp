#include "physics/sound/player_ground.h"
#include "player/state/owner.h"
#include "player/state/lifecycle.h"
#include "player/state/reset.h"
#include "player/animation/sound.h"
#include "player/animation/events.h"
#include "audio/speech/player_entity.h"
#include "physics/sound/player_queue.h"
#include "audio/process/sound_process.h"
#include "audio/process/sound_context.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include <errno.h>
#include <string.h>
/* 1134A0: Source checks both actual Human bytes before touching the queue.
 * Its 20550 frame starts from the shared context's live default volume. */
int ssx3_sound_player_ground_impact(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s)return EINVAL;
 if(!p->view_icon_class||!p->animation_events_enabled)return 0;
 struct ssx3_native_sound_context *sound;int e=ssx3_player_sound_binding(p,&sound);if(e)return e;
 int queued=0;e=ssx3_sound_player_queue_contains(sound,6,0,&queued);if(e||queued)return e;
 if(!s->module||!s->module->process)return ENODATA;
 struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(p);
 struct ssx3_player_animation_sound_operation *op=ssx3_player_rider_sound_operation(p);
 if(!entity||!op)return ENODATA;
 int32_t handle=-1;
 e=ssx3_player_position_sound_start_range(sound,p,entity,0,0x36,
  sound->inherited.context.defaults.layer.volume,&sound->settings.values[5].effective,
  s->module->process->player.peer_sound_listener_range,0,0,op,&handle);
 if(e)return e;
 e=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(e)return e;
 uint32_t bits=sound->inherited.clock.ticks+50u;int32_t deadline;memcpy(&deadline,&bits,4);
 e=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(e)return e;
 return ssx3_sound_player_queue_add(sound,6,handle,deadline,0,0);
}
