#include "native_player_replay_submodes.h"
#include "native_player_transition.h"
#include "native_player_channels.h"
struct replay41_submodes_cleanup {
 struct ssx3_player *player;
 struct ssx3_renderer *renderer;
 const struct ssx3_player_effects_process *process;
 struct ssx3_replay_frame baseline,after,short_frame,view;
 struct ssx3_player_channel channels[SSX3_PLAYER_CHANNEL_COUNT];
 struct ssx3_player_effects effects;
 struct ssx3_native_strip_grid_vertex wake_strips[5][30];
 uint16_t trail_coordinates[6][64][2];
 struct ssx3_player_anger_view anger_views[2];
 float physics_3c0;
 int saved,baseline_valid;
};
static int replay41_submodes_retire(struct replay41_submodes_cleanup *c)
{
 int e=ssx3_replay_frame_close(&c->view);if(e)return e;
 if(c->baseline_valid){
  ssx3_replay_frame_rewind_read(&c->baseline);
  e=ssx3_player_replay_submodes_read(&c->baseline,c->player,c->renderer,c->process);if(e)return e;
  c->baseline_valid=0;
 }
 if(c->saved){
  struct ssx3_player_effects *s=&c->player->physics.effects;
  if(!s->board_wake.strips||!s->board_trail.coordinates||!s->anger.views)return ENODATA;
  if(s->board_wake.strips!=c->effects.board_wake.strips||s->board_trail.coordinates!=c->effects.board_trail.coordinates||s->anger.views!=c->effects.anger.views)return EBUSY;
  memcpy(s->board_wake.strips,c->wake_strips,sizeof c->wake_strips);
  memcpy(s->board_trail.coordinates,c->trail_coordinates,sizeof c->trail_coordinates);
  memcpy(s->anger.views,c->anger_views,sizeof c->anger_views);
  s->board_wake=c->effects.board_wake;s->spark=c->effects.spark;s->board_trail=c->effects.board_trail;
  s->boost=c->effects.boost;s->planes=c->effects.planes;s->air=c->effects.air;
  s->anger=c->effects.anger;s->pulse=c->effects.pulse;s->glow=c->effects.glow;
  memcpy(c->player->channels,c->channels,sizeof c->channels);c->player->reset.physics_3c0=c->physics_3c0;c->saved=0;
 }
 e=ssx3_replay_frame_close(&c->short_frame);if(e)return e;
 e=ssx3_replay_frame_close(&c->after);if(e)return e;
 return ssx3_replay_frame_close(&c->baseline);
}
static int replay41_submodes_preserve_player(struct shared_fixture *scope,struct replay41_submodes_cleanup *c,struct ssx3_player *player)
{
 struct player_speech_fixture *f=scope->f;
 if(!f->game.players||!f->game.players->human_count||!f->game.players->players[0]||!f->reset.renderer||!f->reset.effects||!f->reset.module||!f->reset.module->process)return ENODATA;
 if(!player||player->manager_owner!=f->game.players||player->load_state!=7)return ENODATA;
 c->player=player;c->renderer=f->reset.renderer;c->process=f->reset.effects;
 struct ssx3_player *p=c->player;
 struct ssx3_player_effects *effects=&p->physics.effects;
 if(!effects->board_wake.strips||!effects->board_trail.coordinates||!effects->anger.views)return ENODATA;
 memcpy(c->channels,p->channels,sizeof c->channels);c->physics_3c0=p->reset.physics_3c0;
 c->effects=*effects;memcpy(c->wake_strips,effects->board_wake.strips,sizeof c->wake_strips);
 memcpy(c->trail_coordinates,effects->board_trail.coordinates,sizeof c->trail_coordinates);
 memcpy(c->anger_views,effects->anger.views,sizeof c->anger_views);c->saved=1;
 return 0;
}
static int replay41_submodes_preserve(struct shared_fixture *scope,struct replay41_submodes_cleanup *c)
{if(!scope||!scope->f||!scope->f->game.players)return ENODATA;return replay41_submodes_preserve_player(scope,c,scope->f->game.players->players[0]);}
static int player_replay41_submodes_probe(struct shared_fixture *scope,struct replay41_submodes_cleanup *c)
{
 int e=replay41_submodes_preserve(scope,c);if(e)return e;
 struct player_speech_fixture *f=scope->f;struct ssx3_player *p=c->player;
 if(p->physics.submode!=6&&p->physics.submode!=13&&p->physics.submode!=14){replay41_submodes_retire(c);return ENODATA;}
 #define RSM41(x) do{if(!(x)){e=EIO;fprintf(stderr,"REPLAY41_SUBMODES_STOP line=%d stage=%s\n",__LINE__,scope->stage);goto out;}}while(0)
 e=ssx3_replay_frame_allocate(&c->baseline,0x14000);if(e)goto out;
 e=ssx3_replay_frame_allocate(&c->after,0x14000);if(e)goto out;
 e=ssx3_replay_frame_allocate(&c->short_frame,0x10);if(e)goto out;
 scope->stage="Replay41 actual Player physics snapshot";
 e=ssx3_player_replay_submodes_write(&c->baseline,p);if(e)goto out;c->baseline_valid=1;
 RSM41(c->baseline.bytes==0x291);
 RSM41(ssx3_player_replay_submodes_write(&c->short_frame,p)==ENOSPC&&c->short_frame.bytes==8);
 for(unsigned cycle=0;cycle<2;cycle++){
  scope->stage="Replay41 actual landing submode transition";
  e=ssx3_player_physics_change_submode(p,&f->reset,7);if(e)goto out;
  RSM41(p->physics.submode==7&&p->physics.landing.index==-1);
  e=ssx3_replay_frame_rewind_write(&c->after);if(e)goto out;
  e=ssx3_player_replay_submodes_write(&c->after,p);if(e)goto out;
  RSM41(c->after.bytes==c->baseline.bytes&&memcmp(c->after.payload,c->baseline.payload,c->baseline.bytes));
  e=ssx3_replay_frame_bind_native(&c->view,&c->baseline,c->baseline.payload,c->baseline.bytes-1);if(e)goto out;
  RSM41(ssx3_player_replay_submodes_read(&c->view,p,c->renderer,c->process)==ENODATA&&c->view.read_cursor==c->view.payload+0x28d);
  RSM41(!p->physics.effects.board_wake.used&&!p->physics.effects.board_wake.cursor&&!p->physics.effects.board_wake.active);
  RSM41(!p->physics.effects.board_trail.used&&!p->physics.effects.board_trail.cursor&&p->physics.effects.board_trail.mode==2);
  RSM41(!p->physics.effects.planes.count&&!p->physics.effects.planes.cursor&&!p->physics.effects.glow.active);
  RSM41(ssx3_replay_frame_rewind_write(&c->baseline)==EBUSY);
  e=ssx3_replay_frame_close(&c->view);if(e)goto out;
  ssx3_replay_frame_rewind_read(&c->baseline);e=ssx3_player_replay_submodes_read(&c->baseline,p,c->renderer,c->process);if(e)goto out;
  e=ssx3_replay_frame_rewind_write(&c->after);if(e)goto out;
  e=ssx3_player_replay_submodes_write(&c->after,p);if(e)goto out;
  RSM41(c->after.bytes==c->baseline.bytes&&!memcmp(c->after.payload,c->baseline.payload,c->baseline.bytes));
 }
 fprintf(stderr,"REPLAY41_SUBMODES_PASS actual_Player_landing_transition sixteen_blocks restore_effects short_block_recovery_reuse=2\n");
out:
 if(e)shared_fixture_fail(scope,e);
 {int cleanup=replay41_submodes_retire(c);if(!e)e=cleanup;}
 #undef RSM41
 return e;
}
