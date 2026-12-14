#include "audio/sound_gameplay_frame.h"
#include "audio/sound_process.h"
#include "services/game_process_context.h"
#include "gameplay/gameplay_owner.h"
#include "gameplay/gameplay_choice.h"
#include "gameplay/gameplay_sound_view.h"
#include "player/player_manager.h"
#include "player/player_owner.h"
#include "physics/player_contact_physics.h"
#include "audio/sound_spatial.h"
#include "audio/sound_sequence.h"
#include "audio/frontend_sequence.h"
#include "audio/world_audio_triggers.h"
#include "services/process_callbacks.h"
#include "services/renderer_numeric.h"
#include <errno.h>
#include <stdio.h>
#include "audio/sound_gameplay_begin_tail.h"
#include "audio/sound_script_music.h"
#include "audio/audio_voice_pool.h"
#include "audio/audio_event.h"
#include <string.h>

static void contact_cleanup_error(struct ssx3_native_sound_context *s,int e)
{if(e&&!s->contact_monitor.cleanup_error)s->contact_monitor.cleanup_error=e;}

int ssx3_sound_contact_monitor_abort_continue(struct ssx3_native_sound_context *s,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!s)return EINVAL;
 if(!s->contact_monitor.aborting&&!s->contact_monitor.launch_active&&!s->contact_frame.phase){out->completed=1;return 0;}
 if(!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->contact_monitor.aborting)*out=s->contact_monitor.cancel;
 else {
  out->operation_error=s->contact_frame.error?s->contact_frame.error:s->contact_monitor.error?s->contact_monitor.error:s->contact_monitor.cleanup_error;
  int diagnostic=0;
  if(s->contact_monitor.callback_reset.active){int e=ssx3_sound_inherited_handoff_callback_error(&s->inherited,&s->contact_monitor.callback_reset,&diagnostic);if(e)return e;}
  s->contact_monitor.cancel.operation_error=s->contact_frame.error?s->contact_frame.error:s->contact_monitor.error?s->contact_monitor.error:diagnostic?diagnostic:s->contact_monitor.cleanup_error;
  s->contact_monitor.cleanup_error=0;s->contact_monitor.aborting=1;
 }
 if(s->contact_frame.phase||s->contact_monitor.stopping){
  if(s->contact_monitor.stopping){int done=0,e=ssx3_sound_contact_monitor_stop(s,&done);
   if(s->contact_monitor.cleanup_error&&!s->contact_monitor.cancel.cleanup_error)s->contact_monitor.cancel.cleanup_error=s->contact_monitor.cleanup_error;
   if(done&&e&&!s->contact_monitor.cancel.cleanup_error)s->contact_monitor.cancel.cleanup_error=e;
   if(!done){*out=s->contact_monitor.cancel;return e?e:EBUSY;}
  }
  *out=s->contact_monitor.cancel;out->completed=1;
  memset(&s->contact_frame,0,sizeof s->contact_frame);memset(&s->contact_monitor,0,sizeof s->contact_monitor);return out->cleanup_error;
 }
 struct ssx3_audio_channel_actor *actor=s->inherited.clock.actor;if(!actor){*out=s->contact_monitor.cancel;return ENODEV;}
 int e=ssx3_native_audio_actor_lock(actor);if(e){*out=s->contact_monitor.cancel;return e;}
 if(s->contact_monitor.monitor){struct ssx3_sound_monitor_outcome child={0};
  e=ssx3_sound_monitor_reset(&s->inherited,s->contact_monitor.monitor,&child);
  contact_cleanup_error(s,child.consumed_error);
  if(!child.backend_completed)goto unlock;
  contact_cleanup_error(s,e);s->contact_monitor.monitor=NULL;s->contact_monitor.handle=-1;
 }
 if(s->contact_monitor.started&&s->contact_monitor.handle>=0){
  struct ssx3_audio_voice_pool *pool=s->process?s->process->device.tick.pool:NULL;
  if(!pool||pool->actor!=actor){e=ENODEV;goto unlock;}
  struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(pool,(uint32_t)s->contact_monitor.handle);
  e=voice?ssx3_audio_voice_pool_release_locked(pool,voice):0;if(e)goto unlock;s->contact_monitor.handle=-1;
 }
 if(s->contact_monitor.frame_active){
  if(s->inherited.context.depth!=s->contact_monitor.frame){e=EBUSY;goto unlock;}
  e=ssx3_sound_context_pop(&s->inherited.context);if(e)goto unlock;
  s->inherited.context.push_blocked=0;s->contact_monitor.frame_active=0;
 }
 if(s->contact_monitor.retained.count||s->contact_monitor.retained.cleanup_error){struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_audio_event_retained_abort_continue(s->process->device.tick.pool,&s->contact_monitor.retained,&child);
  contact_cleanup_error(s,child.cleanup_error);if(!child.completed){if(!e)e=EBUSY;goto unlock;}
 }
 out->completed=1;
unlock:
 {int release=ssx3_native_audio_actor_unlock(actor);contact_cleanup_error(s,release);if(!e)e=release;}
 if(s->contact_monitor.cleanup_error&&!s->contact_monitor.cancel.cleanup_error)s->contact_monitor.cancel.cleanup_error=s->contact_monitor.cleanup_error;
 unsigned completed=out->completed;*out=s->contact_monitor.cancel;out->completed=completed;
 if(completed){memset(&s->contact_monitor,0,sizeof s->contact_monitor);return out->cleanup_error;}
 return e?e:EBUSY;
}
int ssx3_sound_contact_monitor_abort(struct ssx3_native_sound_context *s,int *done)
{
 if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_sound_contact_monitor_abort_continue(s,&out);*done=(int)out.completed;
 return out.completed&&out.operation_error?out.operation_error:e;
}

int ssx3_sound_contact_monitor_start(struct ssx3_native_sound_context *s,int *done)
{
 if(!s||!done||!s->process)return EINVAL;*done=0;
 if(s->contact_frame.phase||s->contact_monitor.stopping||s->contact_monitor.aborting)return EBUSY;
 if(s->gameplay_monitor_enabled_540c){*done=1;return 0;}
 if(s->contact_monitor.launch_active)return s->contact_monitor.error?s->contact_monitor.error:EBUSY;
 if(!s->inherited.effects.states||!s->inherited.effects.count||!s->inherited.monitors)return ENODATA;
 int e=ssx3_sound_source_context_enter(s);if(e)return e;
 struct ssx3_sound_context *c=&s->inherited.context;
 if(c->depth!=-1){int release=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);return release?release:EBUSY;}
 s->contact_monitor.launch_active=1;s->contact_monitor.handle=-1;
 e=ssx3_sound_context_push(c);
 if(!e){int frame=c->depth;s->contact_monitor.frame=frame;s->contact_monitor.frame_active=1;c->push_blocked=1;
  c->volume_control[frame]=&s->gameplay_monitor_counter_5408;
  c->close_on_end[frame]=0;
  c->frame_control[frame]=(struct ssx3_sound_monitor_callback){.invoke=ssx3_sound_gameplay_monitor_ret};
  int32_t volume=c->base_volume[frame];
  e=ssx3_sound_context_scale_volume(c,*c->volume_control[frame]);
  if(!e){struct ssx3_script_sound_effect *effect=&s->inherited.effects.states[0];
   int32_t bank=effect->state==1?effect->bank_slot:-1;
   struct ssx3_audio_event_result r=ssx3_audio_event_start_owned(&s->process->device.banks,
    s->process->device.tick.pool,&s->process->device.notifications,&s->process->device.random,
    (int16_t)bank,32,&c->current[frame],&s->contact_monitor.retained);
   s->contact_monitor.started=1;s->contact_monitor.handle=r.game_result;
   e=r.native_error?r.native_error:r.partial?EIO:0;
   if(!e&&(r.game_result>=0||!c->close_on_end[frame]))
    e=ssx3_sound_monitor_open_effect_context(&s->inherited,c,r.game_result,bank,32,volume,&s->contact_monitor.monitor);
  }
  if(!e){e=ssx3_sound_context_pop(c);if(!e){c->push_blocked=0;s->contact_monitor.frame_active=0;}}
  if(!e){s->gameplay_monitor_enabled_540c=1;s->contact_monitor.launch_active=s->contact_monitor.started=0;
   s->contact_monitor.monitor=NULL;*done=1;}
 }
 if(e)s->contact_monitor.error=e;
 int release=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);return e?e:release;
}

