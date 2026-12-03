#include "native_player_replay_prefix.h"
#include "native_player_channels.h"

struct replay41_player_cleanup {
 struct ssx3_player *player;
 struct ssx3_replay_frame baseline,after,short_frame,view;
 int baseline_valid;
};
static int replay41_player_retire(struct replay41_player_cleanup *c)
{
 int e=ssx3_replay_frame_close(&c->view);if(e)return e;
 if(c->baseline_valid){ssx3_replay_frame_rewind_read(&c->baseline);e=ssx3_player_replay_prefix_restore(c->player,&c->baseline);if(e)return e;c->baseline_valid=0;}
 e=ssx3_replay_frame_close(&c->short_frame);if(e)return e;
 e=ssx3_replay_frame_close(&c->after);if(e)return e;
 return ssx3_replay_frame_close(&c->baseline);
}
static int player_replay41_player_probe(struct shared_fixture *scope,struct replay41_player_cleanup *c)
{
 struct player_speech_fixture *f=scope->f;int e=0;
 if(!f->game.players||!f->game.players->human_count||!f->game.players->players[0])return ENODATA;
 c->player=f->game.players->players[0];
 #define RP41(x) do{if(!(x)){e=EIO;fprintf(stderr,"REPLAY41_PLAYER_STOP line=%d baseline=%u after=%u short=%u error=%d\n",__LINE__,c->baseline.bytes,c->after.bytes,c->short_frame.bytes,e);goto out;}}while(0)
 scope->stage="Replay41 actual Player prefix";
 e=ssx3_replay_frame_allocate(&c->baseline,0x690);if(e)goto out;
 e=ssx3_replay_frame_allocate(&c->after,0x690);if(e)goto out;
 e=ssx3_replay_frame_allocate(&c->short_frame,0x68f);if(e)goto out;
 e=ssx3_player_replay_prefix_write(c->player,&c->baseline);if(e)goto out;c->baseline_valid=1;
 RP41(c->baseline.bytes==0x690);
 for(unsigned cycle=0;cycle<2;cycle++){
  ssx3_player_channels_toggle_stance(c->player->channels);
  e=ssx3_replay_frame_rewind_write(&c->after);if(e)goto out;
  e=ssx3_player_replay_prefix_write(c->player,&c->after);if(e)goto out;
  RP41(c->after.bytes==0x690&&memcmp(c->baseline.payload,c->after.payload,0x690));
  e=ssx3_replay_frame_bind_native(&c->view,&c->after,c->after.payload,0x68f);if(e)goto out;
  RP41(ssx3_player_replay_prefix_restore(c->player,&c->view)==ENODATA&&c->view.read_cursor==c->view.payload);
  RP41(ssx3_replay_frame_rewind_write(&c->after)==EBUSY);
  e=ssx3_replay_frame_close(&c->view);if(e)goto out;
  e=ssx3_replay_frame_rewind_write(&c->short_frame);if(e)goto out;
  RP41(ssx3_player_replay_prefix_write(c->player,&c->short_frame)==ENOSPC&&!c->short_frame.bytes&&c->short_frame.write_cursor==c->short_frame.payload);
  e=ssx3_replay_frame_rewind_write(&c->after);if(e)goto out;
  e=ssx3_player_replay_prefix_write(c->player,&c->after);if(e)goto out;
  RP41(memcmp(c->baseline.payload,c->after.payload,0x690));
  ssx3_replay_frame_rewind_read(&c->baseline);
  e=ssx3_player_replay_prefix_restore(c->player,&c->baseline);if(e)goto out;
  RP41(c->baseline.read_cursor==c->baseline.payload+0x690);
  e=ssx3_replay_frame_rewind_write(&c->after);if(e)goto out;
  e=ssx3_player_replay_prefix_write(c->player,&c->after);if(e)goto out;
  RP41(!memcmp(c->baseline.payload,c->after.payload,0x690));
 }
 fprintf(stderr,"REPLAY41_PLAYER_PREFIX_PASS actual_Human_channel_stance_restore_short_block_view_recovery_reuse=2 bytes=1680\n");
out:
 if(e)shared_fixture_fail(scope,e);
 {int cleanup=replay41_player_retire(c);if(!e)e=cleanup;}
 #undef RP41
 return e;
}
