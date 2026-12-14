#include "audio/gameplay/sound_scene_consumers.h"
#include "audio/gameplay/sound_gameplay_queries.h"
#include "audio/process/sound_process.h"
#include "audio/world/sound_spatial.h"
#include "services/process/game_process_context.h"
#include "services/game/game_services.h"
#include "gameplay/session/owner.h"
#include "gameplay/session/sound_view.h"
#include "audio/music/countdown_music.h"
#include "audio/sequence/frontend_sequence.h"
#include "audio/process/sound_master_settings.h"
#include "services/process/process_callbacks.h"
#include "services/numeric/renderer_numeric.h"
#include "audio/music/voice.h"
#include "audio/gameplay/sound_gameplay_events.h"
#include "audio/music/script_music.h"
#include "audio/speech/speech.h"
#include "audio/music/song.h"
#include "services/process/actor.h"
#include "player/state/owner.h"
#include <string.h>
#include <limits.h>
#include <errno.h>

/* 10BFF0(-1) uses the actual Replay and Manager owners, not the caller's
 * local Human index.  The original NULL player result remains distinct from
 * inability to reach those owners. */
static int selected_player(struct ssx3_player **selected)
{
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 if(!process||!process->gameplay||!process->gameplay->players)return ENODATA;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *replay=NULL;
 int e=ssx3_native_gameplay_sound_view(process->gameplay,&views,&replay);if(e)return e;
 (void)views;
 return ssx3_sound_select_player(process->gameplay->players,replay?*replay:15,-1,selected);
}
static int scene_select(struct ssx3_native_sound_context *s,int32_t value,int playlist)
{
 struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();
 if(!p)return ENODATA;
 int e=0,native=0,completed=1;int32_t result=0;
 if(s->music.playlist_enabled&&s->music.current_sequence&&(!playlist||s->music.active_playlist!=(uint32_t)value)){
  completed=0;int ok=ssx3_frontend_sequence_select_attempt(s->music.current_sequence,value,0,&result,&completed,&native);
  if(!ok)e=native?native:EIO;
  else if(!completed)e=EBUSY;
 }
 if(completed&&playlist&&s->music.playlist_enabled)s->music.active_playlist=(uint32_t)value;
 if(e)return e;
 int32_t current=s->music.playlist_enabled&&s->music.current_sequence?s->music.current_sequence->last_value:-1;
 if(current==-1&&(value==10||value==11||value==18)){
  if(p->gameplay_sound_previous==1&&s->music.playlist_enabled&&s->music.current_sequence){
   completed=0;int ok=ssx3_frontend_sequence_select_attempt(s->music.current_sequence,8,0,&result,&completed,&native);
   if(!ok)return native?native:EIO;if(!completed)return EBUSY;
  }
  s->music.playlist_enabled=0;
 }
 return 0;
}
static int scene_next_selector(int32_t value,int32_t *next)
{
 uint32_t raw=(uint32_t)value+1u;memcpy(next,&raw,sizeof raw);return 0;
}
static int scene_release_marker(struct ssx3_native_sound_context *s,struct ssx3_player *p,int *released)
{
 *released=0;if(p&&(s->gameplay_music_marker==-1||p->selection_index!=s->gameplay_music_marker))return 0;
 s->gameplay_music_marker=-1;
 if(s->gameplay_scene_music_selector_5dfc){int32_t next;scene_next_selector(s->gameplay_scene_music_selector_5dfc,&next);
  int e=scene_select(s,next,1);if(e)return e;
  s->gameplay_scene_music_selector_5dfc=0;s->gameplay_music_counter[0]=0;
 }
 *released=1;return 0;
}
static int scene_level(struct ssx3_native_sound_context *s,struct ssx3_player *p,int32_t kind,int32_t value)
{
 if(kind==1){
  if(s->challenge_sequence_active||s->challenge_music_flag||s->gameplay_scene_music_selector_5dfc==value)return 0;
  if(s->gameplay_music_marker==-1){struct ssx3_player *selected=NULL;int e=selected_player(&selected);if(e)return e;if(p!=selected)return 0;s->gameplay_music_marker=p->selection_index;}
  else if(p->selection_index!=s->gameplay_music_marker)return 0;
  if(s->gameplay_scene_music_selector_5dfc){int32_t next;scene_next_selector(s->gameplay_scene_music_selector_5dfc,&next);int e=scene_select(s,next,1);if(e)return e;}
  s->gameplay_scene_music_selector_5dfc=value;s->gameplay_music_counter[0]=0;return scene_select(s,value,1);
 }
 if(s->gameplay_music_counter[0]==value||s->gameplay_music_marker==-1||p->selection_index!=s->gameplay_music_marker)return 0;
 if(s->gameplay_scene_music_selector_5dfc==value){s->gameplay_music_counter[0]=value;return 0;}
 int released=0;return scene_release_marker(s,p,&released);
}
static int scene_marker_music(struct ssx3_native_sound_context *sound,struct ssx3_player *player,int32_t kind,int32_t value,int *completed)
{
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 if(!process||!sound->inherited.clock.actor)return ENODATA;
 int e=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(e)return e;
 if(sound->scene_marker.stage&&(sound->scene_marker.player!=player||kind!=0||value!=13)){e=EBUSY;goto out;}
 int changed=sound->gameplay_marker_5e4c!=value;
 if(sound->scene_marker.stage)goto select13;
 sound->gameplay_marker_5e4c=value;
 if(changed){
  int different=kind!=sound->spatial_music_kind_5e20||value!=sound->spatial_music_value_5e24;
  int event=0;
  if(different){int present=0;if(!sound->process||!sound->process->services)e=ENODATA;
   else {e=ssx3_game_services_kind_access(sound->process->services,0,&present);if(!e&&!present)e=ENODATA;}
   if(e){sound->scene_music_error=e;goto out;}event=process->game_mode.selection.event;}
  if(different&&(event<6||event>11)){
   if(value==13)sound->speech.pending_actions[3]=1;
   else{sound->speech.pending_actions[5]=1;sound->finish_dj.scene_value=value;sound->speech.pending_actions[0]=1;}
  }
  if(value==13&&sound->music.playlist_enabled&&sound->music.active_playlist!=(uint32_t)value){
   sound->scene_marker.stage=1;sound->scene_marker.player=player;
select13:
   if(sound->music.current_sequence){int native=0,child=0;int32_t result=0;
    int ok=ssx3_frontend_sequence_select_attempt(sound->music.current_sequence,value,0,&result,&child,&native);
    if(child)sound->music.active_playlist=(uint32_t)value;
    if(!ok){e=native?native:EIO;sound->scene_marker.error=e;sound->scene_music_error=e;goto out;}
    if(!child){e=EBUSY;goto out;}
   }else sound->music.active_playlist=(uint32_t)value;
   memset(&sound->scene_marker,0,sizeof sound->scene_marker);
  }
 }
 sound->spatial_music_kind_5e20=kind;sound->spatial_music_value_5e24=value;*completed=1;
out:
 {int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);return e?e:unlock;}
}
static int scene18_step(struct ssx3_native_sound_context *,int,int *,int *);
struct scene18_clock_call {struct ssx3_native_sound_context *sound;int done,result,error,pending;};
static void scene18_clock_source(void *arg)
{
 struct scene18_clock_call *c=arg;c->error=scene18_step(c->sound,1,&c->done,&c->result);c->pending=c->error==EBUSY&&c->sound->scene18.pending;
}
static struct ssx3_sound_clock_callback_result scene18_retry(void *target,struct ssx3_sound_clock_entry *entry)
{
 struct ssx3_native_sound_context *s=target;
 if(!s||!entry||!s->process||!s->process->callbacks||!s->settings.actor)return (struct ssx3_sound_clock_callback_result){.native_error=EINVAL};
 struct scene18_clock_call c={.sound=s};int native=0;
 int ok=ssx3_native_audio_actor_call_source(s->settings.actor,s->process->callbacks->actor,scene18_clock_source,&c,&native);
 if(c.done&&c.result){if(!s->scene18_retry_timers)return (struct ssx3_sound_clock_callback_result){.native_error=EINVAL};--s->scene18_retry_timers;}
 if(!ok&&native==EAGAIN)return (struct ssx3_sound_clock_callback_result){.native_pending=1};
 if(ok&&c.pending)return (struct ssx3_sound_clock_callback_result){.native_pending=1};
 return (struct ssx3_sound_clock_callback_result){.game_result=c.done?c.result:0,.native_error=c.error?c.error:(ok?0:(native?native:EIO))};
}
static int scene18_step(struct ssx3_native_sound_context *s,int retry,int *done,int *result)
{
 if(!s||!done||!result||!s->process||!s->process->callbacks)return EINVAL;
 *done=0;*result=0;if(s->scene_cancel_active){s->scene18.pending=1;return EBUSY;}
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->scene18_latched_error)return s->scene18_latched_error;
 if(s->scene18.error)return s->scene18.error;
 s->scene18.pending=0;
 if(!s->scene18.stage){s->scene18.stage=1;s->scene18.retry=retry!=0;}
 else if(s->scene18.retry!=(unsigned)(retry!=0))return EBUSY;
 int e=0;
 if(s->scene18.stage==1){int active=0;e=ssx3_sound_speech_character_active(&s->speech,10,&active);if(e==EBUSY){s->scene18.pending=1;return EBUSY;}if(e)goto fail;
  if(active){if(!retry){int32_t payload[4]={0,0,0,0},slot=-1;
    e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)goto fail;
    if(s->scene18_retry_timers==UINT_MAX)e=EOVERFLOW;
    else e=ssx3_sound_clock_schedule(&s->inherited.clock,100,scene18_retry,s,NULL,payload,&slot);
    if(slot>=0)++s->scene18_retry_timers;
    int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(!e)e=unlock;
    if(e)goto fail;
   }
   memset(&s->scene18,0,sizeof s->scene18);*done=1;return 0;
  }
  s->scene18.stage=2;
 }
 if(s->scene18.stage==2){
  if(!s->settings.secondary_enabled&&s->music.playlist_enabled&&s->music.current_sequence){int native=0;
   if(!ssx3_frontend_sequence_fade(s->music.current_sequence,2.0f,&native)){e=native?native:EIO;goto fail;}}
  s->scene18.stage=3;
 }
 if(s->scene18.stage==3){
  if(s->music.playlist_enabled&&s->music.active_playlist!=18){
   if(s->music.current_sequence){int native=0,child=0;int32_t result_value=0;
    int ok=ssx3_frontend_sequence_select_attempt(s->music.current_sequence,18,0,&result_value,&child,&native);
    if(child){s->music.active_playlist=18;s->scene18.stage=4;}
    if(!ok){e=native?native:EIO;goto fail;}if(!child){s->scene18.pending=1;return EBUSY;}
   }else{s->music.active_playlist=18;s->scene18.stage=4;}
  }else s->scene18.stage=4;
 }
 if(s->scene18.stage==4){int chosen=0;e=ssx3_sound_gameplay_choose_song(s,&s->scene18.choice,&chosen);if(e)goto fail;if(!chosen){s->scene18.pending=1;return EBUSY;}s->scene18.stage=5;}
 if(s->scene18.stage==5){int committed=0;e=ssx3_sound_script_music_schedule(s,2000,1,1,&committed);if(committed||!e)s->scene18.stage=6;if(e)goto fail;}
 if(s->scene18.stage==6){int32_t i=s->music.current_song;
  if(i<0||(size_t)i>=s->music.count||!s->music.entries[i].song){e=ENODATA;goto fail;}
  int committed=0;e=ssx3_sound_gameplay_scene18_announcement(s,s->music.entries[i].song->sed_value,&committed);
  if(committed||!e)s->scene18.stage=7;if(e)goto fail;
 }
 memset(&s->scene18,0,sizeof s->scene18);*done=1;*result=1;return 0;
