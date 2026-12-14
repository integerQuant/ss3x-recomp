#include "physics/sound/player_jump.h"
#include "audio/process/sound_process.h"
#include "player/state/owner.h"
#include "player/manager/manager.h"
#include "physics/contacts/contact_physics.h"
#include "player/animation/sound.h"
#include "player/animation/events.h"
#include "player/state/lifecycle.h"
#include "player/speech/speech_listener.h"
#include "player/speech/speech_identity.h"
#include "player/speech/speech_parameters.h"
#include "audio/speech/player_entity.h"
#include "audio/world/sound_spatial.h"
#include "gameplay/session/sound_view.h"
#include "gameplay/session/owner.h"
#include "gameplay/course/course.h"
#include "services/process/game_process_context.h"
#include "frontend/mountain/map.h"
#include "services/game/game_services.h"
#include "services/process/process_callbacks.h"
#include "services/numeric/renderer_numeric.h"
#include "services/numeric/game_random.h"
#include "physics/sound/player_queue.h"
#include "audio/gameplay/sound_player_special.h"
#include "audio/world/group.h"
#include "player/state/service_scale.h"
#include <xmmintrin.h>
#include <errno.h>
#include <string.h>

static int admit(struct ssx3_native_sound_context *o,struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!o||!p||!s||!o->process||!o->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(o->process->published!=o||o->source_stopped||o->process->retiring)return EBUSY;
 return 0;
}
static int views_state(const struct ssx3_player_reset_services *s,const struct ssx3_native_game_view_layout **v,const int32_t **state)
{
 if(!s->module)return ENODATA;
 return ssx3_native_gameplay_sound_view(s->module,v,state);
}
static int selected(struct ssx3_player *p,const struct ssx3_player_reset_services *s,int *active,int32_t *index,struct ssx3_player **result)
{
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 int e=views_state(s,&views,&state);if(e)return e;
 *active=state&&*state!=0&&*state<10;
 *index=*active?0:(p->view_icon_class&&p->animation_events_enabled)?p->local_human_index:-1;
 return ssx3_sound_select_player(s->players,state?*state:15,*index,result);
}
static int course_id(struct ssx3_native_sound_context *o,const struct ssx3_player_reset_services *s,int32_t *id)
{
 int present=0,error=0;
 if(!ssx3_game_services_kind0_present(o->process->services,&present,&error))return error?error:EIO;
 /*4FD30 reads process data even when the discarded4BB70 result is NULL. */
 if(!s->module||!s->module->process)return ENODATA;
 const struct ssx3_game_mode_process *mode=&s->module->process->game_mode;
 if(mode->selection.course<0||mode->selection.course>=23)return ERANGE;
 *id=mode->map_catalog.course_id[mode->selection.course];return 0;
}
int32_t ssx3_sound_player_surface_class(const struct ssx3_native_sound_context *o,const struct ssx3_player *p)
{
 static const uint8_t classes[21]={0,0,2,1,1,3,0,0,7,7,5,4,8,0,1,0,0,0,0,7,0};
 int32_t material=p->physics.mode==4?o->player_surface_override:p->surface_material_index;
 uint32_t index=(uint32_t)material+1u;return index<21?classes[index]:0;
}
int ssx3_sound_player_contact_speech(struct ssx3_native_sound_context *o,struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 int e=admit(o,p,s);if(e)return e;
 if(ssx3_native_float_equal(o->settings.values[4].requested,0.0f))return 0;
 int32_t id;e=course_id(o,s,&id);if(e)return e;
 if(id>=14&&id<=16)return 0;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 e=views_state(s,&views,&state);if(e)return e;if(state&&*state!=0&&*state<10)return 0;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
 if(order!=SSX3_NUM_LESS&&order!=SSX3_NUM_UNORDERED)return 0;
 if(!p->contact_physics||!s->module->process)return ENODATA;
 order=ssx3_native_original_compare_f32(p->contact_physics->depth,s->module->process->player.contact_speech_minimum_depth);
 /*TEST AH,05 / JNP declines LESS, preserving equal and unordered. */
 if(order==SSX3_NUM_LESS)return 0;
 if(!p->view_icon_class||!p->animation_events_enabled){
  struct ssx3_player *chosen=NULL;e=ssx3_sound_select_player(s->players,state?*state:15,-1,&chosen);if(e)return e;if(chosen!=p)return 0;
 }
 e=ssx3_native_audio_actor_lock(o->settings.actor);if(e)return e;
 int ready=0;e=ssx3_sound_speech_voice_ready(&o->speech,0,&ready);
 if(!e&&ready){
  int32_t character,variant,listener=-1;
  e=ssx3_player_speech_identity(o->process->services,s->service_data,p,0,&character);
  if(!e)e=ssx3_player_speech_identity(o->process->services,s->service_data,p,1,&variant);
  uint32_t mask=!e?ssx3_player_speech_character_mask(character,variant):0;
  if(!e)e=ssx3_player_speech_listener(views,p->motion.position,s->module->process->player.script_listener_range,&listener);
  if(!e&&listener>=0){
   e=course_id(o,s,&id);
   static const uint8_t category[22]={1,1,2,2,4,1,2,4,1,2,4,1,2,4,1,2,4,1,1,2,2,4};
   uint32_t group=(uint32_t)id<22?category[id]:0,event=group==1?0x2084u:group==2?0x2083u:0x2091u;
   int32_t identity=0;if(!e)e=ssx3_player_speech_identity(o->process->services,s->service_data,p,0,&identity);
   struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(p);int accepted=0;
   if(!e&&!entity)e=ENODATA;
   if(!e)e=ssx3_sound_speech_register_mapping_attempt(&o->speech,0,event,entity,identity,0,NULL,0,&accepted);
   if(!e&&accepted){struct ssx3_speech_request request={.event_id=UINT32_C(0x01000000)|event,.parameter_count=2};
    memcpy(&request.parameters[0],&mask,4);request.parameters[1]=3;int queued=0;
    e=ssx3_speech_schedule_enqueue(&o->process->speech_schedule,&request,&queued);}
  }
 }
 int unlock=ssx3_native_audio_actor_unlock(o->settings.actor);return e?e:unlock;
}
/*1177D0: reaction speech does not perform1164D0's voice-ready precheck.
 *107050 itself decides whether the real positional mapping is admitted. */