int ssx3_sound_contact_monitor_stop(struct ssx3_native_sound_context *s,int *done)
{
 if(!s||!done)return EINVAL;*done=0;
 if(s->contact_monitor.launch_active&&!s->contact_monitor.stopping)return EBUSY;
 struct ssx3_audio_channel_actor *actor=s->inherited.clock.actor;if(!actor)return ENODEV;
 if(!s->contact_monitor.stopping){s->contact_monitor.stopping=1;s->contact_monitor.launch_active=1;}
 int e=ssx3_native_audio_actor_lock(actor);if(e)return e;
 struct ssx3_sound_monitor_outcome out={0};
 e=ssx3_sound_inherited_reset_callback_continue(&s->inherited,ssx3_sound_gameplay_monitor_ret,&s->contact_monitor.callback_reset,&out);
 if(s->contact_monitor.callback_reset.first_error)contact_cleanup_error(s,s->contact_monitor.callback_reset.first_error);
 contact_cleanup_error(s,out.consumed_error);
 if(out.backend_completed){contact_cleanup_error(s,e);s->gameplay_monitor_counter_5408=0.0f;s->gameplay_monitor_enabled_540c=0;}
 int release=ssx3_native_audio_actor_unlock(actor);contact_cleanup_error(s,release);if(!e)e=release;
 if(!out.backend_completed)return e?e:EBUSY;
 int first=s->contact_monitor.cleanup_error;s->contact_monitor.cleanup_error=0;
 s->contact_monitor.stopping=0;
 if(!s->contact_frame.phase)s->contact_monitor.launch_active=0;
 *done=1;return first?first:e;
}

static float contact_limit(float value)
{
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(value,127.0f);
 if(order!=SSX3_NUM_LESS)return 127.0f;
 if(ssx3_native_original_compare_f32(value,20.0f)==SSX3_NUM_LESS)return 20.0f;
 return value;
}

static int8_t contact_byte(float value)
{
 uint8_t raw=(uint8_t)ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(value));
 int8_t result;memcpy(&result,&raw,1);return result;
}

static int contact_factor(struct ssx3_native_sound_context *sound,float gain)
{
 struct ssx3_sound_sequence *sequence=sound->music.current_sequence;
 if(!sound->music.playlist_enabled||!sequence||!sequence->flag_51)return 0;
 if(sound->gameplay_sound_error)return sound->gameplay_sound_error;
 uint8_t raw=(uint8_t)ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(gain,100.0f));
 int8_t factor;memcpy(&factor,&raw,1);int native=0;
 if(!ssx3_native_sound_sequence_set_factor(sound->process->sequence_players,UINT32_C(0x11000002),factor,&native)){
  sound->gameplay_sound_error=native?native:EIO;return sound->gameplay_sound_error;}
 return 0;
}

static int contact_frame_continue(struct ssx3_native_sound_context *s)
{
 if(s->contact_frame.error)return s->contact_frame.error;
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 if(!process||process->gameplay!=s->contact_frame.game||s->music.current_sequence!=s->contact_frame.sequence)return s->contact_frame.error=ESTALE;
 struct ssx3_sound_sequence *sequence=s->contact_frame.sequence;int e=0;
 if(s->contact_frame.phase==1){int done=0;e=ssx3_sound_contact_monitor_stop(s,&done);
  if(done)s->contact_frame.phase=2;
  if(e){if(done||(e!=EBUSY&&e!=EAGAIN))s->contact_frame.error=e;return e;}if(!done)return EBUSY;
 }
 if(s->contact_frame.phase==2){
  if(sequence&&sequence->flag_4c&&(s->settings.output_mode==0||s->settings.output_mode==1||s->settings.output_mode==3)){
   int native=0,completed=0;int32_t result=0;
   int ok=ssx3_frontend_sequence_select_attempt(sequence,8,0,&result,&completed,&native);
   if(completed)s->contact_frame.phase=3;
   if(!ok){e=native?native:EIO;if(completed||(e!=EBUSY&&e!=EAGAIN))s->contact_frame.error=e;return e;}if(!completed)return EBUSY;
  }else s->contact_frame.phase=3;
 }
 if(s->contact_frame.phase==3){if(sequence&&sequence->flag_4c)sequence->flag_4c=0;s->contact_frame.phase=4;}
 if(s->contact_frame.phase==4){if(s->music.playlist_enabled&&sequence)sequence->level=127;s->contact_frame.phase=5;}
 if(s->contact_frame.phase==5){e=contact_factor(s,s->gameplay_sound_user_gain);
  if(e){s->contact_frame.error=e;return e;}s->contact_frame.phase=6;
 }
 if(s->contact_frame.phase!=6)return EINVAL;
 memset(&s->contact_frame,0,sizeof s->contact_frame);s->contact_monitor.launch_active=0;return 0;
}
int ssx3_native_sound_gameplay_frame(struct ssx3_native_sound_context *sound)
{
 if(!sound||!sound->process)return EINVAL;
 if(sound->contact_frame.phase)return contact_frame_continue(sound);
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 if(!process||!process->gameplay)return ENODATA;
 struct ssx3_native_gameplay_state *game=process->gameplay;
 if(!game->players||!game->players->constructed)return ENODATA;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *replay=NULL;
 int e=ssx3_native_gameplay_sound_view(game,&views,&replay);if(e)return e;(void)views;
 struct ssx3_player *p=NULL;e=ssx3_sound_select_player(game->players,replay?*replay:15,-1,&p);
 if(e)return e;if(!p||p->manager_owner!=game->players||!p->physics.constructed)return ENODATA;
 float depth=0.0f;int capture=0,previous=process->gameplay_sound_active;
 struct ssx3_player_contact_physics *contact=p->contact_physics;
 if(p->physics.mode==1){
  if(!contact)return ENODATA;
  if(contact->state==1||contact->state==3){
   if(previous==1)depth=sound->gameplay_sound_depth;
   else {depth=contact->depth;capture=1;}
  }else if(previous==1)depth=sound->gameplay_sound_depth;
 }
 int active=(!replay||*replay==0||*replay>=10)&&
  ssx3_native_original_compare_f32(depth,2.0f)==SSX3_NUM_GREATER;
 int music_gate=0;
 if(ssx3_native_original_compare_f32(depth,0x1.ffef92p+1f)==SSX3_NUM_GREATER&&sound->music.playlist_enabled){
  int32_t course=process->game_mode.selection.course;
  if(course<0||course>=23)return ERANGE;
  int32_t id=process->game_mode.map_catalog.course_id[course],category=process->game_mode.selection.category;
  if(!((id>=8&&id<=13)||category==2||category==3)&&!sound->gameplay_scene_music_selector_5dfc)music_gate=1;
 }
 struct ssx3_sound_sequence *sequence=sound->music.current_sequence;
 if(sound->gameplay_sound_countdown>0)--sound->gameplay_sound_countdown;
 if(capture){sound->gameplay_sound_depth=depth;sound->gameplay_sound_peak=0.0f;}
 sound->gameplay_sound_user_gain=sound->settings.values[1].effective;
 process->gameplay_sound_previous=previous;process->gameplay_sound_active=0;
 if(active){
  if(!contact)return ENODATA;
  process->gameplay_sound_active=1;
  float peak=contact->depth_reference;
  if(ssx3_native_original_compare_f32(peak,sound->gameplay_sound_peak)==SSX3_NUM_LESS)peak=sound->gameplay_sound_peak;
  sound->gameplay_sound_peak=peak;
  float marker=sound->gameplay_sound_marker;
  if(!previous){
   double v=ssx3_native_pc24_divide_memory(ssx3_native_pc24_sub_extended(contact->scalar_9c,contact->depth_reference),2.0f);
   float delta=ssx3_native_pc24_store_extended(v);
   if(ssx3_native_original_compare_f32(delta,0.5f)==SSX3_NUM_LESS)delta=0.5f;
   marker=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(delta),peak);
   sound->gameplay_sound_marker=marker;
  }
  double scaled=ssx3_native_pc24_mul_pair_extended(depth,0x1.af5ebep-1f);
  scaled=ssx3_native_pc24_divide_memory(scaled,2.0f);
  float fade=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(scaled,1.0f));
  float volume=contact_limit(ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(fade,127.0f)));
  float monitor;int8_t level=0;int normal_factor=0;
  if(ssx3_native_original_compare_f32(peak,marker)==SSX3_NUM_LESS){
   float ratio=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(peak),marker);
   if(music_gate){
    double x=ssx3_native_pc24_mul_pair_extended(ratio,107.0f);
    float blend=contact_limit(ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(x,127.0f)));
    int32_t attenuation=147-(int32_t)contact_byte(blend);
    x=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(ssx3_native_original_i32_f32(attenuation)),127.0f);
    sound->gameplay_sound_user_gain=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(x,sound->settings.values[1].effective));
    e=contact_factor(sound,sound->gameplay_sound_user_gain);if(e)return e;
   }
   double mixed=ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_load_extended(volume),127.0f);
   mixed=ssx3_native_pc24_mul_extended(mixed,ratio);
   float blended_level=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(mixed,127.0f));
   float capped=ssx3_native_original_compare_f32(blended_level,127.0f)!=SSX3_NUM_LESS?127.0f:blended_level;
   float chosen=ssx3_native_original_compare_f32(volume,capped)==SSX3_NUM_GREATER?volume:capped;
   if(ssx3_native_original_compare_f32(chosen,127.0f)!=SSX3_NUM_LESS)chosen=127.0f;
   level=contact_byte(chosen);
   int32_t v=127-(int32_t)level;
   monitor=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(ssx3_native_original_i32_f32(v)),127.0f);
  }else{
   double x=ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_load_extended(volume),127.0f);
   monitor=ssx3_native_pc24_div_store(x,127.0f);
   level=contact_byte(volume);normal_factor=1;
  }
  e=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(e)return e;
  sound->gameplay_monitor_counter_5408=monitor;
  e=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(e)return e;
  if(music_gate){
   if(sound->music.playlist_enabled&&sequence)sequence->level=level;
   if(normal_factor){sound->gameplay_sound_user_gain=sound->settings.values[1].effective;
    e=contact_factor(sound,sound->gameplay_sound_user_gain);if(e)return e;}
  }
  float gain=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(monitor,sound->settings.values[5].effective));
  e=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(e)return e;
  sound->gameplay_monitor_counter_5408=gain;
  e=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(e)return e;
  if(!previous){int done=0;e=ssx3_sound_contact_monitor_start(sound,&done);if(e)return e;if(!done)return EBUSY;
   if(music_gate&&sequence){int native=0;
    if(!ssx3_frontend_sequence_transition(sequence,&native))return native?native:EIO;
    if(sequence->transition_state==2&&(sound->settings.output_mode==0||sound->settings.output_mode==1||sound->settings.output_mode==3)){
     int32_t result=0;int completed=0;
     if(!ssx3_frontend_sequence_select_attempt(sequence,7,0,&result,&completed,&native))return native?native:EIO;
     if(!completed)return EBUSY;
    }
   }
  }
  return 0;
 }
 if(previous==1){
  if(sound->contact_monitor.launch_active)return EBUSY;
  sound->contact_frame.phase=1;sound->contact_frame.sequence=sequence;sound->contact_frame.game=game;
  sound->contact_monitor.stopping=1;sound->contact_monitor.launch_active=1;
  return contact_frame_continue(sound);
 }

 if(sound->music.playlist_enabled&&sequence)sequence->level=127;
 return contact_factor(sound,sound->gameplay_sound_user_gain);
}