fail:if(!s->scene18.error)s->scene18.error=e;if(!s->scene18_latched_error)s->scene18_latched_error=e;return e;
}
int ssx3_sound_scene18_retry_timer(const struct ssx3_native_sound_context *s,const struct ssx3_sound_clock_entry *e)
{return s&&e&&e->active&&e->callback==scene18_retry&&e->target==s&&e->selector==100;}
static int scene11_step(struct ssx3_native_sound_context *s,struct ssx3_player *player,int *completed)
{
 if(!s||!player||!completed)return EINVAL;*completed=0;
 struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();if(!p)return ENODATA;
 if(s->scene11.error)return s->scene11.error;
 if(!s->scene11.stage){if(!s->process||!s->process->services)return ENODATA;
  int present=0,access=ssx3_game_services_kind_access(s->process->services,0,&present);if(access)return access;if(!present)return ENODATA;
  int event=p->game_mode.selection.event;int race=event>=6&&event<=11;
  if(!s->spatial_music_pending_5e2c){*completed=1;return 0;}
  int changed=s->gameplay_marker_5e4c!=11;s->gameplay_marker_5e4c=11;
  if(!changed){*completed=1;return 0;}
  s->scene11.player=player;s->scene11.different=s->spatial_music_kind_5e20!=0||s->spatial_music_value_5e24!=11;
  s->scene11.race=race;s->scene11.stage=1;
 }else if(s->scene11.player!=player)return EBUSY;
 int e=0;
 if(s->scene11.stage==1){
  if(s->scene11.race){if(s->scene11.different){int done=0,result=0;
    if(!s->scene18.stage)s->scene18.player=player;
    e=scene18_step(s,0,&done,&result);if(e){if(e==EBUSY&&!s->scene18.error)return EBUSY;goto fail;}if(!done)return EBUSY;}
   s->scene11.stage=4;
  }else {e=scene_select(s,11,1);if(e){if(e==EBUSY)return e;goto fail;}s->scene11.stage=2;}
 }
 if(s->scene11.stage==2){int committed=0;e=ssx3_sound_script_music_schedule(s,2000,4,s->settings.secondary_enabled!=0,&committed);
  if(committed||!e)s->scene11.stage=3;if(e)goto fail;}
 if(s->scene11.stage==3){if(s->scene11.different){int committed=0;
   e=ssx3_sound_gameplay_scene11_announcement(s,s->finish_dj.initialized!=0,&committed);
   if(committed||!e)s->scene11.stage=4;if(e)goto fail;
  }else s->scene11.stage=4;}
 if(s->scene11.stage==4){s->spatial_music_pending_5e2c=0;memset(&s->scene11,0,sizeof s->scene11);*completed=1;return 0;}
 return EBUSY;
fail:if(!s->scene11.error)s->scene11.error=e?e:EIO;if(!s->scene_music_error)s->scene_music_error=s->scene11.error;return s->scene11.error;
}
int ssx3_sound_scene18_cancel_continue(struct ssx3_native_sound_context *s,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!s)return EINVAL;
 if(!s->process||!s->process->callbacks||!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(!s->scene_cancel_active){s->scene_cancel_active=1;
  s->scene_cancel.operation_error=s->scene18_latched_error?s->scene18_latched_error:s->scene18.error?s->scene18.error:s->scene11.error?s->scene11.error:s->scene_marker.error;}
 *out=s->scene_cancel;
 if(!s->inherited.clock.actor){
  if(s->scene18_retry_timers||s->scene18.stage||s->scene11.stage||s->scene_marker.stage)return EINVAL;
  out->completed=1;s->scene_cancel_active=0;s->scene_cancel=(struct ssx3_sound_cancel_outcome){0};return out->cleanup_error;
 }
 int e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)return e;
 if(s->inherited.clock.dispatch_depth){int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);
  if(unlock&&!s->scene_cancel.cleanup_error)s->scene_cancel.cleanup_error=unlock;*out=s->scene_cancel;return unlock?unlock:EBUSY;}
 int canceled=1;if(s->scene18_retry_timers)e=ssx3_sound_clock_cancel_callback_attempt(&s->inherited.clock,scene18_retry,s,&canceled);
 if(canceled){s->scene18_retry_timers=0;if(e&&!s->scene_cancel.cleanup_error)s->scene_cancel.cleanup_error=e;}
 int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(unlock&&!s->scene_cancel.cleanup_error)s->scene_cancel.cleanup_error=unlock;
 *out=s->scene_cancel;if(!canceled)return e?e:unlock?unlock:EBUSY;
 memset(&s->scene18,0,sizeof s->scene18);memset(&s->scene11,0,sizeof s->scene11);memset(&s->scene_marker,0,sizeof s->scene_marker);
 out->completed=1;s->scene_cancel_active=0;s->scene_cancel=(struct ssx3_sound_cancel_outcome){0};return out->cleanup_error;
}
int ssx3_sound_scene18_cancel(struct ssx3_native_sound_context *s,int *done)
{
 if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_scene18_cancel_continue(s,&out);
 *done=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}

