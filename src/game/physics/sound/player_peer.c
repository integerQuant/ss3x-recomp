#include "physics/contacts/pair_response.h"
#include "player/state/owner.h"
#include "player/manager/manager.h"
#include "physics/triggers/proximity.h"
#include "player/state/reset.h"
#include "player/state/lifecycle.h"
#include "player/animation/sound.h"
#include "player/animation/events.h"
#include "player/speech/speech_listener.h"
#include "player/speech/speech_identity.h"
#include "player/speech/speech_parameters.h"
#include "audio/speech/player_entity.h"
#include "audio/gameplay/sound_player_special.h"
#include "physics/sound/player_jump.h"
#include "physics/sound/player_queue.h"
#include "audio/world/sound_spatial.h"
#include "audio/process/sound_process.h"
#include "gameplay/session/owner.h"
#include "gameplay/session/sound_view.h"
#include "services/process/game_process_context.h"
#include "scripts/runtime/script_runtime.h"
#include "gameplay/views/layout.h"
#include "services/game/game_camera.h"
#include "services/process/process_callbacks.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static int visible(const struct ssx3_native_game_view_layout *views,const float position[4],float range,int *out)
{
 if(!views||!position||!out)return EINVAL;if(views->closing)return EBUSY;
 if(views->construction_error)return views->construction_error;
 if(views->active_count>views->camera_count||views->active_count>2)return ERANGE;
 float scaled=ssx3_native_original_mul_f32(range,100.0f),limit=ssx3_native_original_mul_f32(scaled,scaled);*out=0;
 for(unsigned i=0;i<views->active_count;i++){
  if(!views->cameras[i])return ENODATA;
  __m128 delta=_mm_sub_ps(_mm_loadu_ps(views->cameras[i]->position),_mm_loadu_ps(position));
  __m128 square=_mm_mul_ps(delta,delta);square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
  square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
  float d[4];_mm_storeu_ps(d,delta);
  if(ssx3_native_original_compare_f32(_mm_cvtss_f32(square),limit)==SSX3_NUM_LESS&&
     ssx3_native_original_compare_f32(d[2],0.0f)==SSX3_NUM_GREATER){*out=1;return 0;}
 }
 return 0;
}
static int peer_cue(struct ssx3_native_sound_context *sound,struct ssx3_player *source,struct ssx3_player *other,
 const struct ssx3_player_reset_services *s,int rear)
{
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 int e=ssx3_native_gameplay_sound_view(s->module,&views,&state);if(e)return e;
 const struct ssx3_player_process *t=&s->module->process->player;
 int32_t volume=90,listener;
 if(rear){
  e=ssx3_player_speech_listener(views,source->motion.position,t->peer_sound_listener_range,&listener);if(e||listener<0)return e;
  int on_screen;e=visible(views,source->motion.position,t->peer_sound_listener_range,&on_screen);if(e||!on_screen)return e;
 }
 if(!(source->view_icon_class&&source->animation_events_enabled)&&!(other->view_icon_class&&other->animation_events_enabled))return 0;
 int queued=0;e=ssx3_sound_player_queue_contains(sound,rear?7:5,0,&queued);if(e||queued)return e;
 if(rear){
  __m128 velocity=_mm_add_ps(_mm_loadu_ps(source->velocity),_mm_loadu_ps(other->velocity));
  __m128 square=_mm_mul_ps(velocity,velocity);square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
  square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));float speed=_mm_cvtss_f32(_mm_sqrt_ps(square));
  uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(speed));int32_t rounded;memcpy(&rounded,&bits,4);
  float input=ssx3_native_original_i32_f32(rounded);
  bits=ssx3_native_pc24_integer_low_word(ssx3_sound_player_volume_curve(t->peer_sound_curve,input));memcpy(&volume,&bits,4);
 }
 struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(source);
 struct ssx3_player_animation_sound_operation *op=ssx3_player_rider_sound_operation(source);
 if(!entity||!op)return ENODATA;int32_t handle=-1;
 if(rear)e=ssx3_player_position_sound_start_range(sound,source,entity,0,54,volume,&sound->settings.values[5].effective,
  t->peer_sound_listener_range,0,0,op,&handle);
 else e=ssx3_player_position_sound_start(sound,source,entity,0,90,volume,&sound->settings.values[5].effective,NULL,op,&handle);
 if(e)return e;
 e=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(e)return e;
 uint32_t bits=sound->inherited.clock.ticks+50u;int32_t deadline;memcpy(&deadline,&bits,4);
 int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(unlock)return unlock;
 return ssx3_sound_player_queue_add(sound,rear?7:5,handle,deadline,0,0);
}
/* 117C40: both directed relation levels precede the saved category. */
static int peer_relation(const struct ssx3_player_reset_services *s,struct ssx3_player *first,struct ssx3_player *second,int *out)
{
 if(!s->players)return ENODATA;
 if(s->players->player_count==2||(first->view_icon_class&&first->animation_events_enabled&&second->view_icon_class&&second->animation_events_enabled)){*out=2;return 0;}
 int e=ssx3_native_game_process_relationship_get(s->module->process);if(e)return e;
 int a,b;e=ssx3_player_proximity_relationship(s,first->selection_index,second->selection_index,&a);
 if(!e)e=ssx3_player_proximity_relationship(s,second->selection_index,first->selection_index,&b);
 if(e)return e;if(a>=2||b>=2){*out=2;return 0;}
 e=ssx3_player_proximity_category(s,first->selection_index,second->selection_index,&a);
 if(!e)*out=a==0?0:a==1?1:2;return e;
}
static int peer_dialogue(struct ssx3_native_sound_context *sound,const struct ssx3_player_reset_services *s,
 struct ssx3_player *player,uint32_t mask,uint32_t event)
{
 int32_t character;int e=ssx3_player_speech_identity(sound->process->services,s->service_data,player,0,&character);
 struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(player);if(!e&&!entity)e=ENODATA;
 int accepted=0;if(!e)e=ssx3_sound_speech_register_mapping_attempt(&sound->speech,0,event,entity,character,0,NULL,0,&accepted);
 if(!e&&accepted){struct ssx3_speech_request request={.event_id=UINT32_C(0x01000000)|event,.parameter_count=2};
  memcpy(&request.parameters[0],&mask,4);request.parameters[1]=3;int queued=0;
  e=ssx3_speech_schedule_enqueue(&sound->process->speech_schedule,&request,&queued);}
 return e;
}
static int peer_speech(struct ssx3_native_sound_context *sound,struct ssx3_player *first,struct ssx3_player *second,
 const struct ssx3_player_reset_services *s,uint8_t special,uint8_t bailout)
{
 if(ssx3_native_float_equal(sound->settings.values[4].requested,0.0f))return 0;
 int32_t phase;int phase_error=ssx3_native_game_process_script_phase(s->module->process,&phase);
 if(phase_error)return phase_error;if(phase!=2)return 0;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 int e=ssx3_native_gameplay_sound_view(s->module,&views,&state);if(e)return e;
 if(state&&*state!=0&&*state<10)return 0;
 int32_t first_variant,second_variant;
 e=ssx3_player_speech_identity(sound->process->services,s->service_data,first,1,&first_variant);
 if(!e)e=ssx3_player_speech_identity(sound->process->services,s->service_data,second,1,&second_variant);
 if(e)return e;if(first_variant||second_variant)return 0;
 enum ssx3_numeric_order a=ssx3_native_original_compare_f32(first->contact_elapsed_4d0,0.0f);
 enum ssx3_numeric_order b=ssx3_native_original_compare_f32(second->contact_elapsed_4d0,0.0f);
 if((a!=SSX3_NUM_LESS&&a!=SSX3_NUM_UNORDERED)||(b!=SSX3_NUM_LESS&&b!=SSX3_NUM_UNORDERED))return 0;
 struct ssx3_player *selected=NULL;e=ssx3_sound_select_player(s->players,state?*state:15,-1,&selected);if(e)return e;
 int first_external=!first->view_icon_class&&first->animation_events_enabled;
 int second_external=!second->view_icon_class&&second->animation_events_enabled;
 if(!first_external&&!second_external&&selected!=first&&selected!=second)return 0;
 e=ssx3_sound_player_wipeout_speech(sound,second,s,0,1);if(e)return e;
 /* 119ED0 checks the voice and both listeners before reading either mask,
  * even when the eventual pair of mode arguments declines the dialogue. */
 e=ssx3_native_audio_actor_lock(sound->settings.actor);if(e)return e;
 int ready=0;e=ssx3_sound_speech_voice_ready(&sound->speech,0,&ready);
 if(!e&&ready){
  int32_t second_listener=-1,first_listener=-1;
  float range=s->module->process->player.script_listener_range;
  e=ssx3_player_speech_listener(views,second->motion.position,range,&second_listener);
  if(!e)e=ssx3_player_speech_listener(views,first->motion.position,range,&first_listener);
  if(!e&&(second_listener>=0||first_listener>=0)){
   int32_t first_character,first_variant,second_character,second_variant;
   e=ssx3_player_speech_identity(sound->process->services,s->service_data,first,0,&first_character);
   if(!e)e=ssx3_player_speech_identity(sound->process->services,s->service_data,first,1,&first_variant);
   uint32_t first_mask=!e?ssx3_player_speech_character_mask(first_character,first_variant):0;
   if(!e)e=ssx3_player_speech_identity(sound->process->services,s->service_data,second,0,&second_character);
   if(!e)e=ssx3_player_speech_identity(sound->process->services,s->service_data,second,1,&second_variant);
   uint32_t second_mask=!e?ssx3_player_speech_character_mask(second_character,second_variant):0;
   if(!e&&special&&!bailout){
    int relation;e=peer_relation(s,first,second,&relation);
    if(!e)e=peer_dialogue(sound,s,second,second_mask,relation==2?0x208f:relation==1?0x207e:0x2078);
    if(!e)e=peer_dialogue(sound,s,first,first_mask,relation==0?0x208e:0x208a);
   }
  }
 }
 int unlock=ssx3_native_audio_actor_unlock(sound->settings.actor);return e?e:unlock;
}
int ssx3_sound_player_pair(struct ssx3_player *p,struct ssx3_player *other,
 const struct ssx3_player_reset_services *s,uint8_t special,uint8_t bailout)
{
 if(!p||!other||!s||!s->module||!s->module->process)return EINVAL;
 struct ssx3_native_sound_context *sound;int e=ssx3_player_sound_binding(p,&sound);if(e)return e;
 if(!sound||!sound->process||!sound->process->callbacks)return ENODATA;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 e=special?peer_cue(sound,other,p,s,0):peer_cue(sound,p,other,s,1);if(e)return e;
 e=peer_speech(sound,other,p,s,special,bailout);if(e)return e;
 return special&&bailout?ssx3_sound_player_peer_deferred(sound,other):0;
}