int ssx3_sound_player_reaction(struct ssx3_native_sound_context *o,struct ssx3_player *p,
 const struct ssx3_player_reset_services *s,uint8_t secondary)
{
 int e=admit(o,p,s);if(e)return e;
 if(ssx3_native_float_equal(o->settings.values[4].requested,0.0f))return 0;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 e=views_state(s,&views,&state);if(e)return e;if(state&&*state!=0&&*state<10)return 0;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
 if(order!=SSX3_NUM_LESS&&order!=SSX3_NUM_UNORDERED)return 0;
 if(!p->view_icon_class||!p->animation_events_enabled){
  struct ssx3_player *chosen=NULL;e=ssx3_sound_select_player(s->players,state?*state:15,-1,&chosen);
  if(e)return e;if(chosen!=p)return 0;
 }
 e=ssx3_native_audio_actor_lock(o->settings.actor);if(e)return e;
 int32_t character,variant,listener=-1;
 e=ssx3_player_speech_identity(o->process->services,s->service_data,p,0,&character);
 if(!e)e=ssx3_player_speech_identity(o->process->services,s->service_data,p,1,&variant);
 uint32_t mask=!e?ssx3_player_speech_character_mask(character,variant):0;
 if(!e&&!s->module->process)e=ENODATA;
 if(!e)e=ssx3_player_speech_listener(views,p->motion.position,s->module->process->player.script_listener_range,&listener);
 if(!e&&listener>=0){
  int32_t id=0;e=course_id(o,s,&id);
  static const uint8_t category[22]={1,1,2,2,4,1,2,4,1,2,4,1,2,4,1,2,4,1,1,2,2,4};
  uint32_t group=(uint32_t)id<22?category[id]:0;
  uint32_t event=secondary?(group==1?0x2090u:group==2?0x209bu:0x209du):
   (group==1?0x2082u:group==2?0x209au:0x209cu);
  int32_t identity=0;if(!e)e=ssx3_player_speech_identity(o->process->services,s->service_data,p,0,&identity);
  struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(p);int accepted=0;
  if(!e&&!entity)e=ENODATA;
  if(!e)e=ssx3_sound_speech_register_mapping_attempt(&o->speech,0,event,entity,identity,0,NULL,0,&accepted);
  if(!e&&accepted){struct ssx3_speech_request request={.event_id=UINT32_C(0x01000000)|event,.parameter_count=1};
   memcpy(&request.parameters[0],&mask,sizeof mask);int queued=0;
   e=ssx3_speech_schedule_enqueue(&o->process->speech_schedule,&request,&queued);}
 }
 int unlock=ssx3_native_audio_actor_unlock(o->settings.actor);return e?e:unlock;
}
int ssx3_sound_player_contact(struct ssx3_native_sound_context *o,struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 int e=admit(o,p,s);if(e)return e;if(!p->contact_physics)return ENODATA;
 int32_t index=p->selection_index,state=p->contact_physics->state;
 if(index<0||index>=6)return ERANGE;
 o->player_sound_enabled[index]=state!=1&&state!=3;
 if(state!=1&&state!=3)return 0;
 float depth=p->contact_physics->depth;e=ssx3_sound_player_contact_speech(o,p,s);if(e)return e;
 int active;int32_t view;struct ssx3_player *chosen=NULL;e=selected(p,s,&active,&view,&chosen);if(e)return e;
 if(chosen==p&&ssx3_native_original_compare_f32(depth,2.0f)==SSX3_NUM_GREATER&&o->events.event_groups){
  struct ssx3_world_audio_group_owner *groups=o->events.event_groups;
  if(view<0||(size_t)view>=groups->count)return ERANGE;
  if(!groups->groups[view].state)groups->groups[view].state=1;
 }
 return 0;
}
int ssx3_sound_player_jump(struct ssx3_native_sound_context *o,struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 int e=admit(o,p,s);if(e)return e;int active;int32_t view;struct ssx3_player *chosen=NULL;
 e=selected(p,s,&active,&view,&chosen);if(e)return e;
 if(chosen==p){
  uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(p->vertical_speed,127.0f));int32_t volume;memcpy(&volume,&bits,4);
  if(volume<64)volume=64;else if(volume>=127)volume=127;
  struct ssx3_audio_voice_pool *pool=o->process->device.tick.pool;if(!pool||!pool->actor)return ENODATA;
  e=ssx3_native_audio_actor_lock(pool->actor);if(e)return e;
  int live=ssx3_audio_voice_pool_lookup(pool,(uint32_t)o->player_jump_handle)!=NULL;
  e=ssx3_native_audio_actor_unlock(pool->actor);if(e)return e;
  if(!live){struct ssx3_sound_monitor_outcome outcome={0};e=ssx3_sound_inherited_stop_monitor(&o->inherited,1,o->player_jump_handle,0.0f,&outcome);if(e)return e;}
  int pan=0;
  if(p->view_icon_class&&p->animation_events_enabled){int present=0,error=0;
   if(!ssx3_game_services_kind0_present(o->process->services,&present,&error))return error?error:EIO;
   if(!s->module||!s->module->process)return ENODATA;pan=s->module->process->game_mode.selection.session==2&&!active;
  }
  int32_t instrument=ssx3_sound_player_surface_class(o,p)*8+2,handle=-1;
  struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(p);
  struct ssx3_player_animation_sound_operation *operation=ssx3_player_rider_sound_operation(p);
  if(!entity||!operation)return ENODATA;
  e=ssx3_player_position_sound_start_pan(o,p,entity,10,instrument,volume,&o->settings.values[6].effective,
   pan,p->local_human_index,operation,&handle);if(e)return e;o->player_jump_handle=handle;
 }
 return ssx3_sound_player_contact(o,p,s);
}

