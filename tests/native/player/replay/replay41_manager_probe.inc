#include "replay/player_manager_replay.h"
#include "player/effects/effect_process.h"

struct replay41_manager_cleanup {
 struct shared_fixture *scope;
 struct ssx3_replay_frame baseline,after,short_frame,view;
 struct replay41_submodes_cleanup effects[2];
 struct ssx3_player_track_state tracks[2];
 unsigned track_saved;
 struct ssx3_player_effect_setting *setting;
 float setting_target[19],setting_previous_x,setting_previous_y;
 int32_t current_phase,previous_phase;
 const char *state_name;
 unsigned setting_saved,phase_saved;
 int baseline_valid;
};
static int replay41_manager_retire(void *payload)
{
 struct replay41_manager_cleanup *c=payload;struct player_speech_fixture *f=c->scope->f;
 int e=ssx3_replay_frame_close(&c->view);if(e)return e;
 if(c->baseline_valid){ssx3_replay_frame_rewind_read(&c->baseline);
  e=ssx3_player_manager_replay_restore(f->game.players,&c->baseline,f->reset.renderer,f->reset.effects);if(e)return e;c->baseline_valid=0;}
 if(c->setting_saved){memcpy(c->setting->target,c->setting_target,sizeof c->setting_target);
  c->setting->previous_x=c->setting_previous_x;c->setting->previous_y=c->setting_previous_y;c->setting_saved=0;}
 if(c->phase_saved){f->game.players->current_phase=c->current_phase;f->game.players->previous_phase=c->previous_phase;
  f->game.players->state_name=c->state_name;c->phase_saved=0;}
 for(unsigned i=0;i<2;i++){e=replay41_submodes_retire(&c->effects[i]);if(e)return e;}
 for(unsigned i=0;i<c->track_saved;i++)f->game.players->humans[i]->track=c->tracks[i];
 c->track_saved=0;
 e=ssx3_replay_frame_close(&c->short_frame);if(e)return e;
 e=ssx3_replay_frame_close(&c->after);if(e)return e;
 e=ssx3_replay_frame_close(&c->baseline);if(e)return e;
 free(c);return 0;
}
static int player_replay41_manager_probe(struct shared_fixture *s)
{
 if(!s||!s->f||!s->banks||s->body_payload||s->body_retire)return EINVAL;
 struct player_speech_fixture *f=s->f;struct ssx3_player_manager *m=f->game.players;
 if(!m||m->human_count!=2||!m->humans[0]||!m->humans[1]||!f->game.effect_settings)return ENODATA;
 if((uint32_t)m->state-1u>=7u)return ENOTSUP;
 struct replay41_manager_cleanup *c=calloc(1,sizeof *c);if(!c)return ENOMEM;
 c->scope=s;s->body_payload=c;s->body_retire=replay41_manager_retire;int e=0;
 #define RM41(x) do{if(!(x)){e=EIO;fprintf(stderr,"REPLAY41_MANAGER_STOP line=%d stage=%s error=%d\n",__LINE__,s->stage,e);goto out;}}while(0)
 s->stage="Replay41 actual manager snapshot";
 c->current_phase=m->current_phase;c->previous_phase=m->previous_phase;c->state_name=m->state_name;c->phase_saved=1;
 c->setting=f->game.effect_settings->records[0].settings[8];
 RM41(c->setting&&c->setting->kind==12);
 memcpy(c->setting_target,c->setting->target,sizeof c->setting_target);
 c->setting_previous_x=c->setting->previous_x;c->setting_previous_y=c->setting->previous_y;c->setting_saved=1;
 const struct ssx3_player_track_data *paths=&f->game.process->ai_paths.data;
 for(unsigned i=0;i<2;i++){
  c->tracks[i]=m->humans[i]->track;c->track_saved=i+1;
  e=ssx3_player_reset_track(m->humans[i],paths,&f->game.process->player,0);if(e)goto out;
  int primary=0,secondary=0;
  for(size_t j=0;j<paths->primary_count;j++)if(m->humans[i]->track.other_path==&paths->primary[j])primary=1;
  for(size_t j=0;j<paths->secondary_count;j++)if(m->humans[i]->track.course_path==&paths->secondary[j])secondary=1;
  if(!primary||!secondary){e=ENOTSUP;goto out;}
  e=replay41_submodes_preserve_player(s,&c->effects[i],m->humans[i]);if(e)goto out;
 }
 e=ssx3_replay_frame_allocate(&c->baseline,0x14000);if(e)goto out;
 e=ssx3_replay_frame_allocate(&c->after,0x14000);if(e)goto out;
 e=ssx3_replay_frame_allocate(&c->short_frame,35);if(e)goto out;
 RM41(ssx3_player_manager_replay_write(m,&c->short_frame)==ENOSPC&&c->short_frame.bytes==0);
 e=ssx3_player_manager_replay_write(m,&c->baseline);if(e)goto out;c->baseline_valid=1;
 RM41(c->baseline.bytes>36+1824&&c->baseline.bytes<=0x14000);
 const unsigned char *globals=c->baseline.payload+c->baseline.bytes-1824;
 for(unsigned i=0;i<6;i++){
  struct ssx3_player_effect_setting *q=f->game.effect_settings->records[i].settings[8];
  RM41(q&&q->kind==12);
  for(unsigned call=0;call<2;call++)for(unsigned j=0;j<19;j++){
   const unsigned char *entry=globals+i*304+call*152+j*8;
   RM41(!memcmp(entry,&q->current[j],4)&&!memcmp(entry+4,&q->elapsed,4));
  }
 }
 unsigned global_changed=0,setting_supported=0;
 for(unsigned cycle=0;cycle<2;cycle++){
  s->stage="Replay41 actual manager mutation and restore";
  ssx3_player_manager_set_state(m,m->state==1?2:1);
  ssx3_player_channels_toggle_stance(m->humans[0]->channels);
  uint32_t automatic_bits=0xc7c34f80u;float automatic;memcpy(&automatic,&automatic_bits,4);
  int setting_error=ssx3_player_effect_setting_update(c->setting,m->humans[0]->surface_contact_position[0],m->humans[0]->surface_contact_position[1],automatic);
  if(setting_error&&setting_error!=ENOTSUP){e=setting_error;goto out;}
  if(!setting_error)setting_supported=1;
  e=ssx3_replay_frame_rewind_write(&c->after);if(e)goto out;
  e=ssx3_player_manager_replay_write(m,&c->after);if(e)goto out;
  RM41(c->after.bytes==c->baseline.bytes&&memcmp(c->after.payload,c->baseline.payload,36));
  RM41(memcmp(c->after.payload+36,c->baseline.payload+36,c->baseline.bytes-36-1824));
  if(!setting_error&&memcmp(c->after.payload+c->after.bytes-1824,globals,304))global_changed=1;
  e=ssx3_replay_frame_bind_native(&c->view,&c->baseline,c->baseline.payload,c->baseline.bytes-1);if(e)goto out;
  RM41(ssx3_player_manager_replay_restore(m,&c->view,f->reset.renderer,f->reset.effects)==ENODATA&&c->view.read_cursor==c->view.payload+c->baseline.bytes-4);
  RM41(ssx3_replay_frame_rewind_write(&c->baseline)==EBUSY);
  e=ssx3_replay_frame_close(&c->view);if(e)goto out;
  ssx3_replay_frame_rewind_read(&c->baseline);e=ssx3_player_manager_replay_restore(m,&c->baseline,f->reset.renderer,f->reset.effects);if(e)goto out;
  e=ssx3_replay_frame_rewind_write(&c->after);if(e)goto out;
  e=ssx3_player_manager_replay_write(m,&c->after);if(e)goto out;
  RM41(c->after.bytes==c->baseline.bytes&&!memcmp(c->after.payload,c->baseline.payload,c->baseline.bytes));
 }
 fprintf(stderr,"REPLAY41_MANAGER_PASS actual_two_Humans setting_supported=%u global_changed=%u partial_restore_recovery reuse=2 bytes=%u\n",setting_supported,global_changed,c->baseline.bytes);
out:
 if(e)shared_fixture_fail(s,e);
 {int x=s->body_retire(s->body_payload);if(!x){s->body_retire=NULL;s->body_payload=NULL;}if(!e)e=x;}
 #undef RM41
 return e;
}
