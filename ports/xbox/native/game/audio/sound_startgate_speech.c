#include "audio/sound_startgate_speech.h"
#include "audio/sound_process.h"
#include "audio/sound_speech.h"
#include "audio/speech_schedule.h"
#include "audio/speech_selection.h"
#include "services/game_process_context.h"
#include "gameplay/gameplay_sound_view.h"
#include "services/game_services.h"
#include "services/game_configuration.h"
#include "services/renderer_numeric.h"
#include "services/process_callbacks.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>

int ssx3_sound_startgate_session_speech(struct ssx3_native_sound_context *o,int *completed)
{
 if(!o||!completed||!o->process||!o->process->callbacks)return EINVAL;*completed=0;
 if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(o->process->published!=o||o->process->retiring||o->source_stopped)return EBUSY;
 if(o->startgate_speech.aborting)return EBUSY;
 if(o->startgate_speech.error||o->startgate_speech.cleanup_error)return o->startgate_speech.error?o->startgate_speech.error:o->startgate_speech.cleanup_error;
 o->startgate_speech.pending=0;
 struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();
 if(!p||!p->gameplay||(p->game_mode.selection.session!=1&&p->game_mode.selection.session!=2))return ENOTSUP;
 if(!o->startgate_speech.stage)o->startgate_speech.stage=1;
 int e=0;
 if(o->startgate_speech.stage==1){ /* 1163C0: Replay and setting2. */
  const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
  e=ssx3_native_gameplay_sound_view(p->gameplay,&views,&state);if(e)return e;(void)views;
  if((state&&*state!=0&&*state<10)||ssx3_native_float_equal(o->settings.values[2].requested,0.0f))o->startgate_speech.stage=6;
  else o->startgate_speech.stage=2;
 }
 if(o->startgate_speech.stage==2){struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_speech_reset_voice_zero_owned_continue(&o->speech,&o->startgate_speech.reset,0,&child);
  if(child.operation_error&&!o->startgate_speech.error)o->startgate_speech.error=child.operation_error;
  if(child.cleanup_error&&!o->startgate_speech.cleanup_error)o->startgate_speech.cleanup_error=child.cleanup_error;
  if(child.completed)o->startgate_speech.stage=3;o->startgate_speech.pending=child.pending&&!o->startgate_speech.error&&!o->startgate_speech.cleanup_error;
  if(e||!child.completed||o->startgate_speech.error||o->startgate_speech.cleanup_error)return e?e:o->startgate_speech.error?o->startgate_speech.error:o->startgate_speech.cleanup_error?o->startgate_speech.cleanup_error:EBUSY;}
 if(o->startgate_speech.stage==3){int accepted=0;
  e=ssx3_native_audio_actor_lock(o->settings.actor);if(e)return e;
  e=ssx3_sound_speech_register_mapping_attempt(&o->speech,0,0x20e5,NULL,10,0,NULL,0,&accepted);
  if(!e)o->startgate_speech.stage=accepted?4:6;
  int unlock=ssx3_native_audio_actor_unlock(o->settings.actor);if(e||unlock)return e?e:unlock;
 }
 if(o->startgate_speech.stage==4){struct ssx3_game_configuration *configuration=NULL;int native=0;
  if(!ssx3_game_services_configuration(o->process->services,&configuration,&native))return native?native:EIO;
  if(!configuration)return ENODATA;
  uint32_t language=(configuration->current.flags>>22)&7u;
  o->startgate_speech.language_mask=language<4?(UINT32_C(1)<<language):1u;
  o->startgate_first_speech=0;o->startgate_speech.stage=5;
 }
 if(o->startgate_speech.stage==5){
  struct ssx3_speech_request request={.event_id=UINT32_C(0x010020e5),.parameter_count=3};
  request.parameters[0]=(int32_t)o->startgate_speech.language_mask;request.parameters[1]=2;request.parameters[2]=1;
  e=ssx3_native_audio_actor_lock(o->settings.actor);if(e)return e;
  int queued=0;e=ssx3_speech_schedule_enqueue(&o->process->speech_schedule,&request,&queued);
  if(!e)o->startgate_speech.stage=6;
  int unlock=ssx3_native_audio_actor_unlock(o->settings.actor);if(e||unlock)return e?e:unlock;
 }
 if(o->startgate_speech.stage==6){int32_t count=0;
  e=ssx3_sound_speech_process_group_zero(&o->speech,&o->process->speech_schedule,&o->process->speech_banks,&ssx3_process_speech_selection_flag,&count);
  if(e){o->startgate_speech.error=e;return e;}o->startgate_speech.stage=7;
 }
 if(o->startgate_speech.stage==7){o->startgate_speech_sent=1;o->startgate_speech.stage=8;}
 if(o->startgate_speech.stage==8){
  int32_t index=o->music.current_song;
  if(index<0||(size_t)index>=o->music.count||!o->music.entries[index].song)return ENODATA;
  o->startgate_music_sed=o->music.entries[index].song->sed_value;
  o->startgate_speech.stage=0;*completed=1;
 }
 return 0;
}
int ssx3_sound_startgate_session_speech_cancel_continue(struct ssx3_native_sound_context *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o||!o->process||!o->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(!o->startgate_speech.stage&&!o->startgate_speech.reset.stream&&!o->startgate_speech.aborting){out->completed=1;return 0;}
 if(!o->startgate_speech.aborting){o->startgate_speech.aborting=1;o->startgate_speech.cancel.operation_error=o->startgate_speech.error;o->startgate_speech.cancel.cleanup_error=o->startgate_speech.cleanup_error;}
 struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_speech_reset_voice_zero_owned_continue(&o->speech,&o->startgate_speech.reset,1,&child);
 if(child.operation_error&&!o->startgate_speech.cancel.operation_error)o->startgate_speech.cancel.operation_error=child.operation_error;
 if(child.cleanup_error&&!o->startgate_speech.cancel.cleanup_error)o->startgate_speech.cancel.cleanup_error=child.cleanup_error;
 if(!child.completed){*out=o->startgate_speech.cancel;out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}
 e=ssx3_speech_schedule_release_failed_borrow(&o->process->speech_schedule);if(e){*out=o->startgate_speech.cancel;return e;}
 *out=o->startgate_speech.cancel;out->completed=1;memset(&o->startgate_speech,0,sizeof o->startgate_speech);return out->cleanup_error;
}
int ssx3_sound_startgate_session_speech_cancel(struct ssx3_native_sound_context *o,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_startgate_session_speech_cancel_continue(o,&out);
 *completed=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
