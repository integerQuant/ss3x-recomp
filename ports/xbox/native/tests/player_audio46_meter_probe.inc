#include "frontend/frontend_rules.h"
#include "player/player_manager_rules.h"
#include "gameplay/rider_metrics_display.h"

static int audio46_meter_step(struct player_speech_fixture *f,uint32_t *tick)
{
 int e=active_draw_pump(f);if(e)return e;
 struct ssx3_native_sound_context *s=f->sound;
 e=atomic_load(&s->process->callbacks->error);if(e)return e;
 e=atomic_load(&s->process->device.tick.error);if(e)return e;
 uint32_t now=atomic_load(&s->process->callbacks->elapsed_ticks);
 if(!s->source_update_active&&now==*tick)return 0;
 if(!s->source_update_active){
  *tick=now;
  for(int32_t i=0;i<f->game.players->human_count;i++){
   struct ssx3_player *p=f->game.players->humans[i];if(!p||!p->metrics)return ENODATA;
   e=ssx3_rider_metrics_update_display(p->metrics,s,s->process->services);if(e)return e;
  }
 }
 e=ssx3_native_sound_context_update_initial(s);return e==EBUSY?0:e;
}

static int audio46_meter_snapshot(struct player_speech_fixture *f,int *queued,int *live,int *decoded,uint16_t pitch,int check_pitch)
{
 struct ssx3_native_sound_context *s=f->sound;
 int e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)return e;
 *queued=*live=*decoded=0;
 for(unsigned i=0;i<48;i++){
  struct ssx3_sound_clock_entry *entry=&s->inherited.clock.entries[i];
  if(!entry->active||entry->target!=s||entry->callback!=ssx3_sound_player_pitched_cue)continue;
  uint16_t offset=(uint16_t)((uint16_t)entry->payload[3]-pitch);
  uint16_t advanced=(uint16_t)(s->player_metric_pitch[0]-pitch);
  if(entry->payload_owner!=&s->settings.values[9].effective||entry->selector!=150||entry->payload[0]!=0||entry->payload[1]!=101||
     entry->payload[2]!=127||entry->payload[3]<0||entry->payload[3]>UINT16_MAX||
     (check_pitch&&(!advanced||(offset&0xffu)||offset>=advanced))){e=EIO;break;}
  ++*queued;
 }
 for(unsigned i=0;!e&&i<64;i++){
  struct ssx3_sound_bank_monitor *m=&s->inherited.monitors[i];
  if(m->mode!=1||m->instrument!=101||m->handle<0||m->bank_slot!=s->inherited.effects.states[0].bank_slot)continue;
  ++*live;
  if(m->volume_control!=&s->settings.values[9].effective){e=EIO;break;}
  struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(s->process->device.tick.pool,(uint32_t)m->handle);
  if(voice&&voice->mixer_ready&&voice->voice.codec==10&&voice->source_amplitude>0.0f&&voice->rate[0].source_position>0)
   for(unsigned j=0;j<28;j++)if(isfinite(voice->voice.channel[0].pending[j])&&voice->voice.channel[0].pending[j]!=0.0f)*decoded=1;
 }
 int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);return e?e:unlock;
}

static int audio46_meter_rules(struct player_speech_fixture *f,uint32_t enabled)
{
 struct ssx3_frontend_rules *rules=&f->game.process->frontend->frontend_rules;
 ssx3_frontend_rules_set(rules,4,enabled);
 if(ssx3_frontend_rules_get(rules,4)!=enabled)return EIO;
 for(int32_t i=0;i<f->game.players->human_count;i++){
  int e=ssx3_player_manager_apply_human_rules(f->game.players->humans[i],rules,(unsigned)i);if(e)return e;
 }
 return 0;
}