int ssx3_sound_scene_music_owned(struct ssx3_native_sound_context *sound,struct ssx3_player *player,
 const struct ssx3_sound_spatial_value *value,const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out,int *completed)
{
 if(!sound||!player||!caller||!retained||!out||!completed)return EINVAL;*retained=sound->countdown_one.stage&&sound->countdown_one.caller==caller;*out=(struct ssx3_sound_cancel_outcome){0};if(*retained){out->operation_error=sound->countdown_one.error;out->cleanup_error=sound->countdown_one.cancel.cleanup_error;}*completed=0;if(sound->scene_cancel_active)return EBUSY;
 if(!value){*completed=1;return 0;}
 if(sound->scene_music_error)return sound->scene_music_error;
 int32_t kind=value->first[0],v=value->second[0];
 if(sound->scene_marker.stage){if(sound->scene_marker.player!=player||kind!=0||v!=13)return EBUSY;
  return scene_marker_music(sound,player,kind,v,completed);}
 if(sound->scene11.stage){
  if(sound->scene11.player!=player||kind!=0||v!=11)return EBUSY;
  int done=0;int e=scene11_step(sound,player,&done);if(e)return e;if(!done)return EBUSY;
  sound->spatial_music_kind_5e20=kind;sound->spatial_music_value_5e24=v;*completed=1;return 0;
 }
 if(sound->scene18.stage&&sound->scene18.retry)return EBUSY;
 if(sound->scene18.stage&&!sound->scene18.retry){
  if(sound->scene18.player!=player||kind!=0||v!=18)return EBUSY;
  int done=0,result=0;int e=scene18_step(sound,0,&done,&result);if(e)return e;if(!done)return EBUSY;
  sound->spatial_music_pending_5e2c=0;sound->spatial_music_kind_5e20=kind;sound->spatial_music_value_5e24=v;*completed=1;return 0;
 }
 if(kind==-1){
  /* 10CDA0 precedes even the +5E2C store when the old kind is 1/2. */
  if(sound->spatial_music_kind_5e20==1||sound->spatial_music_kind_5e20==2){int released=0;int e=scene_release_marker(sound,player,&released);
   if(e){sound->scene_music_error=e;return e;}sound->spatial_music_pending_5e2c=1;if(!released){*completed=1;return 0;}
  }else sound->spatial_music_pending_5e2c=1;
 }else if(kind==0){
  struct ssx3_player *selected=NULL;int e=selected_player(&selected);if(e)return e;
  if(player!=selected){*completed=1;return 0;}
  if(v==18&&sound->scene18_latched_error)return sound->scene18_latched_error;
  if(v==11){int done=0;e=scene11_step(sound,player,&done);if(e)return e;if(!done)return EBUSY;
   sound->spatial_music_kind_5e20=kind;sound->spatial_music_value_5e24=v;*completed=1;return 0;}
  if(v==13||(v>=14&&v<=17))return scene_marker_music(sound,player,kind,v,completed);
  if(v==18){
   struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
   if(!process||!sound->process||!sound->process->services)return ENODATA;
   int present=0;e=ssx3_game_services_kind_access(sound->process->services,0,&present);if(e){sound->scene18_latched_error=e;return e;}
   if(process->game_mode.selection.category==4){
    e=ssx3_game_services_kind_access(sound->process->services,0,&present);if(e){sound->scene18_latched_error=e;return e;}
    int event=process->game_mode.selection.event;
    if((event<6||event>11)&&sound->spatial_music_pending_5e2c){
     int changed=sound->gameplay_marker_5e4c!=v;
     if(!sound->scene18.stage)sound->gameplay_marker_5e4c=v;
     if(changed||sound->scene18.stage){int done=0,result=0;
      if(!sound->scene18.stage)sound->scene18.player=player;
      e=scene18_step(sound,0,&done,&result);if(e)return e;if(!done)return EBUSY;
      sound->spatial_music_pending_5e2c=0;
     }
    }
   }
   sound->spatial_music_kind_5e20=kind;sound->spatial_music_value_5e24=v;*completed=1;return 0;
  }

  if(v==0&&!sound->music.playlist_enabled){
   e=ssx3_sound_countdown_music_owned_continue(sound,2,0,0,caller,retained,out);if(e)return e;
   if(!out->completed)return 0;
  }else if(v==0||(v!=11&&v!=13&&(v<14||v>18)&&v!=42)){
   /* +120 virtual +0C is 103010: genuine active playlist selection. */
   if(sound->music.playlist_enabled&&sound->music.active_playlist!=(uint32_t)v){
    if(sound->music.current_sequence){int native=0,child=0;int32_t result=0;
     int ok=ssx3_frontend_sequence_select_attempt(sound->music.current_sequence,v,0,&result,&child,&native);
     if(child)sound->music.active_playlist=(uint32_t)v;
     if(!ok)return native?native:EIO;if(!child)return 0;
    }else sound->music.active_playlist=(uint32_t)v;
   }
  }else if(v==42){
   if(sound->spatial_music_kind_5e20!=kind||sound->spatial_music_value_5e24!=v){e=scene_select(sound,42,0);if(e){sound->scene_music_error=e;return e;}}
  }else return ENOTSUP;
 }else if(kind==1||kind==2){
  int e=scene_level(sound,player,kind,v);if(e){sound->scene_music_error=e;return e;}
 }
 sound->spatial_music_kind_5e20=kind;
 sound->spatial_music_value_5e24=v;
 *completed=1;return 0;
}
/* 10AE80: +6014 is published before reading the authored 25-cell mix.
 * The settings object is the shared actual 108940/109400 owner. */
