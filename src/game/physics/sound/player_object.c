#include "physics/sound/player_object.h"
#include "player/state/owner.h"
#include "player/state/reset.h"
#include "player/state/lifecycle.h"
#include "player/animation/sound.h"
#include "player/animation/events.h"
#include "player/speech/speech_listener.h"
#include "audio/speech/player_entity.h"
#include "gameplay/session/sound_view.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "grid/objects/object.h"
#include "grid/resources/property.h"
#include "physics/sound/player_queue.h"
#include "physics/sound/player_jump.h"
#include "audio/process/sound_process.h"
#include "audio/world/triggers.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
int ssx3_sound_player_object_collision(struct ssx3_player *p,struct ssx3_grid_object *object,int32_t part,
 const struct ssx3_player_reset_services *services)
{
 if(!p||!object||!services)return EINVAL;
 if(!object->property)return 0;
 if(!services->module||!services->module->process||!object->property->body)return ENODATA;
 struct ssx3_native_sound_context *sound=NULL;int e=ssx3_player_sound_binding(p,&sound);if(e)return e;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 e=ssx3_native_gameplay_sound_view(services->module,&views,&state);if(e)return e;
 int32_t listener=-1;e=ssx3_player_speech_listener(views,p->motion.position,
  services->module->process->player.crash_sound_listener_range,&listener);if(e||listener<0)return e;
 int queued=0;e=ssx3_sound_player_queue_contains_object(sound,object,part,&queued);if(e||queued)return e;
 __m128 velocity=_mm_loadu_ps(p->velocity),square=_mm_mul_ps(velocity,velocity);
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));float speed=_mm_cvtss_f32(_mm_sqrt_ps(square));
 uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_sound_player_volume_curve(sound->process->object_collision_curve,speed));
 int32_t volume;memcpy(&volume,&bits,4);if(volume<0)volume=0;else if(volume>=127)volume=127;
 const struct ssx3_grid_property_body *body=object->property->body;
 if(part<0||!body->attribute_count||!body->attributes)return ENOTSUP;
 if((uint32_t)part>=body->attribute_count)part=0;
 uint32_t event=body->attributes[part]?body->attributes[part]:body->attributes[0];
 int32_t event_id;memcpy(&event_id,&event,4);
 struct ssx3_world_audio_process *world_audio=sound->process->world_audio;if(!world_audio)return ENODATA;
 int32_t effect=0,instrument=0;int found=0;
 e=ssx3_world_audio_collision_resolve(world_audio,sound->process,services,object,event_id,sound->process->random,&effect,&instrument,&found);
 if(e||!found)return e;
 struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(p);
 struct ssx3_player_animation_sound_operation *op=ssx3_player_rider_sound_operation(p);
 if(!entity||!op)return ENODATA;int32_t handle=-1;
 e=ssx3_player_position_sound_start_collision(sound,p,entity,effect,instrument,volume,
  &sound->settings.values[7].effective,op,&handle);if(e||handle<0)return e;
 e=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(e)return e;
 bits=sound->inherited.clock.ticks+1000u;int32_t deadline;memcpy(&deadline,&bits,4);
 e=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(e)return e;
 return ssx3_sound_player_queue_add_object(sound,object,handle,deadline,0,part);
}
