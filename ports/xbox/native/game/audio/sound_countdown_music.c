#include "audio/sound_countdown_music.h"
#include "audio/sound_process.h"
#include "audio/sound_context.h"
#include "audio/sound_spatial.h"
#include "audio/frontend_sequence.h"
#include "audio/sound_sequence.h"
#include "services/game_process_context.h"
#include "gameplay/gameplay_owner.h"
#include "replay/replay_owner.h"
#include "gameplay/gameplay_sound_view.h"
#include "services/game_services.h"
#include "player/player_manager.h"
#include "player/player_owner.h"
#include "player/player_reset.h"
#include "player/player_service_scale.h"
#include "frontend/ui_engine.h"
#include "frontend/ui_context_lookup.h"
#include "frontend/fe_ui_context.h"
#include "services/renderer_numeric.h"
#include "services/process_callbacks.h"
#include "audio/music_voice.h"
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <string.h>

/* 10CE20. Each Source visit obtains kind0 before reading event/course. */
static int selection_category(struct ssx3_native_sound_context *o,int32_t *category)
{
 struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();
 if(!p||!category)return ENODEV;int present=0,e=ssx3_game_services_kind_access(o->process->services,0,&present);
 if(e)return e;if(!present)return ENODATA;
 int event=p->game_mode.selection.event,course=p->game_mode.selection.course;
 if((event>=6&&event<=8)||(course>=0&&course<=4))*category=0;
 else if((event>=9&&event<=11)||(course>=5&&course<=7))*category=1;
 else if(course>=8&&course<=10)*category=2;
 else if(course>=11&&course<=13)*category=3;
 else *category=4;return 0;
}
/* 103260(1,category) scans the real song mask cyclically; an empty eligible
 * set is the original nonterminating loop, not a successful empty choice. */
