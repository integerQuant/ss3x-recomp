#include "gameplay/gameplay_ui_runtime.h"
#include "audio/sound_cancel_outcome.h"
#include "gameplay/gameplay_owner.h"
#include "replay/replay_restore.h"
#include "gameplay/gameplay_hud_ui.h"
#include "frontend/ui_update.h"
#include "frontend/ui_engine.h"
#include "frontend/ui_context_lookup.h"
#include "frontend/fe_ui_context.h"
#include "gameplay/gameplay_screen9.h"
#include "gameplay/gameplay_replay_ui.h"
#include "gameplay/gameplay_replay_save.h"
#include "gameplay/gameplay_challenge_ui.h"
#include "gameplay/gameplay_message_center.h"
#include "rendering/gameplay_actor_registry.h"
#include "scripts/wscript_process.h"
#include "gameplay/gameplay_course_input.h"
#include "gameplay/game_view_process.h"
#include "replay/replay_owner.h"
#include "replay/replay_timeline.h"
#include "services/game_process_context.h"
#include "gameplay/gameplay_choice.h"
#include "gameplay/gameplay_profile.h"
#include "gameplay/gameplay_lodge_prompt.h"
#include "gameplay/gameplay_session_map.h"
#include "gameplay/gameplay_world_map.h"
#include "services/game_action_owner.h"
#include "input/process_input.h"
#include "frontend/first_state_owner.h"
#include "audio/sound_process.h"
#include "physics/sound_player_jump.h"
#include "audio/sound_player_special.h"
#include "player/player_manager.h"
#include "player/player_owner.h"
#include "player/player_reset.h"
#include "rendering/renderer_source.h"
#include "services/process_callbacks.h"
#include <limits.h>
#include <errno.h>

int ssx3_gameplay_ui_startgate_event(struct ssx3_native_gameplay_state *g,int *consumed)
{
 if(!g||!g->constructed||!g->ui||!consumed)return EINVAL;
 *consumed=0;
 struct ssx3_ui_context *hud=ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"));
 if(!hud){*consumed=1;return 0;}
 if(!hud->ops||!hud->ops->context_event)return ENOTSUP;
 int32_t result=0;int error=0;
 int ok=hud->ops->context_event(hud,6,0,&result,&error);
 *consumed=1;
 return ok?0:(error?error:EIO);
}

int ssx3_gameplay_ui_update_primary(struct ssx3_gameplay_hud_ui *hud)
{
 if(!hud||!hud->game||!hud->game->constructed||!hud->game->ui||!hud->input||
    hud->game->ui->input!=hud->input)return EINVAL;
 int error=0;
 enum ssx3_native_ui_update_status status=ssx3_native_ui_engine_update_primary(hud->game->ui,hud->input,&error);
 if(status==SSX3_NATIVE_UI_UPDATE_OK&&hud->game->pause_frame.sound_pending)return EBUSY;
 return status==SSX3_NATIVE_UI_UPDATE_OK?0:(error?error:EIO);
}

