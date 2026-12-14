#include "replay/replay_original.h"
#include "replay/replay_original_wscript.h"
#include "replay/replay_frames.h"
#include "gameplay/session/owner.h"
#include "services/startup/startup_states.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "services/process/actor.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
static int copy(struct ssx3_replay_frame *from,struct ssx3_replay_frame *to,uint32_t bytes)
{unsigned char p[256];while(bytes){unsigned n=bytes>sizeof p?sizeof p:bytes;int e=ssx3_replay_frame_read(from,p,n);if(e)return e;e=ssx3_replay_frame_write(to,p,n);if(e)return e;bytes-=n;}return 0;}
static uint32_t word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int crowd3d(struct ssx3_replay_frame *from,struct ssx3_replay_frame *to)
{
 for(unsigned i=0;i<5;i++){unsigned char id[4];int e=ssx3_replay_frame_read(from,id,4);if(!e)e=ssx3_replay_frame_write(to,id,4);if(e)return e;uint32_t key=word(id);if(key==UINT32_MAX)continue;
  unsigned char p[0x10c];e=ssx3_replay_frame_read(from,p,sizeof p);if(e)return e;if(word(p)>32||word(p+8)!=key)return EILSEQ;uint32_t count=0;for(unsigned j=0;j<32;j++)if(word(p+12+8*j)!=UINT32_MAX)count++;if(count!=word(p))return EILSEQ;e=ssx3_replay_frame_write(to,p,sizeof p);if(e)return e;
 }return 0;
}
static int effects(struct ssx3_replay_frame *from,struct ssx3_replay_frame *to)
{
 for(unsigned i=0;i<4;i++){unsigned char p[12];int e=ssx3_replay_frame_read(from,p,4);if(e)return e;uint32_t present=word(p);if(present>1)return EILSEQ;e=ssx3_replay_frame_write(to,p,4);if(e)return e;if(!present)continue;
  e=ssx3_replay_frame_read(from,p,8);if(e)return e;uint32_t capacity=word(p),count=word(p+4);if(capacity>INT32_MAX||count>capacity)return EILSEQ;uint32_t remaining;e=ssx3_replay_frame_remaining(from,&remaining);if(e)return e;if(remaining<0x114||count>(remaining-0x114)/4)return EILSEQ;e=ssx3_replay_frame_write(to,p,8);if(!e)e=copy(from,to,0xd8);if(e)return e;
  e=ssx3_replay_frame_read(from,p,12);if(e)return e;p[9]=p[10]=p[11]=0;e=ssx3_replay_frame_write(to,p,12);if(!e)e=copy(from,to,48);if(!e)e=copy(from,to,count*4);if(e)return e;
 }return 0;
}
int ssx3_replay_original_frame(struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *from,struct ssx3_replay_frame *to)
{
 if(!g||!g->constructed||!g->process||!g->process->frontend||!g->process->frontend->services||!g->actor_registry||!g->actor_registry->script_loan||!g->module_parent||!g->module_parent->source_actor||!from||!to||from==to||from->encoding!=SSX3_REPLAY_FRAME_ORIGINAL||to->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 if(!ssx3_native_actor_is_current(g->module_parent->source_actor))return EPERM;if(to->bytes||to->program_count||to->collision_count||to->reference_borrowers||to->reference_owner)return EBUSY;
 ssx3_replay_frame_rewind_read(from);struct ssx3_replay_frame scan=*from;int e=ssx3_game_services_replay_scan(g->process->frontend->services,&scan);if(e)return e;
 size_t prefix=(size_t)(scan.read_cursor-from->payload);if(prefix>UINT32_MAX)return EOVERFLOW;e=copy(from,to,(uint32_t)prefix);if(e)return e;
 e=ssx3_replay_original_module(g,from,to);if(!e)e=ssx3_replay_original_players(g,from,to);if(!e)e=copy(from,to,128);if(!e)e=ssx3_replay_original_wscript(g->actor_registry->script_loan,from,to);if(!e)e=copy(from,to,512);if(!e)e=crowd3d(from,to);if(!e)e=effects(from,to);if(!e)e=ssx3_replay_original_actors(g,from,to);if(!e)e=ssx3_replay_original_focus(g,from,to);if(e)return e;
 uint32_t remaining;e=ssx3_replay_frame_remaining(from,&remaining);if(e)return e;if(remaining)return EILSEQ;
 to->tick=from->tick;to->sequence=from->sequence;to->flags=from->flags;memcpy(to->offsets,from->offsets,sizeof to->offsets);ssx3_replay_frame_rewind_read(to);return 0;
}