int ssx3_sound_scene_apply_mix(struct ssx3_native_sound_context *s,int32_t index)
{
 if(!s||!s->process||!s->process->callbacks||!s->settings.globals)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(index<0)index=0;
 if(index==s->spatial_mix_index_6014)return 0;
 s->spatial_mix_index_6014=index;
 if(index>=25)return ERANGE; /* Source indexes out of the fixed table. */
 const int32_t raw[9]={s->mixes[index].music,s->mixes[index].dj,s->mixes[index].pa,
  s->mixes[index].character,s->mixes[index].board,s->mixes[index].collision,
  s->mixes[index].ambient,s->mixes[index].arcade_sfx,s->mixes[index].arcade_speech};
 static const unsigned channel[9]={1,2,3,4,6,7,8,9,10};
 struct ssx3_sound_master_settings *settings=&s->settings;
 float target[9];
 for(unsigned j=0;j<9;j++){
  unsigned i=channel[j];
  if(raw[j]>=0)target[j]=ssx3_native_original_div_f32(ssx3_native_original_i32_f32(raw[j]),100.0f);
  else target[j]=settings->factor_ramping?settings->factor_target[i]:settings->modifiers[i];
 }
 float seconds=s->mixes[index].seconds;
 if(ssx3_native_float_equal(seconds,0.0f)){
  for(unsigned j=0;j<9;j++)settings->modifiers[channel[j]]=target[j];
  for(unsigned i=0;i<11;i++)settings->values[i].effective=
   ssx3_native_original_mul_f32(settings->values[i].factored,settings->modifiers[i]);
  for(unsigned i=0;i<10;i++)settings->effect_gains[i]=
   ssx3_native_original_mul_f32(settings->globals->effect_multipliers[i],settings->values[4].effective);
 }else{
  for(unsigned j=0;j<9;j++){
   int e=ssx3_sound_settings_factor_target(settings,channel[j],target[j],seconds,(uint8_t)(raw[j]!=-1));
   if(e)return e;
  }
  settings->factor_ramping=1;
 }
 return 0;
}
int ssx3_sound_scene_environment(struct ssx3_native_sound_context *sound,struct ssx3_player *player,
 const struct ssx3_sound_spatial_value *value)
{
 if(!sound||!player)return EINVAL;
 struct ssx3_player *selected=NULL;int e=selected_player(&selected);if(e)return e;
 if(player!=selected||!value)return 0;
 /* channel 1 is 0x101 after 223480; type1 virtual +8 returns +8. */
 return ssx3_sound_scene_apply_mix(sound,value->first[0]);
}