/*10F6E0: the five actual authored crash points, including both endpoint
 * declines and the retained final addition before212958. */
static double crash_volume(float value)
{
 static const float x[5]={100.0f,800.0f,1200.0f,1400.0f,1600.0f};
 for(unsigned i=1;i<5;i++){
  enum ssx3_numeric_order low=ssx3_native_original_compare_f32(value,x[i-1]);
  if((low==SSX3_NUM_EQUAL||low==SSX3_NUM_GREATER)&&
     ssx3_native_original_compare_f32(value,x[i])==SSX3_NUM_LESS){
   float span=ssx3_native_original_sub_f32(x[i],x[i-1]);
   float difference=ssx3_native_original_sub_f32(127.0f,127.0f);
   float offset=ssx3_native_original_sub_f32(value,x[i-1]);
   float scaled=ssx3_native_original_mul_div_f32(offset,difference,span);
   return ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(scaled),127.0f);
  }
 }
 if(ssx3_native_original_compare_f32(value,x[0])==SSX3_NUM_LESS)return 127.0;
 enum ssx3_numeric_order high=ssx3_native_original_compare_f32(value,x[4]);
 return high==SSX3_NUM_EQUAL||high==SSX3_NUM_GREATER?127.0:0.0;
}
int ssx3_sound_player_bailout_enter(struct ssx3_native_sound_context *o,const struct ssx3_player *p)
{
 if(!o||!p||!o->process||!o->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(o->process->published!=o||o->source_stopped||o->process->retiring)return EBUSY;
 /* 114F80 indexes +5C40 without a Human gate. Actual Computer -1
  * reaches +5C3C, the real race-clock cell. Preserve that Source alias
  * through its typed owner rather than indexing outside a native array. */
 if(p->local_human_index==-1){o->race_clock_previous_5c3c=0;return 0;}
 if(p->local_human_index<0||p->local_human_index>=2)return ERANGE;
 o->player_state_5c40[p->local_human_index]=0;return 0;
}
/*112350 selects the same actual group array as1003D0/101A90. There is
 * no separate Player pulse allocation or synthesized crowd completion. */
static int reset_statistics(struct ssx3_native_sound_context *o,struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 /*10D2D0 discards109A10's level class, but preserves the actual kind3
  * getter and stat read before writing the distinct Sound state cell. */
 int present=0;int32_t level;
 int e=ssx3_game_services_kind_access(o->process->services,3,&present);if(e)return e;
 e=ssx3_player_service_level(s->characters,s->service_data,(unsigned)p->selection_index,&level);if(e)return e;
 o->player_state_5e40=0;return 0;
}
int ssx3_sound_player_score_reaction(struct ssx3_native_sound_context *o,struct ssx3_player *p,
 const struct ssx3_player_reset_services *s,float amount)
{
 int e=admit(o,p,s);if(e)return e;
 int active;int32_t index;struct ssx3_player *chosen=NULL;
 e=selected(p,s,&active,&index,&chosen);if(e)return e;if(chosen!=p)return 0;
 uint32_t bits;memcpy(&bits,&amount,4);bits&=0x7fffffffu;memcpy(&amount,&bits,4);
 if(ssx3_native_float_equal(amount,0.0f))e=ssx3_sound_event_owner_group_stop(&o->events,(unsigned)index);
 else{
  unsigned tier=ssx3_native_original_compare_f32(amount,0.25f)==SSX3_NUM_LESS?0u:
   ssx3_native_original_compare_f32(amount,0.65f)==SSX3_NUM_LESS?1u:2u;
  e=ssx3_sound_event_owner_group_play(&o->events,(unsigned)index,tier,1);
 }
 if(e)return e;
 return reset_statistics(o,p,s);
}
int ssx3_sound_player_crash(struct ssx3_native_sound_context *o,struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 int e=admit(o,p,s);if(e)return e;
 if(!p->view_icon_class||!p->animation_events_enabled){
  const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
  e=views_state(s,&views,&state);if(e)return e;
  if(!s->module->process)return ENODATA;
  int32_t listener=-1;e=ssx3_player_speech_listener(views,p->motion.position,
   s->module->process->player.crash_sound_listener_range,&listener);if(e)return e;if(listener<0)return 0;
 }
 uint32_t bits=ssx3_native_pc24_integer_low_word(crash_volume(p->crash_sound_strength_740));
 int32_t volume;memcpy(&volume,&bits,4);if(volume<0)volume=0;else if(volume>=127)volume=127;
 int32_t effect=0,instrument;
 if(p->surface_material_index==2||p->surface_material_index==3){effect=10;instrument=9;}
 else{
  if(!o->process->random)return ENODATA;
  uint32_t n=(ssx3_game_random_next(o->process->random)&0x7fffu)*3u;
  uint32_t high=(uint32_t)(((uint64_t)n*0x20005u)>>32);
  instrument=(int32_t)((((n-high)>>1)+high)>>14)+48;
 }
 int pan=0;
 if(p->view_icon_class&&p->animation_events_enabled){
  int present=0,error=0;if(!ssx3_game_services_kind0_present(o->process->services,&present,&error))return error?error:EIO;
  if(!s->module||!s->module->process)return ENODATA;
  if(s->module->process->game_mode.selection.session==2){const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
   e=views_state(s,&views,&state);if(e)return e;pan=!(state&&*state!=0&&*state<10);}
 }
 struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(p);
 struct ssx3_player_animation_sound_operation *op=ssx3_player_rider_sound_operation(p);
 if(!entity||!op)return ENODATA;int32_t handle;
 return ssx3_player_position_sound_start_pan(o,p,entity,effect,instrument,volume,
  &o->settings.values[5].effective,pan,p->local_human_index,op,&handle);
}

double ssx3_sound_player_volume_curve(const float points[10],float value)
{
 for(unsigned i=1;i<5;i++){
  enum ssx3_numeric_order low=ssx3_native_original_compare_f32(value,points[i-1]);
  if((low==SSX3_NUM_EQUAL||low==SSX3_NUM_GREATER)&&
     ssx3_native_original_compare_f32(value,points[i])==SSX3_NUM_LESS){
   float span=ssx3_native_original_sub_f32(points[i],points[i-1]);
   float difference=ssx3_native_original_sub_f32(points[i+5],points[i+4]);
   float offset=ssx3_native_original_sub_f32(value,points[i-1]);
   float scaled=ssx3_native_original_mul_div_f32(offset,difference,span);
   return ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(scaled),points[i+4]);
  }
 }
 if(ssx3_native_original_compare_f32(value,points[0])==SSX3_NUM_LESS)return ssx3_native_pc24_load_extended(points[5]);
 enum ssx3_numeric_order high=ssx3_native_original_compare_f32(value,points[4]);
 return high==SSX3_NUM_EQUAL||high==SSX3_NUM_GREATER?ssx3_native_pc24_load_extended(points[9]):0.0;
}
int ssx3_sound_player_land(struct ssx3_native_sound_context *o,struct ssx3_player *p,
 const struct ssx3_player_reset_services *s,float amount)
{
 int e=admit(o,p,s);if(e)return e;
 int active;int32_t index;struct ssx3_player *chosen=NULL;
 e=selected(p,s,&active,&index,&chosen);if(e)return e;
 if(chosen==p){
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(amount,0.0f);
  if(order==SSX3_NUM_GREATER||order==SSX3_NUM_UNORDERED){
   unsigned tier=ssx3_native_original_compare_f32(amount,0.25f)==SSX3_NUM_LESS?0u:
    ssx3_native_original_compare_f32(amount,0.65f)==SSX3_NUM_LESS?1u:2u;
   e=ssx3_sound_event_owner_group_play(&o->events,(unsigned)index,tier,0);
  }else e=ssx3_sound_event_owner_group_stop(&o->events,(unsigned)index);
  if(e)return e;
 }
 int human=p->view_icon_class&&p->animation_events_enabled;
 if(!human){
  const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
  e=views_state(s,&views,&state);if(e)return e;if(!s->module->process)return ENODATA;
  int32_t listener=-1;e=ssx3_player_speech_listener(views,p->motion.position,
   s->module->process->player.crash_sound_listener_range,&listener);if(e)return e;if(listener<0)return 0;
 }
 static const float points[10]={100.0f,300.0f,800.0f,1200.0f,2000.0f,10.0f,28.0f,34.0f,80.0f,127.0f};
 uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_sound_player_volume_curve(points,p->crash_sound_strength_740));
 int32_t volume;memcpy(&volume,&bits,4);if(volume<0)volume=0;else if(volume>=127)volume=127;
 int32_t instrument=ssx3_sound_player_surface_class(o,p)*8+(human?1:5);
 struct ssx3_audio_voice_pool *pool=o->inherited.effects.voices;
 if(!pool||!pool->actor)return ENODATA;
 e=ssx3_native_audio_actor_lock(pool->actor);if(e)return e;
 int live=ssx3_audio_voice_pool_lookup(pool,(uint32_t)o->player_landing_handle)!=NULL;
 {int unlock=ssx3_native_audio_actor_unlock(pool->actor);if(unlock)return unlock;}
 if(!live){struct ssx3_sound_monitor_outcome outcome={0};
  e=ssx3_sound_inherited_stop_monitor(&o->inherited,1,o->player_landing_handle,0.0f,&outcome);if(e)return e;}
 int pan=0;
 if(human){int present=0,error=0;
  if(!ssx3_game_services_kind0_present(o->process->services,&present,&error))return error?error:EIO;
  if(!s->module||!s->module->process)return ENODATA;
  pan=s->module->process->game_mode.selection.session==2&&!active;
 }
 struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(p);
 struct ssx3_player_animation_sound_operation *op=ssx3_player_rider_sound_operation(p);
 if(!entity||!op)return ENODATA;int32_t handle;
 e=ssx3_player_position_sound_start_range(o,p,entity,10,instrument,volume,&o->settings.values[6].effective,
  30.0f,pan,p->local_human_index,op,&handle);
 if(!e)o->player_landing_handle=handle;return e;
}
/*119A20: the exit speech uses a real stream-ready gate and two payload
 * words. Its secondary payload is the original course/mode category. */