int ssx3_native_sound_gameplay_set_countdown(struct ssx3_native_sound_context *sound,int frames)
{
 if(!sound||!sound->process)return EINVAL;
 sound->gameplay_sound_countdown=frames;
 return 0;
}

#include "physics/sound_player_queue.h"
#include "physics/sound_player_jump.h"
#include "audio/sound_object_records.h"
#include "audio/sound_script_music.h"
#include "replay/replay_owner.h"
#include "audio/audio_voice_pool.h"
#include "audio/music_voice.h"
#include "gameplay/rider_metrics.h"
#include "audio/sound_player_special.h"
#include "player/player_metric_speech.h"
#include "services/game_mode.h"
#include "frontend/first_state_owner.h"
#include "player/player_reset.h"
#include "player/player_service_scale.h"
#include "services/game_services.h"
#include <string.h>

/* 10D180: current sequence type 1..3 receives 127. Other types use
 * the selected live Player's 569A0 level and the old 5E40 counter. */
static int gameplay_music_ramp(struct ssx3_native_sound_context *s,struct ssx3_native_gameplay_state *g)
{
 struct ssx3_sound_sequence *sequence=s->music.current_sequence;
 int32_t value=s->music.playlist_enabled&&sequence?sequence->last_value:-1;
 uint8_t parameter=127;
 if(value!=1&&value!=2&&value!=3){
  if(s->spatial_sound_counter_5e3c!=2){s->spatial_sound_counter_5e3c=2;s->player_state_5e40=0;}
  const struct ssx3_native_game_view_layout *views=NULL;const int32_t *replay=NULL;
  int e=ssx3_native_gameplay_sound_view(g,&views,&replay);if(e)return e;(void)views;
  struct ssx3_player *player=NULL;e=ssx3_sound_select_player(g->players,replay?*replay:15,-1,&player);
  if(e)return e;if(!player)return ENODATA;
  struct ssx3_player_reset_services reset={0};e=ssx3_player_manager_course_reset_inputs(g->players,&reset);if(e)return e;
  int present=0;e=ssx3_game_services_kind_access(s->process->services,3,&present);if(e)return e;
  int32_t level;e=ssx3_player_service_level(reset.characters,reset.service_data,(unsigned)player->selection_index,&level);if(e)return e;
  int32_t duration=level<=3?800:level<=7?1000:1200;
  int32_t counter=s->player_state_5e40;
  float numerator=ssx3_native_original_i32_f32(counter),denominator=ssx3_native_original_i32_f32(duration);
  float ratio=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(numerator),denominator));
  s->player_state_5e40=counter<duration?(int32_t)((uint32_t)counter+1u):duration;
  if(ssx3_native_original_compare_f32(ratio,0.0f)==SSX3_NUM_LESS)ratio=0.0f;
  if(ssx3_native_original_compare_f32(ratio,1.0f)!=SSX3_NUM_LESS)ratio=1.0f;
  parameter=(uint8_t)ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(ratio,127.0f));
 }
 if(s->music.playlist_enabled&&sequence){int native=0;
  if(!ssx3_native_sound_sequence_range_parameter(s->process->sequence_players,UINT32_C(0x11000001),parameter,&native))return native?native:EIO;
 }
 return 0;
}
/* 10FAF0: complete a committed monitor stop even if unlock reports an
 * error, so the Source stores are never replayed on retry. */
int ssx3_sound_surface_stop_continue(struct ssx3_native_sound_context *s,float seconds,
 struct ssx3_sound_monitor_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_monitor_outcome){.game_result=-1};
 if(!s)return out->native_error=EINVAL;
 if(!s->source_5b90){out->backend_completed=1;return 0;}
 struct ssx3_audio_channel_actor *actor=s->inherited.clock.actor;
 if(!actor)return out->native_error=ENODEV;
 int e=ssx3_native_audio_actor_lock(actor);if(e)return out->native_error=e;
 if(s->source_5b90){
  if(s->source_5b94>=0){
   e=ssx3_sound_inherited_stop_monitor(&s->inherited,1,s->source_5b94,seconds,out);
   if(out->backend_completed){s->source_5b94=-1;s->source_5b90=0;}
  }else{s->source_5b90=0;out->backend_completed=1;}
 }else out->backend_completed=1;
 int unlock=ssx3_native_audio_actor_unlock(actor);
 if(unlock&&!out->consumed_error)out->consumed_error=unlock;
 if(!e)e=unlock;out->native_error=e;return e;
}
int ssx3_sound_surface_stop(struct ssx3_native_sound_context *s,float seconds)
{
 struct ssx3_sound_monitor_outcome out={0};return ssx3_sound_surface_stop_continue(s,seconds,&out);
}
static void surface_cleanup_error(struct ssx3_native_sound_context *s,int e)
{if(e&&!s->surface.cleanup_error)s->surface.cleanup_error=e;}
/* Called under the audio actor. Record errors even when the associated
 * backend mutation committed, and keep them through subsequent retries. */
