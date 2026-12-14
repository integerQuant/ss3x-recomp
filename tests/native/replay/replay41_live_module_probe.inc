#include "replay/gameplay_module_replay.h"
#include "gameplay/ui/screen9.h"
#include "gameplay/states/state_transition.h"
#include "services/process/execution_manager.h"
#include "services/game/game_services.h"
static int replay41_saved_five_fields(struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *f,int32_t *current,int32_t *phase,int32_t *countdown)
{
 struct ssx3_replay_frame scan=*f;ssx3_replay_frame_rewind_read(&scan);
 int e=ssx3_game_services_replay_scan(g->process->frontend->services,&scan);if(e)return e;
 unsigned char header[96],objects[240];
 for(unsigned i=0;i<15;i++){e=ssx3_replay_frame_read(&scan,header,sizeof header);if(e)return e;
  uint32_t n=(uint32_t)header[92]|(uint32_t)header[93]<<8|(uint32_t)header[94]<<16|(uint32_t)header[95]<<24;
  if(n>60)return ERANGE;e=ssx3_replay_frame_read(&scan,objects,n*4);if(e)return e;}
 int32_t fields[15];e=ssx3_replay_frame_read(&scan,fields,sizeof fields);if(e)return e;
 *current=fields[0];*phase=fields[13];*countdown=fields[14];return 0;
}
struct replay41_live_module_call {
 struct ssx3_native_gameplay_state *game;
 struct ssx3_gameplay_module_replay_restore restore;
 struct ssx3_replay_frame frame,short_frame,enclosing;
 int operation,error,done;
 int32_t pending,argument;
 size_t module_offset;
};
static void replay41_live_module_source(void *payload)
{
 struct replay41_live_module_call *c=payload;
 if(c->operation==1)c->error=ssx3_gameplay_module_replay_write(c->game,&c->frame);
 else if(c->operation==2)c->error=ssx3_gameplay_module_replay_restore(&c->restore,c->game,&c->frame,&c->done);
 else if(c->operation==3)c->error=ssx3_gameplay_module_replay_restore(&c->restore,c->game,&c->short_frame,&c->done);
 else if(c->operation==4)c->error=ssx3_gameplay_state_request_deferred(c->game,c->pending,c->argument);
 else if(c->operation==5)c->error=ssx3_gameplay_module_replay_abort(&c->restore);
 else if(c->operation==6){struct ssx3_game_services_owner *s=c->game->process->frontend->services;
  c->error=ssx3_game_services_replay_process_write(s,&c->enclosing);
  if(!c->error)c->error=ssx3_game_services_replay_write(s,&c->enclosing);
  if(!c->error){c->module_offset=c->enclosing.bytes;c->error=ssx3_gameplay_module_replay_write(c->game,&c->enclosing);}}
 else if(c->operation==7){struct ssx3_replay_frame scan=c->enclosing;
  ssx3_replay_frame_rewind_read(&scan);c->error=ssx3_game_services_replay_scan(c->game->process->frontend->services,&scan);
  if(!c->error&&(size_t)(scan.read_cursor-scan.payload)!=c->module_offset)c->error=EIO;
  if(!c->error)c->error=ssx3_gameplay_module_replay_preflight(c->game,&scan);
  if(!c->error&&(size_t)(scan.read_cursor-scan.payload)!=c->module_offset)c->error=EIO;}
 else c->error=EINVAL;
}
static int replay41_live_module_call_source(struct player_speech_fixture *f,struct replay41_live_module_call *c)
{
 struct ssx3_native_execution_manager **slot=c->game->process->frontend->renderer_owner->execution_slot;int error=0;
 (void)f;
 if(!slot||!*slot)return ENODATA;
 if(!ssx3_native_execution_manager_call_source(*slot,replay41_live_module_source,c,&error))return error?error:EIO;
 return c->error;
}
static struct replay41_live_module_call *replay41_live_retained;
static int replay41_live_module_retire(struct player_speech_fixture *f)
{
 struct replay41_live_module_call *c=replay41_live_retained;if(!c)return 0;
 if(c->restore.stage){c->operation=5;int e=replay41_live_module_call_source(f,c);if(c->restore.stage)return e?e:EBUSY;}
 int e=ssx3_replay_frame_close(&c->short_frame);if(e)return e;
 e=ssx3_replay_frame_close(&c->frame);if(e)return e;
 e=ssx3_replay_frame_close(&c->enclosing);if(e)return e;
 free(c);replay41_live_retained=NULL;return 0;
}
static int replay41_live_module_probe(struct player_speech_fixture *f,struct ssx3_native_gameplay_state *g)
{
 if(replay41_live_retained)return EBUSY;
 struct replay41_live_module_call *owned=calloc(1,sizeof *owned);if(!owned)return ENOMEM;
 replay41_live_retained=owned;owned->game=g;
 #define c (*owned)
 int e=0,first=0;
 int32_t current=g->state_service.current,old_pending=g->state_service.pending,old_argument=g->state_service.pending_argument;
 struct ssx3_native_script_runtime *script=current==5?g->state_five.script:current==13?g->state_thirteen.script:current==14?g->state_fourteen.script:NULL;
 unsigned active=current==5?g->state_five.active:current==13?g->state_thirteen.active:current==14?g->state_fourteen.active:g->state_fifteen.active;
 if(!g->surface_effects||!g->snowfall||!active){e=ENODATA;goto out;}
 e=ssx3_replay_frame_allocate(&c.frame,65536);if(e)goto out;
 c.operation=1;e=replay41_live_module_call_source(f,&c);if(e)goto out;
 e=ssx3_replay_frame_allocate(&c.enclosing,65536);if(e)goto out;
 c.operation=6;e=replay41_live_module_call_source(f,&c);if(e)goto out;
 c.operation=7;e=replay41_live_module_call_source(f,&c);if(e)goto out;
 if(c.frame.bytes<123){e=EIO;goto out;}
 e=ssx3_replay_frame_bind_native(&c.short_frame,&c.frame,c.frame.payload,c.frame.bytes-1);if(e)goto out;
 c.operation=3;c.done=0;e=replay41_live_module_call_source(f,&c);
 if(e!=ENODATA||c.done||c.restore.stage||g->state_service.module_snapshot_active||g->state_service.current!=current||g->state_service.pending!=old_pending||g->state_service.pending_argument!=old_argument||c.short_frame.read_cursor!=c.short_frame.payload){e=EIO;goto out;}
 e=ssx3_replay_frame_close(&c.short_frame);if(e)goto out;
 for(unsigned cycle=0;cycle<2;cycle++){
  c.operation=4;c.pending=old_pending;c.argument=old_argument^1;e=replay41_live_module_call_source(f,&c);if(e)goto out;
  if(g->state_service.pending_argument!=(old_argument^1)){e=EIO;goto out;}
  ssx3_replay_frame_rewind_read(&c.frame);c.operation=2;c.done=0;double deadline=active_draw_time()+30.0;
  do{e=replay41_live_module_call_source(f,&c);if(c.done)break;if(e!=EBUSY||c.restore.error)goto out;
   e=active_draw_pump(f);if(e)goto out;if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}}
  while(!c.done);
  if(g->state_service.current!=current||!g->state_service.current_present||g->state_service.pending!=old_pending||g->state_service.pending_argument!=old_argument||g->state_service.module_snapshot_active||g->state_service.module_snapshot_damaged||
     (current==5&&(!g->state_five.active||g->state_five.script!=script))||
     (current==13&&(!g->state_thirteen.active||g->state_thirteen.script!=script))||
     (current==14&&(!g->state_fourteen.active||g->state_fourteen.script!=script))||
     (current==15&&!g->state_fifteen.active)){e=EIO;goto out;}
 }
 fprintf(stderr,"REPLAY41_MODULE_LIVE_PASS state=%d real_owner_process_service_scan_short_refusal_pending_restore_reuse=2\n",current);
out:
 first=e;
 {double deadline=active_draw_time()+30.0;
  while(replay41_live_retained){e=replay41_live_module_retire(f);if(!replay41_live_retained){if(e&&!first)first=e;break;}
   if(e!=EBUSY&&e!=EAGAIN){if(!first)first=e?e:EIO;break;}
   e=active_draw_pump(f);if(e){if(!first)first=e;break;}if(active_draw_time()>deadline){if(!first)first=ETIMEDOUT;break;}}
 }
 #undef c
 return first;
}