struct message_sound_call {struct ssx3_native_gameplay_state *game;int abort,completed,error;struct ssx3_sound_cancel_outcome retirement;};
static void release_message_sound(struct ssx3_native_gameplay_state *g)
{
 --g->message_sound.manager->sound_start_borrowers;
 --g->message_sound.sound->process->module_borrowers;
 g->message_sound.sound=NULL;g->message_sound.manager=NULL;g->message_sound.stage=0;g->message_sound.error=0;g->message_sound.retirement=(struct ssx3_sound_cancel_outcome){0};
}
static void message_sound_source(void *context)
{
 struct message_sound_call *c=context;struct ssx3_native_gameplay_state *g=c->game;
 struct ssx3_native_sound_context *o=g->message_sound.sound;
 if(!o){
  if(c->abort){c->completed=1;c->retirement.completed=1;return;}
  if(!g->process->frontend->audio){c->error=ENODATA;return;}
  o=g->process->frontend->audio->owner;
 }
 if(!o||!o->process||!o->process->callbacks){c->error=ENODATA;return;}
 if(!ssx3_process_callbacks_is_actor(o->process->callbacks)){c->error=EPERM;return;}
 if(o->source_executing||o->source_stopped||o->process->retiring||o->process->closing||o->process->published!=o){c->error=EBUSY;return;}
 if(!g->message_sound.stage){
  struct ssx3_player_manager *m=g->players;
  if(!m||!m->constructed||m->gameplay!=g||m->shutdown_stage||m->player_count<1||!m->players[0]){c->error=ENODATA;return;}
  if(o->player_special.launch_active||o->player_special.pending_stop){c->error=EBUSY;return;}
  if(m->sound_start_borrowers==UINT_MAX||o->process->module_borrowers==UINT_MAX){c->error=EOVERFLOW;return;}
  ++m->sound_start_borrowers;++o->process->module_borrowers;
  g->message_sound.sound=o;g->message_sound.manager=m;g->message_sound.stage=1;
 }
 o->source_executing=1;
 if(c->abort){
  if(g->message_sound.error&&!g->message_sound.retirement.operation_error)g->message_sound.retirement.operation_error=g->message_sound.error;
  if(g->message_sound.stage>=4){struct ssx3_sound_cancel_outcome child={0};
   int error=ssx3_sound_player_special_reset_continue(o,&o->player_special,&child);
   if(child.operation_error&&!g->message_sound.retirement.operation_error)g->message_sound.retirement.operation_error=child.operation_error;
   if(child.cleanup_error&&!g->message_sound.retirement.cleanup_error)g->message_sound.retirement.cleanup_error=child.cleanup_error;
   if(!child.completed){o->source_executing=0;c->error=error?error:EBUSY;c->retirement=g->message_sound.retirement;return;}
  }
  c->retirement=g->message_sound.retirement;c->retirement.completed=1;c->error=c->retirement.cleanup_error;
  o->source_executing=0;release_message_sound(g);c->completed=1;return;
 }
 for(;;){
  int error=0;unsigned stage=g->message_sound.stage;
  if(stage==1||stage==2){
   struct ssx3_player_manager *m=g->players;
   if(m!=g->message_sound.manager||m->player_count<1||!m->players[0]){error=ENODATA;goto failed;}
   struct ssx3_player *p=m->players[0];struct ssx3_player_reset_services services={.module=g};
   error=ssx3_sound_player_loop_end(o,p,&services,stage-1);
   if(!error||p->loop_sound[stage-1]<0)++g->message_sound.stage;
  }else if(stage==3){
   error=ssx3_sound_player_metric_special_end(o,NULL);
   if(!error||o->metric_special_handle==-1)++g->message_sound.stage;
  }else if(stage==4){
   if(o->player_special.count>0||o->player_special.pending_stop){
    int done=0;error=ssx3_sound_player_special_reset_attempt(o,&o->player_special,&done);
    if(done)++g->message_sound.stage;
   }else ++g->message_sound.stage;
  }else if(stage==5){
   c->error=g->message_sound.error;o->source_executing=0;release_message_sound(g);c->completed=1;return;
  }else error=EINVAL;
 failed:
  if(error){
   if(error!=EBUSY&&error!=EAGAIN&&!g->message_sound.error)g->message_sound.error=error;
   c->error=error;o->source_executing=0;return;
  }
 }
}
static int message_sound_invoke(struct ssx3_native_gameplay_state *g,int abort,int *completed)
{
 if(!g||!completed||!g->process||!g->process->frontend||!g->process->frontend->renderer)return EINVAL;
 *completed=0;struct message_sound_call call={.game=g,.abort=abort};int error=0;
 if(!ssx3_renderer_source_call(g->process->frontend->renderer,message_sound_source,&call,&error))return error?error:EIO;
 *completed=call.completed;return call.error;
}
int ssx3_gameplay_message_center_sound(struct ssx3_native_gameplay_state *g,int *completed)
{return message_sound_invoke(g,0,completed);}
int ssx3_gameplay_message_center_sound_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!g||!g->process||!g->process->frontend||!g->process->frontend->renderer)return EINVAL;
 struct message_sound_call call={.game=g,.abort=1};int error=0;
 int invoked=ssx3_renderer_source_call(g->process->frontend->renderer,message_sound_source,&call,&error);
 *out=call.retirement;if(!invoked)return error?error:EIO;return call.error;
}
int ssx3_gameplay_message_center_sound_abort(struct ssx3_native_gameplay_state *g,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome result={0};
 int e=ssx3_gameplay_message_center_sound_abort_continue(g,&result);*completed=result.completed;
 return result.completed?(result.operation_error?result.operation_error:result.cleanup_error):e;
}

