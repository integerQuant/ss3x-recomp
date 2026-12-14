#include "scripts/player/player_script.h"
#include "scripts/player/target.h"
#include "player/speech/speech_identity.h"
#include "player/speech/speech_listener.h"
#include "player/speech/speech_parameters.h"
#include "audio/speech/player_entity.h"
#include "audio/process/sound_process.h"
#include "audio/speech/speech.h"
#include "audio/speech/schedule.h"
#include "services/process/game_process_context.h"
#include "gameplay/session/sound_view.h"
#include "services/game/game_services.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "scripts/runtime/script_runtime.h"
#include "scripts/runtime/script_scope.h"
#include "scripts/runtime/script_pulse_value.h"
#include "services/numeric/renderer_numeric.h"
#include "audio/music/voice.h"
#include "services/process/process_callbacks.h"
#include <errno.h>
#include <stddef.h>
#include <string.h>
static int acquire_kind0(struct ssx3_player_script *o)
{int present=0,error=0;return ssx3_game_services_kind0_present(o->services,&present,&error)?0:error?error:EIO;}
static int identity(struct ssx3_player_script *o,const struct ssx3_player *p,int variant,int32_t *out)
{return ssx3_player_speech_identity(o->services,o->service_data,p,variant,out);}
static int mask(struct ssx3_player_script *o,const struct ssx3_player *p,int other,uint32_t *out)
{
 int32_t character,variant;int e=identity(o,p,0,&character);if(e)return e;
 e=identity(o,p,1,&variant);if(e)return e;
 *out=other?ssx3_player_speech_other_character_mask(character,variant):ssx3_player_speech_character_mask(character,variant);return 0;
}
static int send_mapping(struct ssx3_player_script *o,struct ssx3_native_sound_context *sound,
 struct ssx3_player *speaker,int32_t character,int32_t event,int *accepted)
{
 struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(speaker);if(!entity)return ENODATA;
 int e=ssx3_native_audio_actor_lock(sound->settings.actor);if(e)return e;
 e=ssx3_sound_speech_register_mapping_attempt(&sound->speech,0,event,entity,character,0,NULL,0,accepted);
 int unlock=ssx3_native_audio_actor_unlock(sound->settings.actor);return e?e:unlock;
}
static int enqueue(struct ssx3_native_sound_context *sound,uint32_t event,const int32_t *params,size_t count)
{
 struct ssx3_speech_request request={.event_id=UINT32_C(0x01000000)|event,.parameter_count=count};
 for(size_t i=0;i<count;i++)request.parameters[i]=params[i];
 int e=ssx3_native_audio_actor_lock(sound->settings.actor);if(e)return e;
 int queued=0;e=ssx3_speech_schedule_enqueue(&sound->process->speech_schedule,&request,&queued);
 int unlock=ssx3_native_audio_actor_unlock(sound->settings.actor);return e?e:unlock;
}
static int pre_gate(struct ssx3_native_sound_context *sound,
 struct ssx3_native_game_process_context **process,const struct ssx3_native_game_view_layout **views,int *admitted)
{
 *admitted=0;if(ssx3_native_float_equal(0.0f,sound->settings.values[4].requested))return 0;
 struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();if(!p)return ENODEV;
 const int32_t *state=NULL;*views=NULL;
 if(p->gameplay){int e=ssx3_native_gameplay_sound_view(p->gameplay,views,&state);if(e)return e;}
 if(state&&*state!=0&&*state<10)return 0;
 *process=p;*admitted=1;return 0;
}
static int listener(struct ssx3_player_script *o,const struct ssx3_native_game_view_layout *views,
 struct ssx3_player *speaker,int *admitted)
{
 if(!views||!speaker||!o->speech_listener_range)return ENODATA;int32_t index;
 int e=ssx3_player_speech_listener(views,speaker->motion.position,*o->speech_listener_range,&index);
 if(e)return e;*admitted=index>=0;return 0;
}
static int primary(struct ssx3_player_script *o,struct ssx3_native_sound_context *sound,struct ssx3_player *speaker)
{
 struct ssx3_native_game_process_context *process=NULL;const struct ssx3_native_game_view_layout *views=NULL;
 int admitted=0,e=pre_gate(sound,&process,&views,&admitted);if(e||!admitted)return e;
 e=listener(o,views,speaker,&admitted);if(e||!admitted)return e;
 int32_t character;e=identity(o,speaker,0,&character);if(e)return e;
 int accepted=0;e=send_mapping(o,sound,speaker,character,0x20b9,&accepted);if(e||!accepted)return e;
 uint32_t speaker_mask;e=mask(o,speaker,0,&speaker_mask);if(e)return e;
 e=acquire_kind0(o);if(e)return e;
 struct ssx3_game_mode_process *mode=&process->game_mode;int32_t course_id=0,rank=0;
 if(mode->selection.session==2){
  e=acquire_kind0(o);if(e)return e;int32_t course=mode->selection.course;
  if(course<0||course>=23)return ERANGE;course_id=mode->map_catalog.course_id[course];rank=ssx3_player_speech_rank(speaker);
 }
 uint32_t ranking=ssx3_player_speech_ranking_mask(mode->selection.session,mode->selection.category,course_id,rank,mode->ranks[0]);
 e=acquire_kind0(o);if(e)return e;
 uint32_t argument=1;
 if(ranking!=1){e=acquire_kind0(o);if(e)return e;
  argument=(mode->selection.event!=4&&mode->selection.event!=5&&mode->selection.session!=2&&(ranking==2||ranking==4))?4:2;}
 int32_t params[2];memcpy(&params[0],&speaker_mask,4);memcpy(&params[1],&argument,4);return enqueue(sound,0x20b9,params,2);
}
static int paired(struct ssx3_player_script *o,struct ssx3_native_sound_context *sound,
 struct ssx3_player *speaker,struct ssx3_player *other,int kind)
{
 struct ssx3_native_game_process_context *process=NULL;const struct ssx3_native_game_view_layout *views=NULL;
 int admitted=0,e=pre_gate(sound,&process,&views,&admitted);if(e||!admitted)return e;
 (void)process;
 if(kind==0){
  e=acquire_kind0(o);if(e)return e;
  if(!speaker){if(o->players&&o->players->player_count>1)speaker=o->players->players[1];else return ENODATA;}
  if(!other){if(o->players&&o->players->player_count>0)other=o->players->players[0];else return ENODATA;}
 }
 e=listener(o,views,speaker,&admitted);if(e||!admitted)return e;
 int32_t character;e=identity(o,speaker,0,&character);if(e)return e;
 int accepted=0;e=send_mapping(o,sound,speaker,character,kind?0x20d4:0x20d3,&accepted);if(e||!accepted)return e;
 uint32_t a,b;e=mask(o,speaker,0,&a);if(e)return e;if(!other)return ENODATA;e=mask(o,other,1,&b);if(e)return e;
 int32_t params[3];memcpy(&params[0],&a,4);memcpy(&params[1],&b,4);params[2]=4;
 return enqueue(sound,kind?0x20d4:0x20d3,params,kind?2:3);
}
int ssx3_player_script_event_update(struct ssx3_native_script_handler *handler,struct ssx3_native_script_scope *scope,float time,uint32_t changed,int *error)
{
 (void)time;if(!handler||!scope||!error)return 0;*error=0;
 if(!(changed&0x10u))return 1;
 struct ssx3_player_script *o=(struct ssx3_player_script *)((char *)handler - offsetof(struct ssx3_player_script,handler));
 if(o->retiring)return (*error=EBUSY),0;
 struct ssx3_native_script_value_view values[9];*error=ssx3_native_script_scope_read_values(scope,values,9);if(*error)return 0;
 if(values[2].kind!=3)return (*error=EINVAL),0;
 const struct ssx3_native_script_pulse_item *items=values[2].extra.pulses;
 if(values[2].current.count&&!items)return (*error=ENODATA),0;
 for(uint32_t i=0;i<values[2].current.count;i++){
  const struct ssx3_native_script_pulse_item *item=&items[i];int32_t event;memcpy(&event,&item->value,sizeof event);
  if(event!=102){
   struct ssx3_player *other=NULL;
   if(event>=100){
    if(!item->extra)return (*error=ENODATA),0;int8_t selector;memcpy(&selector,item->extra,1);
    const int32_t *roles=scope->task&&scope->task->context&&scope->task->context->descriptor?scope->task->context->descriptor->roles:NULL;
    *error=ssx3_player_script_target(o->players,roles,selector,&other);if(*error)return 0;
   }
   if(event==2||event==100||event==101){
    if(!o->services||!o->service_data||!o->sound_process||!o->sound_process->published)return (*error=ENODATA),0;
    struct ssx3_native_sound_context *sound=o->sound_process->published;
    if(!sound->process||!sound->process->callbacks||!sound->settings.actor||!ssx3_process_callbacks_is_actor(sound->process->callbacks))return (*error=EPERM),0;
    if(sound->source_stopped||sound->process->retiring)return (*error=EBUSY),0;
    *error=event==2?primary(o,sound,o->player):paired(o,sound,o->player,other,event-100);
   }
   if(*error)return 0;o->sound_pending=1;
  }
 }
 return 1;
}