int ssx3_sound_player_bailout_exit(struct ssx3_native_sound_context *o,struct ssx3_player *p,
 const struct ssx3_player_reset_services *s)
{
 int e=admit(o,p,s);if(e)return e;
 if(ssx3_native_float_equal(o->settings.values[4].requested,0.0f))return 0;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 e=views_state(s,&views,&state);if(e)return e;if(state&&*state!=0&&*state<10)return 0;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
 if(order!=SSX3_NUM_LESS&&order!=SSX3_NUM_UNORDERED)return 0;
 if(!p->view_icon_class||!p->animation_events_enabled){
  struct ssx3_player *chosen=NULL;e=ssx3_sound_select_player(s->players,state?*state:15,-1,&chosen);
  if(e)return e;if(chosen!=p)return 0;
 }
 e=ssx3_native_audio_actor_lock(o->settings.actor);if(e)return e;
 int ready=0;e=ssx3_sound_speech_voice_ready(&o->speech,0,&ready);
 if(!e&&ready){
  int32_t character=0,variant=0,id=0,listener=-1;
  e=ssx3_player_speech_identity(o->process->services,s->service_data,p,0,&character);
  if(!e)e=ssx3_player_speech_identity(o->process->services,s->service_data,p,1,&variant);
  uint32_t mask=!e?ssx3_player_speech_character_mask(character,variant):0;
  if(!e)e=course_id(o,s,&id);
  int32_t payload=3;
  if(!e&&id>=17&&id<=21)payload=1;
  else if(!e){int present=0;e=ssx3_game_services_kind_access(o->process->services,0,&present);
   if(!e&&(!s->module||!s->module->process))e=ENODATA;
   if(!e&&s->module->process->game_mode.selection.category==4)payload=1;
  }
  if(!e&&!s->module->process)e=ENODATA;
  if(!e)e=ssx3_player_speech_listener(views,p->motion.position,s->module->process->player.script_listener_range,&listener);
  if(!e&&listener>=0){
   /*The course getter occurs again after the range query in119AE1. */
   e=course_id(o,s,&id);
   static const uint8_t groups[22]={1,1,2,2,4,1,2,4,1,2,4,1,2,4,1,2,4,1,1,2,2,4};
   uint32_t group=(uint32_t)id<22?groups[id]:0,event=group==1?0x2088u:group==2?0x20a0u:0x20a1u;
   if(!e)e=ssx3_player_speech_identity(o->process->services,s->service_data,p,0,&character);
   struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(p);int accepted=0;
   if(!e&&!entity)e=ENODATA;
   if(!e)e=ssx3_sound_speech_register_mapping_attempt(&o->speech,0,event,entity,character,0,NULL,0,&accepted);
   if(!e&&accepted){struct ssx3_speech_request request={.event_id=UINT32_C(0x01000000)|event,.parameter_count=2};
    memcpy(&request.parameters[0],&mask,4);request.parameters[1]=payload;int queued=0;
    e=ssx3_speech_schedule_enqueue(&o->process->speech_schedule,&request,&queued);
   }
  }
 }
 int unlock=ssx3_native_audio_actor_unlock(o->settings.actor);return e?e:unlock;
}
int ssx3_sound_player_wipeout_speech(struct ssx3_native_sound_context *o,struct ssx3_player *p,
 const struct ssx3_player_reset_services *s,int32_t kind,uint8_t force)
{
 int e=admit(o,p,s);if(e)return e;
 if(ssx3_native_float_equal(o->settings.values[4].requested,0.0f))return 0;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 e=views_state(s,&views,&state);if(e)return e;
 if(state&&*state!=0&&*state<10)return 0;
 int human=p->view_icon_class&&p->animation_events_enabled;
 int32_t character=0;
 if(!human&&!force){int active=0;
  e=ssx3_player_speech_identity(o->process->services,s->service_data,p,0,&character);if(e)return e;
  e=ssx3_sound_speech_character_active(&o->speech,character,&active);if(e)return e;if(active)return 0;
 }
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
 if(order!=SSX3_NUM_LESS&&order!=SSX3_NUM_UNORDERED)return 0;
 int queued=0;e=ssx3_sound_player_queue_contains(o,3,0,&queued);if(e)return e;if(queued)return 0;
 e=ssx3_player_speech_identity(o->process->services,s->service_data,p,0,&character);if(e)return e;
 int cleared=0;e=ssx3_sound_speech_interrupt_character(&o->speech,character,&cleared);if(e)return e;
 /*116560 uses the real virtual+18 selection index, not local Human id. */
 int32_t effect=p->selection_index?15:14,instrument;
 if(effect==14){
  if(kind==0||kind==1){
   if(!o->process->random)return ENODATA;
   uint32_t n=(ssx3_game_random_next(o->process->random)&0x7fffu)*3u;
   uint32_t high=(uint32_t)(((uint64_t)n*0x20005u)>>32);
   instrument=(int32_t)((((n-high)>>1)+high)>>14)+(kind==0?3:0);
  }else{
   instrument=o->player_wipeout_cycle;uint32_t next=(uint32_t)instrument+1u;
   memcpy(&o->player_wipeout_cycle,&next,4);if(o->player_wipeout_cycle>5)o->player_wipeout_cycle=0;
  }
 }else{
  int32_t variant;e=ssx3_player_speech_identity(o->process->services,s->service_data,p,1,&variant);if(e)return e;
  static const uint8_t classes[22]={0,2,2,2,2,2,2,2,2,2,2,2,2,2,1,2,1,2,2,2,2,1};
  uint8_t group=(uint32_t)variant<22?classes[variant]:2;
  int32_t value;
  if(!group){e=ssx3_player_speech_identity(o->process->services,s->service_data,p,0,&value);if(e)return e;}
  else value=group==1?6:7;
  uint32_t bits=(uint32_t)value*2u+(kind==1);memcpy(&instrument,&bits,4);
 }
 int pan=0;
 if(human){int present=0,error=0;
  if(!ssx3_game_services_kind0_present(o->process->services,&present,&error))return error?error:EIO;
  if(!s->module||!s->module->process)return ENODATA;pan=s->module->process->game_mode.selection.session==2;
 }
 if(!s->module->process)return ENODATA;
 const struct ssx3_player_process *t=&s->module->process->player;
 __m128 square=_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_loadu_ps(p->velocity));
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
 float speed=_mm_cvtss_f32(_mm_sqrt_ps(square));
 uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_sound_player_volume_curve(t->wipeout_sound_curve,speed));
 int32_t volume;memcpy(&volume,&bits,4);if(volume<0)volume=0;else if(volume>=127)volume=127;
 /*108BE0(4,character) points to that character's gain when below10. */
 e=ssx3_player_speech_identity(o->process->services,s->service_data,p,0,&character);if(e)return e;
 if(character<0)return ERANGE;
 float *gain=character<10?&o->settings.effect_gains[character]:&o->settings.values[4].effective;
 struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(p);
 struct ssx3_player_animation_sound_operation *op=ssx3_player_rider_sound_operation(p);
 if(!entity||!op)return ENODATA;int32_t handle;
 e=ssx3_player_position_sound_start_character(o,p,entity,effect,instrument,volume,gain,character,
  t->wipeout_sound_range[human?0:1],pan,p->local_human_index,op,&handle);if(e)return e;
 /*11985A reads the live periodic clock after FF870 returns. */
 e=ssx3_native_audio_actor_lock(o->inherited.clock.actor);if(e)return e;
 bits=o->inherited.clock.ticks+50u;int32_t deadline;memcpy(&deadline,&bits,4);
 e=ssx3_native_audio_actor_unlock(o->inherited.clock.actor);if(e)return e;
 return ssx3_sound_player_queue_add(o,3,handle,deadline,0,0);
}

