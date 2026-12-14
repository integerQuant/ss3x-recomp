#include "physics/sound/player_finish.h"
#include "audio/process/sound_process.h"
#include "audio/speech/speech.h"
#include "audio/speech/schedule.h"
#include "services/numeric/game_random.h"
#include "audio/speech/selection.h"
#include "services/game/game_services_data.h"
#include "gameplay/session/ordering.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "gameplay/session/owner.h"
#include "gameplay/session/sound_view.h"
#include "services/game/game_services.h"
#include "services/game/game_configuration.h"
#include "frontend/riders/character_process.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "player/speech/speech_identity.h"
#include "player/speech/speech_parameters.h"
#include "services/numeric/renderer_numeric.h"
#include "services/process/process_callbacks.h"
#include "audio/music/voice.h"
#include "player/speech/speech_listener.h"
#include "audio/speech/player_entity.h"
#include <limits.h>
#include <errno.h>
#include <string.h>

static int game(struct ssx3_native_sound_context *s,struct ssx3_native_game_process_context **g)
{
 if(!s||!s->process||!s->process->services)return EINVAL;
 *g=ssx3_native_game_process_current();
 return *g&&(*g)->frontend&&(*g)->gameplay&&(*g)->gameplay->players?0:ENODATA;
}
static uint32_t course_group(int32_t course)
{
 /* 116790's authenticated byte table. */
 static const uint8_t group[22]={1,1,2,2,4,1,2,4,1,2,4,1,2,4,1,2,4,1,1,2,2,4};
 return (uint32_t)course<22?group[course]:0;
}
static uint32_t course_mask(int32_t course,int32_t selector)
{
 static const uint32_t mask[17]={1,2,4,8,16,64,128,256,512,1024,2048,4096,8192,16384,32768,65536,131072};
 if((uint32_t)course<17)return mask[course];
 if(selector==-1)return 0;
 switch(course){
  case 17:return selector==14?1:selector==15?64:selector==16?512:0;
  case 18:return selector==14?2:selector==17?4096:0;
  case 19:return selector==14?4:selector==16?1024:selector==17?8192:0;
  case 20:return selector==14?8:selector==15?128:0;
  case 21:return selector==14?16:selector==15?256:selector==16?2048:selector==17?16384:0;
  default:return 0;
 }
}
static int live_course(struct ssx3_native_sound_context *s,struct ssx3_native_game_process_context *g,int32_t *id)
{
 int present=0,e=ssx3_game_services_kind_access(s->process->services,0,&present);if(e)return e;
 int32_t course=g->game_mode.selection.course;if((uint32_t)course>=23)return ERANGE;
 *id=g->game_mode.map_catalog.course_id[course];return 0;
}
static int cue_locked(struct ssx3_native_sound_context *s,uint32_t event,int32_t course)
{
 struct ssx3_native_game_process_context *g;int e=game(s,&g);if(e)return e;
 /* 1163C0: Replay suppresses DJ speech, then setting2 is compared to zero. */
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 e=ssx3_native_gameplay_sound_view(g->gameplay,&views,&state);if(e)return e;
 if(state&&*state!=0&&*state<10)return 0;
 if(ssx3_native_float_equal(s->settings.values[2].requested,0.0f))return 0;
 int accepted=0;e=ssx3_sound_speech_register_mapping_attempt(&s->speech,0,(int32_t)event,NULL,10,0,NULL,0,&accepted);
 if(e)return e;
 if(accepted){
  struct ssx3_game_configuration *config=NULL;int native=0;
  if(!ssx3_game_services_configuration(s->process->services,&config,&native))return native?native:EIO;
  if(!config)return ENODATA;unsigned language=(config->current.flags>>22)&7u;
  struct ssx3_speech_request request={.event_id=UINT32_C(0x01000000)|event,.parameter_count=2};
  request.parameters[0]=language==1?2:language==2?4:language==3?8:1;
  if(event==0x20ca||event==0x2102){
   struct ssx3_player_manager *m=g->gameplay->players;
   if(!m->constructed||m->player_count<=0||!m->players[0])return ENODATA;
   struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
   e=ssx3_game_services_player_state_borrow_marshaled(s->process->services,&characters,&data);if(e)return e;
   int32_t character,variant;e=ssx3_player_speech_identity(s->process->services,data,m->players[0],0,&character);if(e)return e;
   e=ssx3_player_speech_identity(s->process->services,data,m->players[0],1,&variant);if(e)return e;
   uint32_t mask=ssx3_player_speech_other_character_mask(character,variant);memcpy(&request.parameters[1],&mask,4);
   e=live_course(s,g,&course);if(e)return e;request.parameters[2]=(int32_t)course_group(course);request.parameter_count=3;
  }else if(event==0x210b){
   int present=0;e=ssx3_game_services_kind_access(s->process->services,0,&present);if(e)return e;
   struct ssx3_character_process *characters=NULL;int native_error=0;
   if(!ssx3_game_services_characters(s->process->services,&characters,&native_error))return native_error?native_error:EIO;
   if(!characters||characters->active_selections[0]>=6)return ENODATA;
   struct ssx3_game_services_data *data=NULL;
   e=ssx3_game_services_player_state_borrow_marshaled(s->process->services,&characters,&data);if(e)return e;
   int32_t slot=-1;e=ssx3_gameplay_ordering_first_selected(characters,data,&slot);if(e)return e;
   if((uint32_t)slot>=6||characters->active_selections[slot]>=6)return ERANGE;
   int ch=data->current_selections[characters->active_selections[slot]].character;
   if((uint32_t)g->game_mode.selection.course>=23)return ERANGE;
   int peak=g->game_mode.map_catalog.course_peak[g->game_mode.selection.course];
   int rival=peak==0?(ch==3?5:3):peak==1?(ch==7?4:7):peak==2?(ch==8?6:8):3;
   request.parameters[1]=(int32_t)ssx3_player_speech_other_character_mask(rival,0);
  }else if(event==0x212c)request.parameters[1]=s->finish_dj.parameter;
  else if(event==0x20e6)request.parameter_count=1;
  else if(event==0x20cf){
   request.parameter_count=4;request.parameters[1]=3;
   uint32_t low=0,high=0;
   if(course>=0&&course!=999){
    if(course<100)low=UINT32_C(1)<<((uint32_t)course&31u);
    else high=UINT32_C(1)<<(((uint32_t)course-100u)&31u);
   }
   memcpy(&request.parameters[2],&low,4);memcpy(&request.parameters[3],&high,4);
  }else if(event==0x212e||event==0x212f)request.parameters[1]=(int32_t)course_mask(course,-1);
  else if(event==0x20cc){
   int32_t selector=course;e=live_course(s,g,&course);if(e)return e;
   request.parameters[1]=(int32_t)course_mask(course,selector);
   request.parameters[2]=3;request.parameter_count=3;
  }else{
   if(course==-1){e=live_course(s,g,&course);if(e)return e;}
   request.parameters[1]=(int32_t)course_group(course);
  }
  int queued=0;e=ssx3_speech_schedule_enqueue(&s->process->speech_schedule,&request,&queued);if(e)return e;
 }
 if(event==0x212c)s->finish_dj.parameter=1;
 return 0;
}
static int cue(struct ssx3_native_sound_context *s,uint32_t event,int32_t course)
{
 if(!s||!s->settings.actor)return EINVAL;
 int e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return e;
 e=cue_locked(s,event,course);
 int unlock=ssx3_native_audio_actor_unlock(s->settings.actor);return e?e:unlock;
}
int ssx3_sound_finish_cue_20e5(struct ssx3_native_sound_context *s,struct ssx3_sound_finish_cue *op,
 int first,int second,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!s||!op||!s->process||!s->process->callbacks||!s->settings.actor)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 out->operation_error=op->operation_error;out->cleanup_error=op->cleanup_error;
 if(op->operation_error||op->cleanup_error)return op->operation_error?op->operation_error:op->cleanup_error;
 if(op->stage&&(op->first!=first||op->second!=second))return EBUSY;
 int e=0;
 if(!op->stage){
  struct ssx3_native_game_process_context *g;e=game(s,&g);if(e)return e;
  const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
  e=ssx3_native_gameplay_sound_view(g->gameplay,&views,&state);if(e)return e;
  if((state&&*state!=0&&*state<10)||ssx3_native_float_equal(s->settings.values[2].requested,0.0f)){out->completed=1;return 0;}
  op->first=first;op->second=second;op->stage=1;
 }
 if(op->stage==1){
  e=ssx3_sound_speech_reset_voice_zero_owned_continue(&s->speech,&op->reset,0,out);
  if(out->operation_error||out->cleanup_error){op->operation_error=out->operation_error;op->cleanup_error=out->cleanup_error;return op->operation_error?op->operation_error:op->cleanup_error;}
  if(!out->completed)return e?e:EBUSY;op->stage=2;
 }
 *out=(struct ssx3_sound_cancel_outcome){0};e=ssx3_native_audio_actor_lock(s->settings.actor);
 if(e){out->operation_error=e;out->completed=1;memset(op,0,sizeof *op);return e;}
 int accepted=0;e=ssx3_sound_speech_register_mapping_attempt(&s->speech,0,0x20e5,NULL,10,0,NULL,0,&accepted);
 if(!e&&accepted){
  struct ssx3_game_configuration *config=NULL;int native=0;
  if(!ssx3_game_services_configuration(s->process->services,&config,&native))e=native?native:EIO;
  if(!e&&!config)e=ENODATA;
  if(!e){unsigned language=(config->current.flags>>22)&7u;
   int32_t mask=language==1?2:language==2?4:language==3?8:1;
   s->startgate_first_speech=0;
   struct ssx3_speech_request request={.event_id=UINT32_C(0x010020e5),.parameter_count=3};
   request.parameters[0]=mask;request.parameters[1]=op->first?1:2;request.parameters[2]=op->second?2:1;
   int queued=0;e=ssx3_speech_schedule_enqueue(&s->process->speech_schedule,&request,&queued);
  }
 }
 out->operation_error=e;out->cleanup_error=ssx3_native_audio_actor_unlock(s->settings.actor);out->completed=1;
 memset(op,0,sizeof *op);return e?e:out->cleanup_error;
}
int ssx3_sound_finish_cue_abort_continue(struct ssx3_native_sound_context *s,struct ssx3_sound_finish_cue *op,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!s||!op)return EINVAL;
 struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_speech_reset_voice_zero_owned_continue(&s->speech,&op->reset,1,&child);
 if(child.operation_error&&!op->operation_error)op->operation_error=child.operation_error;
 if(child.cleanup_error&&!op->cleanup_error)op->cleanup_error=child.cleanup_error;
 out->operation_error=op->operation_error;out->cleanup_error=op->cleanup_error;
 if(child.completed){out->completed=1;memset(op,0,sizeof *op);return out->cleanup_error;}
 out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;
 return e?e:EBUSY;
}
static int ordinal(struct ssx3_native_sound_context *s,unsigned count,unsigned *out)
{
 if(!s->process->random)return ENODATA;
 uint32_t n=(ssx3_game_random_next(s->process->random)&0x7fffu)*count;
 uint32_t high=(uint32_t)(((uint64_t)n*UINT32_C(0x20005))>>32);
 *out=((((n-high)>>1)+high)>>14)+1;return 0;
}
static int dj(struct ssx3_native_sound_context *,int);
/* 1191D0 consumes the actual accumulator only when 1186B0 dispatches it. */
static int summary(struct ssx3_native_sound_context *s,int *handled)
{
 *handled=0;if(!s->finish_summary.active)return 0;
 uint8_t candidates[3]={0};unsigned count=0;s->finish_summary.active=0;
 if(s->finish_summary.perfect){
  if(!s->finish_summary.rank){candidates[0]=1;++count;}
  int32_t total;memcpy(&total,&s->finish_summary.stat120_total,4);
  if(total>=5){candidates[1]=1;++count;}
  int32_t id=s->finish_summary.course,threshold=((uint32_t)id<=7||(id>=11&&id<=13))?27:24;
  memcpy(&total,&s->finish_summary.stat10c_total,4);
  if(total>=threshold){candidates[2]=1;++count;}
 }
 s->finish_summary.perfect=0;int e=0;
 if(!count){
  int32_t t=s->finish_summary.threshold;if(!s->script_sound_active_5e14||t==23)return 0;
  *handled=1;
  if(t>=17&&t<=21)return dj(s,0);
  return cue(s,t>=14&&t<=16?0x20e9:0x20cc,t);
 }
 int32_t previous=s->finish_summary.last_type;
 if(count>1&&previous!=-1){if((uint32_t)previous>=3)return ERANGE;if(candidates[previous]){candidates[previous]=0;--count;}}
 unsigned n;e=ordinal(s,count,&n);if(e)return e;
 unsigned chosen=0;
 /* Source permits RNG's inclusive endpoint to walk beyond the candidate
  * bytes. Refuse that unbacked original read rather than change its draw. */
 for(;chosen<3;chosen++)if(candidates[chosen]&&!--n)break;
 if(chosen==3)return ENODATA;
 e=cue(s,chosen==0?0x2102:chosen==1?0x212e:0x212f,s->finish_summary.course);if(e)return e;
 s->finish_summary.last_type=(int32_t)chosen;*handled=1;return 0;
}
static int dj(struct ssx3_native_sound_context *s,int limited)
{
 int32_t selected=0;int e=0;
 if(!s->finish_dj.initialized&&!s->finish_dj.blocked){
  s->finish_dj.initialized=1;s->finish_dj.initial_pending=0;s->finish_dj.forced=3;s->finish_dj.played|=0x80;
 }else{
  int handled=0;e=summary(s,&handled);if(e||handled)return e;
  if(s->finish_dj.forced!=-1&&!s->finish_dj.blocked){selected=s->finish_dj.forced;s->finish_dj.forced=-1;}
  else{
   unsigned count=limited?5:8,available=0;
   for(unsigned i=0;i<count;i++)if(!(s->finish_dj.played&(1u<<i)))++available;
   if(!available){
    s->finish_dj.played=0;
    struct ssx3_native_game_process_context *g;e=game(s,&g);if(e)return e;
    struct ssx3_character_process *characters=NULL;int native=0;
    if(!ssx3_game_services_characters(s->process->services,&characters,&native))return native?native:EIO;
    if(!characters||characters->active_selections[0]>=6)return ENODATA;
    int32_t character=characters->selections[characters->active_selections[0]].character;
    if((uint32_t)character>=10)return ERANGE;
    int32_t course;e=live_course(s,g,&course);if(e)return e;
    uint32_t group=course_group(course);int32_t course_id=group==1?14:group==2?15:16;
    int present=0;e=ssx3_game_services_kind_access(s->process->services,13,&present);if(e)return e;
    struct ssx3_character_settings *profile=&characters->profiles[0][character];
    struct ssx3_character_score *a=ssx3_character_score_for_event(profile,course_id,4);
    struct ssx3_character_score *b=ssx3_character_score_for_event(profile,course_id,5);
    if(a&&a->selection!=-1&&b&&b->selection!=-1)s->finish_dj.played|=8;
    /* The Source restores the pre-reset count, even when bit3 was set. */
    available=count;
   }
   unsigned n;e=ordinal(s,available,&n);if(e)return e;
   for(selected=0;selected<32;selected++)if(!(s->finish_dj.played&(1u<<selected))&&!--n)break;
   if(selected==32)return ENODATA;
  }
 }
 s->finish_dj.played|=1u<<((uint32_t)selected&31u);
 static const uint16_t events[8]={0x20ca,0x20e9,0x20c8,0x210b,0x212c,0x20e7,0x20e8,0x20c9};
 if((uint32_t)selected<8){e=cue(s,events[selected],-1);if(e)return e;}
 int32_t count=0;return ssx3_sound_speech_process_pending_group_zero(&s->speech,&s->process->speech_schedule,
  &s->process->speech_banks,&ssx3_process_speech_selection_flag,&count);
}
static int paired_cue_locked(struct ssx3_native_sound_context *s,struct ssx3_native_game_process_context *g)
{
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
 int e=ssx3_native_gameplay_sound_view(g->gameplay,&views,&state);if(e)return e;
 if((state&&*state!=0&&*state<10)||ssx3_native_float_equal(s->settings.values[4].requested,0.0f))return 0;
 int present=0;e=ssx3_game_services_kind_access(s->process->services,0,&present);if(e)return e;
 struct ssx3_player_manager *m=g->gameplay->players;
 if(m->player_count<2||!m->players[0]||!m->players[1])return ENODATA;
 struct ssx3_player *speaker=m->players[1],*other=m->players[0];
 int32_t listener=-1;
 e=ssx3_player_speech_listener(views,speaker->motion.position,g->player.script_listener_range,&listener);if(e||listener<0)return e;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 e=ssx3_game_services_player_state_borrow_marshaled(s->process->services,&characters,&data);if(e)return e;
 int32_t character;e=ssx3_player_speech_identity(s->process->services,data,speaker,0,&character);if(e)return e;
 struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(speaker);if(!entity)return ENODATA;
 int accepted=0;e=ssx3_sound_speech_register_mapping_attempt(&s->speech,0,0x20d3,entity,character,0,NULL,0,&accepted);if(e||!accepted)return e;
 int32_t variant;e=ssx3_player_speech_identity(s->process->services,data,speaker,1,&variant);if(e)return e;
 uint32_t first=ssx3_player_speech_character_mask(character,variant);
 e=ssx3_player_speech_identity(s->process->services,data,other,0,&character);if(e)return e;
 e=ssx3_player_speech_identity(s->process->services,data,other,1,&variant);if(e)return e;
 uint32_t second=ssx3_player_speech_other_character_mask(character,variant);
 struct ssx3_speech_request request={.event_id=UINT32_C(0x010020d3),.parameter_count=3};
 memcpy(&request.parameters[0],&first,4);memcpy(&request.parameters[1],&second,4);request.parameters[2]=4;
 int queued=0;return ssx3_speech_schedule_enqueue(&s->process->speech_schedule,&request,&queued);
}
static int paired_cue(struct ssx3_native_sound_context *s,struct ssx3_native_game_process_context *g)
{
 int e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return e;
 e=paired_cue_locked(s,g);
 int unlock=ssx3_native_audio_actor_unlock(s->settings.actor);return e?e:unlock;
}
static int dispatch_pending(struct ssx3_native_sound_context *s)
{
 if(s->finish_dispatch.error)return s->finish_dispatch.error;
 if(s->finish_dispatch.executing||s->finish_dispatch.cancel_stage)return EBUSY;
 unsigned pending_index=14;
 if(!s->finish_dispatch.active){
  static const uint8_t order[12]={7,11,8,10,9,12,13,2,3,4,5,0};
  for(unsigned i=0;i<12;i++)if(order[i]==13?s->startgate_speech_sent:s->speech.pending_actions[order[i]]){pending_index=order[i];break;}
  if(pending_index==14&&!s->speech.pending_actions[1])return 0;
 }
 struct ssx3_native_game_process_context *g;int e=game(s,&g);if(e)return e;
 struct ssx3_player_manager *m=g->gameplay->players;
 if(!s->finish_dispatch.active){
  if(!m->constructed||m->player_count<0||m->player_count>6)return ENODATA;
  if(m->sound_start_borrowers==UINT_MAX)return EOVERFLOW;
  ++m->sound_start_borrowers;s->finish_dispatch.manager=m;s->finish_dispatch.active=1;
  s->finish_dispatch.index=pending_index;s->finish_dispatch.stage=1;
 }else if(s->finish_dispatch.manager!=m)return EBUSY;
 s->finish_dispatch.executing=1;
 if(s->finish_dispatch.stage==1){unsigned index=s->finish_dispatch.index;
  if(index!=14){
   switch(index){
    case 7:{struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_finish_cue_20e5(s,&s->finish_dispatch.cue,0,0,&child);
     if(child.operation_error||child.cleanup_error){e=child.operation_error?child.operation_error:child.cleanup_error;goto failed;}
     if(!child.completed&&(!e||e==EBUSY||e==EAGAIN)){s->finish_dispatch.executing=0;return e?e:EBUSY;}break;}
    case 11:e=cue(s,0x212b,-1);break;
    case 8:e=cue(s,0x20ba,-1);break;
    case 10:e=cue(s,0x212c,-1);break;
    case 9:e=cue(s,0x212d,-1);break;
    case 12:e=paired_cue(s,g);break;
    case 13:e=cue(s,0x20cf,s->startgate_music_sed);break;
    case 2:case 3:case 4:e=dj(s,index==4);break;
    case 5:e=cue(s,0x20cc,s->finish_dj.scene_value);break;
    case 0:e=cue(s,0x20e6,-1);break;
    default:e=EINVAL;break;
   }
   if(e)goto failed;
   if(index==13)s->startgate_speech_sent=0;else s->speech.pending_actions[index]=0;
  }
  s->finish_dispatch.stage=2;
 }
 if(s->finish_dispatch.stage==2&&s->speech.pending_actions[1]){
  s->finish_dispatch.index=1;int32_t selected=s->speech.pending_player;
  if((uint32_t)selected>=6){e=ERANGE;goto failed;}
  struct ssx3_player *p=m->players[selected];
  if(p){e=ssx3_sound_finish_player_cue(s,p);if(e)goto failed;}
  s->speech.pending_actions[1]=0;
 }
 if(!m->sound_start_borrowers){e=EINVAL;goto failed;}
 --m->sound_start_borrowers;memset(&s->finish_dispatch,0,sizeof s->finish_dispatch);return 0;
failed:s->finish_dispatch.executing=0;s->finish_dispatch.active=0;s->finish_dispatch.error=e;return e;
}
int ssx3_sound_finish_dispatch_pending(struct ssx3_native_sound_context *s)
{
 if(!s||!s->settings.actor||!s->process||!s->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->process->published!=s||s->source_stopped||s->process->retiring)return EBUSY;
 return dispatch_pending(s);
}
int ssx3_sound_finish_dispatch_cancel_continue(struct ssx3_native_sound_context *s,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!s||!s->process||!s->process->callbacks||!s->settings.actor)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 if(s->finish_dispatch.cancel_stage)*out=s->finish_dispatch.cancel;else out->operation_error=s->finish_dispatch.error;
 int e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return e;
 if(s->finish_dispatch.executing)e=EBUSY;
 else if(s->finish_dispatch.active||s->finish_dispatch.error||s->finish_dispatch.cancel_stage){
  if(!s->finish_dispatch.cancel_stage){s->finish_dispatch.cancel_stage=1;s->finish_dispatch.cancel.operation_error=s->finish_dispatch.error;}
  if(s->finish_dispatch.cancel_stage==1){struct ssx3_sound_cancel_outcome reset={0};
   e=ssx3_sound_finish_cue_abort_continue(s,&s->finish_dispatch.cue,&reset);
   if(reset.operation_error&&!s->finish_dispatch.cancel.operation_error)s->finish_dispatch.cancel.operation_error=reset.operation_error;
   if(reset.cleanup_error&&!s->finish_dispatch.cancel.cleanup_error)s->finish_dispatch.cancel.cleanup_error=reset.cleanup_error;
   if(!reset.completed)goto pending_cancel;
   struct ssx3_sound_cancel_outcome child={0};
   e=ssx3_sound_speech_abort_dispatch_continue(&s->speech,&s->process->speech_schedule,&child);
   if(child.cleanup_error&&!s->finish_dispatch.cancel.cleanup_error)s->finish_dispatch.cancel.cleanup_error=child.cleanup_error;
   if(child.completed)s->finish_dispatch.cancel_stage=2;
  }
  if(s->finish_dispatch.cancel_stage==2){
   struct ssx3_player_manager *m=s->finish_dispatch.manager;
   if(m&&!m->sound_start_borrowers)e=EINVAL;
   else {
    unsigned index=s->finish_dispatch.index;
    if(index==13)s->startgate_speech_sent=0;else if(index<13)s->speech.pending_actions[index]=0;
    if(m)--m->sound_start_borrowers;
    *out=s->finish_dispatch.cancel;out->completed=1;memset(&s->finish_dispatch,0,sizeof s->finish_dispatch);
   }
  }
  if(!out->completed)*out=s->finish_dispatch.cancel;
 }else out->completed=1;
pending_cancel:
 if(!out->completed&&s->finish_dispatch.cancel_stage)*out=s->finish_dispatch.cancel;
 int unlock=ssx3_native_audio_actor_unlock(s->settings.actor);
 if(unlock&&!out->cleanup_error)out->cleanup_error=unlock;
 if(!out->completed&&out->cleanup_error&&!s->finish_dispatch.cancel.cleanup_error)s->finish_dispatch.cancel.cleanup_error=out->cleanup_error;
 return out->completed?out->cleanup_error:e?e:unlock?unlock:EBUSY;
}
int ssx3_sound_finish_dispatch_cancel(struct ssx3_native_sound_context *s,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_sound_finish_dispatch_cancel_continue(s,&out);*completed=(int)out.completed;
 return out.completed&&out.operation_error?out.operation_error:e;
}
