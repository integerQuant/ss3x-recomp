#include "audio/sound_process.h"
#include "audio/sound_player_special.h"
#include "audio/sound_master_settings.h"
#include "audio/world_audio_triggers.h"
#include "player/player_manager.h"
#include "player/player_owner.h"
#include "gameplay/gameplay_owner.h"
#include "services/game_process_context.h"
#include "services/process_callbacks.h"
#include "frontend/first_state_owner.h"
#include <errno.h>
#include <limits.h>
#include <string.h>

/* Native continuation records only a partially consumed 10A730. Source
 * runs synchronously on its own actor; earlier committed calls never replay. */
static void release_start(struct ssx3_native_sound_context *o)
{
 struct ssx3_player_manager *m=o->gameplay_start.manager;
 if(m&&m->sound_start_borrowers)--m->sound_start_borrowers;
 memset(&o->gameplay_start,0,sizeof o->gameplay_start);
}
int ssx3_native_sound_context_cancel_gameplay_start_owned_continue(struct ssx3_native_sound_context *o,const void *caller,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o||!caller||!o->process||!o->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(!o->gameplay_start.stage){out->completed=1;return 0;}if(o->gameplay_start.caller!=caller)return EBUSY;
 if(!o->gameplay_start.aborting){o->gameplay_start.aborting=1;o->gameplay_start.cancel.operation_error=o->gameplay_start.first_error;o->gameplay_start.cancel.cleanup_error=o->gameplay_start.cleanup_error;}
 if(o->source_executing){*out=o->gameplay_start.cancel;return EBUSY;}
 if(o->gameplay_start.stage==7&&o->player_special.reset_active){struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_sound_player_special_reset_continue(o,&o->player_special,&child);
  if(child.operation_error&&!o->gameplay_start.cancel.operation_error)o->gameplay_start.cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!o->gameplay_start.cancel.cleanup_error)o->gameplay_start.cancel.cleanup_error=child.cleanup_error;
  if(!child.completed){*out=o->gameplay_start.cancel;out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}
 }
 if(o->player_special.pending_stop||o->player_special.launch_active){*out=o->gameplay_start.cancel;return EBUSY;}
 if(!o->gameplay_start.manager||!o->gameplay_start.manager->sound_start_borrowers){*out=o->gameplay_start.cancel;return EINVAL;}
 *out=o->gameplay_start.cancel;release_start(o);out->completed=1;return out->cleanup_error;
}
int ssx3_native_sound_context_cancel_gameplay_start_continue(struct ssx3_native_sound_context *o,struct ssx3_sound_cancel_outcome *out)
{return ssx3_native_sound_context_cancel_gameplay_start_owned_continue(o,o,out);}
int ssx3_native_sound_context_cancel_gameplay_start(struct ssx3_native_sound_context *o)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_sound_context_cancel_gameplay_start_continue(o,&out);return out.completed&&out.operation_error?out.operation_error:e;}