/*117640 selects the first actual Player's grunt class and attaches both
 *authored banks through FDBC0. Their real effect slots own file/bank lifetime. */
int ssx3_sound_player_grunt_banks(struct ssx3_native_sound_context *o,
 const struct ssx3_player_reset_services *s,int *loaded_count)
{
 if(!o||!s||!loaded_count||!s->players)return EINVAL;*loaded_count=0;
 if(o->player_grunt_error)return o->player_grunt_error;
 if(!s->players->constructed||s->players->player_count<1||!s->players->players[0])return ENODATA;
 struct ssx3_player *p=s->players->players[0];int e=admit(o,p,s);
 if(e==EPERM&&s->module&&ssx3_gameplay_prefix_is_worker(s->module)&&
    s->module->process&&o->process->callbacks==s->module->process->callbacks)
  e=o->process->published!=o||o->source_stopped||o->process->retiring?EBUSY:0;
 if(e)return e;
 if(!o->files||!o->music.live_priority)return ENODATA;
 int32_t variant,character;
 e=ssx3_player_speech_identity(o->process->services,s->service_data,p,1,&variant);if(e)goto failed;
 if(variant==0){e=ssx3_player_speech_identity(o->process->services,s->service_data,p,0,&character);if(e)goto failed;}
 else character=(variant==14||variant==16||variant==21)?6:7;
 static const char *const paths[10]={
  "data/audio/GRNT_mob.bnk","data/audio/GRNT_kao.bnk","data/audio/GRNT_ari.bnk",
  "data/audio/GRNT_mac.bnk","data/audio/GRNT_zoe.bnk","data/audio/GRNT_grf.bnk",
  "data/audio/GRNT_eli.bnk","data/audio/GRNT_nat.bnk","data/audio/GRNT_psy.bnk","data/audio/GRNT_vig.bnk"};
 const char *first=(uint32_t)character<10?paths[character]:"data/audio/GRNT_none.bnk";
 int loaded=0,error=0;
 error=ssx3_sound_loader_load_effect_file(&o->inherited.loader,&o->inherited.effects,o->files,14,first,*o->music.live_priority,0,1,&loaded);
 if(error){e=error;goto failed;}
 *loaded_count+=loaded;
 error=ssx3_sound_loader_load_effect_file(&o->inherited.loader,&o->inherited.effects,o->files,15,"data/audio/GRNT_AI.bnk",*o->music.live_priority,0,1,&loaded);
 if(error){e=error;goto failed;}
 *loaded_count+=loaded;return 0;
failed:o->player_grunt_error=e;return e;
}