static int surface_abort_locked(struct ssx3_native_sound_context *s,int *done)
{
 if(s->surface.monitor){struct ssx3_sound_monitor_outcome out={0};
  int e=ssx3_sound_monitor_reset(&s->inherited,s->surface.monitor,&out);
  surface_cleanup_error(s,out.consumed_error);
  if(out.backend_completed||(e!=EBUSY&&e!=EAGAIN))surface_cleanup_error(s,e);
  if(!out.backend_completed)return e?e:EBUSY;
  s->surface.monitor=NULL;s->surface.handle=-1;
 }
 if(s->surface.started&&s->surface.handle>=0){
  struct ssx3_audio_voice_pool *pool=s->process?s->process->device.tick.pool:NULL;
  if(!pool||!pool->actor||pool->actor!=s->inherited.clock.actor){surface_cleanup_error(s,ENODEV);return ENODEV;}
  struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(pool,(uint32_t)s->surface.handle);
  int e=voice?ssx3_audio_voice_pool_release_locked(pool,voice):0;
  if(e!=EBUSY&&e!=EAGAIN)surface_cleanup_error(s,e);if(e)return e;s->surface.handle=-1;
 }
 if(s->surface.frame_active){
  if(s->inherited.context.depth!=s->surface.frame)return EBUSY;
  int e=ssx3_sound_context_pop(&s->inherited.context);
  surface_cleanup_error(s,e);if(e)return e;s->surface.frame_active=0;
 }
 if(s->surface.retained.count||s->surface.retained.cleanup_error){struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_audio_event_retained_abort_continue(s->process->device.tick.pool,&s->surface.retained,&child);
  surface_cleanup_error(s,child.cleanup_error);if(!child.completed)return e?e:EBUSY;
 }
 *done=1;return 0;
}
/* Retire a native partial FF870 without inventing a completed Source call. */
int ssx3_sound_surface_abort(struct ssx3_native_sound_context *s,int *done)
{
 if(!s||!done)return EINVAL;*done=0;
 /* A zero-filled early constructor has no audio child to lock. */
 if(!s->surface.launch_active){s->surface.phase=s->surface.cursor=0;*done=1;return 0;}
 struct ssx3_audio_channel_actor *actor=s->inherited.clock.actor;
 if(!actor){surface_cleanup_error(s,ENODEV);return ENODEV;}
 int e=ssx3_native_audio_actor_lock(actor);if(e){if(e!=EBUSY&&e!=EAGAIN)surface_cleanup_error(s,e);return e;}
 e=surface_abort_locked(s,done);
 int unlock=ssx3_native_audio_actor_unlock(actor);surface_cleanup_error(s,unlock);
 if(*done){int first=s->surface.cleanup_error;memset(&s->surface,0,sizeof s->surface);return first;}
 return e?e:unlock?unlock:EBUSY;
}
/* 114B00: 6819 is the second live grid bank, not the extra-gain option. */
static int surface_start(struct ssx3_native_sound_context *s,int *done)
{
 *done=0;
 if(!s->world_resource_bank[1].loaded){s->source_5b90=1;*done=1;return 0;}
 if(s->surface.launch_active)return s->surface.error?s->surface.error:EBUSY;
 if(!s->inherited.effects.states||!s->inherited.effects.count||!s->inherited.monitors)return ENODATA;
 int e=ssx3_sound_source_context_enter(s);if(e)return e;
 struct ssx3_sound_context *c=&s->inherited.context;
 s->surface.launch_active=1;s->surface.handle=-1;
 e=ssx3_sound_context_push(c);
 if(!e){s->surface.frame=c->depth;s->surface.frame_active=1;
  int frame=c->depth,volume=c->base_volume[frame];
  c->volume_control[frame]=&s->settings.values[5].effective;
  e=ssx3_sound_context_scale_volume(c,*c->volume_control[frame]);
  if(!e){struct ssx3_script_sound_effect *effect=&s->inherited.effects.states[0];
   int32_t bank=effect->state==1?effect->bank_slot:-1;
   struct ssx3_audio_event_result r=ssx3_audio_event_start_owned(&s->process->device.banks,
    s->process->device.tick.pool,&s->process->device.notifications,&s->process->device.random,
    (int16_t)bank,9,&c->current[frame],&s->surface.retained);
   s->surface.started=1;s->surface.handle=r.game_result;
   e=r.native_error?r.native_error:r.partial?EIO:0;
   if(!e&&(r.game_result>=0||!c->close_on_end[frame])){
    e=ssx3_sound_monitor_open_effect(&s->inherited,r.game_result,-1,9,volume,&s->surface.monitor);
    if(s->surface.monitor)s->surface.monitor->bank_slot=bank;
   }
   if(!e){e=ssx3_sound_context_pop(c);if(!e)s->surface.frame_active=0;}
   if(!e){s->source_5b94=r.game_result;s->source_5b90=1;
    s->surface.launch_active=s->surface.started=0;s->surface.monitor=NULL;*done=1;}
  }
 }
 if(e)s->surface.error=e;
 int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);return e?e:unlock;
}
static int surface_changed(struct ssx3_native_sound_context *s,struct ssx3_player *player)
{
 int e=0,done=0;const float fade=0x1.41eb42p+2f; /* bits 40a0f5a1 */
 if(!s->surface.phase){int32_t key=player->surface_patch_key;
  if(key==-1||(uint8_t)key==(uint8_t)s->spatial_music_count_5b8c)return 0;
  s->spatial_music_count_5b8c=key;s->surface.phase=player->surface_kind<22?1:2;
 }
 if(s->surface.phase==1){e=surface_start(s,&done);if(done)s->surface.phase=5;if(e)return e;}
 if(s->surface.phase==2){e=ssx3_sound_surface_stop(s,fade);if(e)return e;s->surface.phase=3;}
 while(s->surface.phase==3||s->surface.phase==4){
  size_t i=s->surface.phase==3?8u:9u;
  struct ssx3_audio_channel_actor *actor=s->inherited.clock.actor;if(!actor)return ENODEV;
  e=ssx3_native_audio_actor_lock(actor);if(e)return e;
  if(!s->inherited.effects.states||s->inherited.effects.count<=i)e=ENODATA;
  else {
   if(!s->surface.cursor){struct ssx3_script_sound_effect *effect=&s->inherited.effects.states[i];
    s->surface.bank=effect->state==1?effect->bank_slot:-1;}
   e=ssx3_sound_inherited_fade_bank(&s->inherited,s->surface.bank,fade,&s->surface.cursor);
   if(!e){s->surface.cursor=0;++s->surface.phase;}
  }
  int unlock=ssx3_native_audio_actor_unlock(actor);if(e||unlock)return e?e:unlock;
 }
 if(s->surface.phase==5){s->surface.phase=0;return 0;}
 return EINVAL;
}
static int surface_restart_absent(struct ssx3_native_sound_context *s)
{
 int e=0,done=0;
 if(!s->surface.phase){if(!s->source_5b90)return 0;
  struct ssx3_audio_voice_pool *pool=s->process->device.tick.pool;if(!pool||!pool->actor)return ENODATA;
  e=ssx3_native_audio_actor_lock(pool->actor);if(e)return e;
  int live=s->source_5b94>=0&&ssx3_audio_voice_pool_lookup(pool,(uint32_t)s->source_5b94)!=NULL;
  int unlock=ssx3_native_audio_actor_unlock(pool->actor);if(unlock)return unlock;
  if(live)return 0;s->surface.phase=6;
 }
 if(s->surface.phase==6){e=ssx3_sound_surface_stop(s,0.0f);if(e)return e;s->surface.phase=7;}
 if(s->surface.phase==7){e=surface_start(s,&done);if(done)s->surface.phase=8;if(e)return e;}
 if(s->surface.phase==8){s->surface.phase=0;return 0;}
 return EINVAL;
}
/* 10BF4C..10BF9D: retain completed prefix when a native operation fails.
 * The remaining 10E030 and later Sound effects must not be silently skipped. */
