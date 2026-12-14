#include "replay/player_manager_replay.h"
#include "player/player_manager.h"
#include "player/player_step.h"
#include "player/player_owner.h"
#include "physics/player_human.h"
#include "player/player_lifecycle.h"
#include "replay/player_replay.h"
#include "replay/player_effect_replay.h"
#include "gameplay/gameplay_owner.h"
#include "gameplay/gameplay_world.h"
#include "rendering/renderer_internal.h"
#include "replay/replay_frames.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

static int admission(struct ssx3_player_manager *m,struct ssx3_replay_frame *f,int write)
{
 if(!m||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 if(!m->constructed||m->construction_error||!m->empty_init_complete||m->empty_init_failure||!m->gameplay||m->gameplay->players!=m||!m->gameplay->world||!m->gameplay->effect_settings)return ENODATA;
 if(!m->gameplay->world->constructing||!m->gameplay->world->parent.constructed||!m->gameplay->world->render||m->gameplay->effect_settings!=&m->gameplay->world->render->player_effects)return ENODATA;
 if(m->gameplay->world->closing)return EBUSY;
 if(m->human_count<0||m->human_count>2||m->computer_count<0||m->computer_count>5||m->computer_actor_count<0||m->computer_actor_count>5)return ERANGE;
 int timed=write&&m->gameplay->schedule.checkpoint_writer==f;
 if((m->domain_timing.owner&&!timed)||m->contact_dispatching||m->shutdown_stage||m->frame.active||(m->state3_pose_frame.stage||m->cancellations.pose.active)||m->phase_construct.kind||m->phase_retire_kind||m->mission_construct.stage||m->course_reset_stage||m->transition_reset_stage||m->populated_init.stage)return EBUSY;
 if(!timed)for(unsigned i=0;i<6;i++)if(m->players[i]&&ssx3_player_impact_pending(&m->players[i]->impact_publication))return EBUSY;
 return 0;
}
static int block(struct ssx3_player_manager *m,struct ssx3_replay_frame *f,int restore)
{
 unsigned char b[36];int e;
 if(!restore){
  memcpy(b,&m->state,4);memcpy(b+4,&m->previous_state,4);memcpy(b+8,&m->tick,4);memcpy(b+12,&m->state_ticks,4);
  b[16]=m->state_flag_14;b[17]=m->state_flag_15;b[18]=b[19]=0;
  if(f->timing==SSX3_FRAME_RECOVERY||m->gameplay->schedule.checkpoint_writer==f){b[18]=m->state_flag_8c;b[19]=m->state_flag_8d;}
  memcpy(b+20,&m->source_18,4);memcpy(b+24,&m->source_1c,4);memcpy(b+28,&m->source_20,4);memcpy(b+32,&m->source_24,4);
  return ssx3_replay_frame_write(f,b,sizeof b);
 }
 e=ssx3_replay_frame_read(f,b,sizeof b);if(e)return e;
 memcpy(&m->state,b,4);memcpy(&m->previous_state,b+4,4);memcpy(&m->tick,b+8,4);memcpy(&m->state_ticks,b+12,4);
 m->state_flag_14=b[16];m->state_flag_15=b[17];
 if(f->timing==SSX3_FRAME_ASSEMBLED||f->timing==SSX3_FRAME_RECOVERY){
  if(b[18]>1||b[19]>1)return EILSEQ;
  m->state_flag_8c=b[18];m->state_flag_8d=b[19];
 }
 memcpy(&m->source_18,b+20,4);memcpy(&m->source_1c,b+24,4);memcpy(&m->source_20,b+28,4);memcpy(&m->source_24,b+32,4);
 int32_t current=m->state,previous=m->previous_state;
 ssx3_player_manager_bind_state(m,previous);
 m->previous_phase=m->current_phase;
 ssx3_player_manager_bind_state(m,current);
 return 0;
}
static int roster(struct ssx3_player_manager *m,struct ssx3_replay_frame *f,struct ssx3_renderer *r,const struct ssx3_player_effects_process *t,int restore)
{
 for(unsigned group=0;group<3;group++){
  int32_t count=group==0?m->human_count:group==1?m->computer_count:m->computer_actor_count;
  for(int32_t i=0;i<count;i++){
   struct ssx3_player *p=group==0?m->humans[i]:group==1?m->computers[i]:m->computer_actors[i];
   if(!p||p->manager_owner!=m)return ENODATA;
   if(group==0){if(!m->owned_humans[i]||&m->owned_humans[i]->player!=p)return ENODATA;}
   else {struct ssx3_player_computer *owner=group==1?m->owned_computers[i]:m->owned_computer_actors[i];if(!owner||ssx3_player_computer_player(owner)!=p)return ENODATA;}
   int e=restore?ssx3_player_replay_restore(p,m->gameplay->world,f,r,t):ssx3_player_replay_write(p,m->gameplay->world,f);
   if(e){fprintf(stderr,"REPLAY_ROSTER_FAILURE group=%u index=%d error=%d bytes=%u restore=%d\n",group,i,e,f->bytes,restore);return e;}
  }
 }
 if((f->timing==SSX3_FRAME_RECOVERY||(restore?f->timing==SSX3_FRAME_ASSEMBLED:m->gameplay->schedule.checkpoint_writer==f))&&m->mission_count){
  if(m->mission_count!=1||!m->mission_riders[0])return ESTALE;
  struct ssx3_player *p=ssx3_player_mission_player(m->mission_riders[0]);
  if(!p||p->manager_owner!=m)return ESTALE;
  return restore?ssx3_player_replay_restore(p,m->gameplay->world,f,r,t):ssx3_player_replay_write(p,m->gameplay->world,f);
 }
 return 0;
}
int ssx3_player_manager_replay_write(struct ssx3_player_manager *m,struct ssx3_replay_frame *f)
{
 int e=admission(m,f,1);if(e)return e;e=block(m,f,0);if(e)return e;e=roster(m,f,0,0,0);if(e)return e;
 return ssx3_player_effect_replay_write(m->gameplay->effect_settings,f);
}
int ssx3_player_manager_replay_restore(struct ssx3_player_manager *m,struct ssx3_replay_frame *f,struct ssx3_renderer *r,const struct ssx3_player_effects_process *t)
{
 int e=admission(m,f,0);if(e)return e;
 if(!r||!r->owner||r->owner->world!=m->gameplay->world->render||t!=&m->gameplay->world->render->player_effects_tuning)return EINVAL;
 e=ssx3_player_manager_physics_epoch(m);if(e)return e;
 m->physics_tick_present=0;
 e=block(m,f,1);if(e)return e;e=roster(m,f,r,t,1);if(e)return e;
 return ssx3_player_effect_replay_restore(m->gameplay->effect_settings,f);
}