/*112630/112940 retain744/748 independently. Their authored volume curve
 *is exactly the five-point127 curve also used by112410. */
int ssx3_sound_player_loop_begin(struct ssx3_native_sound_context *o,struct ssx3_player *p,
 const struct ssx3_player_reset_services *s,unsigned slot)
{
 int e=admit(o,p,s);if(e)return e;if(slot>=2)return EINVAL;
 if(p->loop_sound[slot]>=0)return 0;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 e=views_state(s,&views,&state);if(e)return e;
 if(!p->view_icon_class||!p->animation_events_enabled){
  if(!s->module||!s->module->process)return ENODATA;
  int32_t listener=-1;e=ssx3_player_speech_listener(views,p->motion.position,s->module->process->player.crash_sound_listener_range,&listener);if(e)return e;if(listener<0)return 0;
 }
 uint32_t bits=ssx3_native_pc24_integer_low_word(crash_volume(p->crash_sound_strength_740));int32_t volume;memcpy(&volume,&bits,4);
 if(volume<0)volume=0;else if(volume>=127)volume=127;
 int pan=0;
 if(p->view_icon_class&&p->animation_events_enabled){
  int present;e=ssx3_game_services_kind_access(o->process->services,0,&present);if(e)return e;
  if(!s->module||!s->module->process)return ENODATA;
  pan=s->module->process->game_mode.selection.session==2&&!(state&&*state!=0&&*state<10);
 }
 struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(p);
 struct ssx3_player_animation_sound_operation *operation=ssx3_player_rider_sound_operation(p);
 if(!entity||!operation)return ENODATA;
 int32_t handle=-1;e=ssx3_player_position_sound_start_loop(o,p,entity,slot?52:51,volume,
  &o->settings.values[5].effective,pan,p->local_human_index,operation,&handle);if(e)return e;
 p->loop_sound[slot]=handle;return 0;
}
int ssx3_sound_player_loop_end(struct ssx3_native_sound_context *o,struct ssx3_player *p,
 const struct ssx3_player_reset_services *s,unsigned slot)
{
 int e=admit(o,p,s);if(e)return e;if(slot>=2)return EINVAL;
 if(p->loop_sound[slot]<0)return 0;
 struct ssx3_sound_monitor_outcome outcome={0};
 e=ssx3_sound_inherited_stop_monitor(&o->inherited,1,p->loop_sound[slot],0.75f,&outcome);
 if(!e||outcome.backend_completed)p->loop_sound[slot]=-1;
 return e;
}
/*113BA0: real bank cue, both Player loop retirements, shared-special
 *reference and selected-Player stat reset, in source order. */
