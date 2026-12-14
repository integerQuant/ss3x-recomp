#include "replay/player_replay_aux.h"
#include "physics/contacts/contact_physics.h"
#include "frontend/animation/owner.h"
#include "frontend/scenes/scene_pose.h"
#include "player/animation/initial_animation.h"
#include "gameplay/metrics/scores.h"
#include "physics/world/world_owner.h"
#include "physics/world/world_surface_cache.h"
#include "physics/world/world_patch_contact.h"
#include "physics/world/world_contact.h"

struct replay41_aux_cleanup {
 struct ssx3_player *player;
 struct ssx3_game_random *random;
 struct ssx3_game_random saved_random;
 const struct ssx3_animation_registry *saved_registry;
 uint32_t saved_selected,saved_result;
 unsigned char contact_before[sizeof(struct ssx3_player_contact_physics)];
 struct ssx3_replay_frame baseline,after,short_frame,view,animation;
 int baseline_valid,contact_saved,random_saved,metadata_saved;
};
static int replay41_aux_retire(struct replay41_aux_cleanup *c)
{
 int e=ssx3_replay_frame_close(&c->view);if(e)return e;
 if(c->baseline_valid){ssx3_replay_frame_rewind_read(&c->baseline);e=ssx3_player_replay_aux_read(&c->baseline,c->player);if(e)return e;c->baseline_valid=0;}
 if(c->metadata_saved){
  c->player->load_prefix.animation.selected=c->saved_selected;c->player->load_prefix.animation.result=c->saved_result;
  c->player->load_prefix.animation.animation->registry=c->saved_registry;c->metadata_saved=0;
 }
 if(c->contact_saved){memcpy(c->player->contact_physics,c->contact_before,sizeof c->contact_before);c->contact_saved=0;}
 if(c->random_saved){*c->random=c->saved_random;c->random_saved=0;}
 e=ssx3_replay_frame_close(&c->animation);if(e)return e;
 e=ssx3_replay_frame_close(&c->short_frame);if(e)return e;
 e=ssx3_replay_frame_close(&c->after);if(e)return e;
 return ssx3_replay_frame_close(&c->baseline);
}
static int replay41_aux_contact(struct shared_fixture *s,struct ssx3_player *p,const struct ssx3_world_contact *ground,float prepared_position[4],float prepared_velocity[4])
{
 struct player_speech_fixture *f=s->f;struct ssx3_player_world_owner *owner=f->reset.world;
 const struct ssx3_render_world *w=f->reset.render_world;
 if(!owner||owner->world!=&f->world||!p->contact_physics||!w||!ground||!ground->patch)return ENODATA;
 for(unsigned attempt=0;attempt<8;attempt++){
  float side=attempt&1?-1.0f:1.0f,depth=2.0f+(float)(attempt/2)*4.0f;
  float start[4],upward[4]={0,0,200.0f,0},downward[4]={0};
  for(unsigned k=0;k<3;k++){start[k]=ground->point[k]+side*depth*ground->normal[k];downward[k]=-side*ground->normal[k]*200.0f;}
  start[3]=1.0f;
  ssx3_player_contact_physics_configure(p->contact_physics,start,upward,10000.0f,w->zero_vector,w->unit_axes[2],w->contact_coordinates_default);
  int e=ssx3_player_contact_physics_update(p->contact_physics,owner,w->normalization_refinement,w->normalization_half,w->unit_axes[2]);if(e)return e;
  ssx3_player_contact_physics_configure(p->contact_physics,start,downward,10000.0f,w->zero_vector,w->unit_axes[2],w->contact_coordinates_default);
  e=ssx3_player_contact_physics_update(p->contact_physics,owner,w->normalization_refinement,w->normalization_half,w->unit_axes[2]);if(e)return e;
  if((p->contact_physics->replay_initialized&7u)==7u){memcpy(prepared_position,start,16);memcpy(prepared_velocity,downward,16);return 0;}
 }
 return ENODATA;
}
static int player_replay41_aux_probe(struct shared_fixture *scope,struct replay41_aux_cleanup *c,const struct ssx3_world_contact *ground)
{
 struct player_speech_fixture *f=scope->f;int e=0;
 if(!f->game.players||!f->game.players->human_count||!f->game.players->players[0]||!f->reset.random||!f->reset.animations||!f->reset.catalog||!f->reset.render_world)return ENODATA;
 c->player=f->game.players->players[0];struct ssx3_player *p=c->player;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->scene||!p->contact_physics||!p->metrics)return ENODATA;
 const struct ssx3_render_world *w=f->reset.render_world;
 c->saved_selected=p->load_prefix.animation.selected;c->saved_result=p->load_prefix.animation.result;
 c->saved_registry=a->registry;c->metadata_saved=1;
 c->random=f->reset.random;c->saved_random=*c->random;c->random_saved=1;
 memcpy(c->contact_before,p->contact_physics,sizeof c->contact_before);c->contact_saved=1;
 #define RA41(x) do{if(!(x)){e=EIO;fprintf(stderr,"REPLAY41_AUX_STOP line=%d stage=%s baseline=%u after=%u short=%u\n",__LINE__,scope->stage,c->baseline.bytes,c->after.bytes,c->short_frame.bytes);goto out;}}while(0)
 scope->stage="Replay41 actual auxiliary contact producers";
 float position[4],velocity[4];e=replay41_aux_contact(scope,p,ground,position,velocity);if(e)goto out;
 e=ssx3_replay_frame_allocate(&c->baseline,0x14000);if(e)goto out;
 e=ssx3_replay_frame_allocate(&c->after,0x14000);if(e)goto out;
 e=ssx3_replay_frame_allocate(&c->animation,0x14000);if(e)goto out;
 e=ssx3_player_replay_aux_write(&c->baseline,p);if(e)goto out;c->baseline_valid=1;
 e=ssx3_player_replay_animation_write(&c->animation,a);if(e)goto out;
 size_t animation_bytes=c->animation.bytes,scene_bytes=a->scene->pose_count*32u;
 RA41(c->baseline.bytes==animation_bytes+scene_bytes+0xb0+0x1a4);
 RA41(c->baseline.bytes>0x1a4&&scene_bytes>0);
 unsigned first_list=0;while(first_list<6&&!a->lists[first_list].count)++first_list;RA41(first_list<6);
 size_t node_begin=0x50u+4u*(first_list+1u);
 e=ssx3_replay_frame_bind_native(&c->view,&c->baseline,c->baseline.payload,(uint32_t)(node_begin+4u+0x53u));if(e)goto out;
 RA41(ssx3_player_replay_animation_read(&c->view,a)==ENODATA&&c->view.read_cursor==c->view.payload+node_begin+4u&&!a->lists[first_list].count&&!a->lists[first_list].head);
 e=ssx3_replay_frame_close(&c->view);if(e)goto out;
 ssx3_replay_frame_rewind_read(&c->baseline);e=ssx3_player_replay_aux_read(&c->baseline,p);if(e)goto out;

 for(unsigned cycle=0;cycle<2;cycle++){
  scope->stage="Replay41 real auxiliary mutations";
  uint32_t selection=a->current[2]==5?6:5;
  e=ssx3_player_initial_animation_select(&p->load_prefix.animation,f->reset.animations,f->reset.catalog,c->random,p->load_prefix.character_mask,selection,w->identity_transform);if(e)goto out;
  float roots[2][8];memcpy(roots[0],w->identity_transform,sizeof roots[0]);memcpy(roots[1],w->identity_transform,sizeof roots[1]);
  roots[0][0]+=1.0f;roots[1][0]+=1.0f;RA41(ssx3_menu_scene_compose_pose(a->scene,(const float (*)[8])roots,w));
  (void)ssx3_rider_metrics_begin_ground(p->metrics,1);
  ssx3_player_contact_physics_configure(p->contact_physics,position,velocity,10000.0f,w->zero_vector,w->unit_axes[2],w->contact_coordinates_default);
  e=ssx3_replay_frame_rewind_write(&c->after);if(e)goto out;
  e=ssx3_player_replay_aux_write(&c->after,p);if(e)goto out;
  e=ssx3_replay_frame_rewind_write(&c->animation);if(e)goto out;
  e=ssx3_player_replay_animation_write(&c->animation,a);if(e)goto out;
  size_t changed_animation=c->animation.bytes;
  RA41(c->after.bytes==changed_animation+scene_bytes+0xb0+0x1a4);
  RA41(changed_animation!=animation_bytes||memcmp(c->baseline.payload,c->after.payload,animation_bytes));
  RA41(memcmp(c->baseline.payload+animation_bytes,c->after.payload+changed_animation,scene_bytes));
  RA41(memcmp(c->baseline.payload+animation_bytes+scene_bytes,c->after.payload+changed_animation+scene_bytes,0xb0));
  RA41(memcmp(c->baseline.payload+c->baseline.bytes-0x1a4,c->after.payload+c->after.bytes-0x1a4,0x1a4));
  e=ssx3_replay_frame_close(&c->short_frame);if(e)goto out;
  e=ssx3_replay_frame_allocate(&c->short_frame,c->after.bytes-1);if(e)goto out;
  RA41(ssx3_player_replay_aux_write(&c->short_frame,p)==ENOSPC&&c->short_frame.bytes==c->after.bytes-0x1a4);
  e=ssx3_replay_frame_bind_native(&c->view,&c->baseline,c->baseline.payload,c->baseline.bytes-1);if(e)goto out;
  RA41(ssx3_player_replay_aux_read(&c->view,p)==ENODATA&&c->view.read_cursor==c->view.payload+c->baseline.bytes-0x1a4);
  RA41(ssx3_replay_frame_rewind_write(&c->baseline)==EBUSY);
  e=ssx3_replay_frame_close(&c->view);if(e)goto out;
  ssx3_replay_frame_rewind_read(&c->baseline);e=ssx3_player_replay_aux_read(&c->baseline,p);if(e)goto out;
  e=ssx3_replay_frame_rewind_write(&c->after);if(e)goto out;
  e=ssx3_player_replay_aux_write(&c->after,p);if(e)goto out;
  RA41(c->after.bytes==c->baseline.bytes&&!memcmp(c->baseline.payload,c->after.payload,c->baseline.bytes));
 }
 fprintf(stderr,"REPLAY41_AUX_PASS actual_Human_animation_scene_terrain_contact_metrics short_final_block_recovery_reuse=2 bytes=%u\n",c->baseline.bytes);
out:
 if(e)shared_fixture_fail(scope,e);
 {int cleanup=replay41_aux_retire(c);if(!e)e=cleanup;}
 #undef RA41
 return e;
}
