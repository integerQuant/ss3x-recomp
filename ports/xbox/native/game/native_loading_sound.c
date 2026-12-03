#include "native_loading_sound.h"
#include "native_game_music.h"
#include "native_sound_process.h"
#include "native_audio_event.h"
#include "native_sound_inherited.h"
#include "native_process_callbacks.h"
#include <errno.h>
static int admission(struct ssx3_native_game_audio *audio)
{
 if(!audio||!audio->owner||!audio->owner->process)return EINVAL;
 struct ssx3_native_sound_context *o=audio->owner;
 if(o->process->published!=o||!o->process->callbacks||!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(o->source_stopped||o->process->retiring)return EBUSY;
 if(!o->inherited.effects.count||!o->inherited.monitors)return ENODEV;
 return 0;
}
int ssx3_native_loading_sound_start(struct ssx3_native_loading_sound *s,struct ssx3_native_game_audio *audio,int *error)
{
 if(!error)return 0;*error=0;if(!s||s->attempted){*error=EINVAL;return 0;}
 int e=admission(audio);if(e){*error=e;return 0;}
 struct ssx3_native_sound_context *o=audio->owner;struct ssx3_native_sound_process *p=o->process;
 struct ssx3_sound_context *c=&o->inherited.context;
 s->audio=audio;s->attempted=1;s->accepted_handle=-1;
 e=ssx3_sound_context_push(c);if(e)goto failed;
 int frame=c->depth;c->base_volume[frame]=127;c->current[frame].layer.volume=127;
 c->volume_control[frame]=&o->settings.values[1].effective;
 e=ssx3_sound_context_scale_volume(c,*c->volume_control[frame]);
 if(!e){struct ssx3_script_sound_effect *effect=&o->inherited.effects.states[0];
  int32_t bank=effect->state==1?effect->bank_slot:-1;
  struct ssx3_audio_event_result result=ssx3_audio_event_start(&p->device.banks,p->device.tick.pool,
   &p->device.notifications,&p->device.random,(int16_t)bank,13,&c->current[frame]);
  s->accepted_handle=result.game_result;s->unresolved_partial=result.partial;
  e=result.native_error?result.native_error:result.partial?EIO:0;
  if(!e){struct ssx3_sound_bank_monitor *monitor=NULL;
   e=ssx3_sound_monitor_open_effect(&o->inherited,result.game_result,-1,13,127,&monitor);
   if(monitor){effect=&o->inherited.effects.states[0];monitor->bank_slot=effect->state==1?effect->bank_slot:-1;s->monitor_admitted=1;}
  }
 }
 {int pop=ssx3_sound_context_pop(c);if(!e)e=pop;}
 if(e)goto failed;
 /* FF870 returns its actual game handle even on a negative decline. */
 audio->map_effect_handle=s->accepted_handle;return 1;
failed:
 s->start_error=e?e:EIO;*error=s->start_error;return 0;
}
int ssx3_native_loading_sound_stop(struct ssx3_native_loading_sound *s,int *error)
{
 if(!error)return 0;*error=0;if(!s||!s->attempted||!s->audio){*error=EINVAL;return 0;}
 /* Fatal launch failure has no callback or loan into this descriptor. Each
  * admitted group is already owned by the Sound process pool, including a
  * group whose release failed. Device shutdown phase2 retires those actual
  * groups before its banks/pool. Relinquish only this borrow, preserving the
  * launch error so the failed state cannot advance as successful playback. */
 if(s->start_error&&!s->monitor_admitted){
  *error=s->start_error;s->audio=NULL;s->attempted=0;return 0;
 }
 int e=admission(s->audio);if(e){*error=e;return 0;}
 /* An admitted monitor still owns its real pending operation. */
 if(s->unresolved_partial){*error=EBUSY;return 0;}
 int32_t handle=s->start_error?s->accepted_handle:s->audio->map_effect_handle;
 if(handle>=0){struct ssx3_sound_monitor_outcome outcome={0};
  e=ssx3_sound_inherited_stop_monitor(&s->audio->owner->inherited,1,handle,1.0f,&outcome);
  if(!outcome.backend_completed){*error=e?e:EBUSY;return 0;}
  if(!s->start_error)s->audio->map_effect_handle=-1;
  s->accepted_handle=-1;if(e){s->audio=NULL;s->attempted=0;*error=e;return 0;}
 }
 *error=s->start_error;s->audio=NULL;s->attempted=0;return !*error;
}