static int gameplay_start_run(struct ssx3_native_sound_context *o,
 struct ssx3_player_manager *m,const void *caller,int *completed,int *pending)
{
 if(!o||!m||!caller||!completed||!pending||!o->process||!o->process->callbacks)return EINVAL;
 *completed=0;*pending=0;
 if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(o->gameplay_start.aborting)return EBUSY;
 if(o->source_executing||o->source_stopped||o->process->retiring||o->process->closing||o->process->published!=o)return EBUSY;
 if(!m->constructed||!m->gameplay||m->gameplay->players!=m||!m->gameplay->process||
    ssx3_native_game_process_current()!=m->gameplay->process)return ENODATA;
 struct ssx3_native_game_process_context *game=m->gameplay->process;
 if(!game->frontend||!game->frontend->audio||game->frontend->audio->owner!=o)return ENODATA;
 if(m->populated_init.stage)return EBUSY;
 if(o->gameplay_start.stage&&(o->gameplay_start.manager!=m||o->gameplay_start.caller!=caller))return EBUSY;
 if(o->gameplay_start.stage&&(o->gameplay_start.first_error||o->gameplay_start.cleanup_error))return o->gameplay_start.first_error?o->gameplay_start.first_error:o->gameplay_start.cleanup_error;
 if(!o->gameplay_start.stage){
  if(m->player_count<0||m->player_count>6)return ERANGE;
  if(m->phase_construct.kind||m->phase_retire_kind||m->phase_rebuild_stage||m->phase_append_stage||m->course_reset_stage||
     o->player_special.launch_active||o->player_special.pending_stop)return EBUSY;
  for(int32_t i=0;i<m->player_count;i++)if(!m->players[i]||m->players[i]->manager_owner!=m)return ENODATA;
  if(m->sound_start_borrowers==UINT_MAX)return EOVERFLOW;
  ++m->sound_start_borrowers;o->gameplay_start.manager=m;o->gameplay_start.caller=caller;
  o->gameplay_start.count=m->player_count;o->gameplay_start.stage=1;
 }
 o->gameplay_start.pending=0;o->source_executing=1;int error=0;
 for(;;){
  switch(o->gameplay_start.stage){
  case 1: /* 10F8C0: Player Sound switches +55C0..55C5. */
   memset(o->player_sound_enabled,0,sizeof o->player_sound_enabled);o->gameplay_start.stage=2;break;
  case 2: { /* 1140A0(NULL), including any consumed native backend error. */
   error=ssx3_sound_player_metric_special_end(o,NULL);
   if(!error||o->metric_special_handle==-1)o->gameplay_start.stage=3;
   if(error)goto failed;break;
  }
  case 3: /* 109320(3, mutable 2FFCC0, 1.0). */
   ssx3_sound_settings_monitor(&o->settings,3,ssx3_process_sound_monitor_release_seconds,1.0f);
   o->gameplay_start.stage=4;break;
  case 4:
   if(!o->process->world_audio){error=ENODATA;goto failed;}
   error=ssx3_world_audio_clear_selected(o->process->world_audio);
   if(error)goto failed;o->gameplay_start.stage=5;break;
  case 5: { /* 1128F0 then 112C00, common Player array in Source order. */
   if(o->gameplay_start.index>=(unsigned)o->gameplay_start.count){o->gameplay_start.stage=6;break;}
   struct ssx3_player *p=m->players[o->gameplay_start.index];
   if(!p||p->manager_owner!=m){error=ENODATA;goto failed;}
   unsigned slot=o->gameplay_start.slot;int32_t handle=p->loop_sound[slot];
   if(handle>=0){struct ssx3_sound_monitor_outcome outcome={0};
    error=ssx3_sound_inherited_stop_monitor(&o->inherited,1,handle,0.75f,&outcome);
    if(outcome.consumed_error&&!o->gameplay_start.first_error)o->gameplay_start.first_error=outcome.consumed_error;
    if(!error||outcome.backend_completed)p->loop_sound[slot]=-1;
    if(error&&!outcome.backend_completed){o->gameplay_start.pending=(outcome.pending_io||outcome.pending_audio)&&!outcome.consumed_error;goto failed;}
   }
   if(++o->gameplay_start.slot==2){o->gameplay_start.slot=0;++o->gameplay_start.index;}
   if(error||o->gameplay_start.first_error){if(!error)error=o->gameplay_start.first_error;goto failed;}break;
  }
  case 6: /* 10A7A2 stores both float zeroes before the shared-loop test. */
   o->player_trick_score[0]=0.0f;o->player_trick_score[1]=0.0f;o->gameplay_start.stage=7;break;
  case 7:
   if(o->player_special.count>0){struct ssx3_sound_cancel_outcome child={0};
    error=ssx3_sound_player_special_reset_continue(o,&o->player_special,&child);
    if(child.operation_error&&!o->gameplay_start.first_error)o->gameplay_start.first_error=child.operation_error;
    if(child.cleanup_error&&!o->gameplay_start.cleanup_error)o->gameplay_start.cleanup_error=child.cleanup_error;
    if(child.completed)o->gameplay_start.stage=8;else o->gameplay_start.pending=child.pending&&!o->gameplay_start.first_error&&!o->gameplay_start.cleanup_error;
    if(error||!child.completed||o->gameplay_start.first_error||o->gameplay_start.cleanup_error){if(!error)error=o->gameplay_start.first_error?o->gameplay_start.first_error:o->gameplay_start.cleanup_error?o->gameplay_start.cleanup_error:EBUSY;goto failed;}
   }else o->gameplay_start.stage=8;
   break;
  case 8: {
   int result=o->gameplay_start.first_error;o->source_executing=0;release_start(o);*completed=1;return result;
  }
  default:error=EINVAL;goto failed;
  }
 }
failed:
 if(error&&!o->gameplay_start.pending&&!o->gameplay_start.first_error&&!o->gameplay_start.cleanup_error)o->gameplay_start.first_error=error;
 *pending=o->gameplay_start.pending&&!o->gameplay_start.first_error&&!o->gameplay_start.cleanup_error;o->source_executing=0;return error?error:EBUSY;
}

int ssx3_native_sound_context_start_gameplay_owned_continue(struct ssx3_native_sound_context *o,struct ssx3_player_manager *m,const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!retained||!out)return EINVAL;*retained=0;*out=(struct ssx3_sound_cancel_outcome){0};if(!o||!caller)return EINVAL;
 *retained=o->gameplay_start.stage&&o->gameplay_start.caller==caller;
 if(*retained){out->operation_error=o->gameplay_start.first_error;out->cleanup_error=o->gameplay_start.cleanup_error;}
 if(o->gameplay_start.stage&&o->gameplay_start.caller!=caller)return EBUSY;
 int done=0,pending=0,e=gameplay_start_run(o,m,caller,&done,&pending);*retained=o->gameplay_start.stage&&o->gameplay_start.caller==caller;
 if(*retained){out->operation_error=o->gameplay_start.first_error;out->cleanup_error=o->gameplay_start.cleanup_error;out->pending=pending&&!out->operation_error&&!out->cleanup_error;}
 out->completed=done;return e;
}
int ssx3_native_sound_context_start_gameplay(struct ssx3_native_sound_context *o,struct ssx3_player_manager *m,int *completed)
{if(!completed)return EINVAL;int retained=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_sound_context_start_gameplay_owned_continue(o,m,o,&retained,&out);*completed=out.completed;return e;}
