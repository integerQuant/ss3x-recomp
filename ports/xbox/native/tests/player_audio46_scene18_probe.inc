#include "native_sound_script_music.h"
#include "native_sound_gameplay_events.h"
#include "native_sound_speech.h"
#include "native_audio_stream_registry.h"
#include "native_sound_spatial.h"
#include "native_gameplay_sound_view.h"

struct audio46_scene18_watch {int timer[2],retired[2],speech_handle,speech_pcm,speech_retired,music_handle,music_pcm,chosen,suppressed;uint32_t prior_music_handle;int32_t remaining[2];struct ssx3_sound_clock_entry published[2];struct ssx3_native_music_song *chosen_song;};
static int audio46_scene18_mode(struct player_speech_fixture *f,const struct ssx3_game_mode_selection *saved,int free_ride)
{
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_game_services_owner *services=g->process->frontend->services;
 struct ssx3_game_mode_process *mode=&g->process->game_mode;int native=0,accepted=0,e;
 int category=free_ride?4:saved->category,event=free_ride?12:saved->event;
 if(!ssx3_game_services_mode_session(services,saved->session,&native))return native?native:EIO;
 if(!ssx3_game_services_mode_category(services,category,&accepted,&native)||!accepted)return native?native:ENODATA;
 if(!ssx3_game_services_mode_event(services,event,&accepted,&native)||(free_ride&&!accepted))return native?native:ENODATA;
 if(!ssx3_game_services_mode_course(services,saved->course,&native))return native?native:EIO;
 if(!free_ride){if(!ssx3_game_services_mode_variant(services,saved->variant,&accepted,&native)||!accepted)return native?native:ENODATA;
  ssx3_game_mode_selection_set_base(&mode->selection,saved->base);}
 if(!ssx3_game_services_restore_active_selection_snapshot(services,&native))return native?native:EIO;
 if(free_ride)e=ssx3_game_mode_select_handler2(mode,services,f->inputs.characters,f->inputs.service_data);
 else e=ssx3_game_mode_select_handler0(mode,event,g->players,services,f->inputs.characters,f->inputs.service_data);
 if(e)return e;int32_t handler=-1;e=ssx3_game_mode_selected_handler(mode,&handler);if(e)return e;
 if(handler!=(free_ride?2:0)||mode->selection.course!=saved->course)return ENODATA;
 return 0;
}
static int audio46_scene18_observe(struct player_speech_fixture *f,struct audio46_scene18_watch *w)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_sound_clock *clock=&s->inherited.clock;
 int e=ssx3_native_audio_actor_lock(clock->actor);if(e)return e;
 for(unsigned i=0;i<48;i++){
  struct ssx3_sound_clock_entry *q=&clock->entries[i];int kind=ssx3_sound_gameplay_scene18_timer(s,q)?0:ssx3_sound_script_music_scene18_timer(s,q)?1:-1;
  if(kind<0)continue;
  if(w->timer[kind]<0){w->timer[kind]=(int)i;w->remaining[kind]=q->remaining;w->published[kind]=*q;if(kind==0){w->chosen=q->payload[1];int32_t index=s->music.current_song;if(index<0||(size_t)index>=s->music.count||!s->music.entries[index].song){e=ENODATA;break;}w->chosen_song=s->music.entries[index].song;if(w->chosen_song->sed_value!=w->chosen){e=EIO;break;}}}
  else {const struct ssx3_sound_clock_entry *first=&w->published[kind];
   if(w->retired[kind]||w->timer[kind]!=(int)i||q->selector!=first->selector||q->callback!=first->callback||q->target!=first->target||q->payload_owner!=first->payload_owner||q->payload_release!=first->payload_release||memcmp(q->payload,first->payload,sizeof q->payload)||q->remaining>w->remaining[kind]){e=EIO;break;}
   w->remaining[kind]=q->remaining;}
 }
 for(unsigned i=0;!e&&i<2;i++)if(w->timer[i]>=0&&!w->retired[i]){
  struct ssx3_sound_clock_entry *q=&clock->entries[w->timer[i]];
  int match=i?ssx3_sound_script_music_scene18_timer(s,q):ssx3_sound_gameplay_scene18_timer(s,q);
  if(!match)w->retired[i]=1;
 }
 if(!e&&w->retired[0]){struct ssx3_native_music_voice_gain_snapshot v={0};int q=ssx3_sound_speech_first_category_gain(&s->speech,10,&v);
  if(!q&&v.playing&&v.amplitude>0.0f&&isfinite(v.decoded_sample)&&v.decoded_sample!=0.0f){if(w->speech_handle<0)w->speech_handle=(int32_t)v.handle;if((uint32_t)w->speech_handle==v.handle)w->speech_pcm=1;}
  if(w->speech_pcm){struct ssx3_native_music_voice *old=ssx3_native_music_voice_lookup_locked(clock->actor,(uint32_t)w->speech_handle);
   if(!old)w->speech_retired=1;else{struct ssx3_native_music_voice_gain_snapshot state={0};
    int x=ssx3_native_music_voice_gain_snapshot(old,&state);if(x)e=x;else if(!state.playing)w->speech_retired=1;}}
  if(q&&q!=ENODATA&&q!=EBUSY)e=q;
 }
 if(!e&&w->retired[1]&&s->music.current_sequence&&s->music.current_sequence->song&&
    s->music.current_sequence->song==w->chosen_song&&!s->spatial_music_flag_5e2d&&!s->script_music.consuming){int32_t low=-1;
  int q=ssx3_native_sound_sequence_primary_stream(s->process->sequence_players,&low);
  if(!q){struct ssx3_native_music_voice_gain_snapshot v={0};q=ssx3_audio_stream_live_gain(s->process->device.stream_registry,low,&v);
   if(!q&&v.handle!=w->prior_music_handle&&v.playing&&v.amplitude>0.0f&&isfinite(v.decoded_sample)&&v.decoded_sample!=0.0f){w->music_handle=(int32_t)v.handle;w->music_pcm=1;}}
  if(q&&q!=ENODATA&&q!=EBUSY)e=q;
 }
 int unlock=ssx3_native_audio_actor_unlock(clock->actor);return e?e:unlock;
}
static int audio46_scene18_selected(struct player_speech_fixture *f,struct ssx3_player **selected,struct ssx3_sound_spatial_value *value)
{
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *replay=NULL;int e=ssx3_native_gameplay_sound_view(&f->game,&views,&replay);if(e)return e;(void)views;
 e=ssx3_sound_select_player(f->game.players,replay?*replay:15,-1,selected);if(e)return e;
 if(!*selected||(*selected)->manager_owner!=f->game.players||(*selected)->local_human_index<0||(*selected)->local_human_index>1)return ENODATA;
 return ssx3_sound_gameplay_query_value(f->sound,(unsigned)(*selected)->local_human_index,value);
}
#include "player_audio46_scene_independent_probe.inc"
#include "player_audio46_ambient_probe.inc"
static int audio46_scene18_repeat(struct player_speech_fixture *f,struct audio46_scene18_watch *w)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_player *selected=NULL;struct ssx3_sound_spatial_value before={0},after={0};
 int e=audio46_scene18_selected(f,&selected,&before);if(e)return e;
 if(before.first[0]!=0||before.second[0]!=18||s->gameplay_marker_5e4c!=18)return ENODATA;
 struct ssx3_sound_clock *clock=&s->inherited.clock;struct ssx3_sound_clock_entry entries[48];
 e=ssx3_native_audio_actor_lock(clock->actor);if(e)return e;
 if(clock->dispatch_depth||s->scene18.stage){int x=ssx3_native_audio_actor_unlock(clock->actor);return x?x:EAGAIN;}
 memcpy(entries,clock->entries,sizeof entries);uint32_t ticks=clock->ticks;unsigned retries=s->scene18_retry_timers;
 int consumed=0;e=ssx3_sound_gameplay_query_player(s,selected,&consumed);
 if(!e&&!consumed)e=EBUSY;
 if(!e){e=ssx3_sound_gameplay_query_value(s,(unsigned)selected->local_human_index,&after);
  if(!e&&(after.first[0]!=0||after.second[0]!=18||s->gameplay_marker_5e4c!=18||ticks!=clock->ticks||retries!=s->scene18_retry_timers))e=EIO;}
 for(unsigned i=0;!e&&i<48;i++){const struct ssx3_sound_clock_entry *x=&entries[i],*y=&clock->entries[i];
  if(x->active!=y->active||x->selector!=y->selector||x->remaining!=y->remaining||x->callback_pending!=y->callback_pending||
     x->callback!=y->callback||x->target!=y->target||x->payload_owner!=y->payload_owner||x->payload_release!=y->payload_release||
     memcmp(x->payload,y->payload,sizeof x->payload))e=EIO;}
 int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!e)e=unlock;
 if(e||!consumed){int first=e?e:EBUSY;unsigned stage=0,index=0;struct ssx3_sound_spatial_value ignored={0};
  if(!ssx3_sound_gameplay_query_snapshot(s,&stage,&index,&ignored)){int abort=ssx3_sound_gameplay_query_player_abort(s);
   if(!ssx3_sound_gameplay_query_snapshot(s,&stage,&index,&ignored))fprintf(stderr,"AUDIO46_SCENE18_REPEAT_RETAINED first=%d abort=%d stage=%u player=%u\n",first,abort,stage,index);}
  return first;}
 ++w->suppressed;
 fprintf(stderr,"AUDIO46_SCENE18_REPEAT selected_local=%d kind=%d value=%d pending=%u retry=%u unchanged_clock=1\n",selected->local_human_index,after.first[0],after.second[0],s->spatial_music_pending_5e2c,retries);
 return 0;
}
#include "player_audio46_challenge_cancel_probe.inc"
static int audio46_scene18_probe(struct player_speech_fixture *f)
{
 const char *markers=getenv("SSX3_NATIVE_TEST_AUDIO46_MARKERS");if(markers&&!strcmp(markers,"1")){
  struct ssx3_player *selected=NULL;struct ssx3_sound_spatial_value value={0};int e=audio46_scene18_selected(f,&selected,&value);
  return e?e:audio46_scene_marker_probe(f,selected);
 }
 const char *ambient=getenv("SSX3_NATIVE_TEST_AUDIO46_AMBIENT");if(ambient&&!strcmp(ambient,"1"))return audio46_ambient_probe(f);
 const char *challenge=getenv("SSX3_NATIVE_TEST_AUDIO46_CHALLENGE_CANCEL");if(challenge&&!strcmp(challenge,"1"))return audio46_challenge_cancel_probe(f);
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_player_manager *m=g->players;struct ssx3_native_sound_context *s=f->sound;
 struct ssx3_game_mode_selection saved=g->process->game_mode.selection;int e=0,changed=0,completed=0;unsigned frames=0,current_cycle=0;
 struct audio46_scene18_watch watch[2]={ {.timer={-1,-1},.speech_handle=-1,.music_handle=-1,.chosen=-1}, {.timer={-1,-1},.speech_handle=-1,.music_handle=-1,.chosen=-1} };
 const char *stage="admission";uint32_t extra_voice=0;int extra_seen=0;
 if(saved.session!=1||saved.category!=3||saved.event!=1||saved.course!=0||g->state_service.current!=4||m->state!=5||!s->gameplay_queries)return ENODATA;
 int active=0;e=ssx3_sound_speech_character_active(&s->speech,10,&active);if(e||active)return e?e:EBUSY;
 changed=1;stage="original Free Ride selection";e=audio46_scene18_mode(f,&saved,1);if(e)goto done;
 fprintf(stderr,"AUDIO46_CUE104_INPUT_READY real_uinput scene18_FreeRide_method_boundary use_game_controls\n");fflush(stderr);
 uint32_t tick=atomic_load(&s->process->callbacks->elapsed_ticks);
 for(unsigned cycle=0;cycle<2;cycle++){
  current_cycle=cycle;double deadline=active_draw_time()+45.0;struct audio46_scene18_watch *w=&watch[cycle];
  int audio_tail=0;unsigned cycle_frames=0;uint32_t frozen_tick=0;int32_t frozen_state_ticks=0;float frozen_position[4]={0};
  {int32_t low=-1;int x=ssx3_native_sound_sequence_primary_stream(s->process->sequence_players,&low);if(!x){struct ssx3_native_music_voice_gain_snapshot v={0};x=ssx3_audio_stream_live_gain(s->process->device.stream_registry,low,&v);if(!x)w->prior_music_handle=v.handle;}if(x&&x!=ENODATA&&x!=EBUSY){e=x;goto done;}}
  while(!(w->timer[0]>=0&&w->timer[1]>=0&&w->retired[0]&&w->retired[1]&&w->speech_pcm&&w->speech_retired&&w->music_pcm&&w->suppressed)){
   stage="scene18 observe";e=audio46_scene18_observe(f,w);if(e)goto done;
   if(!audio_tail&&cycle_frames){struct ssx3_player *selected=NULL;struct ssx3_sound_spatial_value q={0};
    stage="actual selected Player entry";e=audio46_scene18_selected(f,&selected,&q);if(e)goto done;
    if(q.first[0]==0&&q.second[0]==18&&s->gameplay_marker_5e4c==18){
     if(!m->humans[0]||m->frame.active){e=EBUSY;goto done;}
     frozen_tick=m->tick;frozen_state_ticks=m->state_ticks;memcpy(frozen_position,m->humans[0]->motion.position,sizeof frozen_position);
     audio_tail=1;fprintf(stderr,"AUDIO46_SCENE18_AUDIO_TAIL cycle=%u manager_frames=%u selected_local=%d kind=%d value=%d marker=%d pending=%u retry=%u real_audio_callbacks\n",cycle,frames,selected->local_human_index,q.first[0],q.second[0],s->gameplay_marker_5e4c,s->spatial_music_pending_5e2c,s->scene18_retry_timers);fflush(stderr);
    }
   }
   if(audio_tail&&!w->suppressed){stage="actual selected Player repeat query";e=audio46_scene18_repeat(f,w);
    if(e==EAGAIN)e=0;else if(e)goto done;
    if(m->frame.active||m->tick!=frozen_tick||m->state_ticks!=frozen_state_ticks||!m->humans[0]||
       memcmp(frozen_position,m->humans[0]->motion.position,sizeof frozen_position)){e=EIO;goto done;}
   }
   e=active_draw_pump(f);if(e)goto done;
   uint32_t now=atomic_load(&s->process->callbacks->elapsed_ticks);
   if(now!=tick){tick=now;
    if(!audio_tail){
    if(!g->process->frontend->actions||!g->process->frontend->actions->input){e=ENODATA;goto done;}
    if(!ssx3_native_process_input_consume(g->process->frontend->actions->input)){if(active_draw_time()>deadline){e=ETIMEDOUT;goto done;}continue;}
    stage="real WScript";e=audio46_countdown_wscript(f,deadline);if(e)goto done;
    stage="real Manager frame";completed=0;do{e=ssx3_player_manager_frame(m,&completed);if(e==EBUSY&&!m->frame.error&&!completed)e=active_draw_pump(f);else break;}while(!completed&&active_draw_time()<deadline);
    if(e||!completed){if(!e)e=ETIMEDOUT;goto done;}++frames;++cycle_frames;
    if(m->state!=5||g->state_service.current!=4){e=ENODATA;goto done;}
    }else if(m->frame.active||m->tick!=frozen_tick||m->state_ticks!=frozen_state_ticks||!m->humans[0]||
      memcmp(frozen_position,m->humans[0]->motion.position,sizeof frozen_position)){e=EIO;goto done;}
    stage="real Sound frame";do{e=ssx3_native_sound_context_update_initial(s);if(e==EBUSY&&s->source_update_active)e=active_draw_pump(f);else break;}while(s->source_update_active&&active_draw_time()<deadline);
    if(e||s->source_update_active){if(!e)e=ETIMEDOUT;goto done;}
    if(!audio_tail&&frames%30u==0){struct ssx3_player *p=m->humans[0];fprintf(stderr,"AUDIO46_CUE104_PROGRESS frames=%u intensity=%g reserve=%g mode=%d submode=%d score=%g height=%g vertical=%g\n",frames,(double)p->effect_intensity_35c,(double)p->effect_scalar_364,p->physics.mode,p->physics.submode,(double)p->metrics->trick.score,(double)p->motion.position[2],(double)p->velocity[2]);}
   }
   if(active_draw_time()>deadline){e=ETIMEDOUT;goto done;}
   struct timespec pause={.tv_nsec=1000000};if(nanosleep(&pause,NULL)){e=errno;goto done;}
  }
  if(cycle==1){const char *choice=getenv("SSX3_NATIVE_TEST_AUDIO46_SCENE_INDEPENDENT");if(choice&&!strcmp(choice,"1")){stage="authored scene independent methods";e=audio46_scene_independent_probe(f,&extra_voice);if(e)goto done;extra_seen=1;}}
  stage="real music sequence retirement";e=audio46_music_stop(f);if(e)goto done;
  {int x=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(x){e=x;goto done;}
   struct ssx3_native_music_voice *old=ssx3_native_music_voice_lookup_locked(s->inherited.clock.actor,(uint32_t)w->music_handle);
   if(old){struct ssx3_native_music_voice_gain_snapshot state={0};x=ssx3_native_music_voice_gain_snapshot(old,&state);if(!x&&state.playing)x=EBUSY;}
   if(!x&&cycle==1&&extra_seen){struct ssx3_native_music_voice *extra=ssx3_native_music_voice_lookup_locked(s->inherited.clock.actor,extra_voice);
    if(extra){struct ssx3_native_music_voice_gain_snapshot state={0};x=ssx3_native_music_voice_gain_snapshot(extra,&state);if(!x&&state.playing)x=EBUSY;}}
   int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(!x)x=unlock;if(x){e=x;goto done;}}
  fprintf(stderr,"AUDIO46_SCENE18_CYCLE cycle=%u timers=%d/%d speech=%d music=%d nonzero_PCM_voices_callbacks_retired actual_Manager_entry_audio_method_tail_10F2C0_10E970\n",cycle,w->timer[0],w->timer[1],w->speech_handle,w->music_handle);
  if(!cycle){stage="real Sound 116060";e=player_state3_sound_retire(f);if(e)goto done;
   stage="retire query owners";e=ssx3_sound_gameplay_queries_close(s);if(e)goto done;
   stage="restore Source startup selection";e=audio46_scene18_mode(f,&saved,0);if(e)goto done;
   stage="real 10C110 reconstruction";e=player_state3_sound_startup(f);if(e)goto done;
   stage="real Free Ride reentry";e=audio46_scene18_mode(f,&saved,1);if(e)goto done;
   if(m->frame.active||m->tick!=frozen_tick||m->state_ticks!=frozen_state_ticks||!m->humans[0]||
      memcmp(frozen_position,m->humans[0]->motion.position,sizeof frozen_position)){e=EIO;goto done;}
  }
 }
 if(watch[0].speech_handle==watch[1].speech_handle||watch[0].music_handle==watch[1].music_handle){e=EIO;goto done;}
 stage="complete final Manager WScript events";e=audio46_countdown_wscript(f,active_draw_time()+10.0);if(e)goto done;
done:
 if(e){struct ssx3_player *selected=NULL;struct ssx3_sound_spatial_value q={0};int x=audio46_scene18_selected(f,&selected,&q);
  fprintf(stderr,"AUDIO46_SCENE18_ENTRY_FAILURE selected_error=%d selected_local=%d query=%d/%d marker=%d pending=%u retry=%u scene=%u/%u/%d\n",x,selected?selected->local_human_index:-1,q.first[0],q.second[0],s->gameplay_marker_5e4c,s->spatial_music_pending_5e2c,s->scene18_retry_timers,s->scene18.stage,s->scene18.retry,s->scene18.error);}
 if(e)fprintf(stderr,"AUDIO46_SCENE18_FAILURE_OWNER manager=%u/%u/%u/%d Sound=%u/%u/%d events=%u/%d/%d callback3=%u/%u/%u snapshot=%u scene=%u/%u/%d/%d speech=%u/%u/%u actor_lost=%u\n",
  m->frame.active,m->frame.phase,m->frame.index,m->frame.error,s->source_update_active,s->source_update_phase,s->gameplay_frame_error,
  s->gameplay_events.stage,s->gameplay_events.error,s->gameplay_events.callback_error,s->gameplay_events.callback3_phase,
  s->gameplay_events.callback3_group_reserved,s->gameplay_events.callback3_retire_phase,s->gameplay_events.snapshot_ready,
  s->scene18.stage,s->scene18.pending,s->scene18.error,s->scene18_latched_error,s->speech.update_in_progress,s->speech.play_in_progress,s->speech.retirement_in_progress,s->speech.actor_lost);
 if(m->frame.active){int x=ssx3_player_manager_frame_abort(m);if(!e)e=x;if(m->frame.active)return e?e:EBUSY;}
 if(e&&changed){int retired=0,x=0;double deadline=active_draw_time()+30.0;
  while(!retired){x=ssx3_native_sound_context_retire_gameplay(s,&retired);if(retired)break;
   if(x&&x!=EBUSY)break;x=active_draw_pump(f);if(x||active_draw_time()>deadline)break;}
  if(!retired){fprintf(stderr,"AUDIO46_SCENE18_RETAINED cleanup=%d first=%d phase=%u error=%d\n",x,e,s->gameplay_retire.stage,s->gameplay_retire.error);return e;}
 }
 if(changed){int x=audio46_scene18_mode(f,&saved,0);if(!e)e=x;}
 if(e)fprintf(stderr,"AUDIO46_SCENE18_STOP stage=%s error=%d cycle=%u frames=%u timers=%d/%d retired=%d/%d speech=%d/%d/%d music=%d/%d marker=%d pending=%u\n",stage,e,current_cycle,frames,watch[current_cycle].timer[0],watch[current_cycle].timer[1],watch[current_cycle].retired[0],watch[current_cycle].retired[1],watch[current_cycle].speech_handle,watch[current_cycle].speech_pcm,watch[current_cycle].speech_retired,watch[current_cycle].music_handle,watch[current_cycle].music_pcm,s->gameplay_marker_5e4c,s->spatial_music_pending_5e2c);
 else fprintf(stderr,"AUDIO46_SCENE18_PASS authentic_FreeRide_two_10C110_lifetimes 1500_2000_callbacks speech_music_nonzero_PCM_retired real_Manager_entry_audio_method_tail_State4\n");
 return e;
}
