#include "gameplay/states/state_transition.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "gameplay/course/course_wscript.h"
#include "gameplay/ui/ui_runtime.h"
#include "services/game/game_services.h"
#include "services/game/game_music.h"
#include "player/manager/manager.h"
#include "replay/replay_owner.h"
#include "audio/process/sound_process.h"
#include "audio/gameplay/sound_startgate.h"
#include "audio/music/countdown_music.h"
#include "audio/gameplay/sound_gameplay_frame.h"
#include "audio/gameplay/sound_player_special.h"
#include "frontend/ui/first_state_context.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

/* D4B50 is a real callback, not a Manager frame driver. The live +1C value
 * comes only from actual Manager 15440/11E90 dispatch. */
int ssx3_gameplay_state_update_three(struct ssx3_native_gameplay_state *g)
{
 if(g&&g->cancellations.three_update.active)return EBUSY;
 if(!g||!g->constructed||!g->process||!g->process->frontend||!g->players||!g->replay||!g->ui)return EINVAL;
 struct ssx3_native_first_state_process *f=g->process->frontend;
 if(!f->services||!f->audio||!f->audio->owner||!g->course||!g->world||!g->actor_registry)return ENODATA;
 if(!g->state_three_update.stage){
  if(!g->state_service.initialized||!g->state_service.current_present||g->state_service.current!=3||g->state_service.entry_incomplete||g->state_three.stage)return EBUSY;
  int32_t replay=g->replay->state;int blocked=0;
  if(replay==1||replay==7)blocked=!g->replay->frame_flag_600;
  if(replay==1||replay==4||replay==7){int32_t position,end;
   memcpy(&position,&g->replay->reset_480,sizeof position);memcpy(&end,&g->replay->reset_3c8,sizeof end);
   if(position>=end)blocked=1;}
  else if(replay==3||replay==5||replay==6||replay==8||replay==9)blocked=1;
  if(blocked)return 0;
  if(g->process->game_mode.selection.category==4){int present=0;return ssx3_game_services_kind_access(f->services,0,&present);}
  if(g->process->game_mode.selection.session<0||g->process->game_mode.selection.session>2)return ENOTSUP;
  int e=ssx3_native_sound_context_acquire_player(f->audio->owner);if(e)return e;
  g->state_three_update.sound=f->audio->owner;g->state_three_update.session=g->process->game_mode.selection.session;g->state_three_update.category=g->process->game_mode.selection.category;g->state_three_update.stage=1;
 }
 if(g->state_three_update.error||g->state_three_update.cleanup_error)return g->state_three_update.error?g->state_three_update.error:g->state_three_update.cleanup_error;
 if(g->state_three_update.sound!=f->audio->owner||g->process->game_mode.selection.category!=g->state_three_update.category||g->process->game_mode.selection.session!=g->state_three_update.session)return EBUSY;
 int e=0,present=0;
 if(g->state_three_update.stage==1){e=ssx3_game_services_kind_access(f->services,0,&present);if(e)return e;
  g->state_three_update.stage=g->players->source_1c<=0?2:6;}
 if(g->state_three_update.stage==2){e=ssx3_native_gameplay_course_wscript_named(g,ssx3_ui_name_id("StartgateOpen"));
  if(e){g->state_three_update.error=e;return e;}g->state_three_update.stage=3;}
 if(g->state_three_update.stage==3){int consumed=0;e=ssx3_gameplay_ui_startgate_event(g,&consumed);
  if(consumed)g->state_three_update.stage=4;if(e){g->state_three_update.error=e;return e;}if(!consumed)return EBUSY;}
 if(g->state_three_update.stage==4){int retained=0;struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_sound_startgate_owned_continue(g->state_three_update.sound,&g->state_three_update,&retained,&child);
  g->state_three_update.startgate_owned=retained;g->state_three_update.startgate_pending=child.pending;
  if(child.operation_error&&!g->state_three_update.error)g->state_three_update.error=child.operation_error;
  if(child.cleanup_error&&!g->state_three_update.cleanup_error)g->state_three_update.cleanup_error=child.cleanup_error;
  if(child.completed)g->state_three_update.stage=5;
  if(e||!child.completed||g->state_three_update.error||g->state_three_update.cleanup_error){if(e&&!child.pending&&!g->state_three_update.error&&!g->state_three_update.cleanup_error)g->state_three_update.error=e;return e?e:g->state_three_update.error?g->state_three_update.error:g->state_three_update.cleanup_error?g->state_three_update.cleanup_error:EBUSY;}}
 if(g->state_three_update.stage==5){e=ssx3_native_sound_gameplay_set_countdown(g->state_three_update.sound,120);if(e)return e;
  if(g->state_service.state_three_target){g->state_service.pending=g->state_service.state_three_target;g->state_service.pending_argument=g->state_service.state_three_argument;}
  g->state_three_update.stage=6;
 }
 if(g->state_three_update.stage==6){int32_t count=g->players->source_1c;
  if(count%60==0){int consumed=0,retained=0;int cue_before=g->state_three_update.sound->countdown_cue_failed;struct ssx3_sound_cancel_outcome child={0};
   e=ssx3_sound_countdown_cue_owned_continue(g->state_three_update.sound,(int32_t)ssx3_native_original_i32_f32(count/60),&g->state_three_update,&consumed,&retained,&child);
   if(!cue_before&&g->state_three_update.sound->countdown_cue_failed)g->state_three_update.cue_owned=1;
   g->state_three_update.music_owned=retained;g->state_three_update.music_pending=child.pending;
   if(child.operation_error&&!g->state_three_update.error)g->state_three_update.error=child.operation_error;
   if(child.cleanup_error&&!g->state_three_update.cleanup_error)g->state_three_update.cleanup_error=child.cleanup_error;
   if(consumed)g->state_three_update.stage=retained?8:7;
   if(e||g->state_three_update.error||g->state_three_update.cleanup_error){if(e&&!child.pending&&!g->state_three_update.error&&!g->state_three_update.cleanup_error)g->state_three_update.error=e;return e?e:g->state_three_update.error?g->state_three_update.error:g->state_three_update.cleanup_error;}
   if(!consumed)return EBUSY;
  }else g->state_three_update.stage=7;
 }
 if(g->state_three_update.stage==8){int retained=0;struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_sound_countdown_music_one_owned_continue(g->state_three_update.sound,&g->state_three_update,&retained,&child);
  g->state_three_update.music_owned=retained;g->state_three_update.music_pending=child.pending;
  if(child.operation_error&&!g->state_three_update.error)g->state_three_update.error=child.operation_error;
  if(child.cleanup_error&&!g->state_three_update.cleanup_error)g->state_three_update.cleanup_error=child.cleanup_error;
  if(e||!child.completed||g->state_three_update.error||g->state_three_update.cleanup_error){if(e&&!child.pending&&!g->state_three_update.error&&!g->state_three_update.cleanup_error)g->state_three_update.error=e;return e?e:g->state_three_update.error?g->state_three_update.error:g->state_three_update.cleanup_error?g->state_three_update.cleanup_error:EBUSY;}
  g->state_three_update.stage=7;
 }
 if(g->state_three_update.stage==7){e=ssx3_native_sound_context_release_player(g->state_three_update.sound);if(e)return e;
  g->state_three_update.sound=NULL;g->state_three_update.stage=0;}
 return 0;
}
int ssx3_gameplay_state_abort_three_update_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g)return EINVAL;
 struct ssx3_runtime_cancel *c=&g->cancellations.three_update;ssx3_runtime_cancel_begin(c,g->state_three_update.error);ssx3_runtime_cancel_cleanup(c,g->state_three_update.cleanup_error);
 struct ssx3_native_sound_context *sound=g->state_three_update.sound;
 if(sound){
  if(c->cursor==0){if(g->state_three_update.music_owned){struct ssx3_sound_cancel_outcome child={0};
    int e=ssx3_sound_countdown_music_one_owned_abort_continue(sound,&g->state_three_update,&child);ssx3_runtime_cancel_join(c,&child);
    if(!child.completed){int r=ssx3_runtime_cancel_pending(c,out,e);out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return r;}g->state_three_update.music_owned=g->state_three_update.music_pending=0;}c->index=0;c->cursor=1;}
  if(c->cursor==1){if(!c->index)c->index=g->state_three_update.startgate_owned?1u:g->state_three_update.cue_owned?2u:3u;
   if(c->index!=3){struct ssx3_sound_cancel_outcome child={0};int e=c->index==1?
    ssx3_sound_startgate_owned_cancel_continue(sound,&g->state_three_update,&child):ssx3_sound_state3_begin_cue_cancel_continue(sound,&child);
    ssx3_runtime_cancel_join(c,&child);if(!child.completed){int r=ssx3_runtime_cancel_pending(c,out,e);out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return r;}g->state_three_update.cue_owned=g->state_three_update.startgate_owned=g->state_three_update.startgate_pending=0;}c->cursor=2;}
  int e=ssx3_native_sound_context_release_player(sound);ssx3_runtime_cancel_cleanup(c,e);
  if(e)return ssx3_runtime_cancel_pending(c,out,e);g->state_three_update.sound=NULL;
 }
 g->state_three_update.stage=g->state_three_update.cue_owned=0;g->state_three_update.error=g->state_three_update.cleanup_error=0;return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_gameplay_state_abort_three_update(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_state_abort_three_update_continue(g,&out);return out.operation_error?out.operation_error:e;
}
