#include "gameplay/gameplay_replay_recording.h"
#include "gameplay/gameplay_course_input.h"
#include "services/game_services_data.h"
#include "replay/replay_frames.h"
#include "player_replay41_player_probe.inc"
#include "player_replay41_track_probe.inc"

struct replay41_cleanup {
 struct shared_fixture *scope;
 struct ssx3_game_services_owner *services;
 struct ssx3_replay_frame baseline,changed,short_frame;
 int baseline_valid,input_owned;
 struct replay41_player_cleanup player;
 struct replay41_track_cleanup track;
};
static int replay41_retire(void *payload)
{
 struct replay41_cleanup *c=payload;
 int track_error=replay41_track_retire(&c->track);if(track_error)return track_error;
 int player_error=replay41_player_retire(&c->player);if(player_error)return player_error;
 if(c->baseline_valid){
  ssx3_replay_frame_rewind_read(&c->baseline);
  int e=ssx3_game_services_replay_restore(c->services,&c->baseline);if(e)return e;
  c->baseline_valid=0;
 }
 if(c->input_owned&&c->scope->f->game.course_input){int e=ssx3_native_gameplay_close_course_input(&c->scope->f->game);if(e)return e;}
 ssx3_replay_frame_close(&c->short_frame);ssx3_replay_frame_close(&c->changed);ssx3_replay_frame_close(&c->baseline);
 free(c);return 0;
}
static int player_replay41_probe(struct shared_fixture *scope)
{
 if(!scope||!scope->f||scope->body_retire||scope->body_payload)return EINVAL;
 struct player_speech_fixture *f=scope->f;
 struct ssx3_native_replay *r=f->game.replay;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 struct ssx3_game_services_owner *services=f->sound->process->services;
 int e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
 if(!r||!characters||!data||!f->game.players)return ENODATA;
 struct replay41_cleanup *c=calloc(1,sizeof *c);if(!c)return ENOMEM;
 c->scope=scope;c->services=services;scope->body_payload=c;scope->body_retire=replay41_retire;
 #define R41(x) do{if(!(x)){e=EIO;fprintf(stderr,"REPLAY41_STOP line=%d state=%d bytes=%u short=%u error=%d\n",__LINE__,r->state,c->baseline.bytes,c->short_frame.bytes,e);goto out;}}while(0)
 scope->stage="Replay41 actual recording allocation";
 R41(r->checkpoint_mask[0]==0&&r->checkpoint_mask[1]==0);
 if(!f->game.course_input){e=ssx3_native_gameplay_open_course_input(&f->game);c->input_owned=f->game.course_input!=NULL;if(e)goto out;}
 R41(ssx3_native_gameplay_course_input_ready(&f->game));
 e=ssx3_native_gameplay_initialize_replay_recording(&f->game);if(e)goto out;
 R41(r->state==10&&r->recording_initialized&&r->frames.frame_count==10&&r->frames.available.count==10&&!r->frames.recorded.count);
 e=ssx3_native_replay_frame(r,NULL);if(e)goto out;
 e=ssx3_native_replay_reset_recording(r,f->game.players->human_count);if(e)goto out;
 R41(!r->checkpoint_mask[0]&&!r->checkpoint_mask[1]);
 fprintf(stderr,"REPLAY41_INITIALIZATION_PASS actual_CourseInput_recording_allocation_empty_reset_checkpoint_initialization\n");
 e=player_replay41_player_probe(scope,&c->player);if(e)goto out;
 e=player_replay41_track_probe(scope,&c->track);if(e)goto out;
 scope->stage="Replay41 service snapshot";
 e=ssx3_replay_frame_allocate(&c->baseline,4096);if(e)goto out;
 e=ssx3_replay_frame_allocate(&c->changed,4096);if(e)goto out;
 e=ssx3_replay_frame_allocate(&c->short_frame,280);if(e)goto out;
 e=ssx3_game_services_replay_write(services,&c->baseline);if(e)goto out;c->baseline_valid=1;
 int32_t count;memcpy(&count,&characters->active_selections[12],4);
 R41(count>=0&&count<=19&&c->baseline.bytes==637u+30u*(unsigned)count);
 uint32_t active=characters->active_selections[0],row=characters->active_selections[16];int32_t category=-1;
 R41(active<6&&row<23&&ssx3_character_selected_category(characters,0,&category)&&category==0);
 int32_t character=characters->selections[active].character;R41(character>=0&&character<10);
 struct ssx3_character_settings *settings=&characters->profiles[0][character];
 unsigned bit=0;int set=0;
 for(;bit<64;bit++){R41(ssx3_character_record_test_bit(&settings->records[row],bit,&set));if(!set)break;}
 R41(bit<64);
 for(unsigned cycle=0;cycle<2;cycle++){
  e=ssx3_game_services_collectible_record(services,0,bit);if(e)goto out;
  R41(ssx3_character_record_test_bit(&settings->records[row],bit,&set)&&set);
  ssx3_replay_frame_rewind_write(&c->changed);
  e=ssx3_game_services_replay_write(services,&c->changed);if(e)goto out;
  R41(c->changed.bytes==c->baseline.bytes&&memcmp(c->changed.payload,c->baseline.payload,c->baseline.bytes));
  ssx3_replay_frame_rewind_read(&c->baseline);
  e=ssx3_game_services_replay_restore(services,&c->baseline);if(e)goto out;
  R41(ssx3_character_record_test_bit(&settings->records[row],bit,&set)&&!set);
  ssx3_replay_frame_rewind_write(&c->short_frame);
  R41(ssx3_game_services_replay_write(services,&c->short_frame)==ENOSPC&&c->short_frame.bytes==280);
  e=ssx3_game_services_collectible_record(services,0,bit);if(e)goto out;
  ssx3_replay_frame_rewind_read(&c->short_frame);
  R41(ssx3_game_services_replay_restore(services,&c->short_frame)==ENODATA&&c->short_frame.read_cursor==c->short_frame.payload+280);
  R41(ssx3_character_record_test_bit(&settings->records[row],bit,&set)&&!set);
  ssx3_replay_frame_rewind_read(&c->baseline);
  e=ssx3_game_services_replay_restore(services,&c->baseline);if(e)goto out;
  R41(c->baseline.read_cursor==c->baseline.payload+c->baseline.bytes);
  ssx3_replay_frame_rewind_write(&c->changed);
  e=ssx3_game_services_replay_write(services,&c->changed);if(e)goto out;
  R41(c->changed.bytes==c->baseline.bytes&&!memcmp(c->changed.payload,c->baseline.payload,c->baseline.bytes));
 }
 fprintf(stderr,"REPLAY41_SERVICES_PASS component_actual_collectible_effect_restore_partial_prefix_recovery_reuse=2 participants=%d bytes=%u\n",count,c->baseline.bytes);
 scope->stage="Replay41 reset after real Start";
 for(unsigned cycle=0;cycle<2;cycle++){
  e=ssx3_native_replay_start_recording(r);if(e)goto out;R41(r->state==11);
  e=ssx3_native_replay_reset_recording(r,f->game.players->human_count);if(e)goto out;R41(r->state==10&&r->frames.available.count==10&&!r->frames.recorded.count);
  e=ssx3_native_replay_start_recording(r);if(e)goto out;e=ssx3_native_replay_frame(r,NULL);if(e)goto out;R41(r->state==12);
  e=ssx3_native_replay_reset_recording(r,f->game.players->human_count);if(e)goto out;R41(r->state==10&&r->frames.available.count==10&&!r->frames.recorded.count);
 }
 fprintf(stderr,"REPLAY41_RESET_TRANSITION_PASS actual_start11_and_frame12_to_reset10 reuse=2\n");
 scope->stage="Replay41 start transition";
 e=ssx3_native_replay_start_recording(r);if(e)goto out;R41(r->state==11);
 e=ssx3_native_replay_frame(r,NULL);if(e)goto out;R41(r->state==12);
 R41(ssx3_native_replay_frame(r,NULL)==ENOTSUP&&r->state==12&&!r->frames.recorded.count);
 fprintf(stderr,"REPLAY41_EARLY_FRAME_PASS actual_10_reset_11_to_12_unbacked_snapshot_refusal\n");
 scope->stage="Replay41 actual stop method";
 for(unsigned cycle=0;cycle<2;cycle++){
  int consumed=0;e=ssx3_native_replay_stop(r,&f->game,&consumed);if(e)goto out;
  R41(consumed&&r->state==13&&!r->statistics_gate_60c&&!r->frames.recorded.count);
  e=ssx3_native_replay_frame(r,NULL);if(e)goto out;
  e=ssx3_native_replay_reset_recording(r,f->game.players->human_count);if(e)goto out;R41(r->state==10&&r->frames.available.count==10);
  e=ssx3_native_replay_start_recording(r);if(e)goto out;e=ssx3_native_replay_frame(r,NULL);if(e)goto out;R41(r->state==12);
 }
 fprintf(stderr,"REPLAY41_STOP_PASS real_recording_allocation_start_to_method_stop13_reset_reuse=2 statistics_branch_guarded\n");
out:
 if(e)shared_fixture_fail(scope,e);
 {int cleanup=scope->body_retire(scope->body_payload);if(!cleanup){scope->body_retire=NULL;scope->body_payload=NULL;}if(!e)e=cleanup;}
 if(!e)fprintf(stderr,"REPLAY41_COMPONENT_PASS service_codec_and_early_recording_only\n");
 #undef R41
 return e;
}