static int frame_ui_error(struct ssx3_native_gameplay_state *g,int error,int resumable)
{
 if(error&&!resumable&&!g->ui_frame.error)g->ui_frame.error=error;
 return error;
}
static int replay_pending_context(const struct ssx3_ui_context *context)
{
 for(;context;context=context->parent)
  if(ssx3_gameplay_replay_ui_pending(context)||ssx3_gameplay_replay_save_pending(context))return 1;
 return 0;
}
static int frame_ui_update(struct ssx3_native_gameplay_state *g,int *resumable)
{
 *resumable=0;if(!g->ui->input)return ENODATA;int error=0;
 enum ssx3_native_ui_update_status status=ssx3_native_ui_engine_update(g->ui,g->ui->input,&error);
 *resumable=status==SSX3_NATIVE_UI_UPDATE_OK;
 if(status==SSX3_NATIVE_UI_UPDATE_OK&&g->pause_frame.sound_pending)return EBUSY;
 return status==SSX3_NATIVE_UI_UPDATE_OK?0:(error?error:EIO);
}
static int frame_pause_allowed(struct ssx3_native_gameplay_state *g,int *allowed)
{
 *allowed=0;
 if(ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("cOVTemplate_PauseMenu")))return 0;
 struct ssx3_ui_context *c=g->ui->first_primary_context;
 while(c&&!(c->state_flags&0x20u))c=c->next;
 if(!c){*allowed=1;return 0;}
 if(c->state_flags&1u)return 0;
 if(!c->ops||!c->ops->pause_allowed)return ENOTSUP;
 int error=0;return c->ops->pause_allowed(c,allowed,&error)?0:(error?error:EIO);
}
static int frame_pause_start(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_native_first_state_process *f=g->process->frontend;if(!f||!f->actions||!f->actions->input)return ENODATA;
 if(g->pause_frame.abort_stage||g->pause_frame.retire_child)return EBUSY;
 if(!g->pause_frame.stage){if(g->pause_frame.context||g->pause_frame.stack_owned)return EBUSY;g->pause_frame.motor_cursor=0;g->pause_frame.stage=1;}
 if(g->pause_frame.stage==1){int e=ssx3_native_process_input_reset_motors(f->actions->input,&g->pause_frame.motor_cursor);if(e)return e;g->pause_frame.stage=2;}
 if(g->pause_frame.stage==2){struct ssx3_ui_context *context=NULL;int e=ssx3_gameplay_pause_open(g,&context);if(e)return e;
  g->pause_frame.context=context;g->pause_frame.stage=3;}
 if(g->pause_frame.stage==3){struct ssx3_game_view_process *camera=&g->process->camera;
  if(camera->frame_stack_index<0||camera->frame_stack_index>=7)return ERANGE;
  ++camera->frame_stack_index;camera->frame_stack[camera->frame_stack_index]=2;camera->frame_flags=camera->frame_flag_table[2];
  g->pause_frame.stack_depth=camera->frame_stack_index;g->pause_frame.stack_owned=1;g->pause_frame.stage=0;g->pause_frame.motor_cursor=0;}
 return 0;
}
static int ssx3_gameplay_frame_ui_run(struct ssx3_native_gameplay_state *,int *);
int ssx3_gameplay_frame_ui(struct ssx3_native_gameplay_state *g,int *continue_frame)
{
 if(!continue_frame)return EINVAL;*continue_frame=0;
 struct ssx3_native_actor_operation operation={0};
 int e=ssx3_replay_restore_frame_enter(g,&operation,SSX3_REPLAY_SOURCE_UI);if(e)return e;
 e=ssx3_gameplay_frame_ui_run(g,continue_frame);int ended=ssx3_replay_restore_frame_leave(g,&operation);return e?e:ended;
}
static int ssx3_gameplay_frame_ui_run(struct ssx3_native_gameplay_state *g,int *continue_frame)
{
 if(!g||!continue_frame||!g->constructed||!g->process||!g->process->callbacks||!g->ui||!g->replay)return EINVAL;
 *continue_frame=0;
 if(!g->state_service.initialized||g->process->gameplay!=g)return ENODATA;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(g->module_stop_active||g->module_runtime_unpublished)return EBUSY;
 int restore_admission=ssx3_replay_restore_admit_frame(g);if(restore_admission)return restore_admission;
 if(g->ui_frame.abort_stage)return EBUSY;
 if(g->ui_frame.error)return g->ui_frame.error;
 int error=0,modal=0;
 if(!g->ui_frame.stage)g->ui_frame.stage=26;
 if(g->ui_frame.stage==26){
  error=ssx3_gameplay_hud_ready_tick(g);if(error)return frame_ui_error(g,error,(error==EBUSY||error==EAGAIN)&&ssx3_gameplay_hud_ready_pending(g));
  g->ui_frame.stage=1;
 }
 if(g->ui_frame.stage==1){
  error=ssx3_native_gameplay_menu_modal_active(g,&modal);if(error)return frame_ui_error(g,error,0);
  struct ssx3_wscript_process *w=g->actor_registry?g->actor_registry->script_loan:NULL;
  if(!w)return frame_ui_error(g,ENODATA,0);
  g->ui_frame.stage=3;
  if(!modal){
   if(w->challenge_ui_error||w->challenge_ui_stage)g->ui_frame.stage=2;
   else if(w->challenge_messages.read!=w->challenge_messages.write){
    int32_t read=w->challenge_messages.read;if(read<0||read>=16)return frame_ui_error(g,ERANGE,0);
    int32_t request=w->challenge_messages.entries[read].request;
    if(request==8||request==9)g->ui_frame.stage=2;
   }
  }
 }
 if(g->ui_frame.stage==2){
  struct ssx3_wscript_process *w=g->actor_registry?g->actor_registry->script_loan:NULL;
  error=ssx3_gameplay_challenge_ui_tick(g);
  if(error)return frame_ui_error(g,error,error==EBUSY&&w&&!w->challenge_ui_error);
  g->ui_frame.stage=0;return 0;
 }
 if(g->ui_frame.stage==3){
  int consumed=0;error=ssx3_gameplay_message_center_tick(g,&consumed);
  if(error)return frame_ui_error(g,error,(error==EBUSY||error==EAGAIN)&&g->process->message_center.operation_stage==1&&!g->process->message_center.operation_error);
  if(consumed){g->ui_frame.stage=0;return 0;}
  g->ui_frame.stage=4;
 }
 if(g->ui_frame.stage==4){
  error=ssx3_native_gameplay_menu_modal_active(g,&modal);if(error)return frame_ui_error(g,error,0);
  if(modal)return frame_ui_error(g,ENOTSUP,0);
  int requested=0;error=ssx3_gameplay_controller_request(g,0,&requested);if(error)return frame_ui_error(g,error,0);
  if(requested&&(g->replay->state==0||g->replay->state>=10)){
   int32_t mode=0;error=ssx3_native_gameplay_course_input_mode(g,&mode);if(error)return frame_ui_error(g,error,0);
   if(mode!=1){int allowed=0;error=frame_pause_allowed(g,&allowed);if(error)return frame_ui_error(g,error,0);
    if(allowed){g->ui_frame.stage=9;error=frame_pause_start(g);if(error)return frame_ui_error(g,error,0);}
   }
  }
  g->ui_frame.old_flag=g->process->camera.frame_flags&1u;g->ui_frame.stage=5;
 }
 if(g->ui_frame.stage==9){error=frame_pause_start(g);if(error)return frame_ui_error(g,error,0);
  g->ui_frame.old_flag=g->process->camera.frame_flags&1u;g->ui_frame.stage=5;}
 if(g->ui_frame.stage==5){
  int resumable=0;error=frame_ui_update(g,&resumable);struct ssx3_ui_context *pending=g->ui->pending_primary;
  int input_pending=pending&&((pending->input_pending&&(ssx3_gameplay_choice_is_context(pending)||ssx3_gameplay_profile_owns_context(g,pending)||ssx3_gameplay_lodge_prompt_is_context(pending)||ssx3_gameplay_session_map_pending(pending)||ssx3_gameplay_world_map_pending(pending)))||replay_pending_context(pending));
  if(error)return frame_ui_error(g,error,resumable&&(error==EBUSY||error==EAGAIN)&&((g->pause_frame.sound_pending&&!g->pause_frame.sound_error)||input_pending));
  if(input_pending)return EBUSY;
  g->ui_frame.stage=6;
 }
 if(g->ui_frame.stage==6){
  if(ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("cOVTemplate_PauseMenu"))){g->ui_frame.stage=0;return 0;}
  g->ui_frame.stage=7;
 }
 if(g->ui_frame.stage==7){
  error=ssx3_native_gameplay_course_input_publish_playback(g);if(error)return frame_ui_error(g,error,0);
  g->ui_frame.stage=8;
 }
 if(g->ui_frame.stage==8){
  error=ssx3_native_gameplay_menu_modal_active(g,&modal);if(error)return frame_ui_error(g,error,0);
  *continue_frame=!modal&&(!g->ui_frame.old_flag||(g->process->camera.frame_flags&1u));
  g->ui_frame.stage=0;g->ui_frame.old_flag=0;return 0;
 }
 return frame_ui_error(g,EINVAL,0);
}
int ssx3_gameplay_map_contexts_active(const struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->ui)return 0;
 for(const struct ssx3_ui_context *c=g->ui->first_primary_context;c;c=c->next)
  if(ssx3_gameplay_session_map_is_context(c)||ssx3_gameplay_world_map_is_context(c))return 1;
 const struct ssx3_ui_context *c=g->ui->pending_primary;
 return ssx3_gameplay_session_map_is_context(c)||ssx3_gameplay_world_map_is_context(c);
}
static int replay_contexts_active(const struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->ui)return 0;
 for(const struct ssx3_ui_context *c=g->ui->first_primary_context;c;c=c->next)
  if(ssx3_gameplay_replay_ui_is_context(c)||ssx3_gameplay_replay_save_owns_context(g,c))return 1;
 return ssx3_gameplay_replay_ui_is_context(g->ui->pending_primary)||ssx3_gameplay_replay_save_owns_context(g,g->ui->pending_primary);
}
static void frame_ui_abort_child(struct ssx3_native_gameplay_state *g,const struct ssx3_sound_cancel_outcome *child)
{
 if(child->operation_error&&!g->ui_frame.retirement.operation_error)g->ui_frame.retirement.operation_error=child->operation_error;
 if(child->cleanup_error&&!g->ui_frame.retirement.cleanup_error)g->ui_frame.retirement.cleanup_error=child->cleanup_error;
}
static int frame_ui_abort_wait(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out,int error)
{*out=g->ui_frame.retirement;return error?error:EBUSY;}
int ssx3_gameplay_frame_ui_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!g||!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(!g->ui_frame.abort_stage){g->ui_frame.abort_stage=1;if(g->ui_frame.error&&!g->ui_frame.retirement.operation_error)g->ui_frame.retirement.operation_error=g->ui_frame.error;}
 if(g->ui_frame.abort_stage==1){
  if(g->ui_frame.stage==26||g->hud_stop.stage||g->hud_stop.retained||g->hud_stop.aborting){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_hud_ready_abort_continue(g,&child);
   frame_ui_abort_child(g,&child);if(!child.completed)return frame_ui_abort_wait(g,out,e);}
  g->ui_frame.abort_stage=2;
 }
 if(g->ui_frame.abort_stage==2){
  if(g->ui_frame.stage==2){struct ssx3_wscript_process *w=g->actor_registry?g->actor_registry->script_loan:NULL;
   if(w&&(w->challenge_ui_stage||w->challenge_ui_error||w->challenge_ui_abort_active||w->challenge_ui_abort_context)){
    struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_challenge_ui_abort_continue(g,&child);
    frame_ui_abort_child(g,&child);if(!child.completed)return frame_ui_abort_wait(g,out,e);}}
  g->ui_frame.abort_stage=3;
 }
 if(g->ui_frame.abort_stage==3){
  if(g->ui_frame.stage==3||g->message_sound.stage){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_message_center_abort_continue(g,&child);
   frame_ui_abort_child(g,&child);if(!child.completed)return frame_ui_abort_wait(g,out,e);}
  g->ui_frame.abort_stage=4;
 }
 if(g->ui_frame.abort_stage==4){
  if(g->ui_frame.retire_context&&ssx3_gameplay_records_save_owns_context(g,g->ui_frame.retire_context)){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_records_save_abort_continue(g,&child);
   frame_ui_abort_child(g,&child);if(!child.completed)return frame_ui_abort_wait(g,out,e);}
  if(replay_contexts_active(g)||(g->ui_frame.retire_context&&(ssx3_gameplay_replay_ui_is_context(g->ui_frame.retire_context)||ssx3_gameplay_replay_save_owns_context(g,g->ui_frame.retire_context)))){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_replay_ui_abort_continue(g,&child);
   frame_ui_abort_child(g,&child);if(!child.completed)return frame_ui_abort_wait(g,out,e);}
  g->ui_frame.abort_stage=5;
 }
 if(g->ui_frame.abort_stage==5){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_pause_abort_continue(g,&child);
  frame_ui_abort_child(g,&child);if(!child.completed)return frame_ui_abort_wait(g,out,e);g->ui_frame.abort_stage=6;
 }
 if(g->ui_frame.abort_stage==6){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_records_save_abort_continue(g,&child);
  frame_ui_abort_child(g,&child);if(!child.completed)return frame_ui_abort_wait(g,out,e);g->ui_frame.abort_stage=7;
 }
 *out=g->ui_frame.retirement;out->completed=1;
 g->ui_frame.stage=g->ui_frame.old_flag=g->ui_frame.abort_stage=0;g->ui_frame.error=g->ui_frame.abort_error=0;
 g->ui_frame.retirement=(struct ssx3_sound_cancel_outcome){0};g->ui_frame.retire_context=NULL;return out->cleanup_error;
}
int ssx3_gameplay_frame_ui_abort(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_frame_ui_abort_continue(g,&out);
 return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):e;
}
