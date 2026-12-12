#include "native_gameplay_module_replay.h"
#include "native_gameplay_owner.h"
#include "native_gameplay_course_input.h"
#include "native_gameplay_state_five.h"
#include "native_replay_file.h"
#include "native_replay_timed_seek.h"
#include "native_script_runtime.h"
#include "native_replay_frames.h"
#include "native_player_manager.h"
#include "native_player_owner.h"
#include "native_replay_owner.h"
#include "native_replay_saved.h"
#include "native_game_services.h"
#include "native_game_process_context.h"
#include "native_first_state_owner.h"
#include <errno.h>
#include <string.h>
#include <stdlib.h>
static int state_two_live(const struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->state_two.active||g->state_two.stage!=25||!g->state_two.entry_done||g->state_two.exit_only||g->state_two.exit_owner||
    g->state_two.error||g->state_two.sound_owned||g->state_two.reset_owned||g->state_two.script_cancel_owned||
    !g->state_two.script||g->state_two.script!=g->script_channels||!g->process)return 0;
 if(g->state_two.stack_depth<0||g->state_two.stack_depth>=8)return 0;
 if(g->process->camera.frame_stack_index<g->state_two.stack_depth||
    g->process->camera.frame_stack[g->state_two.stack_depth]!=1)return 0;
 return 1;
}
static int state10_live(const struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->course||!g->course_phase.script||g->course_phase.script!=g->script_channels)return 0;
 if(g->course_phase.state10_entry_stage!=18||g->course_phase.state10_select_stage!=3||g->course_phase.state10_exit_stage||
    g->course_phase.state10_entry_error||g->course_phase.leaving||(g->course_phase.entry_stage&&g->course_phase.entry_stage!=6)||g->course_phase.update_stage||
    g->course_phase.state10_script_play_pending||g->course_phase.state10_wscript_pending||
    g->course_phase.state10_speech_pending||g->course_phase.state10_speech.stream||
    g->course_phase.career_music_owned||g->course_phase.mode_start_owned||g->course_phase.rebuild_pending||
    g->course_phase.retire_pending||g->course_phase.retirement_error||g->course_phase.retirement_operation_error)return 0;
 return 1;
}
static int admitted(struct ssx3_native_gameplay_state *g,int timed)
{
 if(g->process&&g->process->game_mode.selected_start.caller)return EBUSY;
 if(g->players&&g->players->contact_dispatching)return EBUSY;
 if(!timed&&g->players)for(unsigned i=0;i<6;i++)if(g->players->players[i]&&ssx3_player_impact_pending(&g->players->players[i]->impact_publication))return EBUSY;
 int course_restart_pause=g->pause_restart_inflight&&g->course_restart.running&&g->course_restart.owner&&
  g->course_restart.owner!=g&&!g->course_restart.stage&&ssx3_native_gameplay_course_input_owns_operation(g)&&
  g->state_service.current_present&&(g->state_service.current==2||g->state_service.current==3||g->state_service.current==4)&&
  !g->state_service.entry_incomplete;
 if(g->state_sixteen.entry_stage||g->state_sixteen.exit_stage||g->state_sixteen.select_stage||g->state_sixteen.script_owned||g->state_sixteen.ui_child||g->state_service.entry_incomplete||g->state_service.state_one_stage||g->state_service.state_one_update_stage||g->state_three_update.stage||g->state_service.state_four_stage||g->state_service.state_six_stage||
    g->course_phase.update_stage||(g->course_phase.state10_select_stage&&g->course_phase.state10_select_stage!=3)||(g->course_phase.state10_entry_stage&&g->course_phase.state10_entry_stage!=18)||(g->course_phase.state10_exit_stage&&g->course_phase.state10_exit_stage!=7)||g->course_phase.state10_script_play_pending||g->course_phase.state10_wscript_pending||g->course_phase.state10_speech_pending||g->course_phase.state10_speech.stream||(g->course_phase.entry_stage&&g->course_phase.entry_stage!=6)||g->course_phase.leaving||g->course_phase.career_music_owned||g->course_phase.mode_start_owned||g->course_phase.rebuild_pending||g->course_phase.retire_pending||
    (g->state_two.active&&(g->state_two.stage!=25||!g->state_two.entry_done||g->state_two.exit_only||g->state_two.exit_owner||g->state_two.sound_owned||g->state_two.reset_owned||g->state_two.script_cancel_owned))||
    g->state_thirteen.stage||g->state_thirteen.update_stage||g->state_fourteen.stage||g->state_fourteen.update_stage||
    g->state_fifteen.select_stage||(g->state_fifteen.active&&g->state_fifteen.entry_stage!=8)||g->state_fifteen.shape||
    g->state_fourteen.select_stage||g->state_fourteen.queue.stage||g->state_fourteen.transition.stage||g->state_fourteen.preload_started||
    g->state_thirteen.transition.stage||g->course_restart.stage||(g->pause_restart_inflight&&!course_restart_pause)||g->state_five.select_stage||g->state_five.update_stage||g->state_five.exit_stage||g->state_seven.select_stage||g->state_twelve.select_stage)return EBUSY;
 if(g->state_two.active&&g->state_two.error)return g->state_two.error;
 if(g->course_phase.state10_entry_error)return g->course_phase.state10_entry_error;
 if(g->course_phase.retirement_operation_error)return g->course_phase.retirement_operation_error;
 if(g->course_phase.retirement_error)return g->course_phase.retirement_error;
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
static int special_can_bind(struct ssx3_native_gameplay_state *g,int32_t target)
{
 if(target==13){if(g->state_thirteen.error)return g->state_thirteen.error;if(g->state_thirteen.active&&g->state_thirteen.script)return 0;}
 else if(target==14){if(g->state_fourteen.error)return g->state_fourteen.error;if(g->state_fourteen.active)return 0;}
 else if(target==15){if(g->state_fifteen.error)return g->state_fifteen.error;return 0;}
 else return EINVAL;
 return ssx3_gameplay_state_five_can_bind(g);
}
static int special_script(struct ssx3_native_gameplay_state *g,struct ssx3_native_script_runtime **slot,int acquire)
{
 struct ssx3_native_game_process_context *p=g->process;int e=pthread_mutex_lock(&p->script_lock);if(e)return e;
 struct ssx3_native_script_runtime *r=p->script_runtime;
 if(acquire){if(p->script_retiring||!r||r!=g->script_channels||r->channel_owner!=g||!r->course.channels_constructed)e=ENODATA;
  else if(r->phase_borrowers==UINT32_MAX)e=EOVERFLOW;else{++r->phase_borrowers;*slot=r;}}
 else if(!*slot||*slot!=r||!r->phase_borrowers)e=EINVAL;
 else{--r->phase_borrowers;*slot=NULL;}
 int u=pthread_mutex_unlock(&p->script_lock);return e?e:u;
}
static int special_bind(struct ssx3_native_gameplay_state *g,int32_t target,unsigned *bound)
{
 *bound=0;int e=special_can_bind(g,target);if(e)return e;
 if(target==13){if(g->state_thirteen.active&&g->state_thirteen.script)return 0;
  e=special_script(g,&g->state_thirteen.script,1);if(!g->state_thirteen.script)return e;
  g->state_thirteen.active=g->state_thirteen.snapshot_bound=1;}
 else if(target==14){if(g->state_fourteen.active)return 0;
  e=special_script(g,&g->state_fourteen.script,1);if(!g->state_fourteen.script)return e;
  g->state_fourteen.active=g->state_fourteen.snapshot_bound=1;}
 else {if(g->state_fifteen.active)return 0;g->state_fifteen.active=g->state_fifteen.snapshot_bound=1;g->state_fifteen.entry_stage=8;}
 *bound=1u<<(unsigned)(target-13);return e;
}
static int special_unbind(struct ssx3_native_gameplay_state *g,int32_t target)
{
 if(target==13){if(!g->state_thirteen.snapshot_bound)return 0;
  if(g->state_thirteen.stage||g->state_thirteen.update_stage||g->state_thirteen.transition.stage)return EBUSY;
  if(g->state_thirteen.channels_touched){g->state_thirteen.snapshot_bound=0;return 0;}
  int e=special_script(g,&g->state_thirteen.script,0);if(g->state_thirteen.script)return e?e:EBUSY;
  g->state_thirteen.active=g->state_thirteen.snapshot_bound=0;if(e)return e;}
 else if(target==14){if(!g->state_fourteen.snapshot_bound)return 0;
  if(g->state_fourteen.stage||g->state_fourteen.select_stage||g->state_fourteen.update_stage||g->state_fourteen.queue.stage||g->state_fourteen.transition.stage||g->state_fourteen.preload_started)return EBUSY;
  if(g->state_fourteen.menu||g->state_fourteen.stack_owned||g->state_fourteen.preload_owned||g->state_fourteen.channels_touched){g->state_fourteen.snapshot_bound=0;return 0;}
  int e=special_script(g,&g->state_fourteen.script,0);if(g->state_fourteen.script)return e?e:EBUSY;
  g->state_fourteen.active=g->state_fourteen.snapshot_bound=0;if(e)return e;}
 else if(target==15){if(!g->state_fifteen.snapshot_bound)return 0;
  if(g->state_fifteen.select_stage||g->state_fifteen.shape||g->state_fifteen.entry_stage!=8)return EBUSY;
  g->state_fifteen.active=g->state_fifteen.snapshot_bound=g->state_fifteen.entry_stage=0;}
 else return EINVAL;return 0;
}
int ssx3_gameplay_module_replay_preflight(struct ssx3_native_gameplay_state *g,const struct ssx3_replay_frame *f)
{
 if(!g||!g->constructed||!g->state_service.source_fields_initialized||!f)return EINVAL;
 if(f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return ENOTSUP;
 if(g->state_service.module_snapshot_active||g->state_service.module_snapshot_damaged)return EBUSY;
 int e=admitted(g,0);if(e)return e;
 struct ssx3_native_gameplay_state *saved=malloc(sizeof *saved);if(!saved)return ENOMEM;
 e=scan_module_fields(g,f,saved);
 if(!e){
  int32_t from=g->state_service.current_present?g->state_service.current:0;
  int32_t to=saved->state_service.current;
  if((uint32_t)to>16)to=0;
  int five_live=g->state_five.active&&g->state_five.entry_stage==5&&g->state_five.script&&g->state_five.script==g->script_channels&&!g->state_five.update_stage&&!g->state_five.exit_stage&&!g->state_five.error;
  int transient=0;int32_t origin=0;
  if(g->replay&&g->replay->saved_frame){e=saved_selector(g,&origin);if(e){free(saved);return e;}}
  int playback=g->replay&&g->replay->state>0&&g->replay->state<10;
  if(playback&&(recorded_frame(g->replay,f)||ssx3_replay_timed_seek_owns(g,f))&&(ssx3_native_replay_file_playback(g->replay)||(origin>=1&&origin<=16)))transient=1;
  else if(playback&&origin>=1&&origin<=16&&to==origin&&g->replay->saved_frame&&
   f->payload==g->replay->saved_frame->payload&&ssx3_native_replay_restoring_saved(g->replay,g->replay->saved_frame))transient=1;
  if((from==2||from==5||from==7||from==10||from==12||from==13||from==14||from==15||
      to==2||to==5||to==7||to==10||to==12||to==13||to==14||to==15)&&from!=to&&!transient)e=ENOTSUP;
  else if(to==2&&!state_two_live(g))e=ENOTSUP;
  else if(to==10&&!state10_live(g))e=ENOTSUP;
  else if(to==5&&!five_live){if(!transient)e=ENOTSUP;else e=ssx3_gameplay_state_five_can_bind(g);}
  else if(to==5&&!transient&&g->state_service.state_five_phase!=saved->state_service.state_five_phase)e=ENOTSUP;
  else if(to==7&&!g->state_seven.active&&!transient)e=ENOTSUP;
  else if(to==12&&!transient&&(!g->players||g->players->state_flag_8c!=1))e=ENOTSUP;
  else if(to==13||to==14||to==15){
   if(to==13&&saved->state_thirteen.phase>3)e=EILSEQ;
   else if(to==14&&(saved->state_fourteen.phase>3||saved->state_fourteen.argument<0||saved->state_fourteen.argument>3))e=EILSEQ;
   else if(transient)e=special_can_bind(g,to);
   else if(to==13&&(!g->state_thirteen.active||(g->state_thirteen.phase<3&&(!g->state_thirteen.script||g->state_thirteen.script!=g->script_channels))||g->state_thirteen.phase!=saved->state_thirteen.phase||g->state_thirteen.special!=saved->state_thirteen.special))e=ENOTSUP;
   else if(to==14&&(!g->state_fourteen.active||!g->state_fourteen.script||g->state_fourteen.script!=g->script_channels||g->state_fourteen.phase!=saved->state_fourteen.phase||g->state_fourteen.argument!=saved->state_fourteen.argument))e=ENOTSUP;
   else if(to==15&&(!g->state_fifteen.active||g->state_fifteen.entry_stage!=8))e=ENOTSUP;
  }
 }
 free(saved);return e;
}
int ssx3_gameplay_module_replay_write(struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *f)
{
 if(!g||!g->constructed||!g->state_service.source_fields_initialized||!f)return EINVAL;
 if(f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return ENOTSUP;
 if(g->state_service.module_snapshot_active||g->state_service.module_snapshot_damaged)return EBUSY;
 int e=admitted(g,g->schedule.checkpoint_writer==f);if(e)return e;
 e=ssx3_gameplay_snapshot_prefix_write(g,f);if(e)return e;
 return fields(g,f,0);
}
int ssx3_gameplay_module_replay_prepare(struct ssx3_gameplay_module_replay_restore *r,struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *f,int *done)
{
 if(!r||!g||!g->constructed||!g->state_service.source_fields_initialized||!f||!done)return EINVAL;
 *done=0;if(f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return ENOTSUP;
 if(r->stage&&(r->game!=g||r->frame!=f))return EBUSY;
 if(r->aborting)return EBUSY;if(r->error)return r->error;
 if(!r->stage){if(g->state_service.module_snapshot_active)return EBUSY;int e=admitted(g,0);if(e)return e;e=ssx3_gameplay_module_replay_preflight(g,f);if(e)return e;
  struct ssx3_native_gameplay_state *saved=malloc(sizeof *saved);if(!saved)return ENOMEM;
  e=scan_module_fields(g,f,saved);int32_t target=saved->state_service.current;free(saved);if(e)return e;
  if(target==5&&!g->state_five.active){e=ssx3_gameplay_state_five_bind(g);
   r->five_bound_here=g->state_five.snapshot_bound;
   if(e){if(r->five_bound_here){g->state_service.module_snapshot_active=1;r->game=g;r->frame=f;r->stage=1;r->error=e;}return e;}}
  if(target>=13&&target<=15){unsigned bound=0;e=special_bind(g,target,&bound);r->special_bound_here=bound;
   if(e){if(bound){g->state_service.module_snapshot_active=1;r->game=g;r->frame=f;r->stage=1;r->error=e;}return e;}}
  g->state_service.module_snapshot_active=1;r->game=g;r->frame=f;r->stage=1;}
 if(r->stage==1){int ready=0;int e=ssx3_gameplay_snapshot_prefix_prepare(&r->prefix,g,f,&ready);
  if(e){if(r->prefix.error)r->error=r->prefix.error;else if(e!=EBUSY&&e!=EAGAIN)r->error=e;return e;}
  if(!ready)return EBUSY;r->stage=2;
 }
 if(r->stage==2){int e=fields(g,f,1);if(e){r->error=e;return e;}r->stage=3;}
 if(r->stage==4){*done=1;return 0;}
 if(g->state_service.current!=5&&g->state_five.active){int e=ssx3_gameplay_state_five_unbind(g);if(e){r->error=e;return e;}}
 for(int32_t target=13;target<=15;target++)if(g->state_service.current!=target){int e=special_unbind(g,target);if(e){r->error=e;return e;}}
 if(g->state_service.current==7)g->state_seven.active=1;else g->state_seven.active=0;
 if((uint32_t)g->state_service.current>16)g->state_service.current=0;
 if((uint32_t)g->state_service.previous>16)g->state_service.previous=0;
 g->state_service.current_present=g->state_service.current!=0;
 g->state_service.previous_present=g->state_service.previous!=0;
 r->stage=4;*done=1;return 0;
}
int ssx3_gameplay_module_replay_finish(struct ssx3_gameplay_module_replay_restore *r,int *done)
{
 if(!r||!done)return EINVAL;*done=0;if(r->aborting)return EBUSY;if(r->error)return r->error;
 if(r->stage!=4||!r->game||!r->game->state_service.module_snapshot_active)return EINVAL;
 int ready=0;int e=ssx3_gameplay_snapshot_prefix_finish(&r->prefix,&ready);
 if(e){if(r->prefix.error)r->error=r->prefix.error;else if(e!=EBUSY&&e!=EAGAIN)r->error=e;return e;}
 if(!ready)return EBUSY;r->game->state_service.module_snapshot_active=r->game->state_service.module_snapshot_damaged=0;
 memset(r,0,sizeof *r);*done=1;return 0;
}
int ssx3_gameplay_module_replay_restore(struct ssx3_gameplay_module_replay_restore *r,struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *f,int *done)
{
 if(!done)return EINVAL;*done=0;int prepared=0;int e=ssx3_gameplay_module_replay_prepare(r,g,f,&prepared);if(e)return e;
 return prepared?ssx3_gameplay_module_replay_finish(r,done):EBUSY;
}

int ssx3_gameplay_module_replay_abort_continue(struct ssx3_gameplay_module_replay_restore *r,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!r||!r->stage)return EINVAL;
 if(r->cancel_running)return EBUSY;r->cancel_running=1;int error=0;
 if(!r->aborting){r->aborting=1;r->cancel.operation_error=r->error;}
 if(r->prefix.stage){struct ssx3_sound_cancel_outcome child={0};error=ssx3_gameplay_snapshot_prefix_abort_continue(&r->prefix,&child);
  if(child.operation_error&&!r->cancel.operation_error)r->cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!r->cancel.cleanup_error)r->cancel.cleanup_error=child.cleanup_error;if(!child.completed)goto pending;}
 if(r->five_bound_here&&r->game->state_five.snapshot_bound){error=ssx3_gameplay_state_five_unbind(r->game);
  if(r->game->state_five.snapshot_bound)goto pending;if(error&&!r->cancel.cleanup_error)r->cancel.cleanup_error=error;r->five_bound_here=0;}
 for(int32_t target=13;target<=15;target++)if(r->special_bound_here&(1u<<(unsigned)(target-13))){error=special_unbind(r->game,target);
  unsigned retained=target==13?r->game->state_thirteen.snapshot_bound:target==14?r->game->state_fourteen.snapshot_bound:r->game->state_fifteen.snapshot_bound;
  if(retained)goto pending;if(error&&!r->cancel.cleanup_error)r->cancel.cleanup_error=error;r->special_bound_here&=~(1u<<(unsigned)(target-13));}
 r->game->state_service.module_snapshot_damaged=1;r->game->state_service.module_snapshot_active=0;
 *out=r->cancel;out->completed=1;memset(r,0,sizeof *r);return out->cleanup_error;
pending:r->cancel_running=0;*out=r->cancel;return error?error:EBUSY;
}
int ssx3_gameplay_module_replay_abort(struct ssx3_gameplay_module_replay_restore *r)
{struct ssx3_sound_cancel_outcome out={0};int error=ssx3_gameplay_module_replay_abort_continue(r,&out);return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):error;}
int ssx3_replay_original_module(struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *from,struct ssx3_replay_frame *to)
{
 if(!g||!g->constructed||!from||!to||from==to)return EINVAL;
 if(from->encoding!=SSX3_REPLAY_FRAME_ORIGINAL||to->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 struct ssx3_replay_frame scan=*from;unsigned char header[96],objects[240],scalars[122];
 for(unsigned i=0;i<15;i++){int e=ssx3_replay_frame_read(&scan,header,96);if(e)return e;
  uint32_t count=(uint32_t)header[92]|(uint32_t)header[93]<<8|(uint32_t)header[94]<<16|(uint32_t)header[95]<<24;
  if(count>60)return ERANGE;e=ssx3_replay_frame_read(&scan,objects,count*4);if(e)return e;}
 int e=ssx3_replay_frame_read(&scan,scalars,122);if(e)return e;
 size_t bytes=(size_t)(scan.read_cursor-from->read_cursor);if(bytes>UINT32_MAX)return EOVERFLOW;
 e=ssx3_replay_frame_write(to,from->read_cursor,(uint32_t)bytes);if(e)return e;
 from->read_cursor=scan.read_cursor;return 0;
}