static int next_song(struct ssx3_native_sound_context *o,int filtered,int category)
{
 size_t count=o->music.count;if(!count||count>64)return ELOOP;
 int32_t pos=o->music.current_song;
 for(size_t i=0;i<count;i++){
  ++pos;if(pos<0||(size_t)pos>=count)pos=0;o->music.current_song=pos;
  if(!(o->playlist_current&(UINT64_C(1)<<(unsigned)pos)))continue;
  if(filtered&&o->playlist_category_count[category]&&!o->music.entries[pos].categories[category])continue;
  return 0;
 }
 return ELOOP;
}
static int event_five(struct ssx3_native_gameplay_state *g,int *consumed)
{
 *consumed=0;if(!g||!g->ui)return ENODATA;
 struct ssx3_ui_context *hud=ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"));
 if(!hud){*consumed=1;return 0;}if(!hud->ops||!hud->ops->context_event)return ENOTSUP;
 int32_t result=0;int error=0;int ok=hud->ops->context_event(hud,5,0,&result,&error);*consumed=1;
 return ok?0:(error?error:EIO);
}
int ssx3_sound_gameplay_choose_song(struct ssx3_native_sound_context *o,
 struct ssx3_sound_song_choice *op,int *completed)
{
 if(!o||!op||!completed||!o->process||!o->process->random||!o->process->callbacks)return EINVAL;
 *completed=0;if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(o->process->published!=o||o->source_stopped||o->process->retiring||o->process->closing)return EBUSY;
 if(op->error)return op->error;
 if(!op->stage){
  op->previous=o->gameplay_music_previous_song;
  uint32_t r=ssx3_game_random_next(o->process->random)&0x7fffu;
  o->music.current_song=(int32_t)((r*(uint32_t)o->music.frontend_count)/32767u);op->stage=1;
 }
 if(op->stage==1){
  uint32_t r=ssx3_game_random_next(o->process->random)&0x7fffu;
  op->remaining=1u+(r*10u)/32767u;op->stage=2;
 }
 int e=0;
 if(op->stage==2){
  while(op->remaining){int32_t category=0;e=selection_category(o,&category);if(e)return op->error=e;
   e=next_song(o,1,category);if(e)return op->error=e;--op->remaining;}
  op->stage=3;
 }
 if(op->stage==3&&op->previous==o->music.current_song){
  int32_t category=0;e=selection_category(o,&category);if(e)return op->error=e;
  e=next_song(o,1,category);if(e)return op->error=e;
  if(op->previous==o->music.current_song){e=next_song(o,0,0);if(e)return op->error=e;}
 }
 memset(op,0,sizeof *op);*completed=1;return 0;
}
static int release_loans(struct ssx3_native_sound_context *o)
{
 struct ssx3_player_manager *m=o->countdown_one.manager;
 if(!m||!m->sound_start_borrowers)return EINVAL;
 int e=ssx3_native_sound_context_release_player(o);if(e)return e;
 --m->sound_start_borrowers;o->countdown_one.manager=NULL;return 0;
}
int ssx3_sound_countdown_music_pending(const struct ssx3_native_sound_context *o,unsigned startup,int32_t selection,unsigned program)
{return o&&o->countdown_one.stage&&o->countdown_one.startup==startup&&o->countdown_one.selection==selection&&o->countdown_one.requested_program==program&&o->countdown_one.pending&&!o->countdown_one.error&&!o->countdown_one.cancel.cleanup_error;}
static int music_common(struct ssx3_native_sound_context *o,int startup,int32_t selection,unsigned program,const void *caller,int *completed)
{
 if(!o||!caller||!completed||!o->process||!o->process->callbacks)return EINVAL;*completed=0;
 if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(o->countdown_one.stage&&o->countdown_one.caller!=caller)return EBUSY;
 if(o->countdown_one.stage&&o->countdown_one.startup==(unsigned)startup&&o->countdown_one.selection==selection&&o->countdown_one.requested_program==program)o->countdown_one.pending=0;
 if(o->process->published!=o||o->source_stopped||o->process->retiring||o->process->closing)return EBUSY;
 if(o->script_music.consuming&&startup!=2&&startup!=4&&startup!=5)return EBUSY;
 struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();
 if(!p||!p->gameplay||!p->gameplay->players||!p->gameplay->replay||program>4)return ENOTSUP;
 struct ssx3_player_manager *m=p->gameplay->players;
 if(m->populated_init.stage)return EBUSY;
 if(!o->countdown_one.stage){
  if(!o->process->random||m->sound_start_borrowers==UINT_MAX)return EOVERFLOW;
  int e=ssx3_native_sound_context_acquire_player(o);if(e)return e;
  ++m->sound_start_borrowers;o->countdown_one.manager=m;o->countdown_one.previous_song=o->gameplay_music_previous_song;
  o->countdown_one.caller=caller;o->countdown_one.startup=(unsigned)startup;o->countdown_one.selection=selection;o->countdown_one.requested_program=program;
  o->countdown_one.named_peak=program;o->countdown_one.stage=(startup==3||startup==5||startup==7)?6:startup>=2?5:1;
 }
 if(o->countdown_one.abort_stage)return EBUSY;
 if(o->countdown_one.manager!=m||o->countdown_one.startup!=(unsigned)startup||o->countdown_one.selection!=selection||o->countdown_one.requested_program!=program)return EBUSY;
 if(o->countdown_one.error||o->countdown_one.cancel.cleanup_error)return o->countdown_one.error?o->countdown_one.error:o->countdown_one.cancel.cleanup_error;
 o->countdown_one.pending=0;int e=0,native=0;
 if(o->countdown_one.stage==1){
  uint32_t r=ssx3_game_random_next(o->process->random)&0x7fffu;
  uint32_t product=r*(uint32_t)o->music.frontend_count;
  o->music.current_song=(int32_t)(product/32767u);o->countdown_one.stage=2;
 }
 if(o->countdown_one.stage==2){
  uint32_t r=ssx3_game_random_next(o->process->random)&0x7fffu;
  o->countdown_one.remaining=1u+(r*10u)/32767u;o->countdown_one.stage=3;
 }
 if(o->countdown_one.stage==3){
  while(o->countdown_one.remaining){int32_t category=0;e=selection_category(o,&category);if(e)return e;
   e=next_song(o,1,category);if(e){o->countdown_one.error=e;return e;}--o->countdown_one.remaining;}
  o->countdown_one.stage=4;
 }
 if(o->countdown_one.stage==4){
  if(o->countdown_one.previous_song==o->music.current_song){int32_t category=0;e=selection_category(o,&category);if(e)return e;
   e=next_song(o,1,category);if(e){o->countdown_one.error=e;return e;}
   if(o->countdown_one.previous_song==o->music.current_song){e=next_song(o,0,0);if(e){o->countdown_one.error=e;return e;}}}
  o->countdown_one.stage=5;
 }
 if(o->countdown_one.stage==5){
  if(startup<=2||startup==6){int32_t state=p->gameplay->replay->state;
   if(state!=0&&state<10&&!o->chartune.active)o->countdown_one.stage=startup==0?16:17;}
  if(o->countdown_one.stage==5){
   o->stream_volume_enabled=0;o->gameplay_music_marker=-1;o->gameplay_scene_music_selector_5dfc=0;o->gameplay_music_counter[0]=o->gameplay_music_counter[1]=0;
   o->countdown_one.stage=6;
  }
 }
 if(o->countdown_one.stage==6){
  int course=p->game_mode.selection.course,event=p->game_mode.selection.event;
  if(o->settings.output_mode==2&&(startup<=2||startup==4||startup==6)){
   o->countdown_one.ambient=1;
   if(!o->countdown_one.named_peak){static const uint8_t group[22]={1,1,2,2,4,1,2,4,1,2,4,1,2,4,1,2,4,1,1,2,2,4};
    int present=0;e=ssx3_game_services_kind_access(o->process->services,0,&present);if(e)return e;if(!present)return ENODATA;
    if((uint32_t)course>=23)return ERANGE;int id=p->game_mode.map_catalog.course_id[course];
    unsigned target=(uint32_t)id<22?group[id]:0;o->countdown_one.named_peak=target==1?1u:target==2?2u:3u;}
  }else if(o->settings.output_mode==2&&startup!=3&&startup!=5)return ENOTSUP;
  if(startup!=7&&!o->countdown_one.ambient&&!o->countdown_one.named_peak&&course>=17&&!(event>=6&&event<=11)){
   int present=0;e=ssx3_game_services_kind_access(o->process->services,0,&present);
   if(e)return e;if(!present)return ENODATA;
   o->countdown_one.named_peak=(course==17||course==18)?1u:(course==19||course==20)?2u:3u;
  }
  if(!o->process->scheduler||!o->process->sequence_players||!o->process->device.tick.actor)return ENODATA;
  e=ssx3_sound_context_push(&o->inherited.context);if(e)return e;
  o->countdown_one.frame_active=1;o->countdown_one.frame_depth=o->inherited.context.depth;
  o->inherited.context.volume_control[o->inherited.context.depth]=&o->settings.values[o->countdown_one.ambient?8:1].effective;
  o->countdown_one.stage=7;
 }
 if(o->countdown_one.stage==7){ /* 105260 begins with 105150 */
  int admitted=0;struct ssx3_sound_cancel_outcome stop={0};o->countdown_one.executing=1;e=ssx3_native_game_audio_stop_music_owned_outcome_continue(&o->game_audio,&o->countdown_one,&admitted,&stop);o->countdown_one.executing=0;
  if(stop.operation_error&&!o->countdown_one.error)o->countdown_one.error=stop.operation_error;
  if(stop.cleanup_error&&!o->countdown_one.cancel.cleanup_error)o->countdown_one.cancel.cleanup_error=stop.cleanup_error;
  if(admitted&&!stop.completed)o->countdown_one.stop_started=1;
  if(!stop.completed){o->countdown_one.pending=admitted&&stop.pending&&!o->countdown_one.error&&!o->countdown_one.cancel.cleanup_error;return e?e:EBUSY;}o->countdown_one.stop_started=0;o->countdown_one.stage=8;
  if(!o->countdown_one.error&&!o->countdown_one.cancel.cleanup_error)o->countdown_one.error=e;
  if(o->countdown_one.error||o->countdown_one.cancel.cleanup_error)return o->countdown_one.error?o->countdown_one.error:o->countdown_one.cancel.cleanup_error;
 }
 if(o->countdown_one.stage==8){struct ssx3_sound_context *context=&o->inherited.context;
  int32_t level=context->base_volume[context->depth];uint8_t low=(uint8_t)level;memcpy(&o->countdown_one.level,&low,1);
  e=ssx3_sound_context_scale_volume(context,*context->volume_control[context->depth]);if(e){o->countdown_one.error=e;return e;}
  o->countdown_one.stage=9;
 }
 if(o->countdown_one.stage==9){int32_t i=o->music.current_song;struct ssx3_sound_context *context=&o->inherited.context;
  if(startup==7){size_t index=0;e=ssx3_frontend_sequence_find_song(&o->music,"chartune",&index);if(e){o->countdown_one.error=e;return e;}i=(int32_t)index;o->music.current_song=i;}
  else if(o->countdown_one.named_peak){
   static const char *const names[]={NULL,"Peak1","Peak2","Peak3","pktrans"};
   static const char *const ambient[]={NULL,"Peak1Amb","Peak2Amb","Peak3Amb"};size_t index=0;
   const char *name=o->countdown_one.ambient?ambient[o->countdown_one.named_peak]:names[o->countdown_one.named_peak];
   e=ssx3_frontend_sequence_find_song(&o->music,name,&index);
   if(e){ /* 105386 publishes the failed backward search index -1. */
    o->music.current_song=-1;o->countdown_one.error=e;return e;
   }
   i=(int32_t)index;o->music.current_song=i;
  }
  if(i<0||(size_t)i>=o->music.count||!o->music.entries[i].song)return ENODATA;
  if(!o->countdown_one.constructing&&!ssx3_frontend_sequence_construct(&o->countdown_one.constructing,&o->music,o->music.entries[i].song,
    o->process->sequence_players,o->process->device.tick.actor,o->process->scheduler,&o->inherited,
    &context->current[context->depth],12,o->countdown_one.level,(o->countdown_one.ambient||startup==7)?0:1,&native)){
   o->countdown_one.error=native?native:EIO;return o->countdown_one.error;}
  /* A failed publication lock retains the already constructed owner. A
   * retry must publish that owner rather than constructing it again. */
  e=ssx3_native_audio_actor_lock(o->process->device.tick.actor);if(e)return e;
  o->music.current_sequence=o->countdown_one.constructing;o->countdown_one.constructing=NULL;o->countdown_one.stage=10;
  e=ssx3_native_audio_actor_unlock(o->process->device.tick.actor);if(e)return e;
 }
 if(o->countdown_one.stage==10){if(!ssx3_frontend_sequence_load_loop_effect(o->music.current_sequence,o->process->random,&native)){
   o->countdown_one.error=native?native:EIO;return o->countdown_one.error;}
  o->music.active_playlist=UINT32_MAX;o->music.playlist_enabled=1;o->countdown_one.stage=11;
 }
 if(o->countdown_one.stage==11){if(o->inherited.context.depth!=o->countdown_one.frame_depth)return EBUSY;
  e=ssx3_sound_context_pop(&o->inherited.context);if(e)return e;
  o->countdown_one.frame_active=0;o->countdown_one.stage=12;}
 if(o->countdown_one.stage==12&&o->countdown_one.ambient)o->countdown_one.stage=27;
 if(o->countdown_one.stage==27){if(o->music.playlist_enabled&&o->music.current_sequence){
   o->music.current_sequence->last_value=(int32_t)o->countdown_one.named_peak+100;o->music.current_sequence->flag_50=1;}
  o->stream_volume_enabled=1;if(o->music.current_sequence)o->music.current_sequence->flag_51=0;o->countdown_one.stage=28;}
 if(o->countdown_one.stage==28){if(!ssx3_native_sound_sequence_range_parameter(o->process->sequence_players,UINT32_C(0x11000001),127,&native)){
   o->countdown_one.error=native?native:EIO;return o->countdown_one.error;}o->countdown_one.stage=17;}
 if(o->countdown_one.stage==12&&(startup==3||startup==7))o->countdown_one.stage=20;
 if(o->countdown_one.stage==12&&startup==5)o->countdown_one.stage=24;
 if(o->countdown_one.stage==12){
  if(ssx3_native_original_compare_f32(o->settings.values[1].effective,0.0f)==SSX3_NUM_GREATER){int consumed=0;
   e=event_five(p->gameplay,&consumed);if(consumed)o->countdown_one.stage=13;
   if(e){o->countdown_one.error=e;return e;}if(!consumed)return EBUSY;
  }else o->countdown_one.stage=13;
 }
 if(o->countdown_one.stage==13){int32_t i=o->music.current_song;
  if(o->countdown_one.named_peak){
   o->music.current_sequence->last_value=(int32_t)o->countdown_one.named_peak;
   o->music.current_sequence->flag_51=1;
   o->countdown_one.stage=18;
  }else{
   o->gameplay_music_previous_song=i;o->startgate_music_sed=o->music.entries[i].song->sed_value;
   o->music.current_sequence->flag_51=1;o->countdown_one.stage=14;
  }
 }
 if(o->countdown_one.stage==14){ /* 10E470(0) */
  if(o->music.playlist_enabled&&o->music.active_playlist!=(uint32_t)selection){int32_t result=0;int done=0;
   int ok=ssx3_frontend_sequence_select_attempt(o->music.current_sequence,selection,0,&result,&done,&native);
   if(done)o->music.active_playlist=(uint32_t)selection;
   if(!ok){o->countdown_one.error=native?native:EIO;return o->countdown_one.error;}if(!done)return EBUSY;}
  o->countdown_one.stage=15;
 }
 if(o->countdown_one.stage==15){ /* 10BFF0(-1) / 109A10 before +5E40 clear. */
  struct ssx3_player *player=NULL;const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
  e=ssx3_native_gameplay_sound_view(p->gameplay,&views,&state);if(e)return e;(void)views;
  e=ssx3_sound_select_player(m,state?*state:15,-1,&player);if(e)return e;if(!player)return ENODATA;
  struct ssx3_player_reset_services reset={0};e=ssx3_player_manager_course_reset_inputs(m,&reset);if(e)return e;
  int present=0,level=0;e=ssx3_game_services_kind_access(o->process->services,3,&present);if(e)return e;
  e=ssx3_player_service_level(reset.characters,reset.service_data,(unsigned)player->selection_index,&level);if(e)return e;
  o->player_state_5e40=0;o->countdown_one.stage=startup?17:16;
 }
 if(o->countdown_one.stage==16){ /* 104650 -> 1037F0 */
  if(o->music.current_sequence&&!ssx3_frontend_sequence_pause(o->music.current_sequence,1,&native)){
   o->countdown_one.error=native?native:EIO;return o->countdown_one.error;}
  o->countdown_one.stage=17;
 }
 if(o->countdown_one.stage==18){ /* 10DD9C: vtable selection 12. */
  if(o->music.playlist_enabled&&o->music.active_playlist!=12){int32_t result=0;int done=0;
   int ok=ssx3_frontend_sequence_select_attempt(o->music.current_sequence,12,0,&result,&done,&native);
   if(done)o->music.active_playlist=12;
   if(!ok){o->countdown_one.error=native?native:EIO;return o->countdown_one.error;}if(!done)return EBUSY;
  }
  o->countdown_one.stage=19;
 }
 if(o->countdown_one.stage==19){ /* 103050(127) -> 18A810. */
  if(!ssx3_native_sound_sequence_range_parameter(o->process->sequence_players,UINT32_C(0x11000001),127,&native)){
   o->countdown_one.error=native?native:EIO;return o->countdown_one.error;}
  o->countdown_one.stage=startup?17:16;
 }
 if(o->countdown_one.stage==20){
  if(o->music.playlist_enabled&&o->music.current_sequence)o->music.current_sequence->last_value=startup==7?201:401;
  o->countdown_one.stage=21;
 }
 if(o->countdown_one.stage==21){
  if(o->music.playlist_enabled&&o->music.active_playlist!=(uint32_t)selection){int32_t result=0;int done=0;
   if(!ssx3_frontend_sequence_select_attempt(o->music.current_sequence,selection,0,&result,&done,&native)){
    if(done)o->music.active_playlist=(uint32_t)selection;
    o->countdown_one.error=native?native:EIO;return o->countdown_one.error;
   }
   if(!done)return EBUSY;o->music.active_playlist=(uint32_t)selection;
  }
  if(startup==7&&o->music.playlist_enabled&&o->music.current_sequence)o->music.current_sequence->selection_blocked=1;
  o->countdown_one.stage=22;
 }
 if(o->countdown_one.stage==22){
  if(!ssx3_native_sound_sequence_range_parameter(o->process->sequence_players,UINT32_C(0x11000001),127,&native)){
   o->countdown_one.error=native?native:EIO;return o->countdown_one.error;
  }
  o->countdown_one.stage=startup==7?17:23;
 }
 if(o->countdown_one.stage==23){
  if(o->music.current_sequence&&!ssx3_frontend_sequence_pause(o->music.current_sequence,1,&native)){
   o->countdown_one.error=native?native:EIO;return o->countdown_one.error;
  }
  o->countdown_one.stage=17;
 }
 if(o->countdown_one.stage==24){
  if(o->music.playlist_enabled&&o->music.current_sequence)o->music.current_sequence->last_value=(int32_t)program;
  o->countdown_one.stage=25;
 }
 if(o->countdown_one.stage==25){
  if(o->music.playlist_enabled&&o->music.active_playlist!=12){int32_t result=0;int done=0;
   if(!ssx3_frontend_sequence_select_attempt(o->music.current_sequence,12,0,&result,&done,&native)){
    if(done)o->music.active_playlist=12;o->countdown_one.error=native?native:EIO;return o->countdown_one.error;
   }
   if(!done)return EBUSY;o->music.active_playlist=12;
  }
  o->countdown_one.stage=26;
 }
 if(o->countdown_one.stage==26){
  if(!ssx3_native_sound_sequence_range_parameter(o->process->sequence_players,UINT32_C(0x11000001),127,&native)){
   o->countdown_one.error=native?native:EIO;return o->countdown_one.error;
  }
  o->countdown_one.stage=17;
 }
 if(o->countdown_one.stage==17){e=release_loans(o);if(e)return e;
  memset(&o->countdown_one,0,sizeof o->countdown_one);*completed=1;}
 return 0;
}
int ssx3_sound_countdown_music_one(struct ssx3_native_sound_context *o,int *completed)
{return music_common(o,0,0,0,o,completed);}
int ssx3_sound_gameplay_start_music(struct ssx3_native_sound_context *o,int32_t selection,int *completed)
{return music_common(o,1,selection,0,o,completed);}
/* 10DBA0-only: preserve the current selected song, without RNG or pause. */
int ssx3_sound_gameplay_load_current_music(struct ssx3_native_sound_context *o,int32_t selection,int *completed)
{return music_common(o,2,selection,0,o,completed);}
int ssx3_sound_gameplay_load_ambient(struct ssx3_native_sound_context *o,unsigned program,int *completed)
{
 if(!o||program<1||program>2)return EINVAL;if(o->settings.output_mode!=2)return ENOTSUP;
 return music_common(o,6,0,program,o,completed);
}
int ssx3_sound_gameplay_load_peak(struct ssx3_native_sound_context *o,unsigned program,int *completed)
{
 if(program<1||program>3)return EINVAL;
 return music_common(o,4,12,program,o,completed);
}
int ssx3_sound_gameplay_load_program(struct ssx3_native_sound_context *o,unsigned program,int32_t selection,int *completed)
{
 if(program<1||program>4)return EINVAL;
 return music_common(o,program==4?3:5,selection,program,o,completed);
}
int ssx3_sound_countdown_music_owned_continue(struct ssx3_native_sound_context *o,unsigned startup,int32_t selection,unsigned program,const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!retained||!out)return EINVAL;*retained=0;*out=(struct ssx3_sound_cancel_outcome){0};if(!o||!caller)return EINVAL;
 *retained=o->countdown_one.stage&&o->countdown_one.caller==caller;
 if(*retained){out->operation_error=o->countdown_one.error;out->cleanup_error=o->countdown_one.cancel.cleanup_error;}
 if(o->countdown_one.stage&&!*retained)return EBUSY;
 if(!o->process||!o->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 int completed=0,e=music_common(o,(int)startup,selection,program,caller,&completed);
 *retained=o->countdown_one.stage&&o->countdown_one.caller==caller;
 if(*retained){out->operation_error=o->countdown_one.error;out->cleanup_error=o->countdown_one.cancel.cleanup_error;
  if(o->countdown_one.startup==startup&&o->countdown_one.selection==selection&&o->countdown_one.requested_program==program)
   out->pending=o->countdown_one.pending&&!out->operation_error&&!out->cleanup_error;}
 out->completed=completed;return e;
}
int ssx3_sound_countdown_music_one_owned_continue(struct ssx3_native_sound_context *o,const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out)
{return ssx3_sound_countdown_music_owned_continue(o,0,0,0,caller,retained,out);}
int ssx3_sound_gameplay_load_peak_owned_continue(struct ssx3_native_sound_context *o,unsigned program,const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out)
{if(program<1||program>3)return EINVAL;return ssx3_sound_countdown_music_owned_continue(o,4,12,program,caller,retained,out);}
int ssx3_sound_gameplay_load_program_owned_continue(struct ssx3_native_sound_context *o,unsigned program,int32_t selection,const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out)
{if(program<1||program>4)return EINVAL;return ssx3_sound_countdown_music_owned_continue(o,program==4?3:5,selection,program,caller,retained,out);}
int ssx3_sound_countdown_music_one_owned_abort_continue(struct ssx3_native_sound_context *o,const void *caller,struct ssx3_sound_cancel_outcome *out)
{
 if(!o||!caller||!out||!o->process||!o->process->callbacks)return EINVAL;memset(out,0,sizeof *out);
 if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(!o->countdown_one.stage||o->countdown_one.caller!=caller){out->completed=1;return 0;}
 struct ssx3_sound_countdown_music *c=&o->countdown_one;
 if(!c->abort_stage){c->abort_stage=1;c->cancel.operation_error=c->error;}
 int e=0;struct ssx3_sound_cancel_outcome child={0};
 if(c->abort_stage==1){
  if(c->constructing){e=ssx3_frontend_sequence_close_continue(&c->constructing,&child);
   if(child.operation_error&&!c->cancel.operation_error)c->cancel.operation_error=child.operation_error;
   if(child.cleanup_error&&!c->cancel.cleanup_error)c->cancel.cleanup_error=child.cleanup_error;
   if(!child.completed){*out=c->cancel;out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}}
  c->abort_stage=2;
 }
 if(c->abort_stage==2){
  if(c->frame_active){if(o->inherited.context.depth!=c->frame_depth){*out=c->cancel;return EBUSY;}
   e=ssx3_sound_context_pop(&o->inherited.context);if(e){*out=c->cancel;return e;}c->frame_active=0;}
  c->abort_stage=3;
 }
 if(c->abort_stage==3){
  if(c->stop_started){c->executing=1;e=ssx3_native_game_audio_stop_music_owned_abort_continue(&o->game_audio,c,&child);c->executing=0;
   if(child.operation_error&&!c->cancel.operation_error)c->cancel.operation_error=child.operation_error;
   if(child.cleanup_error&&!c->cancel.cleanup_error)c->cancel.cleanup_error=child.cleanup_error;
   if(!child.completed){*out=c->cancel;out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}c->stop_started=0;}
  c->abort_stage=4;
 }
 e=release_loans(o);if(e){*out=c->cancel;return e;}
 *out=c->cancel;out->completed=1;memset(c,0,sizeof *c);return out->cleanup_error;
}
int ssx3_sound_countdown_music_one_abort_continue(struct ssx3_native_sound_context *o,struct ssx3_sound_cancel_outcome *out)
{return ssx3_sound_countdown_music_one_owned_abort_continue(o,o,out);}
int ssx3_sound_countdown_music_one_abort(struct ssx3_native_sound_context *o,int *completed)
{
 if(!completed)return EINVAL;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_sound_countdown_music_one_abort_continue(o,&out);*completed=(int)out.completed;
 return out.completed&&out.operation_error?out.operation_error:e;
}

int ssx3_sound_gameplay_load_chartune(struct ssx3_native_sound_context *o,int32_t selection,int *completed)
{return music_common(o,7,selection,0,o,completed);}
