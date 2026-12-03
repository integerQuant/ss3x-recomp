#include "native_gameplay_module_replay.h"
#include "native_gameplay_owner.h"
#include "native_gameplay_state_five.h"
#include "native_replay_frames.h"
#include "native_player_manager.h"
#include "native_replay_owner.h"
#include "native_replay_saved.h"
#include "native_game_services.h"
#include "native_game_process_context.h"
#include "native_first_state_owner.h"
#include <errno.h>
#include <string.h>
#include <stdlib.h>
static int admitted(struct ssx3_native_gameplay_state *g)
{
 if(g->state_service.entry_incomplete||g->state_service.state_one_stage||g->state_service.state_one_update_stage||g->state_three_update.stage||g->state_service.state_four_stage||g->state_service.state_six_stage||g->course_phase.update_stage||
    g->state_thirteen.stage||g->state_thirteen.update_stage||g->state_fourteen.stage||g->state_fourteen.update_stage||
    g->course_restart.stage||g->pause_restart_inflight||g->state_five.select_stage||g->state_five.update_stage||g->state_five.exit_stage||g->state_seven.select_stage||g->state_twelve.select_stage)return EBUSY;
 if(g->state_service.current_present&&g->state_service.current==5&&(!g->state_five.active||g->state_five.entry_stage!=5||!g->state_five.script))return ENOTSUP;
 if(g->state_five.active&&g->state_five.error)return g->state_five.error;
 return 0;
}
static int fields(struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *f,int read)
{
 int e;
#define FIELD(x) do {e=read?ssx3_replay_frame_read(f,&(x),sizeof(x)):ssx3_replay_frame_write(f,&(x),sizeof(x));if(e)return e;} while(0)
 FIELD(g->state_service.current);
 FIELD(g->state_service.previous);
 FIELD(g->state_service.pending);
 FIELD(g->state_service.pending_argument);
 FIELD(g->state_service.state_one_target);
 FIELD(g->state_service.state_one_wait_gate);
 FIELD(g->state_service.state_one_script_flag);
 FIELD(g->state_service.state_one_mode);
 FIELD(g->state_service.state_one_ready);
 FIELD(g->state_service.state_two_target);
 FIELD(g->state_service.state_three_target);
 FIELD(g->state_service.state_four_target);
 FIELD(g->state_service.state_five_target);
 FIELD(g->state_service.state_five_phase);
 FIELD(g->state_service.state_five_countdown);
 FIELD(g->state_service.state_six_target);
 FIELD(g->state_service.state_seven_target);
 FIELD(g->state_service.state_eight_target);
 FIELD(g->state_service.state_nine_target);
 FIELD(g->course_phase.state10_mode);
 FIELD(g->course_phase.state);
 FIELD(g->course_phase.special);
 FIELD(g->course_phase.ticks);
 FIELD(g->state_service.state_eleven_target);
 FIELD(g->state_service.state_twelve_target);
 FIELD(g->state_service.state_thirteen_target);
 FIELD(g->state_thirteen.phase);
 FIELD(g->state_thirteen.ticks);
 FIELD(g->state_thirteen.special);
 FIELD(g->state_service.state_fourteen_target);
 FIELD(g->state_fourteen.phase);
 FIELD(g->state_fourteen.argument);
 FIELD(g->state_fourteen.ready);
 FIELD(g->state_fourteen.target);
 FIELD(g->state_service.state_fifteen_target);
#undef FIELD
 return 0;
}
static int scan_module_fields(struct ssx3_native_gameplay_state *g,const struct ssx3_replay_frame *f,struct ssx3_native_gameplay_state *saved)
{
 struct ssx3_replay_frame scan=*f;
 unsigned char header[96],objects[240];
 for(unsigned i=0;i<15;i++){
  int e=ssx3_replay_frame_read(&scan,header,sizeof header);if(e)return e;
  uint32_t count=(uint32_t)header[92]|(uint32_t)header[93]<<8|(uint32_t)header[94]<<16|(uint32_t)header[95]<<24;
  if(count>60)return ERANGE;
  e=ssx3_replay_frame_read(&scan,objects,count*4);if(e)return e;
 }
 memcpy(saved,g,sizeof *saved);return fields(saved,&scan,1);
}
static int saved_selector(struct ssx3_native_gameplay_state *g,int32_t *selector)
{
 if(!g||!selector)return EINVAL;
 if(!g->replay||!g->replay->saved_frame||!g->process||!g->process->frontend||!g->process->frontend->services)return ENODATA;
 struct ssx3_replay_frame scan=*g->replay->saved_frame;ssx3_replay_frame_rewind_read(&scan);
 int e=ssx3_game_services_replay_scan(g->process->frontend->services,&scan);if(e)return e;
 struct ssx3_native_gameplay_state *saved=malloc(sizeof *saved);if(!saved)return ENOMEM;
 e=scan_module_fields(g,&scan,saved);if(!e)*selector=saved->state_service.current;free(saved);return e;
}
static int recorded_frame(const struct ssx3_native_replay *r,const struct ssx3_replay_frame *f)
{
 const struct ssx3_replay_frame *owner=f;while(owner->reference_owner)owner=owner->reference_owner;
 const struct ssx3_replay_frame *p=r->frames.recorded.first;
 for(uint32_t i=0;p&&i<r->frames.recorded.count&&i<16;i++,p=p->next)
  if((p==owner||(!f->reference_owner&&p->bytes==f->bytes))&&p->payload==f->payload&&f->bytes<=p->bytes&&p->encoding==f->encoding)return 1;
 return 0;
}
int ssx3_gameplay_module_replay_preflight(struct ssx3_native_gameplay_state *g,const struct ssx3_replay_frame *f)
{
 if(!g||!g->constructed||!f)return EINVAL;
 if(f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return ENOTSUP;
 struct ssx3_native_gameplay_state *saved=malloc(sizeof *saved);if(!saved)return ENOMEM;
 int e=scan_module_fields(g,f,saved);
 if(!e){
  int32_t from=g->state_service.current_present?g->state_service.current:0;
  int32_t to=saved->state_service.current;
  if((uint32_t)to>16)to=0;
  int five_live=g->state_five.active&&g->state_five.entry_stage==5&&g->state_five.script&&!g->state_five.update_stage&&!g->state_five.exit_stage&&!g->state_five.error;
  int transient=0;int32_t origin=0;
  if(g->replay&&g->replay->saved_frame){e=saved_selector(g,&origin);if(e){free(saved);return e;}}
  if(origin==5||origin==7){
   int candidate=from==3||from==4||from==5||from==7||from==12;
   if(candidate&&(to==3||to==4||to==5)&&g->replay->state>0&&g->replay->state<10&&recorded_frame(g->replay,f))transient=1;
   else if(candidate&&to==origin&&f->payload==g->replay->saved_frame->payload&&
    ssx3_native_replay_restoring_saved(g->replay,g->replay->saved_frame))transient=1;
  }
  if((from==5||from==7||from==12||from==13||from==14||from==15||to==5||to==7||to==12||to==13||to==14||to==15)&&from!=to&&!transient)e=ENOTSUP;
  else if(to==5&&!five_live){if(!transient)e=ENOTSUP;else e=ssx3_gameplay_state_five_can_bind(g);}
  else if(to==5&&!transient&&g->state_service.state_five_phase!=saved->state_service.state_five_phase)e=ENOTSUP;
  else if(to==7&&!g->state_seven.active&&!transient)e=ENOTSUP;
  else if(to==12&&(!g->players||g->players->state_flag_8c!=1))e=ENOTSUP;
  else if(to==13&&(!g->state_thirteen.active||(g->state_thirteen.phase<3&&!g->state_thirteen.script)||g->state_thirteen.phase!=saved->state_thirteen.phase||g->state_thirteen.special!=saved->state_thirteen.special))e=ENOTSUP;
  else if(to==14&&(!g->state_fourteen.active||!g->state_fourteen.script||g->state_fourteen.phase!=saved->state_fourteen.phase||g->state_fourteen.argument!=saved->state_fourteen.argument))e=ENOTSUP;
  else if(to==15&&!g->state_fifteen.active)e=ENOTSUP;
 }
 free(saved);return e;
}
int ssx3_gameplay_module_replay_write(struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *f)
{
 if(!g||!g->constructed||!g->state_service.source_fields_initialized||!f)return EINVAL;
 if(f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return ENOTSUP;
 if(g->state_service.module_snapshot_active||g->state_service.module_snapshot_damaged)return EBUSY;
 int e=admitted(g);if(e)return e;
 e=ssx3_gameplay_snapshot_prefix_write(g,f);if(e)return e;
 return fields(g,f,0);
}
int ssx3_gameplay_module_replay_restore(struct ssx3_gameplay_module_replay_restore *r,struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *f,int *done)
{
 if(!r||!g||!g->constructed||!g->state_service.source_fields_initialized||!f||!done)return EINVAL;
 *done=0;if(f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return ENOTSUP;
 if(r->stage&&(r->game!=g||r->frame!=f))return EBUSY;
 if(r->error)return r->error;
 if(!r->stage){if(g->state_service.module_snapshot_active)return EBUSY;int e=admitted(g);if(e)return e;e=ssx3_gameplay_module_replay_preflight(g,f);if(e)return e;
  struct ssx3_native_gameplay_state *saved=malloc(sizeof *saved);if(!saved)return ENOMEM;
  e=scan_module_fields(g,f,saved);int32_t target=saved->state_service.current;free(saved);if(e)return e;
  if(target==5&&!g->state_five.active){e=ssx3_gameplay_state_five_bind(g);if(e)return e;r->five_bound_here=1;}
  g->state_service.module_snapshot_active=1;r->game=g;r->frame=f;r->stage=1;}
 if(r->stage==1){int ready=0;int e=ssx3_gameplay_snapshot_prefix_restore(&r->prefix,g,f,&ready);
  if(e){if(r->prefix.error)r->error=r->prefix.error;else if(e!=EBUSY&&e!=EAGAIN)r->error=e;return e;}
  if(!ready)return EBUSY;r->stage=2;
 }
 if(r->stage==2){int e=fields(g,f,1);if(e){r->error=e;return e;}r->stage=3;}
 if(g->state_service.current!=5&&g->state_five.active){int e=ssx3_gameplay_state_five_unbind(g);if(e){r->error=e;return e;}}
 if(g->state_service.current==7)g->state_seven.active=1;else g->state_seven.active=0;
 if((uint32_t)g->state_service.current>16)g->state_service.current=0;
 if((uint32_t)g->state_service.previous>16)g->state_service.previous=0;
 g->state_service.current_present=g->state_service.current!=0;
 g->state_service.previous_present=g->state_service.previous!=0;
 g->state_service.module_snapshot_active=g->state_service.module_snapshot_damaged=0;
 memset(r,0,sizeof *r);*done=1;return 0;
}
int ssx3_gameplay_module_replay_abort(struct ssx3_gameplay_module_replay_restore *r)
{
 if(!r||!r->stage)return EINVAL;
 if(r->prefix.stage){int e=ssx3_gameplay_snapshot_prefix_abort(&r->prefix);if(r->prefix.stage)return e?e:EBUSY;if(e&&!r->error)r->error=e;}
 if(r->five_bound_here&&r->game->state_five.snapshot_bound){int e=ssx3_gameplay_state_five_unbind(r->game);if(e)return e;r->five_bound_here=0;}
 int e=r->error;r->game->state_service.module_snapshot_damaged=1;
 r->game->state_service.module_snapshot_active=0;memset(r,0,sizeof *r);return e;
}
