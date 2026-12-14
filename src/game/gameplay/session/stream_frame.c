#include "gameplay/session/stream_frame.h"
#include "audio/process/sound_cancel_outcome.h"
#include "gameplay/session/owner.h"
#include "replay/replay_restore.h"
#include "gameplay/world/world.h"
#include "gameplay/course/course.h"
#include "gameplay/states/state_transition.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "gameplay/views/layout.h"
#include "gameplay/views/view.h"
#include "grid/world/scheduler.h"
#include "rendering/frames/drain.h"
#include "rendering/frames/frame.h"
#include "services/process/process_callbacks.h"
#include "services/process/game_loop.h"
#include <errno.h>
#include <stdatomic.h>
#include <string.h>

static int stream_error(struct ssx3_native_gameplay_state *g,int error)
{
 int phase_error=g->state_service.entry_incomplete&&g->state_service.current==10?g->course_phase.state10_entry_error:0;
 if(!phase_error&&g->course)phase_error=g->course->requests.retirement.operation_error?g->course->requests.retirement.operation_error:g->course->requests.retirement.cleanup_error;
 int consumed=phase_error?phase_error:g->world?g->world->parent.grid.world.operation_error?g->world->parent.grid.world.operation_error:
  g->world->parent.first_error?g->world->parent.first_error:
  g->world->parent.grid.world.consumed_retirement_error:0;
 if(!g->stream_frame.error){
  if(consumed)g->stream_frame.error=consumed;
  else if(error!=EBUSY&&error!=EAGAIN)g->stream_frame.error=error;
 }
 return g->stream_frame.error?g->stream_frame.error:error;
}
static void stream_time(struct ssx3_native_gameplay_state *g)
{
 uint32_t tick=atomic_load_explicit(&g->process->frontend->game_loop->game_updates,memory_order_relaxed);
 uint32_t elapsed=atomic_load_explicit(&g->process->callbacks->elapsed_ticks,memory_order_relaxed);
 memcpy(&g->stream_frame.tick,&tick,4);memcpy(&g->stream_frame.elapsed,&elapsed,4);
}
static int stream_complete(struct ssx3_native_gameplay_state *g,int *advance,int value)
{
 memset(&g->stream_frame,0,sizeof g->stream_frame);*advance=value;return 0;
}
static int ssx3_gameplay_stream_frame_run(struct ssx3_native_gameplay_state *,int *);
int ssx3_gameplay_stream_frame(struct ssx3_native_gameplay_state *g,int *advance)
{
 if(!advance)return EINVAL;*advance=0;
 struct ssx3_native_actor_operation operation={0};
 int e=ssx3_replay_restore_frame_enter(g,&operation,SSX3_REPLAY_SOURCE_STREAM);if(e)return e;
 e=ssx3_gameplay_stream_frame_run(g,advance);int ended=ssx3_replay_restore_frame_leave(g,&operation);return e?e:ended;
}
static int ssx3_gameplay_stream_frame_run(struct ssx3_native_gameplay_state *g,int *advance)
{
 if(!g||!advance||!g->constructed||!g->process||!g->process->callbacks)return EINVAL;
 *advance=0;if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(!g->views||!g->world||!g->course||!g->process->frontend||!g->process->frontend->game_loop||!g->process->frontend->renderer_owner||!g->process->frontend->renderer)return ENODATA;
 if(g->process->gameplay!=g||g->views->game!=g||g->views->world!=g->world||g->course->world!=g->world)return EINVAL;
 if(g->module_stop_active||g->module_runtime_unpublished||g->activation.stage)return EBUSY;
 int restore_admission=ssx3_replay_restore_admit_frame(g);if(restore_admission)return restore_admission;
 if(g->stream_frame.error)return g->stream_frame.error;
 if(g->world->parent.grid.world.operation_error)return stream_error(g,g->world->parent.grid.world.operation_error);
 if(g->world->parent.first_error)return stream_error(g,g->world->parent.first_error);
 if(g->world->parent.grid.world.consumed_retirement_error)return stream_error(g,g->world->parent.grid.world.consumed_retirement_error);
 if(ssx3_renderer_has_error(g->process->frontend->renderer))return EIO;
 int e=0,ready=0;
 if(!g->stream_frame.stage){
  e=ssx3_game_view_layout_stream_ready(g->views,&ready);if(e)return e;
  if(ready&&g->course->requests.ready_for_frame){
   e=ssx3_grid_world_set_stream_pacing(&g->world->parent.grid.world,1);if(e)return e;
   g->field_9c=g->field_9d=0;g->stream_frame.stage=1;
  }else{
   e=ssx3_grid_world_set_stream_pacing(&g->world->parent.grid.world,0);if(e)return e;
   g->stream_frame.stage=3;
  }
  stream_time(g);
 }
 if(g->stream_frame.stage==1){
  e=ssx3_gameplay_world_tick(g->world,g->stream_frame.tick,g->stream_frame.elapsed);if(e)return stream_error(g,e);
  g->stream_frame.stage=2;
 }
 if(g->stream_frame.stage==2){e=ssx3_course_requests_tick(&g->course->requests);if(e)return stream_error(g,e);return stream_complete(g,advance,1);}
 if(g->stream_frame.stage==3){
  e=ssx3_gameplay_world_tick(g->world,g->stream_frame.tick,g->stream_frame.elapsed);if(e)return stream_error(g,e);
  g->stream_frame.view=0;g->stream_frame.stage=4;
 }
 if(g->stream_frame.stage==4){
  while(g->stream_frame.view<g->views->active_count){
   if(g->views->active_count>2||g->views->active_count>g->views->camera_count)return stream_error(g,ERANGE);
   struct ssx3_game_view *view=g->views->owned_views[g->stream_frame.view];if(!view)return stream_error(g,ENODATA);
   e=ssx3_game_view_update(view);if(e)return stream_error(g,e);++g->stream_frame.view;
  }
  g->stream_frame.stage=g->course->requests.ready_for_frame?7:5;
 }
 if(g->stream_frame.stage==5){
  int pending=0;e=ssx3_gameplay_schedule_before_state(g,&pending);if(e)return pending?e:stream_error(g,e);
  e=ssx3_gameplay_state_scheduler_frame(g);if(e)return stream_error(g,e);g->stream_frame.stage=6;}
 if(g->stream_frame.stage==6){e=ssx3_course_requests_tick(&g->course->requests);if(e)return stream_error(g,e);g->stream_frame.stage=7;}
 if(g->stream_frame.stage==7){
  if(!g->field_9c){e=ssx3_game_view_layout_stream_ready(g->views,&ready);if(e)return stream_error(g,e);if(!ready)g->field_9d=1;}
  g->field_9c=1;g->stream_frame.stage=g->field_9d?8:11;
 }
 if(g->stream_frame.stage==8){
  if(!ssx3_renderer_drain(g->process->frontend->renderer_owner))return stream_error(g,EIO);
  g->stream_frame.stage=9;
 }
 if(g->stream_frame.stage==9){e=ssx3_game_view_layout_stream_update(g->views);if(e)return stream_error(g,e);stream_time(g);g->stream_frame.stage=10;}
 if(g->stream_frame.stage==10){
  e=ssx3_grid_scheduler_refresh(&g->world->parent.grid.scheduler,g->stream_frame.tick);if(e)return stream_error(g,e);
  g->field_9d=0;g->stream_frame.stage=11;
 }
 if(g->stream_frame.stage==11)return stream_complete(g,advance,0);
 return stream_error(g,EINVAL);
}
int ssx3_gameplay_stream_frame_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);
 if(!g||!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(g->state_service.entry_incomplete||g->state_two.active||g->state_three.stage||g->state_three_update.stage||g->state_service.state_four_stage||g->state_service.state_one_stage||g->state_service.state_one_update_stage||g->state_service.course_entry_stage||g->state_service.course_transition_stage||g->state_service.course_caller_stage)return EBUSY;
 out->operation_error=g->stream_frame.error;
 if(g->course){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_course_requests_cancel_pass_continue(&g->course->requests,&child);
  if(child.operation_error&&!out->operation_error)out->operation_error=child.operation_error;
  if(child.cleanup_error&&!out->cleanup_error)out->cleanup_error=child.cleanup_error;
  if(!child.completed){out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}}
 memset(&g->stream_frame,0,sizeof g->stream_frame);out->completed=1;return out->cleanup_error;
}
int ssx3_gameplay_stream_frame_abort(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_stream_frame_abort_continue(g,&out);return out.completed?out.operation_error:e;
}
