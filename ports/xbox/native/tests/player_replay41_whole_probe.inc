#include "native_player_replay.h"

struct replay41_whole_cleanup {
 struct shared_fixture *scope;
 struct ssx3_player *player;
 struct ssx3_replay_frame baseline,after,view;
 struct replay41_submodes_cleanup effects;
 int baseline_valid;
};
static int replay41_whole_retire(struct replay41_whole_cleanup *c)
{
 int e=ssx3_replay_frame_close(&c->view);if(e)return e;
 if(c->baseline_valid){
  struct player_speech_fixture *f=c->scope->f;ssx3_replay_frame_rewind_read(&c->baseline);
  e=ssx3_player_replay_restore(c->player,&f->world,&c->baseline,f->reset.renderer,f->reset.effects);if(e)return e;c->baseline_valid=0;
 }
 e=replay41_submodes_retire(&c->effects);if(e)return e;
 e=ssx3_replay_frame_close(&c->after);if(e)return e;
 return ssx3_replay_frame_close(&c->baseline);
}
static int player_replay41_whole_probe(struct shared_fixture *scope,struct replay41_whole_cleanup *c,const struct ssx3_world_contact *ground)
{
 struct player_speech_fixture *f=scope->f;int e=0;c->scope=scope;
 e=replay41_submodes_preserve(scope,&c->effects);if(e)return e;
 c->player=c->effects.player;struct ssx3_player *p=c->player;
 unsigned initial_configured=p->contact_physics->configured,initial_initialized=p->contact_physics->replay_initialized;
 #define RW41(x) do{if(!(x)){e=EIO;fprintf(stderr,"REPLAY41_WHOLE_STOP line=%d stage=%s baseline=%u after=%u configured=%u initialized=%u\n",__LINE__,scope->stage,c->baseline.bytes,c->after.bytes,p->contact_physics->configured,p->contact_physics->replay_initialized);goto out;}}while(0)
 scope->stage="Replay41 complete Player initial snapshot";
 RW41((initial_initialized&7u)!=7u);
 e=ssx3_player_replay_finish_restore(p);if(e)goto out;
 e=ssx3_replay_frame_allocate(&c->baseline,0x14000);if(e)goto out;
 e=ssx3_replay_frame_allocate(&c->after,0x14000);if(e)goto out;
 e=ssx3_player_replay_write(p,&f->world,&c->baseline);if(e)goto out;c->baseline_valid=1;
 RW41(c->baseline.bytes>0x690+0xb0+0x1a4+0x291+72);
 for(unsigned cycle=0;cycle<2;cycle++){
  scope->stage="Replay41 complete Player real mutations";
  float position[4],velocity[4];e=replay41_aux_contact(scope,p,ground,position,velocity);if(e)goto out;
  RW41((p->contact_physics->replay_initialized&7u)==7u&&p->contact_physics->configured);
  ssx3_player_channels_toggle_stance(p->channels);
  e=ssx3_player_physics_change_submode(p,&f->reset,7);if(e)goto out;
  (void)ssx3_rider_metrics_begin_ground(p->metrics,1);
  float roots[2][8];memcpy(roots[0],f->reset.render_world->identity_transform,sizeof roots[0]);memcpy(roots[1],f->reset.render_world->identity_transform,sizeof roots[1]);roots[0][0]+=1.0f;roots[1][0]+=1.0f;
  RW41(ssx3_menu_scene_compose_pose(p->load_prefix.animation.animation->scene,(const float (*)[8])roots,f->reset.render_world));
  e=ssx3_replay_frame_rewind_write(&c->after);if(e)goto out;e=ssx3_player_replay_write(p,&f->world,&c->after);if(e)goto out;
  RW41(c->after.bytes==c->baseline.bytes&&memcmp(c->after.payload,c->baseline.payload,c->baseline.bytes));
  scope->stage="Replay41 complete Player partial recovery";
  e=ssx3_replay_frame_bind_native(&c->view,&c->baseline,c->baseline.payload,c->baseline.bytes-1);if(e)goto out;
  RW41(ssx3_player_replay_restore(p,&f->world,&c->view,f->reset.renderer,f->reset.effects)==ENODATA&&c->view.read_cursor==c->view.payload+c->baseline.bytes-8);
  RW41(ssx3_replay_frame_rewind_write(&c->baseline)==EBUSY);
  e=ssx3_replay_frame_close(&c->view);if(e)goto out;
  ssx3_replay_frame_rewind_read(&c->baseline);e=ssx3_player_replay_restore(p,&f->world,&c->baseline,f->reset.renderer,f->reset.effects);if(e)goto out;
  RW41(p->contact_physics->configured==initial_configured&&p->contact_physics->replay_initialized==initial_initialized);
  e=ssx3_replay_frame_rewind_write(&c->after);if(e)goto out;e=ssx3_player_replay_write(p,&f->world,&c->after);if(e)goto out;
  RW41(c->after.bytes==c->baseline.bytes&&!memcmp(c->after.payload,c->baseline.payload,c->baseline.bytes));
 }
 fprintf(stderr,"REPLAY41_WHOLE_PLAYER_PASS Source_order_all_components_initial_unwritten_contact_preserved actual_mutations_partial_restore_views_recovery_reuse=2 bytes=%u initialized=%u\n",c->baseline.bytes,initial_initialized);
out:
 if(e){fprintf(stderr,"REPLAY41_WHOLE_ERROR error=%d stage=%s\n",e,scope->stage);shared_fixture_fail(scope,e);}
 {int cleanup=replay41_whole_retire(c);if(!e)e=cleanup;}
 #undef RW41
 return e;
}
