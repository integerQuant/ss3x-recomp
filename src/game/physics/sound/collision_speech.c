#include "physics/sound/collision_speech.h"
#include "audio/process/sound_process.h"
#include "audio/world/sound_spatial.h"
#include "player/state/reset.h"
#include "player/state/owner.h"
#include "player/speech/speech_identity.h"
#include "player/speech/speech_parameters.h"
#include "gameplay/session/owner.h"
#include "gameplay/session/sound_view.h"
#include "services/process/game_process_context.h"
#include "services/game/game_services.h"
#include "services/game/game_configuration.h"
#include "services/process/process_callbacks.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
/* Exact 11E4BF -> 11DF60 -> 11D900 call: Player=NULL, readiness
 * gate enabled, selector=1. Its non-null Player deferred branch is not
 * reachable from this caller. */
int ssx3_sound_special77(struct ssx3_native_sound_context *sound,
 const struct ssx3_player_reset_services *s,int32_t selector,int *handled)
{
 if(!sound||!s||!handled||!sound->process||!sound->process->callbacks||!sound->settings.actor)return EINVAL;
 *handled=0;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 if(ssx3_native_float_equal(sound->settings.values[3].requested,0.0f)){*handled=1;return 0;}
 if(!s->module||!s->module->process||!s->players||!s->service_data)return ENODATA;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 int e=ssx3_native_gameplay_sound_view(s->module,&views,&state);if(e)return e;
 if(state&&*state!=0&&*state<10){*handled=1;return 0;}
 const struct ssx3_game_mode_process *mode=&s->module->process->game_mode;
 if(mode->selection.event>=6&&mode->selection.event<=11){*handled=1;return 0;}
 e=ssx3_native_audio_actor_lock(sound->settings.actor);if(e)return e;
 int ready=0;e=ssx3_sound_speech_voice_ready(&sound->speech,0,&ready);
 if(e||!ready)goto done;
 int present=0,native_error=0;
 if(!ssx3_game_services_kind0_present(sound->process->services,&present,&native_error)){
  e=native_error?native_error:EIO;goto done;
 }
 if(mode->selection.course<0||mode->selection.course>=23){e=ERANGE;goto done;}
 int32_t course=mode->map_catalog.course_id[mode->selection.course];
 if(!((course>=0&&course<=4)||mode->selection.category==0||mode->selection.category==5)||
    mode->selection.category==4){*handled=1;goto done;}
 struct ssx3_player *player=NULL;
 e=ssx3_sound_select_player(s->players,state?*state:15,selector,&player);if(e)goto done;
 if(!player){e=ENODATA;goto done;}
 int32_t variant=0;e=ssx3_player_speech_identity(sound->process->services,s->service_data,player,1,&variant);if(e)goto done;
 if(variant){*handled=1;goto done;}
 int accepted=0;e=ssx3_sound_speech_register_mapping_attempt(&sound->speech,0,0x20c4,NULL,11,0,NULL,0,&accepted);
 if(e)goto done;
 if(!accepted){*handled=1;goto done;}
 struct ssx3_game_configuration *config=NULL;
 if(!ssx3_game_services_configuration(sound->process->services,&config,&native_error)){e=native_error?native_error:EIO;goto done;}
 if(!config){e=ENODATA;goto done;}
 unsigned language=(config->current.flags>>22)&7u;
 int32_t language_mask=language==1?2:language==2?4:language==3?8:1;
 int32_t character=0;e=ssx3_player_speech_identity(sound->process->services,s->service_data,player,0,&character);if(e)goto done;
 uint32_t character_mask=ssx3_player_speech_other_character_mask(character,variant);
 static const uint16_t rank_mask[6]={1,2,4,8,16,512};
 uint32_t rank=(uint32_t)player->course_rank_164<6?rank_mask[player->course_rank_164]:0;
 struct ssx3_speech_request request={.event_id=UINT32_C(0x010020c4),.parameter_count=3};
 request.parameters[0]=language_mask;memcpy(&request.parameters[1],&character_mask,4);memcpy(&request.parameters[2],&rank,4);
 int queued=0;e=ssx3_speech_schedule_enqueue(&sound->process->speech_schedule,&request,&queued);
 if(!e)*handled=1;
done:{int unlock=ssx3_native_audio_actor_unlock(sound->settings.actor);return e?e:unlock;}
}
int ssx3_sound_collision_special77(struct ssx3_native_sound_context *sound,
 const struct ssx3_player_reset_services *s)
{
 int handled=0;
 return ssx3_sound_special77(sound,s,1,&handled);
}