/* 10C830, channel 2.  The 31/32 branches require the distinct 10DBA0
 * (0,0,1|2,0) named-song loader, not the random-selection operation. */
int ssx3_sound_scene_alternate_owned(struct ssx3_native_sound_context *sound,struct ssx3_player *player,
 const struct ssx3_sound_spatial_value *value,const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out,int *completed)
{
 if(!sound||!player||!caller||!retained||!out||!completed)return EINVAL;*retained=sound->countdown_one.stage&&sound->countdown_one.caller==caller;*out=(struct ssx3_sound_cancel_outcome){0};if(*retained){out->operation_error=sound->countdown_one.error;out->cleanup_error=sound->countdown_one.cancel.cleanup_error;}*completed=0;if(sound->scene_cancel_active)return EBUSY;
 struct ssx3_player *selected=NULL;int e=selected_player(&selected);if(e)return e;
 if(player!=selected||!value){*completed=1;return 0;}
 int32_t v=value->first[0];
 if(v==-1||v==33){*completed=1;return 0;}
 if(v==31||v==32){
  int32_t current=sound->music.playlist_enabled&&sound->music.current_sequence?
   sound->music.current_sequence->last_value:-1;
  if(current==(v==31?101:102)){*completed=1;return 0;}
  if(sound->settings.output_mode!=2)return ENOTSUP;int e=ssx3_sound_countdown_music_owned_continue(sound,6,0,v==31?1u:2u,caller,retained,out);*completed=out->completed;return e;
 }
 /* 103010 calls 102FE0 then stores +424 even if Source's sequencer
  * declines the request. A partial native enqueue must not be replayed. */
 if(!sound->music.playlist_enabled||sound->music.active_playlist==(uint32_t)v){*completed=1;return 0;}
 if(sound->music.current_sequence){int native=0,done=0;int32_t result=0;
  int ok=ssx3_frontend_sequence_select_attempt(sound->music.current_sequence,v,0,&result,&done,&native);
  if(done){sound->music.active_playlist=(uint32_t)v;*completed=1;}
  if(!ok)return native?native:EIO;
  return 0;
 }
 sound->music.active_playlist=(uint32_t)v;*completed=1;return 0;
}

int ssx3_sound_scene_music(struct ssx3_native_sound_context *s,struct ssx3_player *p,const struct ssx3_sound_spatial_value *v,int *done)
{int retained=0;struct ssx3_sound_cancel_outcome out={0};return ssx3_sound_scene_music_owned(s,p,v,s,&retained,&out,done);}
int ssx3_sound_scene_alternate(struct ssx3_native_sound_context *s,struct ssx3_player *p,const struct ssx3_sound_spatial_value *v,int *done)
{int retained=0;struct ssx3_sound_cancel_outcome out={0};return ssx3_sound_scene_alternate_owned(s,p,v,s,&retained,&out,done);}
