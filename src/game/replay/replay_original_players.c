#include "replay/replay_original.h"
#include "replay/replay_original_player_aux.h"
#include "replay/replay_frames.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "physics/control/human.h"
#include "player/state/lifecycle.h"
#include "replay/player_replay_prefix.h"
#include "player/effects/effect_process.h"
#include "player/state/focus.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "rendering/renderer/internal.h"
#include "services/process/game_process_context.h"
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <string.h>

struct span {uint32_t offset,bytes;};
static uint32_t word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int copy(struct ssx3_replay_frame *from,struct ssx3_replay_frame *to,uint32_t count)
{
 unsigned char bytes[256];
 while(count){uint32_t n=count>sizeof bytes?sizeof bytes:count;int e=ssx3_replay_frame_read(from,bytes,n);if(e)return e;e=ssx3_replay_frame_write(to,bytes,n);if(e)return e;count-=n;}
 return 0;
}
static int normalized(struct ssx3_replay_frame *from,struct ssx3_replay_frame *to,uint32_t size,const struct span *spans,size_t count)
{
 unsigned char source[160],bytes[160]={0};if(size>sizeof bytes)return EINVAL;
 int e=ssx3_replay_frame_read(from,source,size);if(e)return e;
 for(size_t i=0;i<count;i++){if(spans[i].offset>size||spans[i].bytes>size-spans[i].offset)return EINVAL;memcpy(bytes+spans[i].offset,source+spans[i].offset,spans[i].bytes);}
 return ssx3_replay_frame_write(to,bytes,size);
}
#define BLOCK(size,...) do {const struct span spans[]={__VA_ARGS__};e=normalized(from,to,size,spans,sizeof spans/sizeof *spans);if(e)return e;} while(0)
static int submodes(struct ssx3_player *p,struct ssx3_replay_frame *from,struct ssx3_replay_frame *to)
{
 int e;
 BLOCK(8,{0,8});
 BLOCK(24,{0,13},{16,8});
 BLOCK(1,{0,1});
 BLOCK(64,{0,5},{16,48});
 BLOCK(80,{0,33},{36,4},{48,20});
 BLOCK(160,{0,146});
 BLOCK(20,{0,17});
 BLOCK(16,{0,10},{12,4});
 BLOCK(88,{0,69},{72,16});
 BLOCK(20,{0,20});
 BLOCK(8,{0,8});
 BLOCK(128,{0,4},{16,sizeof p->physics.bailout.hips},{48,sizeof p->physics.bailout.board},{80,4},{84,1},{96,16},{112,4});
 BLOCK(8,{0,1},{4,4});
 BLOCK(4,{0,4});
 BLOCK(16,{0,10},{12,4});
 BLOCK(8,{0,8});
 BLOCK(4,{0,4});
 return 0;
}
#undef BLOCK
static int player(struct ssx3_native_gameplay_state *g,struct ssx3_player *p,struct ssx3_replay_frame *from,struct ssx3_replay_frame *to)
{
 if(!p||p->manager_owner!=g->players||p->load_state!=7||!p->physics.constructed)return ENODATA;
 int e=ssx3_player_replay_prefix_original(p,from,to);if(e)return e;
 e=ssx3_replay_original_player_aux(g,p,from,to);if(e)return e;
 const struct span hints[]={{0,4},{8,5},{16,4}};
 for(unsigned i=0;i<2;i++){e=normalized(from,to,20,hints,sizeof hints/sizeof *hints);if(e)return e;}
 e=submodes(p,from,to);if(e)return e;
 const struct span cursor[]={{0,24}};
 for(unsigned i=0;i<2;i++){e=normalized(from,to,32,cursor,1);if(e)return e;}
 unsigned char paths[8];e=ssx3_replay_frame_read(from,paths,sizeof paths);if(e)return e;
 for(unsigned i=0;i<2;i++){uint32_t bits=word(paths+4*i);int32_t id;memcpy(&id,&bits,4);size_t count=i?g->process->ai_paths.data.primary_count:g->process->ai_paths.data.secondary_count;
  if(id < -1)return EILSEQ;if(id>=0&&(size_t)id>=count)return ERANGE;}
 return ssx3_replay_frame_write(to,paths,sizeof paths);
}
static int admit(struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *from,struct ssx3_replay_frame *to)
{
 if(!g||!g->constructed||!g->players||!g->process||!from||!to||from==to||from->encoding!=SSX3_REPLAY_FRAME_ORIGINAL||to->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 struct ssx3_player_manager *m=g->players;
 if(!m->constructed||m->gameplay!=g||m->human_count<0||m->human_count>2||m->computer_count<0||m->computer_count>5||m->computer_actor_count<0||m->computer_actor_count>5)return ENODATA;
 return 0;
}
static int players_ready(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_player_manager *m=g->players;
 if(m->construction_error||!m->empty_init_complete||m->empty_init_failure||!g->world||!g->world->constructing||
    !g->world->parent.constructed||!g->world->render||g->effect_settings!=&g->world->render->player_effects)return ENODATA;
 if(!g->effect_settings->constructed||!g->effect_settings->world)return ENODATA;
 for(unsigned i=0;i<6;i++){const struct ssx3_player_effect_setting *q=g->effect_settings->records[i].settings[8];
  if(!q||q->kind!=12||q->world!=g->effect_settings->world||q->binding.world!=g->effect_settings->world)return ENODATA;}
 if(g->world->closing||m->shutdown_stage||m->frame.active||m->phase_construct.kind||m->phase_retire_kind||
    m->mission_construct.stage||m->course_reset_stage||m->transition_reset_stage||m->populated_init.stage)return EBUSY;
 const struct ssx3_ai_paths *paths=&g->process->ai_paths;
 if(!paths->initialized||(paths->manager&&paths->manager!=m))return ENODATA;
 if(paths->replacing||paths->retiring)return EBUSY;
 if(paths->data.primary_count>INT32_MAX||paths->data.secondary_count>INT32_MAX)return EOVERFLOW;
 if((paths->data.primary_count&&!paths->data.primary)||(paths->data.secondary_count&&!paths->data.secondary))return ENODATA;
 return 0;
}
int ssx3_replay_original_players(struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *from,struct ssx3_replay_frame *to)
{
 int e=admit(g,from,to);if(e)return e;e=players_ready(g);if(e)return e;struct ssx3_player_manager *m=g->players;
 const struct span header[]={{0,18},{20,16}};e=normalized(from,to,36,header,2);if(e)return e;
 for(unsigned group=0;group<3;group++){int32_t count=group==0?m->human_count:group==1?m->computer_count:m->computer_actor_count;
  for(int32_t i=0;i<count;i++){struct ssx3_player *p=group==0?m->humans[i]:group==1?m->computers[i]:m->computer_actors[i];
   if(group==0){if(!m->owned_humans[i]||&m->owned_humans[i]->player!=p)return ENODATA;}
   else {struct ssx3_player_computer *owner=group==1?m->owned_computers[i]:m->owned_computer_actors[i];if(!owner||ssx3_player_computer_player(owner)!=p)return ENODATA;}
   e=player(g,p,from,to);if(e)return e;
  }
 }
 return copy(from,to,6u*2u*19u*8u);
}
int ssx3_replay_original_focus(struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *from,struct ssx3_replay_frame *to)
{
 int e=admit(g,from,to);if(e)return e;struct ssx3_player_focus_list *focus=g->players->focus;
 if(!focus||focus->count>6||!g->actor_registry||g->actor_registry->changes.focus!=focus)return ENODATA;
 const struct ssx3_grid_actor_change_queue *queue=&g->actor_registry->changes;
 if(focus->snapshot_active||focus->frame.stage)return EBUSY;if(queue->update_failure)return queue->update_failure;
 if(focus->state>512||focus->state>queue->capacity||(focus->state&&!queue->objects))return ENODATA;
 for(size_t i=0;i<focus->count;i++)if(!focus->entries[i].box)return ENODATA;
 e=copy(from,to,4);if(!e)e=copy(from,to,(uint32_t)focus->count*16u);if(e)return e;
 unsigned char bytes[4];e=ssx3_replay_frame_read(from,bytes,4);if(e)return e;uint32_t count=word(bytes);if(count>512)return EILSEQ;
 uint32_t remaining;e=ssx3_replay_frame_remaining(from,&remaining);if(e)return e;if(count>remaining/4u)return EILSEQ;
 e=ssx3_replay_frame_write(to,bytes,4);if(e)return e;
 for(uint32_t i=0;i<count;i++){e=ssx3_replay_frame_read(from,bytes,4);if(e)return e;if(word(bytes)==UINT32_MAX)return EILSEQ;e=ssx3_replay_frame_write(to,bytes,4);if(e)return e;}
 return 0;
}