/* 119BA0's two/three-parameter events keep the actual mapping and speech
 * entity even if the scheduler declines its own enqueue. */
static int passing_event(struct ssx3_native_sound_context *sound,const struct ssx3_player_reset_services *s,
 struct ssx3_player *player,uint32_t event,uint32_t mask,int32_t speed_type,uint32_t other_mask,int third)
{
 int32_t character;int e=ssx3_player_speech_identity(sound->process->services,s->service_data,player,0,&character);
 struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(player);if(!e&&!entity)e=ENODATA;
 int accepted=0;if(!e)e=ssx3_sound_speech_register_mapping_attempt(&sound->speech,0,event,entity,character,0,NULL,0,&accepted);
 if(!e&&accepted){
  struct ssx3_speech_request request={.event_id=UINT32_C(0x01000000)|event,.parameter_count=third?3u:2u};
  memcpy(&request.parameters[0],&mask,4);request.parameters[1]=speed_type;
  if(third)memcpy(&request.parameters[2],&other_mask,4);
  int queued=0;e=ssx3_speech_schedule_enqueue(&sound->process->speech_schedule,&request,&queued);
 }
 return e;
}
static int passing_speech(struct ssx3_native_sound_context *sound,struct ssx3_player *first,struct ssx3_player *second,
 const struct ssx3_player_reset_services *s)
{
 if(ssx3_native_float_equal(sound->settings.values[4].requested,0.0f))return 0;
 int32_t phase;int e=ssx3_native_game_process_script_phase(s->module->process,&phase);if(e||phase!=2)return e;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *replay=NULL;
 e=ssx3_native_gameplay_sound_view(s->module,&views,&replay);if(e)return e;
 if(replay&&*replay!=0&&*replay<10)return 0;
 int32_t a_variant,b_variant;
 e=ssx3_player_speech_identity(sound->process->services,s->service_data,first,1,&a_variant);
 if(!e)e=ssx3_player_speech_identity(sound->process->services,s->service_data,second,1,&b_variant);
 if(e||a_variant||b_variant)return e;
 uint32_t elapsed_bits=s->players->tick-sound->gameplay_start_tick_5404;int32_t elapsed;memcpy(&elapsed,&elapsed_bits,4);
 if(elapsed<600)return 0;
 enum ssx3_numeric_order a=ssx3_native_original_compare_f32(first->contact_elapsed_4d0,0.0f);
 enum ssx3_numeric_order b=ssx3_native_original_compare_f32(second->contact_elapsed_4d0,0.0f);
 if((a!=SSX3_NUM_LESS&&a!=SSX3_NUM_UNORDERED)||(b!=SSX3_NUM_LESS&&b!=SSX3_NUM_UNORDERED))return 0;
 if(!first->player_class||!first->player_class->track_class||!second->player_class||!second->player_class->track_class)return ENODATA;
 int a_external=first->player_class->track_class(first)||!first->animation_events_enabled;
 int b_external=second->player_class->track_class(second)||!second->animation_events_enabled;
 struct ssx3_player *selected=NULL;e=ssx3_sound_select_player(s->players,replay?*replay:15,-1,&selected);if(e)return e;
 if(a_external&&b_external&&selected!=first&&selected!=second)return 0;
 if(!sound->settings.actor||!views)return ENODATA;
 e=ssx3_native_audio_actor_lock(sound->settings.actor);if(e)return e;
 int ready=0;e=ssx3_sound_speech_voice_ready(&sound->speech,0,&ready);
 if(!e&&ready){
  int32_t a_listener=-1,b_listener=-1;float range=s->module->process->player.script_listener_range;
  e=ssx3_player_speech_listener(views,first->motion.position,range,&a_listener);
  if(!e&&a_listener>=0)e=ssx3_player_speech_listener(views,second->motion.position,range,&b_listener);
  if(!e&&a_listener>=0&&a_listener==b_listener){
   float cosine,sine;if(!ssx3_native_original_sincos_f32(second->track.other_heading,&cosine,&sine))e=EDOM;
   if(!e){
    __m128 axis=_mm_set_ps(0.0f,0.0f,sine,cosine);
    __m128 va=_mm_mul_ps(axis,_mm_loadu_ps(first->velocity));
    __m128 vb=_mm_mul_ps(axis,_mm_loadu_ps(second->velocity));
    va=_mm_add_ps(va,_mm_shuffle_ps(va,va,0xb1));va=_mm_add_ps(va,_mm_shuffle_ps(va,va,0x4e));
    vb=_mm_add_ps(vb,_mm_shuffle_ps(vb,vb,0xb1));vb=_mm_add_ps(vb,_mm_shuffle_ps(vb,vb,0x4e));
    float difference=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(_mm_cvtss_f32(va),_mm_cvtss_f32(vb)));
    uint32_t lo_bits=0x4427a3d7u,hi_bits=0x44df851eu,mid_bits=0x44a7a3d7u;float lo,hi,mid;
    memcpy(&lo,&lo_bits,4);memcpy(&hi,&hi_bits,4);memcpy(&mid,&mid_bits,4);
    if(ssx3_native_original_compare_f32(difference,lo)==SSX3_NUM_GREATER&&
       ssx3_native_original_compare_f32(difference,hi)==SSX3_NUM_LESS){
     int32_t ac,av,bc,bv,oc,ov;
     e=ssx3_player_speech_identity(sound->process->services,s->service_data,first,0,&ac);
     if(!e)e=ssx3_player_speech_identity(sound->process->services,s->service_data,first,1,&av);
     if(!e)e=ssx3_player_speech_identity(sound->process->services,s->service_data,second,0,&oc);
     if(!e)e=ssx3_player_speech_identity(sound->process->services,s->service_data,second,1,&ov);
     if(!e)e=ssx3_player_speech_identity(sound->process->services,s->service_data,second,0,&bc);
     if(!e)e=ssx3_player_speech_identity(sound->process->services,s->service_data,second,1,&bv);
     if(!e){
      uint32_t am=ssx3_player_speech_character_mask(ac,av),bm=ssx3_player_speech_character_mask(bc,bv);
      uint32_t other=ssx3_player_speech_other_character_mask(oc,ov);
      int type=ssx3_native_original_compare_f32(difference,mid)==SSX3_NUM_LESS?1:2,relation;
      e=peer_relation(s,first,second,&relation);
      if(!e&&relation==2){e=passing_event(sound,s,first,0x2081,am,type,0,0);if(!e)e=passing_event(sound,s,second,0x207f,bm,type,0,0);}
      else if(!e&&(relation==0||relation==1)){e=passing_event(sound,s,first,0x2080,am,type,other|0x1000u,1);if(!e)e=passing_event(sound,s,second,0x207d,bm,type,0,0);}
     }
    }
   }
  }
 }
 int unlock=ssx3_native_audio_actor_unlock(sound->settings.actor);return e?e:unlock;
}
/* 113A70 after the caller's mode/state gate. */
int ssx3_sound_player_rank_change(struct ssx3_native_sound_context *sound,struct ssx3_player *player,
 struct ssx3_player *next,struct ssx3_player *previous,int32_t old_rank,int32_t new_rank,
 const struct ssx3_player_reset_services *s)
{
 if(!sound||!player||!s||!s->module||!s->module->process||!s->players||!sound->process||!sound->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 int e;
 if(!player->view_icon_class||!player->animation_events_enabled){
  const struct ssx3_native_game_view_layout *views=NULL;const int32_t *replay=NULL;
  e=ssx3_native_gameplay_sound_view(s->module,&views,&replay);if(e)return e;
  struct ssx3_player *selected=NULL;e=ssx3_sound_select_player(s->players,replay?*replay:15,-1,&selected);if(e)return e;
  if(selected!=player)return 0;
 }
 uint32_t count_bits=(uint32_t)s->players->human_count+(uint32_t)s->players->computer_count;int32_t count;memcpy(&count,&count_bits,4);
 if(count<=1)return 0;
 if(new_rank==0){
  int queued=0;e=ssx3_sound_player_queue_contains(sound,1,0,&queued);if(e)return e;
  if(!queued){
   const struct ssx3_native_game_view_layout *views=NULL;const int32_t *replay=NULL;
   e=ssx3_native_gameplay_sound_view(s->module,&views,&replay);if(e)return e;
   if(!(replay&&*replay!=0&&*replay<10)){e=ssx3_sound_player_rank_cue(sound);if(e)return e;}
  }
 }
 if(new_rank<old_rank)return next?passing_speech(sound,player,next,s):0;
 return previous?passing_speech(sound,previous,player,s):0;
}