int ssx3_native_sound_gameplay_ordered_prefix(struct ssx3_native_sound_context *s)
{
 if(!s||!s->process)return EINVAL;
 struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();
 if(!p||!p->gameplay||!p->gameplay->players)return ENODATA;
 struct ssx3_native_gameplay_state *g=p->gameplay;struct ssx3_player_manager *m=g->players;
 if(s->gameplay_frame_error)return s->gameplay_frame_error;
 int e=0;
 if(!s->gameplay_frame_phase){e=ssx3_native_sound_gameplay_frame(s);if(e){
   if((e==EBUSY||e==EAGAIN)&&s->contact_frame.phase&&!s->contact_frame.error)return e;
   return s->gameplay_frame_error=e;
  }
  s->gameplay_frame_phase=1;}
 if(s->gameplay_frame_phase==1){if(s->gameplay_music_state_601c!=6){s->gameplay_frame_phase=0;return 0;}
  if(!s->music_pause_active){e=gameplay_music_ramp(s,g);if(e)return s->gameplay_frame_error=e;}
  s->gameplay_frame_phase=2;}
 if(s->gameplay_frame_phase==2){e=ssx3_sound_player_queue_update(s);if(e)return s->gameplay_frame_error=e;
  s->gameplay_frame_phase=3;}
 if(s->gameplay_frame_phase==3){
  if(!g->state_service.initialized)return ENODATA;
  if(g->state_service.entry_incomplete||g->state_service.hud_closing)return EBUSY;
  if(g->state_service.current!=4){memset(s->player_sound_enabled,0,sizeof s->player_sound_enabled);s->gameplay_frame_phase=4;}
  else {
   if(m->player_count<0||m->player_count>6)return s->gameplay_frame_error=ERANGE;
   while(s->gameplay_frame_index<6){unsigned i=s->gameplay_frame_index;
    if(s->player_sound_enabled[i]&&i<(unsigned)m->player_count&&m->players[i]){
     struct ssx3_player_reset_services reset={0};e=ssx3_player_manager_course_reset_inputs(m,&reset);if(e)return e;
     e=ssx3_sound_player_contact(s,m->players[i],&reset);if(e)return s->gameplay_frame_error=e;
    }else s->player_sound_enabled[i]=0;
    ++s->gameplay_frame_index;
   }
   s->gameplay_frame_index=0;s->gameplay_frame_phase=4;
  }
 }
 if(s->gameplay_frame_phase==4){e=ssx3_sound_object_update(s);if(e)return s->gameplay_frame_error=e;
  s->gameplay_frame_phase=5;}
 if(s->gameplay_frame_phase==5){
  int completed=0;s->gameplay_frame_pause_pending=0;e=ssx3_sound_gameplay_pending_music_update(s,&completed);
  if(e||!completed){s->gameplay_frame_pause_pending=s->script_music.music_owned&&s->script_music.music_pending&&!s->script_music.consuming_error&&!s->script_music.cleanup.cleanup_error;
   if(!s->gameplay_frame_pause_pending&&!s->gameplay_frame_error)s->gameplay_frame_error=e?e:EIO;return e?e:EBUSY;}
  s->gameplay_frame_phase=6;
 }
 if(s->gameplay_frame_phase==6){ /* 1155C0 uses the real first Player. */
  if(m->player_count<=0||!m->players[0])return ENODATA;
  e=surface_changed(s,m->players[0]);if(e)return e;
  s->gameplay_frame_phase=7;
 }
 if(s->gameplay_frame_phase==7){ /* 113DA0, including 10B250. */
  if(!g->replay)return ENODATA;int32_t state=g->replay->state;
  if(state==0||state>=10){
   int present=0,native=0;if(!ssx3_game_services_kind0_present(s->process->services,&present,&native))return native?native:EIO;
   unsigned count=p->game_mode.selection.session==2?2u:1u;
   while(s->gameplay_frame_index<count){unsigned i=s->gameplay_frame_index;
    if(i>=(unsigned)m->player_count||!m->players[i])return ENODATA;
    struct ssx3_player *player=m->players[i];
    if(player->view_icon_class&&player->animation_events_enabled){
     struct ssx3_rider_metrics *metrics=player->metrics;
     if(!metrics||!metrics->hud||metrics->hud_count<=6)return ENODATA;
     struct ssx3_rider_hud_effect *hud=&metrics->hud[6];
     /* Source reads elapsed/duration unconditionally; until the real HUD
      * producer publishes these words the native allocation has no value. */
     if(!hud->timing_initialized){fprintf(stderr,"SOUND_113DA0 uninitialized player=%u kind=%d\n",i,hud->kind);return ENOTSUP;}
     double fraction=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(hud->elapsed),hud->duration);
     float scaled=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(fraction,0.1f));
     int32_t meter=ssx3_native_original_floor_i32_f32(scaled);
     if(meter>s->player_metric_meter_5ba8[i]&&meter>0){
      if(player->local_human_index<0||player->local_human_index>=2)return ERANGE;
      int consumed=0;e=ssx3_sound_player_meter_schedule(s,(unsigned)player->local_human_index,&consumed);
      if(consumed)s->player_metric_meter_5ba8[i]=meter;
      if(e)return e;}
     s->player_metric_meter_5ba8[i]=meter;
     float doubled=ssx3_native_original_add_f32(player->effect_intensity_35c,player->effect_intensity_35c);
     int32_t count_now=ssx3_native_original_floor_i32_f32(doubled);
     int32_t prev=s->player_metric_count_5bb4[i];
     if(count_now>0&&(uint32_t)count_now==(uint32_t)prev-1u&&count_now<=12&&
        (!(count_now&1)||count_now<=4)){
      enum ssx3_numeric_order contact=ssx3_native_original_compare_f32(player->contact_elapsed_4d0,0.0f);
      if((contact==SSX3_NUM_LESS||contact==SSX3_NUM_UNORDERED)&&!(p->camera.frame_flags&1u)&&
         g->state_service.current==4){e=ssx3_sound_player_countdown_cue(s);if(e)return s->gameplay_frame_error=e;}
     }
     s->player_metric_count_5bb4[i]=count_now;
    }
    ++s->gameplay_frame_index;
   }
   s->gameplay_frame_index=0;
  }
  s->gameplay_frame_phase=10;
 }
 if(s->gameplay_frame_phase==10){ /* 114180 */
  int32_t state=g->replay->state;
  if(state==0||state>=10){const struct ssx3_native_game_view_layout *views=NULL;const int32_t *replay=NULL;
   e=ssx3_native_gameplay_sound_view(g,&views,&replay);if(e)return e;(void)views;
   struct ssx3_player *player=NULL;e=ssx3_sound_select_player(m,replay?*replay:15,-1,&player);
   if(e)return e;if(!player)return ENODATA;
   int32_t id=player->local_human_index,mode=player->effect_mode_360;
   if(id==s->player_mode_owner_53f8&&mode==10&&s->player_mode_previous_53f4!=10){
    if(!g->state_service.initialized)return ENODATA;
    if(g->state_service.current==4){e=ssx3_player_metric_mode_speech(s,player);
     if(e)return s->gameplay_frame_error=e;}
   }else if(id!=s->player_mode_owner_53f8)s->player_mode_owner_53f8=id;
   s->player_mode_previous_53f4=mode;
  }
  s->gameplay_frame_phase=11;
 }
 if(s->gameplay_frame_phase==11){ /* 114840 */
  int32_t state=g->replay->state;
  if((state==0||state>=10)&&p->game_mode.published){
   int32_t current,round,elapsed;uint8_t b,a;
   e=ssx3_game_mode_hud_state(&p->game_mode,&current,&round,&b,&elapsed,&a);if(e)return e;
   if(a){if(!p->frontend)return ENODATA;
    if(!(p->frontend->frontend_rules.flags&(1u<<9))){
     /* FILD/FST32 of unsigned GameMode+78 and signed Manager+10,
      * each multiplied under PC24 before 212958's low-word result. */
     float mode_ticks=ssx3_native_original_u32_f32((uint32_t)elapsed);
     float manager_ticks=ssx3_native_original_i32_f32(m->state_ticks);
     const float scale=-0x1.111112p-6f;
     uint32_t mode_word=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(mode_ticks,scale));
     uint32_t manager_word=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(manager_ticks,scale));
     uint32_t wrapped=manager_word-mode_word;int32_t difference;memcpy(&difference,&wrapped,4);
     int32_t remaining=difference%3600;
     if(remaining>0){
      if(remaining!=s->race_clock_previous_5c3c&&remaining<=10&&
         (remaining==10||remaining==8||remaining==6||remaining<=4)){
       int consumed=0;e=ssx3_sound_race_clock_cue(s,&consumed);
       if(consumed)s->race_clock_previous_5c3c=remaining;
       if(e)return e;if(!consumed)return EBUSY;
      }
      s->race_clock_previous_5c3c=remaining;
     }
    }
   }
  }
  s->gameplay_frame_phase=8;
 }
 if(s->gameplay_frame_phase==8){ /* 114B50 queries the actual voice pool. */
  e=surface_restart_absent(s);if(e)return e;
  s->gameplay_frame_phase=9;
 }
 if(s->gameplay_frame_phase==9){
  if(s->music_pause_active&&!(p->camera.frame_flags&2u)){struct ssx3_sound_cancel_outcome child={0};s->gameplay_frame_pause_pending=0;
   if(s->sound_pause_owner==&g->pause_frame&&g->pause_frame.sound==s)e=ssx3_gameplay_pause_sound_resume_continue(g,&child);
   else {int retained=0;e=ssx3_sound_gameplay_pause_owned_continue(s,s,0,&retained,&child);}
   if(child.operation_error&&!s->gameplay_frame_error)s->gameplay_frame_error=child.operation_error;
   if(child.cleanup_error&&!s->source_frame_cleanup_error)s->source_frame_cleanup_error=child.cleanup_error;
   if(!child.completed){s->gameplay_frame_pause_pending=child.pending&&!child.operation_error&&!child.cleanup_error;if(!s->gameplay_frame_pause_pending&&!s->gameplay_frame_error)s->gameplay_frame_error=e?e:EIO;return e?e:EBUSY;}
   if(e||child.operation_error||child.cleanup_error){if(!s->gameplay_frame_error)s->gameplay_frame_error=child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:e;return s->gameplay_frame_error;}
  }
  s->gameplay_frame_phase=0;return 0;
 }
 return EINVAL;
}