static int audio46_meter_probe(struct player_speech_fixture *f)
{
 const char *choice=getenv("SSX3_NATIVE_TEST_AUDIO46_METER");if(!choice||strcmp(choice,"1"))return 0;
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_player_manager *m=f->game.players;
 if(!f->game.process->frontend||!m||m->human_count<1||m->human_count>2||!s->inherited.effects.count)return ENODATA;
 struct ssx3_frontend_rules *rules=&f->game.process->frontend->frontend_rules;
 if(ssx3_frontend_rules_get(rules,4)||ssx3_frontend_rules_get(rules,5)||s->source_update_active)return ENODATA;
 for(int32_t i=0;i<m->human_count;i++)if(!m->humans[i]||!m->humans[i]->metrics||
    !m->humans[i]->metrics->hud||m->humans[i]->metrics->hud_count<34||
    (m->humans[i]->metrics->hud[6].kind!=52&&!m->humans[i]->metrics->hud[6].timing_initialized))return ENODATA;
 uint32_t tick=atomic_load(&s->process->callbacks->elapsed_ticks);int e=0,queued=0,live=0,decoded=0;
 const char *site="baseline";uint16_t pitch=s->player_metric_pitch[0];
 e=audio46_meter_rules(f,0);if(e)return e;
 double baseline_deadline=active_draw_time()+10.0;
 for(;;){
  e=audio46_meter_step(f,&tick);if(e)return e;
  e=audio46_meter_snapshot(f,&queued,&live,&decoded,pitch,0);if(e)return e;
  if(!queued&&!live&&!s->source_update_active&&s->player_metric_meter_5ba8[0]==0&&
     ssx3_native_float_equal(m->humans[0]->metrics->hud[6].elapsed,0.0f))break;
  if(active_draw_time()>baseline_deadline)return ETIMEDOUT;
  struct timespec pause={.tv_nsec=1000000};if(nanosleep(&pause,NULL))return errno;
 }
 for(unsigned cycle=0;cycle<2&&!e;cycle++){
  site="enable original Unlimited Boost rule";e=audio46_meter_rules(f,1);if(e)break;
  pitch=s->player_metric_pitch[0];int admitted=0,played=0,retired=0;double deadline=active_draw_time()+10.0;
  while(!e&&!retired){
   site="real HUD and ordered Sound frame";e=audio46_meter_step(f,&tick);if(e)break;
   site="pitched101 voice observation";e=audio46_meter_snapshot(f,&queued,&live,&decoded,pitch,1);if(e)break;
   if(queued){admitted=1;uint16_t advanced=(uint16_t)(s->player_metric_pitch[0]-pitch);if(!advanced||(advanced&0xffu)){e=EIO;break;}}
   if(decoded)played=1;
   if(admitted&&played&&!queued&&!live&&!s->source_update_active)retired=1;
   if(active_draw_time()>deadline){e=ETIMEDOUT;break;}
   struct timespec pause={.tv_nsec=1000000};if(nanosleep(&pause,NULL)){e=errno;break;}
  }
  if(e)break;
  fprintf(stderr,"AUDIO46_METER_CYCLE cycle=%u rule4_source_Player_rules_full32E60_full113DA0_150ms101 decoded_nonzero retired pitch=%u\n",cycle,(unsigned)pitch);
  site="restore rule and drain falling meter";e=audio46_meter_rules(f,0);if(e)break;
  deadline=active_draw_time()+10.0;
  for(;;){
   e=audio46_meter_step(f,&tick);if(e)break;
   e=audio46_meter_snapshot(f,&queued,&live,&decoded,pitch,0);if(e)break;
   if(!queued&&!live&&!s->source_update_active&&s->player_metric_meter_5ba8[0]==0&&
      ssx3_native_float_equal(m->humans[0]->metrics->hud[6].elapsed,0.0f))break;
   if(active_draw_time()>deadline){e=ETIMEDOUT;break;}
   struct timespec pause={.tv_nsec=1000000};if(nanosleep(&pause,NULL)){e=errno;break;}
  }
 }
 ssx3_frontend_rules_set(rules,4,0);
 if(e)fprintf(stderr,"AUDIO46_METER_STOP site=%s error=%d meter=%d pitch=%u queued=%d live=%d source_active=%u\n",site,e,s->player_metric_meter_5ba8[0],(unsigned)s->player_metric_pitch[0],queued,live,s->source_update_active);
 else fprintf(stderr,"AUDIO46_METER_PASS real_rule_producer_real_HUD_timing_pitched101_two_cycles_rule_restored outer_retirement_follows\n");
 return e;
}
