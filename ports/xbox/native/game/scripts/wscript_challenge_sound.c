#include "scripts/wscript_challenge_sound.h"
#include "scripts/wscript_process.h"
#include "grid/grid_script_actor_ops.h"
#include "gameplay/gameplay_owner.h"
#include "services/game_process_context.h"
#include "frontend/first_state_owner.h"
#include "services/game_music.h"
#include "audio/sound_process.h"
#include "physics/sound_player_jump.h"
#include "audio/sound_player_special.h"
#include "audio/frontend_sequence.h"
#include "player/player_manager.h"
#include "player/player_owner.h"
#include "player/player_reset.h"
#include "services/process_callbacks.h"
#include <errno.h>
#include <limits.h>
#include <string.h>

static int cancel_release(struct ssx3_wscript_process *p)
{
 if(!p->cancel_sound.stage||!p->cancel_sound.sound||!p->cancel_sound.manager||!p->cancel_sound.sound->process->module_borrowers||!p->cancel_sound.manager->sound_start_borrowers)return EINVAL;
 int e=ssx3_wscript_actor_release(p);if(e)return e;
 --p->cancel_sound.sound->process->module_borrowers;--p->cancel_sound.manager->sound_start_borrowers;
 memset(&p->cancel_sound,0,sizeof p->cancel_sound);return 0;
}
int ssx3_wscript_challenge_cancel_sound(struct ssx3_wscript_process *p,uint8_t quiet)
{
 if(!p||!p->actor_services||!p->actor_services->process)return EINVAL;
 struct ssx3_native_game_process_context *process=p->actor_services->process;
 if(!process->callbacks||!ssx3_process_callbacks_is_actor(process->callbacks))return EPERM;
 struct ssx3_native_gameplay_state *g=process->gameplay;
 if(!g||!process->frontend||!process->frontend->audio||!process->frontend->audio->owner)return ENODATA;
 struct ssx3_native_sound_context *sound=p->cancel_sound.stage?p->cancel_sound.sound:process->frontend->audio->owner;
 if(!sound||!sound->process||!sound->process->callbacks||!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->source_executing||sound->source_stopped||sound->process->retiring||sound->process->closing||sound->process->published!=sound)return EBUSY;
 if(p->cancel_sound.stage){if(p->cancel_sound.quiet!=quiet)return EBUSY;if(p->cancel_sound.error)return p->cancel_sound.error;}
 else{
  if(!sound->challenge_sequence_active)return 0;
  struct ssx3_player_manager *m=g->players;if(!m||!m->constructed||m->gameplay!=g||m->shutdown_stage||m->player_count<1||!m->players[0])return ENODATA;
  if(sound->player_special.launch_active||sound->player_special.pending_stop)return EBUSY;
  if(m->sound_start_borrowers==UINT_MAX||sound->process->module_borrowers==UINT_MAX)return EOVERFLOW;
  int e=ssx3_wscript_actor_acquire(p);if(e)return e;
  ++m->sound_start_borrowers;++sound->process->module_borrowers;
  p->cancel_sound.sound=sound;p->cancel_sound.manager=m;p->cancel_sound.quiet=quiet;p->cancel_sound.stage=1;
 }
 sound->source_executing=1;int e=0;
 if(p->cancel_sound.stage==1){
  if(!quiet){int native=0;if(!ssx3_native_game_audio_submit_ui_event(process->frontend->audio,14,&native)){e=native?native:EIO;goto failed;}}
  p->cancel_sound.stage=2;
 }
 while(p->cancel_sound.stage==2||p->cancel_sound.stage==3){
  struct ssx3_player_manager *m=g->players;if(m!=p->cancel_sound.manager||m->player_count<1||!m->players[0]){e=ENODATA;goto failed;}
  unsigned index=p->cancel_sound.stage-2;struct ssx3_player *player=m->players[0];struct ssx3_player_reset_services reset={.module=g};
  e=ssx3_sound_player_loop_end(sound,player,&reset,index);
  if(!e||player->loop_sound[index]<0)++p->cancel_sound.stage;if(e)goto failed;
 }
 if(p->cancel_sound.stage==4){e=ssx3_sound_player_metric_special_end(sound,NULL);
  if(!e||sound->metric_special_handle==-1)++p->cancel_sound.stage;if(e)goto failed;}
 if(p->cancel_sound.stage==5){
  struct ssx3_sound_sequence *sequence=sound->music.current_sequence;
  if(sequence){int result=0,done=0,native=0;int ok=ssx3_frontend_sequence_select_attempt(sequence,39,0,&result,&done,&native);
   if(done)++p->cancel_sound.stage;if(!ok){e=native?native:EIO;goto failed;}if(!done){sound->source_executing=0;return EBUSY;}
  }else ++p->cancel_sound.stage;
 }
 if(p->cancel_sound.stage==6){sound->challenge_sequence_kind=0;sound->challenge_sequence_active=0;sound->source_executing=0;return cancel_release(p);}
 e=EINVAL;
 failed:sound->source_executing=0;if(!p->cancel_sound.error)p->cancel_sound.error=e;return e;
}
int ssx3_wscript_challenge_cancel_sound_abort_continue(struct ssx3_wscript_process *p,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!p)return EINVAL;
 if(!p->cancel_sound.stage){out->completed=1;return 0;}out->operation_error=p->cancel_sound.error;
 struct ssx3_native_sound_context *sound=p->cancel_sound.sound;
 if(!sound||!sound->process||!sound->process->callbacks||!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->source_executing)return EBUSY;
 int e=cancel_release(p);if(e)return e;out->completed=1;return 0;
}
int ssx3_wscript_challenge_cancel_sound_abort(struct ssx3_wscript_process *p)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_wscript_challenge_cancel_sound_abort_continue(p,&out);return out.completed&&out.operation_error?out.operation_error:e;}