int ssx3_sound_low_pause_owned_continue(struct ssx3_native_sound_context *s,const void *caller,int pause,
 int *admitted,struct ssx3_sound_cancel_outcome *out)
{
 if(!admitted||!out)return EINVAL;*admitted=0;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!s||!caller||!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->low_pause_owner&&s->low_pause_owner!=caller)return EBUSY;
 if(s->low_pause_owner==caller){*admitted=1;out->operation_error=s->low_pause_error;out->cleanup_error=s->low_pause_cleanup_error;}
 if(s->process->published!=s||s->source_stopped||s->process->closing||s->process->retiring)return EBUSY;
 if(s->source_update_active||s->source_executing||s->sound_pause.stage||s->sound_pause.cleanup_stage)return EBUSY;
 if(s->low_pause_cleanup_stage)return EBUSY;
 if(s->low_pause_error||s->low_pause_cleanup_error){out->operation_error=s->low_pause_error;out->cleanup_error=s->low_pause_cleanup_error;return s->low_pause_error?s->low_pause_error:s->low_pause_cleanup_error;}
 if(!s->low_pause_stage){
  if(!s->low_pause_owner){
   if(s->sound_pause_low_active||s->inherited.pause_active||s->inherited.monitors_paused||s->music_pause_active)return EBUSY;
   if(!pause){out->completed=1;return 0;}
  }
  if((pause!=0)==(s->sound_pause_low_active!=0)){out->completed=1;return out->operation_error;}
  if(!pause&&(!s->process->world_audio||!s->process->world_audio->published||!s->process->world_audio->published->instances))return ENODATA;
  s->low_pause_owner=caller;*admitted=1;s->low_pause_error=s->low_pause_cleanup_error=0;out->operation_error=out->cleanup_error=0;
  s->low_pause_direction=pause!=0;s->sound_pause_low_active=pause!=0;
  if(pause)s->monitor_pause_selector=1;
  s->low_pause_stage=1;
 }
 if(s->low_pause_direction!=(unsigned)(pause!=0))return EBUSY;
 int e=0;
 if(s->low_pause_stage==1){
  struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_inherited_pause_scan_continue(&s->inherited,pause!=0,&child);
  if(child.operation_error&&!s->low_pause_error)s->low_pause_error=child.operation_error;
  if(child.cleanup_error&&!s->low_pause_cleanup_error)s->low_pause_cleanup_error=child.cleanup_error;
  if(child.completed)s->low_pause_stage=2;
  if(e&&!child.pending&&!s->low_pause_error&&!s->low_pause_cleanup_error)s->low_pause_error=e;
  out->operation_error=s->low_pause_error;out->cleanup_error=s->low_pause_cleanup_error;
  if(!child.completed||out->operation_error||out->cleanup_error){out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:out->operation_error?out->operation_error:out->cleanup_error?out->cleanup_error:EBUSY;}
 }
 if(!pause&&s->low_pause_stage==2){
  struct ssx3_world_audio_process *w=s->process->world_audio;
  if(atomic_exchange_explicit(&w->operation_active,1,memory_order_acquire)){out->operation_error=s->low_pause_error;return EBUSY;}
  s->monitor_pause_selector=0;
  for(unsigned i=0;i<64;i++)s->inherited.monitors[i].previous_distance=-1.0f;
  for(unsigned i=0;i<40;i++)if(w->published->instances[i].active==1)w->published->instances[i].property_refreshed=1;
  atomic_store_explicit(&w->operation_active,0,memory_order_release);
 }
 s->low_pause_stage=0;out->completed=1;out->operation_error=s->low_pause_error;
 if(!pause){s->low_pause_owner=NULL;s->low_pause_error=s->low_pause_cleanup_error=0;}
 return out->operation_error;
}
int ssx3_sound_low_pause(struct ssx3_native_sound_context *s,int pause,int *done)
{
 if(!done)return EINVAL;*done=0;int admitted=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_sound_low_pause_owned_continue(s,s,pause,&admitted,&out);*done=out.completed;return e;
}

int ssx3_sound_low_pause_owned_abort_continue(struct ssx3_native_sound_context *s,const void *caller,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!s||!caller||!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(!s->low_pause_owner){out->completed=1;return 0;}if(s->low_pause_owner!=caller)return EBUSY;
 if(s->low_pause_cleanup_stage)*out=s->low_pause_cancel;else {out->operation_error=s->low_pause_error;out->cleanup_error=s->low_pause_cleanup_error;}
 if(s->sound_pause.stage||s->sound_pause.cleanup_stage||(s->source_update_active&&!s->source_frame_prepared)||s->source_executing)return EBUSY;
 struct ssx3_world_audio_process *w=s->process->world_audio;if(!w||!w->published||!w->published->instances)return ENODATA;
 if(!s->low_pause_cleanup_stage){s->low_pause_cleanup_stage=10;s->low_pause_cancel.operation_error=s->low_pause_error;s->low_pause_cancel.cleanup_error=s->low_pause_cleanup_error;}
 if(s->low_pause_cleanup_stage==10){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_inherited_pause_cancel_continue(&s->inherited,&child);
  if(child.operation_error&&!s->low_pause_cancel.operation_error)s->low_pause_cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!s->low_pause_cancel.cleanup_error)s->low_pause_cancel.cleanup_error=child.cleanup_error;
  if(!child.completed){if(!child.pending&&e&&!s->low_pause_cancel.cleanup_error)s->low_pause_cancel.cleanup_error=e;*out=s->low_pause_cancel;out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}s->low_pause_cleanup_stage=1;
 }
 if(atomic_exchange_explicit(&w->operation_active,1,memory_order_acquire)){*out=s->low_pause_cancel;return EBUSY;}
 s->sound_pause_low_active=0;s->monitor_pause_selector=0;
 for(unsigned i=0;i<64;i++)s->inherited.monitors[i].previous_distance=-1.0f;
 for(unsigned i=0;i<40;i++)if(w->published->instances[i].active==1)w->published->instances[i].property_refreshed=1;
 atomic_store_explicit(&w->operation_active,0,memory_order_release);
 *out=s->low_pause_cancel;out->completed=1;s->low_pause_cancel=(struct ssx3_sound_cancel_outcome){0};
 s->low_pause_owner=NULL;s->low_pause_error=s->low_pause_cleanup_error=0;s->low_pause_stage=s->low_pause_cleanup_stage=0;return out->cleanup_error;
}
int ssx3_sound_low_pause_abort_continue(struct ssx3_native_sound_context *s,struct ssx3_sound_cancel_outcome *out)
{return ssx3_sound_low_pause_owned_abort_continue(s,s,out);}
int ssx3_sound_low_pause_abort(struct ssx3_native_sound_context *s,int *done)
{
 if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_low_pause_abort_continue(s,&out);
 *done=(int)out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}

