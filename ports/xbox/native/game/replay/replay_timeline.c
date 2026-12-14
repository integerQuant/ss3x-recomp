#include "replay/replay_timeline.h"
#include "replay/replay_timed_seek.h"
#include "replay/replay_timed_state.h"
#include "replay/replay_owner.h"
#include "replay/replay_frames.h"
#include "gameplay/gameplay_owner.h"
#include "services/game_process_context.h"
#include "gameplay/game_view_layout.h"
#include "gameplay/game_view.h"
#include "player/player_manager.h"
#include "player/player_owner.h"
#include "physics/player_course_trigger.h"
#include "gameplay/rider_metrics.h"
#include "services/game_music.h"
#include "audio/sound_script_music.h"
#include "audio/sound_process.h"
#include "frontend/first_state_owner.h"
#include "services/game_action_owner.h"
#include "frontend/ui_engine.h"
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const int32_t camera_selections[9]={0x5d,0x0b,0x3c,0x3d,0x3e,0x5e,0x5f,0x60,0x61};
static int32_t signed_word(uint32_t bits)
{int32_t value;memcpy(&value,&bits,4);return value;}
int ssx3_native_replay_skip_simulation(const struct ssx3_native_replay *r)
{
 if(!r||!r->constructed)return 0;
 if(r->resume_epoch)return 1;
 if(r->timed_position)return !r->timed_position->domain||!r->timed_position->suffix_pending;
 int32_t cursor=signed_word(r->reset_480),end=signed_word(r->reset_3c8);
 switch(r->state){
 case 1:case 7:return !r->frame_flag_600||cursor>=end;
 case 4:return cursor>=end;
 case 3:case 5:case 6:case 8:case 9:return 1;
 default:return 0;
 }
}
int ssx3_native_replay_select_frame(struct ssx3_native_replay *r,struct ssx3_replay_frame *target)
{
 if(!r||!r->constructed)return EINVAL;
 if(!target)target=r->frames.recorded.first;
 if(!target)return ENODATA;
 struct ssx3_replay_frame *p=r->frames.recorded.first;while(p&&p!=target)p=p->next;if(!p)return EINVAL;
 if(target->timing==SSX3_FRAME_SPLIT){
  if(r->seek||r->physical_writer||r->physical_inputs.pending_active||r->physical_inputs.read_mask)return EBUSY;
  r->timed_request=target;return 0;
 }
 if(r->timed_position||r->timed_request)return ENOTSUP;
 r->frame_flag_600=0;r->selected_frame=target;memcpy(&r->reset_480,&target->tick,4);
 for(unsigned i=0;i<2;i++)if(r->input.channels[i]){int found=0;int e=ssx3_replay_input_seek(r->input.channels[i],r->reset_480,&found);if(e)return e;}
 return 0;
}
static int seek_cancel(void *context,struct ssx3_sound_cancel_outcome *out)
{return ssx3_native_replay_seek_abort_continue(context,out);}
static int seek_finish(struct ssx3_native_replay_seek *o)
{
 if(o->displaced){int e=ssx3_replay_timed_state_close(&o->displaced);if(e)return e;}
 if(o->frame_loan){if(!o->frame->reference_borrowers)return EINVAL;--o->frame->reference_borrowers;o->frame_loan=0;}
 if(o->owns_scope){int e=ssx3_replay_restore_scope_end(&o->scope);if(e)return e;}
 if(o->owner->timed_request==o->frame)o->owner->timed_request=NULL;
 o->owner->seek=NULL;memset(o,0,sizeof *o);return 0;
}
int ssx3_native_replay_seek_frame(struct ssx3_native_replay_seek *o,struct ssx3_native_replay *r,
 struct ssx3_native_gameplay_state *g,struct ssx3_renderer *renderer,struct ssx3_native_sound_context *sound,int *done)
{
 if(!o||!r||!r->constructed||!g||g->replay!=r||!renderer||!sound||!done)return EINVAL;*done=0;
 if(o->stage){if(o->owner!=r||o->game!=g||o->frame!=(r->timed_request?r->timed_request:r->selected_frame)||r->seek!=o)return EBUSY;
  if(!ssx3_replay_restore_scope_current(g)||g->replay_restore_scope!=o->scope_loan)return EBUSY;}
 if(o->cancelling)return EBUSY;if(o->error)return o->error;
 if(!o->stage){
  if(r->seek||r->saved_restore)return EBUSY;
  if(!r->frames.recorded.first)return ENODATA;
  struct ssx3_replay_frame *f=r->timed_request?r->timed_request:ssx3_replay_frame_list_find(&r->frames.recorded,signed_word(r->reset_480));
  if(f&&f==r->saved_frame)f=f->previous;
  if(!f)return ENODATA;if(f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return ENOTSUP;
  if(f->reference_borrowers==UINT_MAX)return EOVERFLOW;
  if(g->replay_restore_scope){if(!ssx3_replay_restore_scope_current(g)||g->replay_restore_scope->restore_users)return EBUSY;o->scope_loan=g->replay_restore_scope;}
  else {int e=ssx3_replay_restore_scope_begin(&o->scope,g,o);if(e)return e;o->owns_scope=1;o->scope_loan=&o->scope;
   e=ssx3_replay_restore_scope_set_cancel(&o->scope,seek_cancel,o);if(e){ssx3_replay_restore_scope_end(&o->scope);memset(o,0,sizeof *o);return e;}}
  o->owner=r;o->game=g;o->frame=f;o->frame_loan=1;++f->reference_borrowers;r->seek=o;o->stage=1;
  if(f->timing==SSX3_FRAME_SPLIT){r->timed_request=f;o->stage=4;}
  else {r->selected_frame=f;memcpy(&r->reset_480,&f->tick,4);}
 }
 if(o->stage==4){
  uint64_t now=0;int e=ssx3_native_fixed_clock_now(&now);if(e)return o->error=e;
  e=ssx3_replay_timed_seek_start(&o->timed,g,o->frame,renderer,sound,now);
  if(e){if(o->timed||(e!=EBUSY&&e!=EAGAIN))o->error=e;return e;}
  o->stage=5;
 }
 if(o->stage==5){
  int prepared=0,e=ssx3_replay_timed_seek_continue(o->timed,&prepared);
  if(e){if(ssx3_replay_timed_seek_error(o->timed)||(e!=EBUSY&&e!=EAGAIN))o->error=e;return e;}if(!prepared)return EBUSY;
  o->stage=6;
 }
 if(o->stage==6){
  struct ssx3_replay_timed_state *next=NULL;
  int e=ssx3_replay_timed_seek_accept(&o->timed,&next);
  if(e)return o->error=e;
  o->displaced=r->timed_position;r->timed_position=next;
  r->frame_flag_600=0;o->stage=3;
 }
 if(o->stage==1){while(o->input<2){struct ssx3_replay_input_channel *ch=r->input.channels[o->input];
   if(ch){int found=0,e=ssx3_replay_input_seek(ch,r->reset_480,&found);if(e){o->error=e;return e;}}++o->input;}o->stage=2;
 }
 if(o->stage==2){int ready=0,e=ssx3_replay_restore_continue_scoped(&o->restore,g,o->frame,renderer,sound,o->scope_loan,&ready);
  if(e){if(o->restore.error||(e!=EBUSY&&e!=EAGAIN))o->error=e;return e;}if(!ready)return EBUSY;o->stage=3;
 }
 int e=seek_finish(o);if(e)return e;*done=1;return 0;
}
int ssx3_native_replay_seek_abort_continue(struct ssx3_native_replay_seek *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o||!o->stage)return EINVAL;
 if(!ssx3_replay_restore_scope_current(o->game)||o->game->replay_restore_scope!=o->scope_loan)return EBUSY;
 if(o->cancel_running)return EBUSY;o->cancel_running=1;if(!o->cancelling){o->cancelling=1;o->cancel.operation_error=o->error;}
 int error=0;
 if(o->timed){
  struct ssx3_sound_cancel_outcome child={0};
  error=ssx3_replay_timed_seek_abort_continue(&o->timed,&child);
  if(!o->cancel.operation_error)o->cancel.operation_error=child.operation_error;
  if(!o->cancel.cleanup_error)o->cancel.cleanup_error=child.cleanup_error;
  if(!child.completed)goto pending;
 }
 if(o->restore.stage){struct ssx3_sound_cancel_outcome child={0};error=ssx3_replay_restore_abort_continue(&o->restore,&child);
  if(child.operation_error&&!o->cancel.operation_error)o->cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!o->cancel.cleanup_error)o->cancel.cleanup_error=child.cleanup_error;if(!child.completed)goto pending;}
 *out=o->cancel;error=seek_finish(o);if(error){o->cancel_running=0;return error;}out->completed=1;return out->cleanup_error;
