#include "native_gameplay_state_transition.h"
#include "native_gameplay_owner.h"
#include "native_game_process_context.h"
#include "native_first_state_owner.h"
#include "native_gameplay_course_wscript.h"
#include "native_gameplay_ui_runtime.h"
#include "native_game_services.h"
#include "native_game_music.h"
#include "native_player_manager.h"
#include "native_replay_owner.h"
#include "native_sound_process.h"
#include "native_sound_startgate.h"
#include "native_sound_countdown_music.h"
#include "native_sound_gameplay_frame.h"
#include "native_sound_player_special.h"
#include "native_fe_ui_context.h"
#include "native_renderer_numeric.h"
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
 if(g->state_three_update.error)return g->state_three_update.error;
 if(g->state_three_update.sound!=f->audio->owner||g->process->game_mode.selection.category!=g->state_three_update.category||g->process->game_mode.selection.session!=g->state_three_update.session)return EBUSY;
 int e=0,present=0;
 if(g->state_three_update.stage==1){e=ssx3_game_services_kind_access(f->services,0,&present);if(e)return e;
  g->state_three_update.stage=g->players->source_1c<=0?2:6;}
 if(g->state_three_update.stage==2){e=ssx3_native_gameplay_course_wscript_named(g,ssx3_ui_name_id("StartgateOpen"));
  if(e){g->state_three_update.error=e;return e;}g->state_three_update.stage=3;}
 if(g->state_three_update.stage==3){int consumed=0;e=ssx3_gameplay_ui_startgate_event(g,&consumed);
  if(consumed)g->state_three_update.stage=4;if(e){g->state_three_update.error=e;return e;}if(!consumed)return EBUSY;}
 if(g->state_three_update.stage==4){int done=0;e=ssx3_sound_startgate(g->state_three_update.sound,&done);
  if(done)g->state_three_update.stage=5;if(e){struct ssx3_native_sound_context *o=g->state_three_update.sound;
   int pending=0,x=ssx3_sound_startgate_pending(o,&pending);if(x)return x;
   if(!((e==EBUSY||e==EAGAIN)&&pending)){
    fprintf(stderr,"STATE3_STARTGATE_FAILURE error=%d stage=%u sound=%u/%d speech=%u/%d cue=%u special=%u/%d countdown=%u/%d session=%d count=%d replay=%d\n",e,g->state_three_update.stage,o->startgate.stage,o->startgate.error,o->startgate_speech.stage,o->startgate_speech.error,o->countdown_cue_failed,o->player_special.launch_active,o->player_special.launch_error,o->countdown_one.stage,o->countdown_one.error,g->state_three_update.session,g->players->source_1c,g->replay->state);
    g->state_three_update.error=e;}return e;}if(!done)return EBUSY;}
 if(g->state_three_update.stage==5){e=ssx3_native_sound_gameplay_set_countdown(g->state_three_update.sound,120);if(e)return e;
  if(g->state_service.state_three_target){g->state_service.pending=g->state_service.state_three_target;g->state_service.pending_argument=g->state_service.state_three_argument;}
  g->state_three_update.stage=6;
 }
 if(g->state_three_update.stage==6){int32_t count=g->players->source_1c;
  if(count%60==0){int consumed=0;e=ssx3_sound_countdown_cue(g->state_three_update.sound,(int32_t)ssx3_native_original_i32_f32(count/60),&consumed);
   if(consumed)g->state_three_update.stage=g->state_three_update.sound->countdown_one.stage?8:7;
   if(e){if(!((e==EBUSY||e==EAGAIN)&&g->state_three_update.stage==8&&!g->state_three_update.sound->countdown_one.error))g->state_three_update.error=e;return e;}
   if(!consumed)return EBUSY;
  }else g->state_three_update.stage=7;
 }
 if(g->state_three_update.stage==8){int done=0;e=ssx3_sound_countdown_music_one(g->state_three_update.sound,&done);
  if(e){if(!((e==EBUSY||e==EAGAIN)&&g->state_three_update.sound->countdown_one.stage&&!g->state_three_update.sound->countdown_one.error))g->state_three_update.error=e;return e;}
  if(!done)return EBUSY;g->state_three_update.stage=7;
 }
 if(g->state_three_update.stage==7){e=ssx3_native_sound_context_release_player(g->state_three_update.sound);if(e)return e;
  g->state_three_update.sound=NULL;g->state_three_update.stage=0;}
 return 0;
}
int ssx3_gameplay_state_abort_three_update_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g)return EINVAL;
 struct ssx3_runtime_cancel *c=&g->cancellations.three_update;ssx3_runtime_cancel_begin(c,g->state_three_update.error);
 struct ssx3_native_sound_context *sound=g->state_three_update.sound;
 if(sound){
  if(c->cursor==0){if(sound->countdown_one.stage||c->index){c->index=1;struct ssx3_sound_cancel_outcome child={0};
    int e=ssx3_sound_countdown_music_one_abort_continue(sound,&child);ssx3_runtime_cancel_join(c,&child);
    if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);}c->index=0;c->cursor=1;}
  if(c->cursor==1){if(!c->index)c->index=sound->startgate.stage?1u:2u;
   struct ssx3_sound_cancel_outcome child={0};int e=c->index==1?
    ssx3_sound_startgate_cancel_continue(sound,&child):ssx3_sound_state3_begin_cue_cancel_continue(sound,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);c->cursor=2;}
  int e=ssx3_native_sound_context_release_player(sound);ssx3_runtime_cancel_cleanup(c,e);
  if(e)return ssx3_runtime_cancel_pending(c,out,e);g->state_three_update.sound=NULL;
 }
 g->state_three_update.stage=0;g->state_three_update.error=0;return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_gameplay_state_abort_three_update(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_state_abort_three_update_continue(g,&out);return out.operation_error?out.operation_error:e;
}
