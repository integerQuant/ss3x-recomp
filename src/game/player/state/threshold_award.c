#include "player/state/threshold_award.h"
#include "player/state/owner.h"
#include "player/manager/manager.h"
#include "gameplay/metrics/metrics.h"
#include "gameplay/metrics/number.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/modes/game_mode.h"
#include "services/game/game_music.h"
#include "audio/process/sound_process.h"
#include "audio/speech/speech.h"
#include "audio/music/voice.h"
#include "audio/speech/schedule.h"
#include "gameplay/session/sound_view.h"
#include "services/process/process_callbacks.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>

/* 118D80(Player,1): 116410 setting10, elapsed/replay gates, then actual
 * voice0 20A9 mapping and one-parameter scheduler submission. */
static int threshold_speech(struct ssx3_native_sound_context *s,struct ssx3_player *p)
{
 if(!s||!p||!s->process||!s->process->callbacks||!s->settings.actor)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->process->published!=s||s->source_stopped||s->process->retiring)return EBUSY;
 if(ssx3_native_float_equal(0.0f,s->settings.values[10].requested))return 0;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
 if(order!=SSX3_NUM_LESS&&order!=SSX3_NUM_UNORDERED)return 0;
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();if(!process)return ENODEV;
 if(process->gameplay){const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
  int e=ssx3_native_gameplay_sound_view(process->gameplay,&views,&state);if(e)return e;(void)views;
  if(state&&*state!=0&&*state<10)return 0;
 }
 int e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return e;
 int accepted=0;e=ssx3_sound_speech_register_mapping_attempt(&s->speech,0,0x20a9,NULL,12,0,NULL,0,&accepted);
 if(!e&&accepted){struct ssx3_speech_request request={.event_id=UINT32_C(0x010020a9),.parameter_count=1};
  request.parameters[0]=1;int queued=0;e=ssx3_speech_schedule_enqueue(&s->process->speech_schedule,&request,&queued);}
 int unlock=ssx3_native_audio_actor_unlock(s->settings.actor);return e?e:unlock;
}
int ssx3_player_threshold_award(struct ssx3_player *p,int32_t amount)
{
 if(!p||!p->metrics||p->metrics->player!=p)return EINVAL;
 /* Player virtual+1C is 118C0: the actual +844 byte. */
 if(!p->view_icon_class)return 0;
 struct ssx3_player_manager *m=p->manager_owner;
 if(!m||!m->constructed||!m->gameplay||!m->gameplay->process)return ENODATA;
 struct ssx3_native_gameplay_state *g=m->gameplay;
 int accepted=0,e=ssx3_game_mode_threshold_award(&g->process->game_mode,m,p->selection_index,amount,&accepted);
 if(e||!accepted)return e;
 int32_t slot=-1;e=ssx3_rider_metrics_hud_number(p->metrics,41,amount,2.5f,0,&slot);if(e)return e;
 if(p->view_icon_class&&p->animation_events_enabled){
  if(!g->process->frontend||!g->process->frontend->audio||!g->process->frontend->audio->owner)return ENODATA;
  return threshold_speech(g->process->frontend->audio->owner,p);
 }
 return 0;
}