pending:o->cancel_running=0;*out=o->cancel;return error?error:EBUSY;
}
int ssx3_native_replay_seek_abort(struct ssx3_native_replay_seek *o,int *done)
{
 if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};int error=ssx3_native_replay_seek_abort_continue(o,&out);
 *done=out.completed;return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):error;
}
static int timeline_error(struct ssx3_native_replay_timeline *o,int e)
{if(!o->error&&(o->seek.error||o->saved.error||o->camera.error||o->game->process->frontend->audio->owner->chartune.error||o->game->process->frontend->audio->owner->ui_event_error||o->game->process->frontend->audio->stop_resume_error||(e!=EBUSY&&e!=EAGAIN)))o->error=e;return e;}
static int timeline_ready(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g)
{
 if(!r||!r->constructed||!g||g->replay!=r||!g->process||!g->process->frontend||!g->process->frontend->renderer||!g->process->frontend->audio||!g->process->frontend->audio->owner||!g->players||!g->views)return EINVAL;
 if(g->replay_restore_scope&&!ssx3_replay_restore_scope_current(g))return EBUSY;
 if(g->views->camera_count<1||g->views->camera_count>2||g->views->active_count>g->views->camera_count)return ENODATA;
 for(unsigned i=0;i<g->views->camera_count;i++){if(!g->views->owned_views[i]||!g->views->controllers[i])return ENODATA;if(!r->timeline&&g->views->controllers[i]->frame_replay_op.stage)return EBUSY;}
 return 0;
}
static int timeline_camera_check(struct ssx3_native_gameplay_state *g,int restore,int32_t selection)
{
 for(unsigned i=0;i<g->views->camera_count;i++){int e=restore?ssx3_game_view_controller_replay_restore_preflight(g->views->controllers[i]):ssx3_game_view_controller_replay_override_preflight(g->views->controllers[i],selection);if(e)return e;}
 return 0;
}
static int timeline_cancel(void *context,struct ssx3_sound_cancel_outcome *out)
{return ssx3_native_replay_timeline_abort_continue(context,out);}
static struct ssx3_native_replay_timeline *timeline_new(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g,unsigned kind,unsigned stage,int *error)
{
 *error=0;struct ssx3_native_replay_timeline *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return NULL;}
 if(g->replay_restore_scope){free(o);*error=EBUSY;return NULL;}
 {int views=(kind==5||kind==6)&&g->schedule.active&&r->timed_position;
  *error=views?ssx3_replay_view_scope_begin(&o->scope,g,o):ssx3_replay_restore_scope_begin(&o->scope,g,o);if(*error){free(o);return NULL;}o->owns_scope=1;o->scope_loan=&o->scope;
  *error=ssx3_replay_restore_scope_set_cancel(&o->scope,timeline_cancel,r);if(*error){ssx3_replay_restore_scope_end(&o->scope);free(o);return NULL;}}
 o->game=g;o->kind=kind;o->stage=stage;o->tick=g->players->tick;o->old_state=r->state;o->entry_state=g->state_service.current;r->timeline=o;return o;
}
static int timeline_finish(struct ssx3_native_replay *r)
{
 struct ssx3_native_replay_timeline *o=r->timeline;
 if(o->scope.views_only){
  struct ssx3_gameplay_schedule *s=&o->game->schedule;
  s->cameras.count=0;s->camera_mask=0;s->aligned=0;s->presentation_error=0;
 }
 if(o->owns_scope){int e=ssx3_replay_restore_scope_end(&o->scope);if(e)return e;}
 r->timeline=NULL;free(o);return 0;
}
int ssx3_native_replay_request_loop(struct ssx3_native_replay *r)
{if(!r||!r->constructed)return EINVAL;if(r->timeline||r->control_exit_pending||r->resume_epoch)return EBUSY;if(!r->statistics_gate_60c&&r->state!=9)r->state=9;return 0;}
static int timeline_start(struct ssx3_native_replay *,struct ssx3_native_replay_timeline *);
static int timeline_begin_step(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,const void *);
int ssx3_native_replay_timeline_begin_owned(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g,const void *caller,
 struct ssx3_replay_frame *target,unsigned highlight,unsigned no_music,int32_t final_state)
{
 if(!caller)return EINVAL;int e=timeline_ready(r,g);if(e)return e;if(r->state==14||r->state==15)return r->timeline?EBUSY:0;
 if(r->timeline){struct ssx3_native_replay_timeline *o=r->timeline;if(o->kind!=1||o->game!=g||o->begin_owner!=caller||o->target!=target||o->highlight!=highlight||o->no_music!=no_music||o->final_state!=final_state)return EBUSY;if(o->error)return o->error;if(o->abort_stage)return EBUSY;return timeline_begin_step(r,g,caller);}
 if(r->control_exit_pending||r->resume_epoch)return EBUSY;
 if(highlight>1||no_music>1||(final_state!=1&&final_state!=2&&final_state!=3&&final_state!=7))return EINVAL;
 if(!r->frames.recorded.first)return ENODATA;
 if(target){struct ssx3_replay_frame *f=r->frames.recorded.first;while(f&&f!=target)f=f->next;if(!f)return EINVAL;}
 if(r->reset_614>=9)return ERANGE;
 if(!highlight){e=timeline_camera_check(g,0,camera_selections[r->reset_614]);if(e)return e;}
 struct ssx3_native_replay_timeline *o=timeline_new(r,g,1,1,&e);if(!o)return e;
 o->begin_owner=caller;o->target=target;o->highlight=highlight;o->no_music=no_music;o->final_state=final_state;o->selection=camera_selections[r->reset_614];
 return timeline_begin_step(r,g,caller);
}
int ssx3_native_replay_timeline_begin(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *target,unsigned highlight,unsigned no_music,int32_t final_state)
{return ssx3_native_replay_timeline_begin_owned(r,g,r,target,highlight,no_music,final_state);}
int ssx3_native_replay_timeline_begin_retained(const struct ssx3_native_replay *r,const struct ssx3_native_gameplay_state *g,const void *caller)
{return r&&g&&caller&&g->replay==r&&r->timeline&&r->timeline->game==g&&r->timeline->kind==1&&r->timeline->begin_owner==caller;}
int ssx3_native_replay_timeline_begin_pending(const struct ssx3_native_replay *r,const struct ssx3_native_gameplay_state *g,const void *caller)
{
 if(!ssx3_native_replay_timeline_begin_retained(r,g,caller)||!ssx3_replay_restore_scope_current(g))return 0;
 const struct ssx3_native_replay_timeline *o=r->timeline;
 if(!o->scope_loan||g->replay_restore_scope!=o->scope_loan||o->error||o->abort_stage||o->cancelling||o->cancel_running)return 0;
 if(o->stage!=3||r->seek!=&o->seek||o->seek.owner!=r||o->seek.game!=g||o->seek.scope_loan!=o->scope_loan||
    o->seek.error||o->seek.cancelling||o->seek.cancel_running)return 0;
 if(o->seek.stage==5)return ssx3_replay_timed_seek_pending(o->seek.timed);
 return o->seek.stage==2&&ssx3_replay_restore_pending(&o->seek.restore);
}
static int timeline_begin_step(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g,const void *caller)
{
 int e=timeline_start(r,r->timeline);
 if((e==EBUSY||e==EAGAIN)&&ssx3_native_replay_timeline_begin_retained(r,g,caller)&&
    !ssx3_native_replay_timeline_begin_pending(r,g,caller)&&ssx3_replay_restore_scope_current(g)&&
    g->replay_restore_scope==r->timeline->scope_loan&&!r->timeline->error)r->timeline->error=e;
 return e;
}
int ssx3_native_replay_timeline_begin_abort_continue(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g,const void *caller,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!r||!r->constructed||!g||!g->constructed||g->replay!=r||!caller)return EINVAL;
 if(!ssx3_native_replay_timeline_begin_retained(r,g,caller)){out->completed=1;return 0;}
 if(!r->timeline->scope_loan||g->replay_restore_scope!=r->timeline->scope_loan||!ssx3_replay_restore_scope_current(g))return EBUSY;
 return ssx3_native_replay_timeline_abort_continue(r,out);
}
static int timeline_start(struct ssx3_native_replay *r,struct ssx3_native_replay_timeline *o)
{
 struct ssx3_native_gameplay_state *g=o->game;int e,done=0;
 if(o->stage==1){if(!r->input_gate_601){e=ssx3_native_replay_save_frame(r,g);if(e)return timeline_error(o,e);}o->stage=2;}
 if(o->stage==2){r->state=7;r->reset_608=0;r->statistics_gate_60c=0;r->statistics_gate_60d=(uint8_t)o->highlight;
  e=ssx3_native_replay_select_frame(r,o->target);if(e)return timeline_error(o,e);o->stage=3;}
 if(o->stage==3){e=ssx3_native_replay_seek_frame(&o->seek,r,g,g->process->frontend->renderer,g->process->frontend->audio->owner,&done);if(e)return timeline_error(o,e);if(!done)return EBUSY;
  if(r->timeline_observer)r->timeline_observer(r->timeline_observer_context,g,r->selected_frame,1);o->tick=g->players->tick;o->stage=4;}
 if(o->stage==4){e=ssx3_player_course_trigger_publish_mask(&g->process->player.course_triggers,1,&o->trigger_cursor);if(e)return timeline_error(o,e);o->trigger_published=1;
  if(o->highlight){r->reset_618=(uint32_t)(signed_word(r->reset_618+1u)%9);o->stage=7;}else o->stage=5;}
 if(o->stage==5){while(o->view<g->views->camera_count){done=0;e=ssx3_game_view_controller_replay_override(&o->camera,g->views->controllers[o->view],o->selection,o->tick,&done);if(e)return timeline_error(o,e);if(!done)return EBUSY;++o->view;}o->stage=6;}
 if(o->stage==6){if(!o->no_music){o->music_attempt=1;done=0;e=ssx3_sound_chartune_enter(g->process->frontend->audio->owner,&done);if(e)return timeline_error(o,e);if(!done)return EBUSY;o->music_entered=1;}o->stage=7;}
 if(o->stage==7){r->state=o->final_state;if(o->final_state==1&&o->no_music)r->statistics_gate_60c=1;
  if(o->highlight){r->statistics_request_60e=0;r->statistics_gate_60d=1;}return timeline_finish(r);}
 return EINVAL;
}
static int controls_refresh(struct ssx3_native_replay *r,struct ssx3_native_replay_timeline *o)
{
 struct ssx3_native_gameplay_state *g=o->game;int e,done=0;
 if(o->stage==20){e=ssx3_native_replay_seek_frame(&o->seek,r,g,g->process->frontend->renderer,g->process->frontend->audio->owner,&done);if(e)return timeline_error(o,e);if(!done)return EBUSY;
  if(r->timeline_observer)r->timeline_observer(r->timeline_observer_context,g,r->selected_frame,1);
  if(o->kind==2)r->state=o->action==4?5:(r->reset_480?5:6);o->tick=g->players->tick;o->stage=21;}
 if(o->stage==21){e=ssx3_game_view_controller_replay_restart(&o->camera,g->views->controllers[0],o->tick,&done);if(e)return timeline_error(o,e);if(!done)return EBUSY;o->stage=22;}
 if(o->stage==22){e=ssx3_game_view_controller_reset(g->views->controllers[0],o->tick);if(e)return timeline_error(o,e);o->stage=23;}
 if(o->stage==23){while(o->view<g->views->active_count){e=ssx3_game_view_update(g->views->owned_views[o->view]);if(e)return timeline_error(o,e);++o->view;}
  if(o->kind==3&&o->action==5)r->state=4;r->reset_608=0;return timeline_finish(r);}
 return EINVAL;
}
static int timeline_step(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g)
{
 unsigned action=r->reset_608;int e;
 if(action>=1&&action<=4){
  if(!r->frames.recorded.first)return ENODATA;
  e=ssx3_game_view_controller_replay_restart_preflight(g->views->controllers[0]);if(e)return e;
  struct ssx3_replay_frame *f;
  if(action==1)f=r->frames.recorded.first;
  else if(action==2)f=ssx3_replay_frame_list_find(&r->frames.recorded,100000000);
  else if(action==3){f=ssx3_replay_frame_list_find(&r->frames.recorded,signed_word(r->reset_480));if(!f)return ENODATA;
   if(f->tick==signed_word(r->reset_480)||(f->next&&f->next->tick==signed_word(r->reset_480)))if(f->previous)f=f->previous;}
  else {f=r->selected_frame;if(!f)return ENODATA;if(f->next){f=ssx3_replay_frame_list_find(&r->frames.recorded,signed_word(r->reset_480));if(f->next)f=f->next;}
   else {struct ssx3_native_replay_timeline *o=timeline_new(r,g,2,21,&e);if(!o)return e;o->action=action;return controls_refresh(r,o);}}
  if(!f)return ENODATA;
  struct ssx3_native_replay_timeline *o=timeline_new(r,g,2,20,&e);if(!o)return e;o->action=action;
  e=ssx3_native_replay_select_frame(r,f);if(e)return timeline_error(o,e);return controls_refresh(r,o);
 }
 if(r->timed_position&&(action==5||action==6)&&r->state==3){
  if(!r->timed_position->advanced&&r->reset_480!=r->reset_3c8)r->state=action==5?4:1;
  r->reset_608=0;return 0;
 }
 if(action==6){r->state=r->state==3?1:3;r->reset_608=0;return 0;}
 if(action==7){r->state=3;r->reset_608=0;return 0;}
 if(action==8){r->reset_608=0;return 0;}
 if(action!=5&&r->state==3){r->reset_608=0;return 0;}
 if(r->selected_frame==r->saved_frame&&r->selected_frame)r->selected_frame=r->selected_frame->previous;
 if(action!=5)r->frame_flag_600=1;
 if(signed_word(r->reset_480)<signed_word(r->reset_3c8)){++r->reset_480;if(action==5)r->state=4;r->reset_608=0;return 0;}
 if(!r->statistics_gate_60c){r->reset_480=r->reset_3c8;r->state=action==5?4:3;r->reset_608=0;return 0;}
 e=ssx3_game_view_controller_replay_restart_preflight(g->views->controllers[0]);if(e)return e;
 struct ssx3_native_replay_timeline *o=timeline_new(r,g,3,20,&e);if(!o)return e;o->action=action;
 e=ssx3_native_replay_select_frame(r,NULL);if(e)return timeline_error(o,e);
 return controls_refresh(r,o);
}
static int action_test(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g,uint32_t action,int *active)
{
 *active=0;if(!g->process->frontend->actions)return ENODATA;if(r->reset_24>=4)return ERANGE;
 struct ssx3_native_ui_controller *c=g->process->frontend->actions->controller_slots[r->reset_24];if(!c)return 0;
 if(!c->actions||!c->controls)return ENODATA;return ssx3_native_action_test(c->actions,c->controls,action,active)?0:EIO;
}
static int control_sound(struct ssx3_native_gameplay_state *g,uint32_t selection)
{
 if(!g->ui)return ENODATA;struct ssx3_ui_sound *s=g->ui->sound;if(!s)return 0;if(!s->play)return ENOTSUP;
 int e=0;return s->play(s,selection,&e)?0:(e?e:EIO);
}
static int camera_cycle(struct ssx3_native_replay *r,struct ssx3_native_replay_timeline *o)
{
 struct ssx3_native_gameplay_state *g=o->game;int e;
 if(o->stage==40){e=control_sound(g,2);if(e)return timeline_error(o,e);if(!o->scope.views_only)r->reset_614=(uint32_t)(signed_word(r->reset_614+1u)%9);o->stage=41;}
 if(o->stage==41){while(o->view<g->views->camera_count){int done=0;e=ssx3_game_view_controller_replay_override(&o->camera,g->views->controllers[o->view],o->selection,o->tick,&done);if(e)return timeline_error(o,e);if(!done)return EBUSY;++o->view;}
  if(o->scope.views_only)r->reset_614=(uint32_t)(signed_word(r->reset_614+1u)%9);
  o->stage=42;
 }
 if(o->stage==42){unsigned step=o->frame_step;e=timeline_finish(r);if(e)return e;return step?timeline_step(r,g):0;}
 return EINVAL;
}
int ssx3_native_replay_poll_controls(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g,
 unsigned allow_exit,int *action_ready,int *exit_requested)
{
 if(!action_ready||!exit_requested||allow_exit>1)return EINVAL;*action_ready=*exit_requested=0;
 int e=timeline_ready(r,g);if(e)return e;
 if(r->control_exit_pending){*exit_requested=1;return 0;}
 if(r->timeline){if(r->timeline->kind==5){if(r->timeline->game!=g||r->timeline->abort_stage)return EBUSY;if(r->timeline->error)return r->timeline->error;return camera_cycle(r,r->timeline);}return EBUSY;}
 if(r->reset_608||r->statistics_gate_60c||r->statistics_gate_60d)return 0;
 int active=0;e=action_test(r,g,0x6a,&active);if(e)return e;
 if(active){r->reset_1c=10;r->reset_20=0;goto forward;}
 e=action_test(r,g,0x6b,&active);if(e)return e;
 if(active){if(signed_word(r->reset_1c)>0)--r->reset_1c;r->reset_20=!r->reset_20;if(signed_word(r->reset_1c)>0||r->reset_20)return 0;goto forward;}
 e=action_test(r,g,0x67,&active);if(e)return e;
 if(active){if(r->state!=3)r->reset_608=7;else if(r->reset_480!=r->reset_3c8)r->reset_608=6;goto result;}
 e=action_test(r,g,0x66,&active);if(e)return e;
 if(active){if(allow_exit){r->control_exit_pending=1;*exit_requested=1;}else if(r->state!=3)r->reset_608=7;return 0;}
 e=action_test(r,g,0x68,&active);if(e)return e;
 if(active){if(r->state!=3)r->reset_608=7;else {int boundary=r->reset_480==r->reset_3c8;e=control_sound(g,boundary?4:2);if(e)return e;if(!boundary)r->reset_608=4;}goto result;}
 e=action_test(r,g,0x69,&active);if(e)return e;
 if(active){if(r->state!=3)r->reset_608=7;else {int boundary=!r->reset_480;e=control_sound(g,boundary?4:2);if(e)return e;if(!boundary)r->reset_608=3;}goto result;}
 e=action_test(r,g,0x6c,&active);if(e)return e;
 if(active){int32_t next=signed_word(r->reset_614+1u)%9;if(next<0)return ERANGE;e=timeline_camera_check(g,0,camera_selections[next]);if(e)return e;
  struct ssx3_native_replay_timeline *o=timeline_new(r,g,5,40,&e);if(!o)return e;o->selection=camera_selections[next];return camera_cycle(r,o);}
 return 0;
forward:
 if(r->state!=3)r->reset_608=7;else if(r->reset_480!=r->reset_3c8)r->reset_608=5;
result:
 *action_ready=r->reset_608!=0;return 0;
}
int ssx3_native_replay_controls_abort_continue(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!r||!r->constructed||!g||g->replay!=r)return EINVAL;
 if(r->timeline){if(r->timeline->game!=g||(r->timeline->kind!=5&&r->timeline->kind!=6))return EBUSY;return ssx3_native_replay_timeline_abort_continue(r,out);}
 if(r->control_exit_pending)return EBUSY;out->completed=1;return 0;
}
int ssx3_native_replay_controls_abort(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g,int *done)
{if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_replay_controls_abort_continue(r,g,&out);*done=out.completed;return out.operation_error?out.operation_error:e;}
int ssx3_native_replay_controls_exit_complete(struct ssx3_native_replay *r)
{if(!r||!r->constructed||!r->control_exit_pending)return EINVAL;if(r->timeline)return EBUSY;r->control_exit_pending=0;r->reset_608=8;return 0;}
int ssx3_native_replay_paused_views(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g)
{
 int e=timeline_ready(r,g);if(e)return e;struct ssx3_native_replay_timeline *o=r->timeline;
 if(!o){
  if(r->state!=3)return 0;int active=0;e=action_test(r,g,0x6c,&active);if(e)return e;unsigned count=active!=0;
  if(r->reset_614>=9)return ERANGE;
  if(camera_selections[r->reset_614]==0x0b){
   if(!g->process->frontend->actions||r->reset_24>=4)return ENODATA;
   struct ssx3_native_ui_controller *c=g->process->frontend->actions->controller_slots[r->reset_24];
   if(c){if(!c->actions||!c->controls)return ENODATA;static const unsigned actions[4]={0x31,0x30,0x32,0x33};
    for(unsigned i=0;i<4;i++){float value=0.0f;if(!ssx3_native_action_value(c->actions,c->controls,actions[i],&value))return EIO;if(value!=0.0f){++count;break;}}}
  }
  if(!count)return 0;o=timeline_new(r,g,6,45,&e);if(!o)return e;o->redraw_remaining=count;
 }
 if(o->kind!=6||o->game!=g||o->abort_stage)return EBUSY;if(o->error)return o->error;
 while(o->redraw_remaining){while(o->view<g->views->active_count){e=ssx3_game_view_update(g->views->owned_views[o->view]);if(e)return timeline_error(o,e);++o->view;}o->view=0;--o->redraw_remaining;}
 return timeline_finish(r);
}
static int timeline_frame(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g)
{
 int e=timeline_ready(r,g);if(e)return e;
 if(r->timeline){struct ssx3_native_replay_timeline *o=r->timeline;if(o->game!=g||o->abort_stage)return EBUSY;if(o->error)return o->error;
  if(o->kind==1){if(o->begin_owner!=r)return EBUSY;return timeline_begin_step(r,g,r);}if(o->kind==2||o->kind==3)return controls_refresh(r,o);if(o->kind==5)return camera_cycle(r,o);if(o->kind==6)return ssx3_native_replay_paused_views(r,g);
  if(o->kind==4){if(o->stop_owner!=r)return EBUSY;int done=0;return ssx3_native_replay_timeline_stop(r,g,&done);}return EINVAL;}
 if(r->timed_position&&r->timed_position->transition){
  if(r->timed_position->domain||g->schedule.active)return EBUSY;
  if(r->state==3&&(r->reset_608==5||r->reset_608==6)){
   r->state=r->reset_608==5?4:1;r->reset_608=0;
  }
  if(r->state==3&&!r->reset_608)return 0;
  if(!r->reset_608){
   unsigned index=0;e=ssx3_replay_timing_transition(&r->physical_inputs,r->reset_480,&index);if(e)return e;
   if(index+1!=r->timed_position->transition)return ESTALE;
   struct ssx3_replay_frame *f=r->frames.recorded.first;
   for(unsigned i=0;f&&i<index;i++)f=f->next;
   if(!f||f->timing!=SSX3_FRAME_SPLIT||(uint32_t)f->tick!=r->reset_480)return EILSEQ;
   e=ssx3_replay_timed_state_validate(f,&r->physical_inputs,index);if(e)return e;
   e=ssx3_game_view_controller_replay_restart_preflight(g->views->controllers[0]);if(e)return e;
   struct ssx3_native_replay_timeline *o=timeline_new(r,g,3,20,&e);if(!o)return e;
   if(r->state==4)r->state=3;
   e=ssx3_native_replay_select_frame(r,f);if(e)return timeline_error(o,e);
   return controls_refresh(r,o);
  }
  if(r->reset_608>=5){
   if(r->reset_608==6||r->reset_608==7)r->state=3;
   r->reset_608=0;return 0;
  }
 }
 if(r->state==8||r->state==9)return ssx3_native_replay_timeline_begin(r,g,NULL,0,r->state==9,r->state==9?1:3);
 if(r->state==2&&signed_word(r->reset_480)>=signed_word(r->reset_3c4-1u)){
  if(r->statistics_gate_60d){int done=0;e=ssx3_native_replay_timeline_stop(r,g,&done);if(r->timeline)r->timeline->resume_record=1;if(e)return e;if(!done)return EBUSY;
   if(!g->players->humans[0]||!g->players->humans[0]->metrics)return ENODATA;ssx3_rider_metrics_clear_hud(g->players->humans[0]->metrics);}
  r->state=0;return 0;
 }
 if(r->state==2||r->state==3){int active=r->state==2;
  if(!active){e=action_test(r,g,0x6b,&active);if(e)return e;}
  if(active){int action=0,exit=0;e=ssx3_native_replay_poll_controls(r,g,0,&action,&exit);if(r->timeline)r->timeline->frame_step=1;if(e)return e;if(r->timeline)return EBUSY;}
 }
 return timeline_step(r,g);
}
int ssx3_native_replay_timeline_frame(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g)
{
 if(!r||!g||g->replay!=r)return EINVAL;
 struct ssx3_native_replay_timeline *o=r->timeline;
 if(!o||!o->recovering_loop){
  int e=timeline_frame(r,g);o=r->timeline;
  if(e!=ESTALE||!o||o->game!=g||o->error!=ESTALE||o->kind!=1||o->begin_owner!=r||
     o->old_state!=9||o->stage!=3||o->final_state!=1||!o->no_music||o->highlight||
     !o->seek.timed||!r->timed_return||!r->saved_frame||r->timed_position||r->input_gate_601||
     !ssx3_replay_restore_scope_current(g)||g->replay_restore_scope!=o->scope_loan)return e;
  fprintf(stderr,"REPLAY_LOOP_ROLLBACK seek=%u tick=%u state=%d error=%d\n",o->seek.stage,o->tick,o->entry_state,e);
  o->recovering_loop=1;
 }
 int32_t state=o->entry_state;uint32_t tick=o->tick;
 struct ssx3_sound_cancel_outcome outcome={0};
 int e=ssx3_native_replay_timeline_begin_abort_continue(r,g,r,&outcome);
 if(!outcome.completed)return e?e:EBUSY;
 if(e||outcome.cleanup_error)return e?e:outcome.cleanup_error;
 if(outcome.operation_error!=ESTALE||g->replay_restore_damaged||g->replay_restore_active||g->replay_restore_scope||
    r->timed_return||r->timed_request||r->timed_position||r->saved_frame||r->saved_restore||r->seek||r->timeline||
    !g->players||g->players->tick!=tick||g->state_service.current!=state||r->state!=13)return ESTALE;
 fprintf(stderr,"REPLAY_LOOP_RECOVERED tick=%u state=%d\n",tick,state);
 return 0;
}
static int timeline_stop(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g,const void *caller,int *done)
{
 if(!done||!caller)return EINVAL;*done=0;int e=timeline_ready(r,g);if(e){if(e!=EBUSY&&e!=EAGAIN)fprintf(stderr,"REPLAY_STOP_FAILURE phase=ready error=%d cameras=%u active=%u\n",e,g&&g->views?g->views->camera_count:0,g&&g->views?g->views->active_count:0);return e;}
 if(r->timeline&&r->timeline->kind==4&&r->timeline->stop_owner!=caller)return EBUSY;
 if(r->state==14||r->state==15){if(r->timeline)return EBUSY;*done=1;return 0;}
 struct ssx3_native_replay_timeline *o=r->timeline;
 if(!o){if(!r->input_gate_601){e=timeline_camera_check(g,1,0);if(e){if(e!=EBUSY&&e!=EAGAIN)fprintf(stderr,"REPLAY_STOP_FAILURE phase=camera_preflight error=%d cameras=%u\n",e,g->views->camera_count);return e;}}o=timeline_new(r,g,4,30,&e);if(!o)return e;o->stop_owner=caller;o->music_leave=!r->statistics_gate_60c&&!r->statistics_gate_60d;}
 if(o->game!=g||o->kind!=4||o->abort_stage)return EBUSY;if(o->error)return o->error;
 if(o->stage==30){if(g->players->human_count==1)r->highlight_active=NULL;o->stage=31;}
 if(o->stage==31){if(o->music_leave){o->music_attempt=1;int ready=0;e=ssx3_sound_chartune_leave(g->process->frontend->audio->owner,&ready);if(e)return timeline_error(o,e);if(!ready)return EBUSY;}o->stage=32;}
 if(o->stage==32){r->statistics_gate_60c=r->statistics_gate_60d=r->statistics_request_60e=0;
  if(r->input_gate_601){if(o->resume_record){if(!g->players->humans[0]||!g->players->humans[0]->metrics)return timeline_error(o,ENODATA);ssx3_rider_metrics_clear_hud(g->players->humans[0]->metrics);r->state=0;}e=timeline_finish(r);if(e)return e;*done=1;return 0;}
  o->timed_return=r->timed_return!=NULL;
  o->return_frame=r->timed_return?NULL:r->saved_frame;o->saved.on_restored=r->timeline_observer;o->saved.observer_context=r->timeline_observer_context;o->stage=33;}
 if(o->stage==33){int ready=0;e=ssx3_native_replay_restore_saved(&o->saved,r,g,g->process->frontend->renderer,g->process->frontend->audio->owner,&ready);if(e){if(e!=EBUSY&&e!=EAGAIN)fprintf(stderr,"REPLAY_STOP_FAILURE phase=saved_restore error=%d saved_frame=%u recorded=%u saved_stage=%u restore_stage=%u\n",e,r->saved_frame!=NULL,r->frames.recorded.first!=NULL,o->saved.stage,o->saved.restore.stage);return timeline_error(o,e);}if(!ready)return EBUSY;o->tick=g->players->tick;o->stage=34;}
 if(o->stage==34){e=ssx3_player_course_trigger_publish_mask(&g->process->player.course_triggers,2,&o->trigger_cursor);if(e)return timeline_error(o,e);o->stage=35;}
 if(o->stage==35){while(o->view<g->views->camera_count){if(!o->camera.stage){e=ssx3_game_view_select_controller(g->views->owned_views[o->view],2);if(e)return timeline_error(o,e);}
   int ready=0;e=ssx3_game_view_controller_replay_restore(&o->camera,g->views->controllers[o->view],o->tick,&ready);if(e)return timeline_error(o,e);if(!ready)return EBUSY;++o->view;}
  r->reset_614=0;r->state=r->input_gate_602?13:0;r->selected_frame=NULL;
  if(o->resume_record){if(!g->players->humans[0]||!g->players->humans[0]->metrics)return timeline_error(o,ENODATA);ssx3_rider_metrics_clear_hud(g->players->humans[0]->metrics);r->state=0;}
  int resume=o->timed_return&&r->state==0;
  if(resume&&(o->tick!=g->players->tick||!g->players->physics_epoch||g->players->physics_steps||
     g->players->physics_tick_present||r->physical_generation!=g->players->physics_generation))return timeline_error(o,ESTALE);
  e=timeline_finish(r);if(e)return e;
  if(resume){r->resume_tick=g->players->tick;r->resume_epoch=g->players->physics_epoch;}
  *done=1;return 0;}
 return EINVAL;
}
int ssx3_native_replay_timeline_stop_retained(const struct ssx3_native_replay *r,const struct ssx3_native_gameplay_state *g,const void *caller)
{
 if(!r||!g||!caller||g->replay!=r||!r->timeline)return 0;
 const struct ssx3_native_replay_timeline *o=r->timeline;
 return o->kind==4&&o->game==g&&o->stop_owner==caller;
}
static int timeline_stop_pending(const struct ssx3_native_replay *r,const struct ssx3_native_gameplay_state *g,const void *caller)
{
 if(!ssx3_native_replay_timeline_stop_retained(r,g,caller)||!ssx3_replay_restore_scope_current(g))return 0;
 const struct ssx3_native_replay_timeline *o=r->timeline;
 if(!o->scope_loan||g->replay_restore_scope!=o->scope_loan||o->error||o->abort_stage||o->cancelling||o->cancel_running)return 0;
 if(o->stage==31){const struct ssx3_native_sound_context *sound=g->process->frontend->audio->owner;
  return o->music_leave&&ssx3_sound_chartune_leave_pending(sound);
 }
 if(o->stage==33)return ssx3_native_replay_restore_saved_pending(&o->saved);
 return 0;
}
int ssx3_native_replay_timeline_stop_continue(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g,const void *caller,int *done,int *pending)
{
 if(!pending)return EINVAL;*pending=0;
 int e=timeline_stop(r,g,caller,done);
 if(e==EBUSY||e==EAGAIN){
  if(timeline_stop_pending(r,g,caller)){*pending=1;return 0;}
  if(ssx3_native_replay_timeline_stop_retained(r,g,caller)&&ssx3_replay_restore_scope_current(g)&&
     g->replay_restore_scope==r->timeline->scope_loan&&!r->timeline->error&&!r->timeline->abort_stage)r->timeline->error=e;
 }
 return e;
}
int ssx3_native_replay_timeline_stop(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g,int *done)
{int pending=0;int e=ssx3_native_replay_timeline_stop_continue(r,g,r,done,&pending);return e?e:pending?EBUSY:0;}
static void timeline_abort_join(struct ssx3_native_replay_timeline *o,const struct ssx3_sound_cancel_outcome *child,int cleanup)
{
 if(child->operation_error){int *first=cleanup?&o->cancel.cleanup_error:&o->cancel.operation_error;if(!*first)*first=child->operation_error;}
 if(child->cleanup_error&&!o->cancel.cleanup_error)o->cancel.cleanup_error=child->cleanup_error;
}
static int timeline_abort_wait(struct ssx3_native_replay_timeline *o,struct ssx3_sound_cancel_outcome *out,int error)
{o->cancel_running=0;*out=o->cancel;return error?error:EBUSY;}
int ssx3_native_replay_timeline_abort_continue(struct ssx3_native_replay *r,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!r)return EINVAL;if(!r->timeline){out->completed=1;return 0;}
 struct ssx3_native_replay_timeline *o=r->timeline;struct ssx3_native_gameplay_state *g=o->game;if(!g)return ENODATA;
 if(!ssx3_replay_restore_scope_current(g)||o->cancel_running)return EBUSY;o->cancel_running=1;
 if(!o->abort_stage){o->cancel.operation_error=o->error;o->abort_stage=1;}
 struct ssx3_sound_cancel_outcome child={0};int e=0,ready=0;
 if(o->abort_stage==1){
  if(o->seek.stage){e=ssx3_native_replay_seek_abort_continue(&o->seek,&child);timeline_abort_join(o,&child,0);if(!child.completed)return timeline_abort_wait(o,out,e);}
  if(o->saved.stage){e=ssx3_native_replay_restore_saved_abort_continue(&o->saved,&child);timeline_abort_join(o,&child,0);if(!child.completed)return timeline_abort_wait(o,out,e);}
  if(o->camera.stage){unsigned damaged=o->camera.old_list_touched||o->camera.stage>=5;e=ssx3_game_view_controller_replay_abort_continue(&o->camera,&child);timeline_abort_join(o,&child,0);
   if(!child.completed)return timeline_abort_wait(o,out,e);if(damaged){o->camera_damaged=1;if(!o->cancel.operation_error)o->cancel.operation_error=ECANCELED;}}
  while(o->abort_frame_view<g->views->camera_count){struct ssx3_game_view_replay_operation *p=&g->views->controllers[o->abort_frame_view]->frame_replay_op;
   if(p->stage){unsigned damaged=p->old_list_touched||p->stage>=5;e=ssx3_game_view_controller_replay_abort_continue(p,&child);timeline_abort_join(o,&child,0);
    if(!child.completed)return timeline_abort_wait(o,out,e);if(damaged){o->camera_damaged=1;if(!o->cancel.operation_error)o->cancel.operation_error=ECANCELED;}}++o->abort_frame_view;}
  if(o->scope.views_only){
   if(o->camera_damaged||(o->kind==5&&o->view&&o->view<g->views->camera_count)){
    g->replay_restore_damaged=1;
    if(!o->cancel.operation_error)o->cancel.operation_error=ECANCELED;
   }
   struct ssx3_sound_cancel_outcome result=o->cancel;e=timeline_finish(r);if(e)return timeline_abort_wait(o,out,e);
   *out=result;out->completed=1;return out->cleanup_error;
  }
  if(r->recording_pending||r->recording_frame_error){e=ssx3_native_replay_frame_abort_continue(r,&child);timeline_abort_join(o,&child,0);if(!child.completed)return timeline_abort_wait(o,out,e);}
  o->abort_stage=2;
 }
 if(o->abort_stage==2){if(o->music_attempt&&!o->music_entered){e=ssx3_sound_chartune_abort_continue(g->process->frontend->audio->owner,&child);timeline_abort_join(o,&child,0);
   if(!child.completed)return timeline_abort_wait(o,out,e);}o->abort_stage=3;}
 if(o->abort_stage==3){if(o->music_entered){struct ssx3_native_sound_context *sound=g->process->frontend->audio->owner;
   if(o->abort_music_stage<2){e=ssx3_sound_chartune_leave_continue(sound,&child);timeline_abort_join(o,&child,1);
    if(child.completed)o->music_entered=0;
    else if(child.operation_error||child.cleanup_error)o->abort_music_stage=2;
    else return timeline_abort_wait(o,out,e);}
   if(o->abort_music_stage==2){e=ssx3_sound_chartune_abort_continue(sound,&child);timeline_abort_join(o,&child,1);
    if(!child.completed)return timeline_abort_wait(o,out,e);o->music_entered=0;}
  }o->abort_stage=4;}
 if(o->abort_stage==4){if(g->replay_restore_damaged||o->camera_damaged){g->replay_restore_damaged=1;o->abort_stage=7;}
  else{if(r->saved_frame){ready=0;e=ssx3_native_replay_restore_saved(&o->saved,r,g,g->process->frontend->renderer,g->process->frontend->audio->owner,&ready);
    if(o->saved.error){if(!o->cancel.cleanup_error)o->cancel.cleanup_error=o->saved.error;o->abort_stage=9;}
    else if(e||!ready)return timeline_abort_wait(o,out,e);}
   if(o->abort_stage==4){o->tick=g->players->tick;o->trigger_cursor=0;o->abort_stage=5;}}
 }
 if(o->abort_stage==5){if(o->trigger_published||o->kind==4){e=ssx3_player_course_trigger_publish_mask(&g->process->player.course_triggers,2,&o->trigger_cursor);
   if(e){if(!o->cancel.cleanup_error)o->cancel.cleanup_error=e;g->replay_restore_damaged=1;o->abort_stage=7;}}
  if(o->abort_stage==5)o->abort_stage=6;}
 if(o->abort_stage==6){unsigned limit=o->kind==1&&o->stage<=5?o->view:g->views->camera_count;if(o->kind==1&&o->stage<4)limit=0;
  while(o->abort_view<limit){if(!o->camera.stage){e=ssx3_game_view_select_controller(g->views->owned_views[o->abort_view],2);
    if(e){if(!o->cancel.cleanup_error)o->cancel.cleanup_error=e;o->abort_stage=8;break;}}
   ready=0;e=ssx3_game_view_controller_replay_restore(&o->camera,g->views->controllers[o->abort_view],o->tick,&ready);
   if(o->camera.error){if(!o->cancel.cleanup_error)o->cancel.cleanup_error=o->camera.error;o->abort_stage=8;break;}
   if(e||!ready)return timeline_abort_wait(o,out,e);++o->abort_view;}
  if(o->abort_stage==6)o->abort_stage=7;}
 if(o->abort_stage==8){if(o->camera.stage){e=ssx3_game_view_controller_replay_abort_continue(&o->camera,&child);timeline_abort_join(o,&child,1);if(!child.completed)return timeline_abort_wait(o,out,e);}
  g->replay_restore_damaged=1;o->abort_stage=7;}
 if(o->abort_stage==9){if(o->saved.stage){e=ssx3_native_replay_restore_saved_abort_continue(&o->saved,&child);timeline_abort_join(o,&child,1);if(!child.completed)return timeline_abort_wait(o,out,e);}
  g->replay_restore_damaged=1;o->abort_stage=7;}
 if(o->abort_stage!=7)return timeline_abort_wait(o,out,EINVAL);
 r->statistics_gate_60c=r->statistics_gate_60d=r->statistics_request_60e=0;r->reset_614=0;r->reset_608=0;r->control_exit_pending=0;r->selected_frame=NULL;r->state=13;
 struct ssx3_sound_cancel_outcome result=o->cancel;e=timeline_finish(r);if(e)return timeline_abort_wait(o,out,e);
 *out=result;out->completed=1;return out->cleanup_error;
}
int ssx3_native_replay_timeline_abort(struct ssx3_native_replay *r,int *done)
{if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_replay_timeline_abort_continue(r,&out);*done=out.completed;return out.operation_error?out.operation_error:e;}
