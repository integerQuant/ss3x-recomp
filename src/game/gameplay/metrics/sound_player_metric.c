#include "gameplay/metrics/sound_player_metric.h"
#include "player/state/owner.h"
#include "player/state/lifecycle.h"
#include "player/state/reset.h"
#include "player/animation/sound.h"
#include "audio/process/sound_process.h"
#include "audio/world/sound_spatial.h"
#include "gameplay/session/owner.h"
#include "gameplay/session/sound_view.h"
#include "gameplay/views/layout.h"
#include "services/process/process_callbacks.h"
#include <errno.h>
/*10F7A0: the first selected Player wins before the view-count check.
 *There is no independent Replay gate in this operation.*/
int ssx3_sound_player_trick_score(struct ssx3_player *p,const struct ssx3_player_reset_services *s,float score)
{
 if(!p||!s||!s->module||!s->players)return EINVAL;
 struct ssx3_native_sound_context *sound;int e=ssx3_player_sound_binding(p,&sound);if(e)return e;
 if(!sound||!sound->process||!sound->process->callbacks)return ENODATA;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 e=ssx3_native_gameplay_sound_view(s->module,&views,&state);if(e)return e;if(!state)return ENODATA;
 struct ssx3_player *selected=NULL;e=ssx3_sound_select_player(s->players,*state,0,&selected);if(e)return e;
 if(selected==p){sound->player_trick_score[0]=score;return 0;}
 if(!views)return ENODATA;if(views->closing)return EBUSY;if(views->construction_error)return views->construction_error;
 if(views->active_count!=2)return 0;
 e=ssx3_sound_select_player(s->players,*state,1,&selected);if(e)return e;
 if(selected==p)sound->player_trick_score[1]=score;return 0;
}