static int gameplay_pause_run(struct ssx3_native_sound_context *s,int pause,int *done)
{
 if(!s||!done||!s->process||!s->process->callbacks)return EINVAL;*done=0;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->process->published!=s||s->source_stopped||s->process->closing||s->process->retiring)return EBUSY;
 if(s->transition_music.stage||s->low_pause_owner||s->low_pause_stage||s->low_pause_cleanup_stage||s->low_pause_error)return EBUSY;
 if(s->sound_pause.cleanup_stage)return EBUSY;
 if(s->sound_pause.error||s->sound_pause.cleanup_error)return s->sound_pause.error?s->sound_pause.error:s->sound_pause.cleanup_error;
 if(!s->sound_pause.stage){if((pause!=0)==(s->music_pause_active!=0)){*done=1;return 0;}
  if(s->game_audio.stop_phase||s->game_audio.music_select_active||s->game_audio.music_select_constructing||s->game_audio.music_loop_stop_phase)return EBUSY;
  if(!pause&&s->sound_pause_low_active&&(!s->process->world_audio||!s->process->world_audio->published||!s->process->world_audio->published->instances))return ENODATA;
  s->sound_pause.direction=pause!=0;s->sound_pause.sequence=s->music.current_sequence;s->sound_pause.stage=1;
 }
 if(s->sound_pause.direction!=(unsigned)(pause!=0))return EBUSY;s->sound_pause.pending=0;
 int e=0,native=0,child=0;struct ssx3_sound_sequence *seq=s->sound_pause.sequence;
 if(s->music.current_sequence!=seq)return EBUSY;
 if(pause){
  if(s->sound_pause.stage==1){if(!s->sound_pause_low_active){s->sound_pause_low_active=1;s->monitor_pause_selector=1;s->sound_pause.stage=10;}else s->sound_pause.stage=2;}
  if(s->sound_pause.stage==10){struct ssx3_sound_cancel_outcome outcome={0};e=ssx3_sound_inherited_pause_scan_continue(&s->inherited,1,&outcome);child=outcome.completed;s->sound_pause.pending=outcome.pending;if(child){s->sound_pause.stage=2;if(e)s->sound_pause.error=e;}if(outcome.operation_error&&!s->sound_pause.error)s->sound_pause.error=outcome.operation_error;if(outcome.cleanup_error&&!s->sound_pause.cleanup_error)s->sound_pause.cleanup_error=outcome.cleanup_error;if(e||!child||s->sound_pause.error||s->sound_pause.cleanup_error)goto out;}
  if(s->sound_pause.stage==2){if(seq){int committed=0;int ok=ssx3_native_sound_sequence_primary_pause(seq->players,1,&committed,&native);if(committed)s->sound_pause.stage=3;if(!ok){e=native?native:EIO;if(committed)s->sound_pause.error=e;goto out;}if(!committed){e=EBUSY;goto out;}}
   s->sound_pause.stage=3;}
  if(s->sound_pause.stage==3){if(seq){struct ssx3_sound_cancel_outcome outcome={0};e=ssx3_native_sound_sequence_pause_mask_attempt_continue(seq->players,s,UINT32_C(0x11000002),1,&outcome);if(outcome.operation_error&&!s->sound_pause.error)s->sound_pause.error=outcome.operation_error;if(outcome.cleanup_error&&!s->sound_pause.cleanup_error)s->sound_pause.cleanup_error=outcome.cleanup_error;s->sound_pause.pending=outcome.pending&&!s->sound_pause.error&&!s->sound_pause.cleanup_error;if(outcome.completed)s->sound_pause.stage=4;if(e||!outcome.completed||s->sound_pause.error||s->sound_pause.cleanup_error)goto out;}else s->sound_pause.stage=4;}
  s->music_pause_active=1;
 }else{
  if(s->sound_pause.stage==1){if(seq){int committed=0;int ok=ssx3_native_sound_sequence_primary_pause(seq->players,0,&committed,&native);if(committed)s->sound_pause.stage=2;if(!ok){e=native?native:EIO;if(committed)s->sound_pause.error=e;goto out;}if(!committed){e=EBUSY;goto out;}}
   s->sound_pause.stage=2;}
  if(s->sound_pause.stage==2){if(seq){struct ssx3_sound_cancel_outcome outcome={0};e=ssx3_native_sound_sequence_pause_mask_attempt_continue(seq->players,s,UINT32_C(0x11000002),0,&outcome);if(outcome.operation_error&&!s->sound_pause.error)s->sound_pause.error=outcome.operation_error;if(outcome.cleanup_error&&!s->sound_pause.cleanup_error)s->sound_pause.cleanup_error=outcome.cleanup_error;s->sound_pause.pending=outcome.pending&&!s->sound_pause.error&&!s->sound_pause.cleanup_error;if(outcome.completed)s->sound_pause.stage=3;if(e||!outcome.completed||s->sound_pause.error||s->sound_pause.cleanup_error)goto out;}else s->sound_pause.stage=3;}
  if(s->sound_pause.stage==3){if(s->sound_pause_low_active){s->sound_pause_low_active=0;s->sound_pause.stage=30;}else s->sound_pause.stage=5;}
  if(s->sound_pause.stage==30){struct ssx3_sound_cancel_outcome outcome={0};e=ssx3_sound_inherited_pause_scan_continue(&s->inherited,0,&outcome);child=outcome.completed;s->sound_pause.pending=outcome.pending;if(child){s->sound_pause.stage=4;if(e)s->sound_pause.error=e;}if(outcome.operation_error&&!s->sound_pause.error)s->sound_pause.error=outcome.operation_error;if(outcome.cleanup_error&&!s->sound_pause.cleanup_error)s->sound_pause.cleanup_error=outcome.cleanup_error;if(e||!child||s->sound_pause.error||s->sound_pause.cleanup_error)goto out;}
  if(s->sound_pause.stage==4){s->monitor_pause_selector=0;
    for(unsigned i=0;i<64;i++)s->inherited.monitors[i].previous_distance=-1.0f;
    struct ssx3_world_audio_process *w=s->process->world_audio;
    if(atomic_exchange_explicit(&w->operation_active,1,memory_order_acquire)){e=EBUSY;goto out;}
    for(unsigned i=0;i<40;i++)if(w->published->instances[i].active==1)w->published->instances[i].property_refreshed=1;
    atomic_store_explicit(&w->operation_active,0,memory_order_release);s->sound_pause.stage=5;}
  if(s->sound_pause.stage==5){s->music_pause_active=0;s->sound_pause.stage=6;}
  if(s->sound_pause.stage==6){if(s->sound_pause_speech_pending){struct ssx3_sound_cancel_outcome outcome={0};e=ssx3_sound_speech_reset_voice_zero_owned_continue(&s->speech,&s->sound_pause_reset,0,&outcome);
    if(outcome.operation_error&&!s->sound_pause.error)s->sound_pause.error=outcome.operation_error;if(outcome.cleanup_error&&!s->sound_pause.cleanup_error)s->sound_pause.cleanup_error=outcome.cleanup_error;s->sound_pause.pending=outcome.pending&&!s->sound_pause.error&&!s->sound_pause.cleanup_error;if(outcome.completed)s->sound_pause.stage=7;if(e||!outcome.completed||s->sound_pause.error||s->sound_pause.cleanup_error)goto out;}else s->sound_pause.stage=8;}
  if(s->sound_pause.stage==7){memset(s->speech.pending_actions,0,sizeof s->speech.pending_actions);s->startgate_speech_sent=0;s->sound_pause_speech_pending=0;s->sound_pause.stage=8;}
 }
 memset(&s->sound_pause,0,sizeof s->sound_pause);*done=1;return 0;
out:if(!e)e=s->sound_pause.error?s->sound_pause.error:s->sound_pause.cleanup_error?s->sound_pause.cleanup_error:EBUSY;if(!s->sound_pause.pending&&!s->sound_pause.error&&!s->sound_pause.cleanup_error)s->sound_pause.error=e;return e;
}

int ssx3_sound_gameplay_pause_owned_continue(struct ssx3_native_sound_context *s,const void *caller,int pause,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!retained||!out)return EINVAL;*retained=0;*out=(struct ssx3_sound_cancel_outcome){0};if(!s||!caller)return EINVAL;
 *retained=s->sound_pause_owner==caller;if(*retained){out->operation_error=s->sound_pause.error;out->cleanup_error=s->sound_pause.cleanup_error;}if(!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->sound_pause_owner&&s->sound_pause_owner!=caller)return EBUSY;
 if(!s->sound_pause_owner){if(s->process->published!=s||s->source_stopped||s->process->closing||s->process->retiring||s->transition_music.stage||s->low_pause_owner||s->low_pause_stage||s->low_pause_cleanup_stage||s->low_pause_error||s->sound_pause.cleanup_stage||s->sound_pause.error||s->sound_pause.cleanup_error||s->sound_pause.stage||s->music_pause_active||s->sound_pause_low_active||s->inherited.pause_active||s->inherited.monitors_paused)return EBUSY;
  if(!pause){out->completed=1;return 0;}if(s->game_audio.stop_phase||s->game_audio.music_select_active||s->game_audio.music_select_constructing||s->game_audio.music_loop_stop_phase)return EBUSY;s->sound_pause_owner=caller;}
 *retained=1;s->sound_pause.pending=0;int done=0,e=gameplay_pause_run(s,pause,&done);out->completed=done;out->operation_error=s->sound_pause.error;out->cleanup_error=s->sound_pause.cleanup_error;out->pending=s->sound_pause.pending&&!out->operation_error&&!out->cleanup_error;
 if(done&&!pause){s->sound_pause_owner=NULL;*retained=0;}return e;
}
int ssx3_sound_gameplay_pause(struct ssx3_native_sound_context *s,int pause,int *done)
{if(!done)return EINVAL;int retained=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_gameplay_pause_owned_continue(s,s,pause,&retained,&out);*done=out.completed;return e;}