int ssx3_sound_player_recovery(struct ssx3_native_sound_context *o,struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 int e=admit(o,p,s);if(e)return e;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 if(p->view_icon_class&&p->animation_events_enabled){
  e=views_state(s,&views,&state);if(e)return e;
  if(!(state&&*state!=0&&*state<10)){e=ssx3_sound_player_recovery_cue(o);if(e)return e;}
 }
 e=ssx3_sound_player_loop_end(o,p,s,0);if(!e)e=ssx3_sound_player_loop_end(o,p,s,1);if(e)return e;
 if(o->player_special.count>0){e=ssx3_sound_player_special_end(o,&o->player_special,p);if(e)return e;}
 e=views_state(s,&views,&state);if(e)return e;
 struct ssx3_player *chosen=NULL;e=ssx3_sound_select_player(s->players,state?*state:15,-1,&chosen);if(e)return e;
 return chosen==p?reset_statistics(o,p,s):0;
}

/*11A190: selected-Player gate, actual1195C0 grunt and optional2077 speech. */
int ssx3_sound_player_collision_reaction(struct ssx3_native_sound_context *o,struct ssx3_player *p,
 const struct ssx3_player_reset_services *s,uint8_t speech)
{
 int e=admit(o,p,s);if(e)return e;
 if(ssx3_native_float_equal(o->settings.values[4].requested,0.0f))return 0;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 e=views_state(s,&views,&state);if(e)return e;if(state&&*state!=0&&*state<10)return 0;
 if(!p->view_icon_class||!p->animation_events_enabled){struct ssx3_player *chosen=NULL;
  e=ssx3_sound_select_player(s->players,state?*state:15,-1,&chosen);if(e)return e;if(chosen!=p)return 0;
 }
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
 if(order!=SSX3_NUM_LESS&&order!=SSX3_NUM_UNORDERED)return 0;
 e=ssx3_native_audio_actor_lock(o->settings.actor);if(e)return e;
 int ready=0;e=ssx3_sound_speech_voice_ready(&o->speech,0,&ready);
 {int unlock=ssx3_native_audio_actor_unlock(o->settings.actor);if(!e)e=unlock;}
 if(e||!ready)return e;
 if(!s->module||!s->module->process)return ENODATA;
 int32_t listener=-1;e=ssx3_player_speech_listener(views,p->motion.position,s->module->process->player.script_listener_range,&listener);
 if(e||listener<0)return e;
 e=ssx3_sound_player_wipeout_speech(o,p,s,2,0);if(e)return e;
 if(!speech||!p->view_icon_class||!p->animation_events_enabled)return 0;
 int32_t character=0,variant=0;
 e=ssx3_player_speech_identity(o->process->services,s->service_data,p,0,&character);
 if(!e)e=ssx3_player_speech_identity(o->process->services,s->service_data,p,1,&variant);
 if(e)return e;
 uint32_t mask=ssx3_player_speech_character_mask(character,variant);
 e=ssx3_player_speech_identity(o->process->services,s->service_data,p,0,&character);if(e)return e;
 struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(p);if(!entity)return ENODATA;
 e=ssx3_native_audio_actor_lock(o->settings.actor);if(e)return e;
 int accepted=0;e=ssx3_sound_speech_register_mapping_attempt(&o->speech,0,0x2077u,entity,character,0,NULL,0,&accepted);
 if(!e&&accepted){struct ssx3_speech_request request={.event_id=UINT32_C(0x01002077),.parameter_count=1};
  memcpy(&request.parameters[0],&mask,4);int queued=0;e=ssx3_speech_schedule_enqueue(&o->process->speech_schedule,&request,&queued);}
 {int unlock=ssx3_native_audio_actor_unlock(o->settings.actor);if(!e)e=unlock;}
 return e;
}