static int gameplay_pause_abort_run(struct ssx3_native_sound_context *s,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!s||!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->low_pause_owner)return EBUSY;
 if(!s->sound_pause.stage&&!s->sound_pause.cleanup_stage&&!s->music_pause_active&&!s->sound_pause_low_active){out->completed=1;return 0;}
 if(!s->sound_pause.cleanup_stage){s->sound_pause.cleanup_stage=1;s->sound_pause.cancel.operation_error=s->sound_pause.error;s->sound_pause.cancel.cleanup_error=s->sound_pause.cleanup_error;
  if(!s->sound_pause.stage)s->sound_pause.sequence=s->music.current_sequence;}
 *out=s->sound_pause.cancel;
 struct ssx3_sound_sequence *seq=s->sound_pause.sequence;int e=0,native=0,completed=0,pending=0;
 if(s->music.current_sequence!=seq)return EBUSY;
 if(s->sound_pause.cleanup_stage==1){
  if(seq&&((s->sound_pause.direction&&s->sound_pause.stage==3)||(!s->sound_pause.direction&&s->sound_pause.stage==2))){struct ssx3_sound_cancel_outcome child={0};
   e=ssx3_native_sound_sequence_pause_mask_cancel_continue(seq->players,s,&child);
   if(child.operation_error&&!s->sound_pause.cancel.operation_error)s->sound_pause.cancel.operation_error=child.operation_error;
   if(child.cleanup_error&&!s->sound_pause.cancel.cleanup_error)s->sound_pause.cancel.cleanup_error=child.cleanup_error;
   if(!child.completed){pending=child.pending;goto pending;}
  }
  s->sound_pause.cleanup_stage=2;
 }
 if(s->sound_pause.cleanup_stage==2){if(seq){int ok=ssx3_native_sound_sequence_primary_pause(seq->players,0,&completed,&native);
   if(!completed){e=native?native:EBUSY;goto pending;}
   if(!ok&&!s->sound_pause.cancel.cleanup_error)s->sound_pause.cancel.cleanup_error=native?native:EIO;
  }s->sound_pause.cleanup_stage=3;}
 if(s->sound_pause.cleanup_stage==3){if(seq){struct ssx3_sound_cancel_outcome child={0};
   e=ssx3_native_sound_sequence_pause_mask_attempt_continue(seq->players,s,UINT32_C(0x11000002),0,&child);
   if(child.operation_error&&!s->sound_pause.cancel.cleanup_error)s->sound_pause.cancel.cleanup_error=child.operation_error;
   if(child.cleanup_error&&!s->sound_pause.cancel.cleanup_error)s->sound_pause.cancel.cleanup_error=child.cleanup_error;
   if(child.completed)s->sound_pause.cleanup_stage=5;
   else if(child.operation_error)s->sound_pause.cleanup_stage=4;
   else {pending=child.pending;goto pending;}
  }else s->sound_pause.cleanup_stage=5;}
 if(s->sound_pause.cleanup_stage==4){struct ssx3_sound_cancel_outcome child={0};e=ssx3_native_sound_sequence_pause_mask_cancel_continue(seq->players,s,&child);
  if(child.operation_error&&!s->sound_pause.cancel.cleanup_error)s->sound_pause.cancel.cleanup_error=child.operation_error;
  if(child.cleanup_error&&!s->sound_pause.cancel.cleanup_error)s->sound_pause.cancel.cleanup_error=child.cleanup_error;
  if(!child.completed){pending=child.pending;goto pending;}s->sound_pause.cleanup_stage=5;}
 if(s->sound_pause.cleanup_stage==5){if(s->sound_pause_low_active||s->inherited.pause_active||s->inherited.monitors_paused){struct ssx3_sound_cancel_outcome child={0};
   e=ssx3_sound_inherited_pause_cancel_continue(&s->inherited,&child);
   if(child.operation_error&&!s->sound_pause.cancel.operation_error)s->sound_pause.cancel.operation_error=child.operation_error;
   if(child.cleanup_error&&!s->sound_pause.cancel.cleanup_error)s->sound_pause.cancel.cleanup_error=child.cleanup_error;
   if(!child.completed){pending=child.pending;goto pending;}s->sound_pause_low_active=0;s->sound_pause.cleanup_stage=6;
  }else s->sound_pause.cleanup_stage=7;}
 if(s->sound_pause.cleanup_stage==6){struct ssx3_world_audio_process *w=s->process->world_audio;
  if(!w||!w->published||!w->published->instances){e=ENODATA;goto pending;}
  if(atomic_exchange_explicit(&w->operation_active,1,memory_order_acquire)){e=EBUSY;goto pending;}
  s->monitor_pause_selector=0;for(unsigned i=0;i<64;i++)s->inherited.monitors[i].previous_distance=-1.0f;
  for(unsigned i=0;i<40;i++)if(w->published->instances[i].active==1)w->published->instances[i].property_refreshed=1;
  atomic_store_explicit(&w->operation_active,0,memory_order_release);s->sound_pause.cleanup_stage=7;}
 if(s->sound_pause.cleanup_stage==7){s->music_pause_active=0;
  if(!s->sound_pause.direction&&s->sound_pause.stage==7)s->sound_pause.cleanup_stage=8;
  else if(s->sound_pause_speech_pending){struct ssx3_sound_cancel_outcome child={0};
   int prior=!s->sound_pause.direction&&s->sound_pause.stage==6;
   e=prior?ssx3_sound_speech_reset_voice_zero_owned_continue(&s->speech,&s->sound_pause_reset,1,&child):ssx3_sound_speech_reset_voice_zero_owned_continue(&s->speech,&s->sound_pause_reset,0,&child);
   if(child.operation_error){int *error=prior?&s->sound_pause.cancel.operation_error:&s->sound_pause.cancel.cleanup_error;if(!*error)*error=child.operation_error;}
   if(child.cleanup_error&&!s->sound_pause.cancel.cleanup_error)s->sound_pause.cancel.cleanup_error=child.cleanup_error;
   if(child.completed)s->sound_pause.cleanup_stage=8;
   else if(!prior&&child.operation_error)s->sound_pause.cleanup_stage=10;
   else {pending=child.pending;goto pending;}
  }else s->sound_pause.cleanup_stage=9;}
 if(s->sound_pause.cleanup_stage==10){struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_sound_speech_reset_voice_zero_owned_continue(&s->speech,&s->sound_pause_reset,1,&child);
  if(child.operation_error&&!s->sound_pause.cancel.cleanup_error)s->sound_pause.cancel.cleanup_error=child.operation_error;
  if(child.cleanup_error&&!s->sound_pause.cancel.cleanup_error)s->sound_pause.cancel.cleanup_error=child.cleanup_error;
  if(!child.completed){pending=child.pending;goto pending;}s->sound_pause.cleanup_stage=8;
 }
 if(s->sound_pause.cleanup_stage==8){memset(s->speech.pending_actions,0,sizeof s->speech.pending_actions);s->startgate_speech_sent=0;s->sound_pause_speech_pending=0;s->sound_pause.cleanup_stage=9;}
 if(s->sound_pause.cleanup_stage!=9){e=EINVAL;goto pending;}
 *out=s->sound_pause.cancel;out->completed=1;memset(&s->sound_pause,0,sizeof s->sound_pause);return out->cleanup_error;
pending:
 if(!pending&&e&&!s->sound_pause.cancel.cleanup_error)s->sound_pause.cancel.cleanup_error=e;
 s->sound_pause.cleanup_error=s->sound_pause.cancel.cleanup_error;*out=s->sound_pause.cancel;out->pending=pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;
}
int ssx3_sound_gameplay_pause_owned_abort_continue(struct ssx3_native_sound_context *s,const void *caller,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!s||!caller||!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(!s->sound_pause_owner){out->completed=1;return 0;}if(s->sound_pause_owner!=caller)return EBUSY;
 int e=gameplay_pause_abort_run(s,out);if(out->completed)s->sound_pause_owner=NULL;return e;
}
int ssx3_sound_gameplay_pause_abort_continue(struct ssx3_native_sound_context *s,struct ssx3_sound_cancel_outcome *out)
{return ssx3_sound_gameplay_pause_owned_abort_continue(s,s,out);}
int ssx3_sound_gameplay_pause_abort(struct ssx3_native_sound_context *s,int *done)
{
 if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_gameplay_pause_abort_continue(s,&out);
 *done=(int)out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
