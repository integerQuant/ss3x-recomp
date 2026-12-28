#include "services/errors/diagnostics.h"
#include "gameplay/states/state_five.h"
#include "audio/music/script_music.h"
#include "rendering/frames/gameplay_scene_draw.h"
#include "gameplay/ui/overlay.h"
#include "player/presentation/presentation.h"
#include "gameplay/session/production_game_module.h"
#include "platform/common/frame_profile.h"
#include "platform/common/video_settings.h"
#include "services/process/game_loop.h"
#include "services/process/fixed_clock.h"
#include "startup/presentation_timing.h"
#include "gameplay/session/loader.h"
#include "gameplay/session/owner.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "gameplay/world/world.h"
#include "grid/world/world.h"
#include "services/startup/startup_states.h"
#include "services/game/game_start_services.h"
#include "services/process/game_process_context.h"
#include "services/process/game_process_input.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "scripts/runtime/script_runtime.h"
#include "audio/process/sound_process.h"
#include "audio/process/sound_cancel_outcome.h"
#include "services/process/actor.h"
#include "services/process/execution_manager.h"
#include "physics/triggers/course_trigger.h"
#include "rendering/frames/drain.h"
#include "rendering/renderer/owner.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/frames/frame.h"
#include "rendering/frames/source.h"
#include "rendering/textures/map_textures.h"
#include "gameplay/course/course_phase.h"
#include "services/modes/game_state_fade.h"
#include "services/io/file_channel.h"
#include "rendering/commands/deferred_owner.h"
#include "gameplay/course/course.h"
#include "player/manager/manager.h"
#include "player/presentation/shadow.h"
#include "gameplay/session/stream_frame.h"
#include "gameplay/session/simulation_frame.h"
#include "replay/replay_owner.h"
#include "replay/replay_timed_state.h"
#include "replay/replay_restore.h"
#include "gameplay/ui/ui_runtime.h"
#include "gameplay/states/state_transition.h"
#include "gameplay/hud/message_center.h"
#include "player/effects/effect_process.h"
#include "gameplay/views/layout.h"
#include "services/numeric/renderer_numeric.h"
#include "scripts/runtime/script_course.h"
#include "scripts/world/process.h"
#include <string.h>
#include <stdatomic.h>
#include <errno.h>
#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>

struct production_module {
 struct ssx3_native_game_state state;
 struct ssx3_native_gameplay_state gameplay;
 struct ssx3_gameplay_loader loader;
 struct ssx3_gameplay_world world;
 struct ssx3_native_game_start_services *services;
 struct ssx3_native_game_process_context *process;
 struct ssx3_native_game_state_fade fade;
 unsigned borrowed,worker_joined,activated,stop_stage,cancel_requested,stop_deferred_index,frame_reported;
 int start_error,stop_error,cleanup_error,abort_error,abort_followup_error,frame_error,stop_pump_operation_error;
 int independent_operation_error;
 unsigned frame_host_cancelled;
 uint32_t physics_request;
 int timing_deferred;
 int last_state,last_course,last_event,last_players;
 unsigned logged_state;
 unsigned stop_admission_error,stop_error_operation,abort_renderer_failure,frame_abort_active;int frame_abort_operation_error,frame_abort_cleanup_error;
 struct ssx3_renderer_owner *stop_failed_renderer;
};
static struct production_module *module(struct ssx3_native_game_state *s)
{return (struct production_module *)s;}
static struct ssx3_native_game_state_result admit(struct ssx3_native_game_state *s)
{
 struct ssx3_native_game_state_result r={0};
 if(!s||!s->source_actor||!ssx3_native_actor_is_current(s->source_actor))r.native_error=EPERM;
 return r;
}
static void load(struct ssx3_native_execution_task *task)
{
 struct production_module *m=(void *)((char *)task - offsetof(struct production_module,state) - offsetof(struct ssx3_native_game_state,task));
 int ready=0;
 while(!ready){
  if(ssx3_native_execution_manager_stopping(m->loader.prefix.worker_manager)){task->native_error=ECANCELED;return;}
  int e=ssx3_gameplay_loader_step(&m->loader,&ready);
  if(e){
   ssx3_diagnostic("load error=%d loader=%u prefix=%u course=%u roster=%u post_menu=%u",e,m->loader.stage,
    m->loader.prefix.stage,m->loader.prefix.course.stage,m->loader.roster.stage,m->loader.post_menu.stage);
   ssx3_diagnostic_stack();
   fprintf(stderr,"native gameplay load failed: error=%d loader=%u prefix=%u course=%u roster=%u post_menu=%u initial_phase=%u\n",
    e,m->loader.stage,m->loader.prefix.stage,m->loader.prefix.course.stage,m->loader.roster.stage,m->loader.post_menu.stage,m->loader.post_menu.initial_phase_stage);
   fprintf(stderr,"native course phase failed: state=%d entry=%u update=%u script_entry=%u roster_rebuild=%u construction=%u reset=%u\n",
    m->gameplay.course_phase.state,m->gameplay.course_phase.entry_stage,m->gameplay.course_phase.update_stage,
    m->gameplay.script_channels?m->gameplay.script_channels->course.entry_stage:0,m->gameplay.players?m->gameplay.players->phase_rebuild_stage:0,
    m->gameplay.players?m->gameplay.players->phase_construct.stage:0,m->gameplay.players?m->gameplay.players->course_reset_stage:0);
   task->native_error=e;return;}
 }
}
/* A real activation wait services the same Source callbacks and timer actor
 * used by native file waits. It never manufactures an input tick or completion. */
static int activation_status(struct production_module *m,int frame)
{
 struct ssx3_native_game_process_context *p=m->gameplay.process;
 if(!p||!p->engine||!p->callbacks)return EINVAL;
 struct ssx3_native_game_loop *loop=&p->engine->loop;
 int e=ssx3_native_execution_manager_status(loop->execution);
 if(!e)e=atomic_load_explicit(&p->callbacks->error,memory_order_relaxed);
 if(e)return e;
 if(m->cancel_requested)return ECANCELED;
 if(loop->host_close&&atomic_load_explicit(loop->host_close,memory_order_acquire)){
  if(frame&&!m->frame_error){
   m->frame_host_cancelled=1;
   if(ssx3_frame_profile_enabled())ssx3_frame_profile_log("NATIVE_FRAME_CLOSE method=%s step=%llu\n",
    m->gameplay.replay_draw_operation?"draw":"update",(unsigned long long)m->gameplay.schedule.committed);
  }
  loop->host_cancelled=1;return ECANCELED;
 }
 return 0;
}
struct update_maps_call {struct ssx3_map_textures *maps;int error;};
static void update_maps_source(void *value)
{struct update_maps_call *call=value;call->error=ssx3_map_textures_update(call->maps);}
static const char *update_frame_owner(unsigned stage)
{
 switch(stage){
 case 0:return "admission_and_draw_policy";case 1:return "Script_publication";
 case 2:return "fade";case 3:return "next_module";case 4:return "streaming";
 case 5:return "UI";case 6:return "simulation";case 60:return "vibration";
 case 7:return "MapTextures";case 8:return "MessageCenter";case 9:return "timer";case 10:return "physics_pause_handoff";
 default:return "invalid_stage";
 }
}
static void report_frame_failure(struct production_module *m,const char *method,const char *owner,int error)
{
 if(!error||m->frame_reported)return;m->frame_reported=1;
 struct ssx3_native_gameplay_state *g=&m->gameplay;
 ssx3_diagnostic("frame method=%s owner=%s error=%d state=%d pending=%d update=%u stream=%u/%d ui=%u/%d simulation=%u/%d draw=%d player=%u/%d",
  method,owner,error,g->state_service.current,g->state_service.pending,g->update_frame.stage,
  g->stream_frame.stage,g->stream_frame.error,g->ui_frame.stage,g->ui_frame.error,
  g->simulation_frame.stage,g->simulation_frame.error,g->production_draw_error,
  g->players?g->players->frame.stage:0,g->players?g->players->frame.error:0);
 ssx3_diagnostic_stack();
 fprintf(stderr,"native gameplay frame failed: method=%s owner=%s error=%d update=%u update_error=%d stream=%u/%d ui=%u/%d simulation=%u/%d view=%u scene=%u draw_error=%d state=%d pending=%d replay=%d player_stage=%u player_index=%u player_error=%d restore_active=%u restore_damaged=%u\n",
  method,owner,error,g->update_frame.stage,g->update_frame.error,
  g->stream_frame.stage,g->stream_frame.error,g->ui_frame.stage,g->ui_frame.error,
  g->simulation_frame.stage,g->simulation_frame.error,g->simulation_frame.view,g->scene_frame.stage,g->production_draw_error,
  g->state_service.current,g->state_service.pending,g->replay?g->replay->state:-1,
  g->players?g->players->frame.stage:0,g->players?g->players->frame.index:0,g->players?g->players->frame.error:0,
  (unsigned)g->replay_restore_active,(unsigned)g->replay_restore_damaged);
}
static int update_frame_error(struct ssx3_native_gameplay_state *g,int e,int pending)
{if(e&&!pending&&!g->update_frame.error)g->update_frame.error=e;return e;}
static int update_frame(struct production_module *m,int *completed)
{
 struct ssx3_native_gameplay_state *g=&m->gameplay;struct ssx3_native_game_process_context *p=g->process;*completed=0;
 if(!p||!p->frontend||!p->frontend->game_loop||!g->views||!g->effect_settings||!g->script_channels||!g->players)return ENODATA;
 if(!m->activated||m->stop_stage||g->module_stop_active||g->module_runtime_unpublished)return EBUSY;
 if(g->update_frame.error)return g->update_frame.error;
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;int e=0,advance=0,done=0;
 if(!g->update_frame.stage){
  const struct ssx3_game_mode_selection *sel=&p->game_mode.selection;
  if(!m->logged_state||m->last_state!=g->state_service.current||m->last_course!=sel->course||
     m->last_event!=sel->event||m->last_players!=g->players->player_count){
   m->logged_state=1;m->last_state=g->state_service.current;m->last_course=sel->course;
   m->last_event=sel->event;m->last_players=g->players->player_count;
   int32_t handler=-1;ssx3_game_mode_selected_handler(&p->game_mode,&handler);
   ssx3_diagnostic("game state=%d course=%d session=%d category=%d event=%d handler=%d players=%d humans=%d tick=%u physics=%u",
    m->last_state,sel->course,sel->session,sel->category,sel->event,handler,m->last_players,g->players->human_count,
    g->players->tick,m->physics_request);
  }
  ssx3_gameplay_overlay_release(&g->scene_frame.interval_overlay);
  g->scene_frame.event_state=0;
  ssx3_player_start_shadows_release(g);
  ++g->scene_frame.update_serial;
  e=ssx3_gameplay_schedule_input_begin(g);if(e)return update_frame_error(g,e,(e==EAGAIN||e==EBUSY)&&!g->schedule.error);
  if(!g->schedule.active&&!g->schedule.starting&&!g->update_frame.handoff_generation&&g->schedule.frame_limit>60&&
     g->state_service.current_present&&!g->state_service.pending&&!g->state_service.entry_incomplete&&
     (g->state_service.current==3||g->state_service.current==4||
      (g->state_service.current==11&&g->state_service.phase_present&&g->course_phase.state==5&&!g->course_phase.leaving))&&
     (g->players->state==4||g->players->state==5)){
   g->schedule.presentation_active=g->schedule.row_active=1;
   g->schedule.camera_mask=g->schedule.aligned=0;
  }else if(!g->schedule.active)ssx3_gameplay_presentation_reset(&g->schedule);
  g->update_frame.physics_allowed=0;
  g->schedule.boundary_known=0;
  if(g->views->active_count>1)loop->draw_policy=1;
  else {struct ssx3_player_effect_setting *setting=g->effect_settings->records[6].settings[4];if(!setting||setting->kind!=8)return ENODATA;
   loop->draw_policy=ssx3_native_original_compare_f32(setting->current[0],0x1.ccccccp-1f)==SSX3_NUM_GREATER;}
  if(ssx3_frame_profile_enabled()){
   struct ssx3_player_effect_setting *setting=g->effect_settings->records[6].settings[4];
   unsigned known=setting&&setting->kind==8;uint32_t value=0,position[2]={0};
   if(known){memcpy(&value,&setting->current[0],4);memcpy(&position[0],&setting->previous_x,4);memcpy(&position[1],&setting->previous_y,4);}
   ssx3_frame_profile_log("NATIVE_DRAW_POLICY loop=%llu gameplay=%llu renderer=%llu monotonic_ns=%llu updates=%u views=%zu retail_draw_policy=%u setting_known=%u setting_bits=%08x query_x_bits=%08x query_y_bits=%08x layer_now_known=%u layer_now=%u\n",
    (unsigned long long)(uintptr_t)loop,(unsigned long long)(uintptr_t)g,(unsigned long long)(uintptr_t)p->frontend->renderer,(unsigned long long)ssx3_frame_profile_clock(CLOCK_MONOTONIC),atomic_load_explicit(&loop->game_updates,memory_order_relaxed),
    (size_t)g->views->active_count,loop->draw_policy,known,value,position[0],position[1],known&&setting->world!=NULL,known&&setting->world?setting->world->current_layer:0);
  }
  g->update_frame.stage=1;
 }
 if(g->update_frame.stage==1){struct ssx3_native_file_result result={0};int native=0;
  if(!ssx3_script_course_publish_frame(g->script_channels,&result,&native))return update_frame_error(g,native?native:EIO,0);
  g->update_frame.stage=2;
 }
 if(g->update_frame.stage==2){ssx3_native_game_state_fade_update(&m->fade);g->update_frame.stage=3;}
 if(g->update_frame.stage==3){if(loop->next){m->fade.stopping=1;g->update_frame.stage=7;}else g->update_frame.stage=4;}
 if(g->update_frame.stage==4){e=ssx3_gameplay_stream_frame(g,&advance);
  if(e)return update_frame_error(g,e,(e==EBUSY||e==EAGAIN)&&!g->stream_frame.error);
  g->update_frame.stage=advance?5:7;
 }
 if(g->update_frame.stage==5){e=ssx3_gameplay_frame_ui(g,&advance);
  if(e)return update_frame_error(g,e,(e==EBUSY||e==EAGAIN)&&!g->ui_frame.error);
  g->update_frame.stage=advance?6:7;
 }
 if(g->update_frame.stage==6){e=ssx3_gameplay_simulation_frame(g,&done);
  if(e)return update_frame_error(g,e,(e==EBUSY||e==EAGAIN)&&!g->simulation_frame.error);
  if(!done)return EBUSY;g->update_frame.stage=60;
 }
 if(g->update_frame.stage==60){e=ssx3_player_manager_update_vibration(g->players);if(e)return update_frame_error(g,e,0);g->update_frame.stage=7;}
 if(g->update_frame.stage==7){if(p->map_textures){struct update_maps_call call={p->map_textures,0};int native=0;
   if(!ssx3_renderer_source_call(p->frontend->renderer,update_maps_source,&call,&native))return update_frame_error(g,native?native:EIO,0);
   if(call.error)return update_frame_error(g,call.error,0);}
  g->update_frame.stage=8;
 }
 if(g->update_frame.stage==8){uint32_t tick=atomic_load_explicit(&loop->game_updates,memory_order_relaxed);
  e=ssx3_gameplay_message_center_maintenance(g,tick);if(e)return update_frame_error(g,e,0);g->update_frame.stage=9;
 }
 if(g->update_frame.stage==9){e=ssx3_native_gameplay_tick_timer(g);if(e)return update_frame_error(g,e,0);
  g->update_frame.stage=10;}
 if(g->update_frame.stage==10){
  int highlight=g->replay&&g->replay->state==0&&g->replay->statistics_request_60e&&g->replay->highlight_active&&
    !g->replay->input_gate_601&&!g->replay->input_gate_602&&g->replay->physical_inputs.count;
  int transition=g->state_service.pending;
  if(g->state_service.current_present&&g->state_service.current==11&&g->state_service.previous_present&&
     g->state_service.previous==4&&!g->state_service.entry_incomplete&&!g->players->domain_timing.playback)
   transition=11;
  if(g->schedule.active&&!g->schedule.releasing&&g->update_frame.physics_allowed&&!highlight&&
     transition==4&&g->state_service.current==3){
   e=ssx3_gameplay_schedule_race_admit(g);if(e)return update_frame_error(g,e,0);
   transition=0;
  }
  if(g->schedule.releasing||(g->schedule.active&&(transition||highlight||g->schedule.finishing)&&g->update_frame.physics_allowed)){
   struct ssx3_sound_cancel_outcome out={0};e=ssx3_gameplay_schedule_release(g,&out);
   if(e)return update_frame_error(g,e,out.pending&&!out.operation_error&&!out.cleanup_error);
   if(!out.completed)return EBUSY;
  }
  int allow=g->update_frame.physics_allowed&&!(p->camera.frame_flags&1u)&&!loop->next;
  e=ssx3_gameplay_schedule_input_end(g,allow);if(e)return update_frame_error(g,e,(e==EAGAIN||e==EBUSY)&&!g->schedule.error);
  if(g->update_frame.physics_allowed)g->update_frame.handoff_generation=g->update_frame.handoff_end=g->update_frame.handoff_row=0;
  g->update_frame.stage=g->update_frame.physics_allowed=0;*completed=1;return 0;}
 return update_frame_error(g,EINVAL,0);
}
static void module_capture_operation(struct production_module *m,int error)
{
 if(!error)return;
 if(!m->frame_error)m->frame_error=error;
 else if(m->frame_host_cancelled&&!m->independent_operation_error)m->independent_operation_error=error;
}
static void module_frame_abort_child(struct production_module *m,const struct ssx3_sound_cancel_outcome *child)
{
 if(child->operation_error&&m->frame_host_cancelled&&!m->independent_operation_error)m->independent_operation_error=child->operation_error;
 if(child->operation_error&&!m->frame_abort_operation_error)m->frame_abort_operation_error=child->operation_error;
 if(child->cleanup_error&&!m->frame_abort_cleanup_error)m->frame_abort_cleanup_error=child->cleanup_error;
}
static int module_frame_abort_wait(struct production_module *m,struct ssx3_sound_cancel_outcome *out,int error)
{out->operation_error=m->frame_abort_operation_error;out->cleanup_error=m->frame_abort_cleanup_error;return error?error:EBUSY;}
static int module_frame_abort_wait_child(struct production_module *m,struct ssx3_sound_cancel_outcome *out,int error,const struct ssx3_sound_cancel_outcome *child)
{int e=module_frame_abort_wait(m,out,error);out->pending=child->pending&&!out->operation_error&&!out->cleanup_error;return e;}
static int update_frame_abort(struct production_module *m,struct ssx3_sound_cancel_outcome *out)
{
 struct ssx3_native_gameplay_state *g=&m->gameplay;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!m->frame_abort_active){m->frame_abort_active=1;m->frame_abort_operation_error=g->update_frame.error?g->update_frame.error:m->frame_error;
  if(g->update_frame.error&&m->frame_host_cancelled&&!m->independent_operation_error)m->independent_operation_error=g->update_frame.error;}
 int e=0;
 if(g->replay_restore_scope){struct ssx3_sound_cancel_outcome child={0};e=ssx3_replay_restore_scope_cancel_continue(g->replay_restore_scope,&child);
  module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);}
 g->module_stop_active=1;
 struct ssx3_wscript_process *script=g->actor_registry?g->actor_registry->script_loan:NULL;
 if(script&&(script->frame_transition||script->frame_transition_stage||script->frame_transition_error||script->mission_frame.active||script->challenge_failure.stage||script->cancel_sound.stage)){
  struct ssx3_sound_cancel_outcome child={0};e=ssx3_wscript_process_frame_abort_continue(script,&child);
  module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);
 }
 {struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_frame_ui_abort_continue(g,&child);
  module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);}
 if(g->restart_request.owner){const void *caller=g->restart_request.owner;struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_gameplay_state_restart_request_abort_owned_continue(g,caller,&child);
  module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);}
 if(g->course_restart.owner){const void *caller=g->course_restart.owner;struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_gameplay_course_restart_abort_owned_continue(g,caller,&child);
  module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);}
 if(g->state_service.state_four_stage>=100){struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_state_abort_four_from_three_continue(g,&child);
  module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);
  if(g->state_service.current_present&&g->state_service.current==4)g->state_service.entry_incomplete=0;}
 if(g->simulation_frame.stage||g->simulation_frame.error||g->update_frame.handoff_generation||g->schedule.active||g->schedule.starting||g->schedule.aborting||(g->players&&g->players->domain_timing.owner)){struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_simulation_frame_abort_continue(g,&child);
  module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);
  g->update_frame.handoff_generation=g->update_frame.handoff_end=g->update_frame.handoff_row=0;}
 if(g->course&&(g->state_service.course_transition_stage||g->state_service.course_entry_stage||g->state_service.course_caller_stage||
    g->course_phase.transport_loan||ssx3_gameplay_course_phase_from_ride(g)||
    (g->state_fourteen.active&&g->state_fourteen.preload_owned))){struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_gameplay_state_abort_course_transport_continue(g,&child);module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);
 }
 if(g->state_three_update.stage){struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_state_abort_three_update_continue(g,&child);
  module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);}
 if(g->state_three.stage){struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_state_abort_three_continue(g,&child);
  module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);}
 if(g->state_two.active&&(g->state_two.exit_only||((g->state_fourteen.select_stage==1||g->state_fifteen.select_stage==1)&&g->state_service.current==2))){
  struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_state_abort_two_continue(g,&child);
  module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);}
 if(g->state_seven.active||g->state_seven.select_stage){
  if(g->state_seven.script_error&&m->frame_host_cancelled&&!m->independent_operation_error)m->independent_operation_error=g->state_seven.script_error;
  if(g->state_seven.script_error&&!m->frame_abort_operation_error)m->frame_abort_operation_error=g->state_seven.script_error;
  if(g->state_seven.script_cleanup_error&&!m->frame_abort_cleanup_error)m->frame_abort_cleanup_error=g->state_seven.script_cleanup_error;
  if(g->state_seven.script_owned){if(!g->state_seven.script)return module_frame_abort_wait(m,out,ENODATA);
   struct ssx3_sound_cancel_outcome child={0};e=ssx3_script_course_cancel_channel_join_owned_continue(g->state_seven.script,0,&g->state_seven,&child);
   module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);g->state_seven.script_owned=0;}
  memset(&g->state_seven,0,sizeof g->state_seven);g->state_service.entry_incomplete=0;}
 if(g->state_twelve.sound){if(g->state_twelve.entry_stage){struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_chartune_abort_continue(g->state_twelve.sound,&child);
   module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);}
  e=ssx3_native_sound_context_release_player(g->state_twelve.sound);if(e){struct ssx3_sound_cancel_outcome child={.cleanup_error=e};module_frame_abort_child(m,&child);return module_frame_abort_wait(m,out,e);}g->state_twelve.sound=NULL;}
 if(g->state_twelve.select_stage){g->state_twelve.select_stage=g->state_twelve.entry_stage=0;g->state_service.entry_incomplete=0;}
 if(g->state_five.active){struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_state_five_abort_continue(g,&child);
  module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);}
 if(g->state_five.select_stage){g->state_five.select_stage=0;g->state_service.entry_incomplete=0;}
 if(g->state_fourteen.active||g->state_fourteen.stage||g->state_fourteen.select_stage||g->state_fourteen.menu||g->state_fourteen.stack_owned){
  struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_state_abort_fourteen_continue(g,&child);
  module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);}
 if(g->state_fifteen.active||g->state_fifteen.select_stage){struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_state_abort_fifteen_continue(g,&child);
  module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);}
 if(g->state_sixteen.entry_stage||g->state_sixteen.exit_stage||g->state_sixteen.select_stage||g->state_sixteen.script_owned||g->state_sixteen.ui_child){
  struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_state_abort_sixteen_continue(g,&child);
  module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);}
 if(ssx3_gameplay_pause_transition_retained(g)||g->state_service.state_one_stage){struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_state_abort_pause_transition_continue(g,&child);
  module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);}
 if(g->state_two.active){struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_state_retire_two_continue(g,&child);
  module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);}
 if(g->state_service.state_six_stage){struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_state_abort_six_continue(g,&child);
  module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);}
 if(g->state_service.current_present&&(g->state_service.current==2||g->state_service.current==3)&&
    !g->state_two.active&&!g->state_three.stage&&!g->state_three_update.stage)g->state_service.entry_incomplete=0;
 if(g->state_service.state_one_source_owner||g->state_service.state_one_update_error){struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_state_one_abort_continue(g,&child);
  module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);}
 if(g->state_service.entry_incomplete||g->state_service.state_one_stage){struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_state_entry_abort_continue(g,&child);
  module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);}
 {struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_message_center_abort_continue(g,&child);
  module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);}
 if(g->stream_frame.stage||g->stream_frame.error||(g->course&&(g->course->requests.active_pass||g->course->requests.budget_pending||g->course->requests.release_pending||g->course->requests.retirement.operation_error||g->course->requests.retirement.cleanup_error))){struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_stream_frame_abort_continue(g,&child);
  module_frame_abort_child(m,&child);if(!child.completed)return module_frame_abort_wait_child(m,out,e,&child);}
 ssx3_gameplay_presentation_reset(&g->schedule);
 g->update_frame.physics_allowed=0;g->update_frame.stage=0;g->update_frame.error=0;out->completed=1;
 out->operation_error=m->frame_abort_operation_error;out->cleanup_error=m->frame_abort_cleanup_error;
 m->frame_abort_active=0;m->frame_abort_operation_error=m->frame_abort_cleanup_error=0;return out->cleanup_error;
}
static int resume_recording(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_gameplay_schedule *s=&g->schedule;
 struct ssx3_native_game_loop *loop=g->process->frontend->game_loop;
 if(!loop||!loop->input)return ENODATA;
 if(loop->next||g->state_service.pending||g->process->camera.frame_flags||g->module_stop_active||
    g->pause_restart_inflight||g->replay_restore_active||g->replay->file_capture||g->replay->control_exit_pending)return 0;
 if(s->active||s->starting||s->aborting||s->releasing||!g->players)return ESTALE;
 uint64_t end=0,row=0;
 int e=ssx3_native_process_input_next_row_end(loop->input,&end);
 if(!e)return 0;
 if(e!=EAGAIN)return e;
 e=ssx3_native_process_input_seed_end(loop->input,&end,&row);if(e)return e;
 s->boundary_tick=atomic_load_explicit(&loop->game_updates,memory_order_relaxed);
 s->boundary_generation=g->replay->physical_generation;s->boundary_epoch=g->replay->resume_epoch;
 s->boundary_input_end=end;s->boundary_input_row=row;s->boundary_known=1;
 int ready=0;e=ssx3_gameplay_schedule_start90(g,&ready);
 if((e==EAGAIN||e==EBUSY)&&!s->error&&!g->players->frame.error&&(s->starting||e==EAGAIN))return 0;
 return e?e:ready?0:EPROTO;
}
static int join_replay(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_native_replay *r=g->replay;
 struct ssx3_gameplay_schedule *s=&g->schedule;
 if(r&&r->resume_epoch)return resume_recording(g);
 if(!r||!r->timed_position||s->active||s->starting||s->releasing||s->aborting||
    r->timeline||r->seek||r->timed_request||r->control_exit_pending||r->reset_608||
    (r->state!=1&&r->state!=2&&r->state!=4)||g->state_service.pending||g->process->camera.frame_flags||
    g->module_stop_active||g->pause_restart_inflight)return 0;
 struct ssx3_replay_timed_state *o=r->timed_position;
 if(o->domain)return ESTALE;
 if(o->advanced||o->transition)return 0;
 if(o->cursor!=r->physical_inputs.cursor||!o->cursor||o->cursor>r->physical_inputs.count)return ESTALE;
 enum ssx3_replay_boundary kind;
 int e=ssx3_replay_timing_boundary(&r->physical_inputs,o->step.legacy_tick,&kind);if(e)return e;
 if((kind==SSX3_REPLAY_END)!=(r->reset_480==r->reset_3c8)||kind==SSX3_REPLAY_MORE)return EILSEQ;
 if(kind!=SSX3_REPLAY_ROW)return ssx3_replay_timed_stop(g,kind);
 struct ssx3_native_game_loop *loop=g->process->frontend->game_loop;
 if(!loop||!loop->input||loop->next)return 0;
 uint64_t end=0,row=0;e=ssx3_native_process_input_consumed_end(loop->input,&end,&row);
 if(e)return e;
 s->boundary_generation=o->generation;s->boundary_epoch=o->epoch;
 s->boundary_tick=atomic_load_explicit(&loop->game_updates,memory_order_relaxed);
 s->boundary_input_end=end;s->boundary_input_row=row;s->boundary_known=1;
 int ready=0;e=ssx3_gameplay_schedule_start90(g,&ready);
 if(e==EAGAIN&&!s->active&&!s->starting)return 0;
 return e?e:ready?0:EPROTO;
}
static int timing_boundary(struct production_module *m,int completed)
{
 struct ssx3_native_gameplay_state *g=&m->gameplay;
 struct ssx3_gameplay_schedule *s=&g->schedule;
 struct ssx3_native_game_loop *loop=m->process->frontend->game_loop;
 struct ssx3_native_replay *r=g->replay;
 if(s->active||s->starting||s->aborting||s->releasing)return 0;
 if(m->physics_request==90&&r&&r->state==0&&!r->physical_inputs.count&&!m->timing_deferred&&
    r->recording_initialized&&!r->input_gate_601&&!r->input_gate_602&&!r->timed_position&&!r->resume_epoch){
  fprintf(stderr,"NATIVE_SIM_DEFERRED requested=90 phase=%d replay=%d reason=recording_already_open\n",g->players->state,r->state);
  m->timing_deferred=1;
 }
 if(!completed||!r||loop->next||(g->state_service.pending&&!ssx3_gameplay_schedule_direct_start(g))||g->state_service.entry_incomplete||
    g->pause_restart_inflight||g->process->camera.frame_flags||g->update_frame.handoff_generation||
    g->replay_restore_damaged||g->replay_restore_active||r->timed_position||r->resume_epoch){
  ssx3_gameplay_presentation_reset(s);return 0;
 }
 uint64_t end=0,row=0,deadline=0;
 int e=ssx3_native_process_input_consumed_timing(loop->input,&end,&row,&deadline);
 if(e){ssx3_gameplay_presentation_reset(s);return e==EBUSY||e==EAGAIN||e==ESTALE?0:e;}
 s->boundary_tick=atomic_load_explicit(&loop->game_updates,memory_order_relaxed);
 s->boundary_generation=g->players->physics_generation;s->boundary_epoch=g->players->physics_epoch;
 s->boundary_input_end=end;s->boundary_input_row=row;s->boundary_known=1;
 int eligible=m->physics_request==90&&g->state_service.current_present&&
   (g->state_service.current==2||g->state_service.current==3||g->state_service.current==4)&&
   (r->state==12||(g->state_service.current==4&&(r->state==14||r->state==15)))&&!r->input_gate_601&&!r->input_gate_602;
 if(eligible){
  ssx3_gameplay_presentation_reset(s);
  int ready=0;e=ssx3_gameplay_schedule_start90(g,&ready);
  if(ssx3_frame_profile_enabled())ssx3_frame_profile_log("NATIVE_SIM_START requested=%u limit=%u phase=%d replay=%d row=%llu ready=%d pending=%u error=%d\n",
   m->physics_request,s->frame_limit,g->players->state,r->state,(unsigned long long)row,ready,s->starting,e);
  if(ready&&!e){m->timing_deferred=0;return 0;}
  if(s->error||g->players->frame.error)return e?e:EPROTO;
  if(s->starting)return e==EBUSY||e==EAGAIN?0:e?e:EPROTO;
  if(e!=EBUSY&&e!=ENODATA&&e!=ESTALE&&e!=ENOTSUP&&e!=EAGAIN)return e?e:EPROTO;
  if(!m->timing_deferred)fprintf(stderr,"NATIVE_SIM_DEFERRED requested=90 phase=%d replay=%d reason=%d\n",g->players->state,r->state,e);
  m->timing_deferred=1;
 }
 if(s->frame_limit>60)ssx3_gameplay_presentation_update(g,end,row,deadline);
 return 0;
}
static struct ssx3_native_game_state_result update(struct ssx3_native_game_state *s)
{
 struct ssx3_native_game_state_result r=admit(s);if(r.native_error){fprintf(stderr,"native gameplay frame refused: method=update owner=Source_actor error=%d\n",r.native_error);return r;}
 struct production_module *m=module(s);const char *boundary="operation_admission";
 uint32_t manager_before=m->gameplay.players?m->gameplay.players->tick:0;
 uint64_t physics_before=m->gameplay.players?m->gameplay.players->physics_steps:0;
 uint64_t generation_before=m->gameplay.players?m->gameplay.players->physics_generation:0;
 uint64_t epoch_before=m->gameplay.players?m->gameplay.players->physics_epoch:0;

 if(!m->activated||m->stop_stage){r.native_error=EBUSY;fprintf(stderr,"native gameplay frame refused: method=update owner=module_admission error=%d\n",r.native_error);return r;}
 struct ssx3_native_actor_operation operation={0};
 int e=ssx3_native_actor_operation_begin(s->source_actor,&operation,NULL);if(e){r.native_error=e;report_frame_failure(m,"update","operation_admission",e);return r;}
 if(m->gameplay.replay_update_operation){r.native_error=EBUSY;goto release;}
 m->gameplay.replay_update_operation=&operation;
 for(;;){int done=0;boundary="activation_status";e=activation_status(m,1);if(e)break;
  boundary="Replay_frame_admission";
  if(m->gameplay.replay_restore_active&&!ssx3_replay_restore_scope_current(&m->gameplay))e=EBUSY;
  else {e=ssx3_replay_restore_admit_frame(&m->gameplay);if(!e){e=update_frame(m,&done);boundary=update_frame_owner(m->gameplay.update_frame.stage);}}
  if(done){if(e&&!m->frame_error)m->frame_error=e;r.native_error=e;goto release;}
  if(e&&((e!=EBUSY&&e!=EAGAIN)||m->gameplay.update_frame.error))break;
  boundary="file_callback_pump";int native=0;if(!ssx3_native_file_pump_actor(m->gameplay.process->frontend->files,&native)){e=native?native:EIO;break;}
 }
 if(!m->frame_error)m->frame_error=e?e:EIO;r.native_error=m->frame_error;
release:if(m->gameplay.replay_update_operation==&operation)m->gameplay.replay_update_operation=NULL;
 e=ssx3_native_actor_operation_end(&operation);if(e&&!r.native_error){r.native_error=e;if(!m->frame_error)m->frame_error=e;boundary="operation_release";}
 else if(e&&m->frame_host_cancelled&&!m->independent_operation_error)m->independent_operation_error=e;
 if(!r.native_error&&(m->physics_request==90||m->gameplay.schedule.frame_limit>60)){
  const struct ssx3_player_manager *players=m->gameplay.players;
  int complete=!m->gameplay.update_frame.stage&&!m->gameplay.simulation_frame.stage&&players&&players->physics_steps&&
    players->physics_tick_present&&players->last_physics_tick==players->tick-1u&&
    (players->physics_generation!=generation_before||players->physics_epoch!=epoch_before||
     (physics_before!=UINT64_MAX&&players->physics_steps==physics_before+1&&players->tick==manager_before+1u));
  boundary="timing_boundary";r.native_error=timing_boundary(m,complete);
  if(r.native_error&&!m->frame_error)m->frame_error=r.native_error;
 }
 if(!r.native_error&&m->gameplay.replay&&(m->gameplay.replay->timed_position||m->gameplay.replay->resume_epoch)){
  ssx3_gameplay_presentation_reset(&m->gameplay.schedule);
  boundary="Replay_rejoin";r.native_error=join_replay(&m->gameplay);
  if(r.native_error&&!m->frame_error)m->frame_error=r.native_error;
 }
 if(r.native_error==ECANCELED&&m->frame_host_cancelled)ssx3_diagnostic("window closed during update");
 else report_frame_failure(m,"update",boundary,r.native_error);
 return r;
}
static struct ssx3_native_game_state_result start(struct ssx3_native_game_state *s)
{
 struct ssx3_native_game_state_result r=admit(s);if(r.native_error)return r;
 struct production_module *m=module(s);
 if(m->start_error){r.native_error=m->start_error;return r;}
 if(m->activated||m->stop_stage){r.native_error=EBUSY;return r;}
 int e=ssx3_gameplay_loader_join_worker(&m->loader);
 if(e){m->start_error=e;r.native_error=e;return r;}
 m->worker_joined=1;
 for(;;){
  e=activation_status(m,0);if(e)break;
  int completed=0;e=ssx3_native_gameplay_activate(&m->gameplay,&completed);
  if(completed){
   m->activated=1;if(!e)e=activation_status(m,0);if(e)break;
   m->physics_request=m->gameplay.schedule.physics_hz=m->gameplay.schedule.frame_limit=60;
   if(m->process->frontend->video_settings){
    struct ssx3_host_video_snapshot video;
    e=ssx3_host_video_settings_snapshot(m->process->frontend->video_settings,&video);if(e)break;
    m->physics_request=video.confirmed.physics_hz;
    m->gameplay.schedule.frame_limit=video.confirmed.frame_limit;
   }
   m->gameplay.schedule.uncapped=ssx3_host_video_uncapped(m->gameplay.schedule.frame_limit);
   if(ssx3_frame_profile_enabled())ssx3_frame_profile_log("NATIVE_COURSE_TIMING requested=%u limit=%u uncapped=%u\n",m->physics_request,m->gameplay.schedule.frame_limit,m->gameplay.schedule.uncapped);
   return r;
  }
  if(e&&!(e==EBUSY&&m->gameplay.activation.stage&&!m->gameplay.activation.error))break;
  if(!m->gameplay.activation.stage){e=e?e:EIO;break;}
  int native=0;
  if(!ssx3_native_file_pump_actor(m->gameplay.process->frontend->files,&native)){e=native?native:EIO;break;}
 }
 ssx3_diagnostic("activation error=%d stage=%u state=%d pending=%d course_phase=%d",e,m->gameplay.activation.stage,
  m->gameplay.state_service.current,m->gameplay.state_service.pending,m->gameplay.course_phase.state);
 ssx3_diagnostic_stack();
 fprintf(stderr,"native gameplay activation failed: error=%d stage=%u loader=%u post_menu=%u current=%d/%u pending=%d phase=%d/%u phase_pending=%d course=%d/%u sound=%u/%d\n",
  e,m->gameplay.activation.stage,m->loader.stage,m->loader.post_menu.stage,m->gameplay.state_service.current,m->gameplay.state_service.current_present,
  m->gameplay.state_service.pending,m->gameplay.state_service.phase,m->gameplay.state_service.phase_present,m->gameplay.state_service.phase_pending,
  m->gameplay.course_phase.state,m->gameplay.course_phase.entry_stage,m->loader.post_menu.sound?m->loader.post_menu.sound->gameplay_query_start.stage:0,
  m->loader.post_menu.sound?m->loader.post_menu.sound->gameplay_query_start.error:0);
 if(m->gameplay.activation.stage==10&&m->loader.post_menu.sound){
  const struct ssx3_native_sound_context *sound=m->loader.post_menu.sound;
  fprintf(stderr,"native sound activation: countdown=%u/%d music_stop=%u operation=%d cleanup=%d pending=%u\n",
   sound->countdown_one.stage,sound->countdown_one.error,sound->game_audio.stop_phase,
   sound->game_audio.stop_operation_error,sound->game_audio.stop_cleanup_error,sound->gameplay_query_start.music_pending);
 }
 m->start_error=e?e:EIO;r.native_error=m->start_error;return r;
}
/* CAC00: the stream-pause virtual and the inherited fade are real predicates.
 * Only after both succeed may the renderer, Script gate and timer change. */
static struct ssx3_native_game_state_result ready(struct ssx3_native_game_state *s)
{
 struct ssx3_native_game_state_result r=admit(s);if(r.native_error)return r;
 struct production_module *m=module(s);struct ssx3_native_gameplay_state *g=&m->gameplay;
 if(!m->activated||m->stop_stage){r.native_error=EBUSY;return r;}
 if(g->replay_restore_active)return r;
 int gate=0,e=ssx3_native_gameplay_stream_pause_ready(g,&gate);
 if(e){r.native_error=e;return r;}if(!gate||!ssx3_native_game_state_fade_request_stop(&m->fade))return r;
 struct ssx3_native_game_process_context *p=g->process;
 if(!p||!p->frontend||!p->frontend->renderer||!g->timer||!g->script_channels){r.native_error=ENODATA;return r;}
 struct ssx3_renderer *renderer=p->frontend->renderer;
 renderer->clear_color_rgb[0]=renderer->clear_color_rgb[1]=renderer->clear_color_rgb[2]=0.0f;
 renderer->clear_color_enabled=1;
 p->debug_enable_30a5c4=p->debug_enable_30a5ec=p->debug_enable_30a674=0;
 e=ssx3_script_course_set_input_gate(g->script_channels,0);if(e){r.native_error=e;return r;}
 /* A6810 clears all four Source fields, releasing their actual native loans. */
 ssx3_ui_locale_release_loan(&g->timer->text);ssx3_ui_fonts_release_loan(&g->timer->font);
 g->timer->flags=0;g->timer->elapsed=0.0f;r.value=1;return r;
}
int ssx3_gameplay_state_ready_to_stop(const struct ssx3_native_gameplay_state *g)
{
 if(!g||g->state_service.entry_incomplete||ssx3_gameplay_pause_transition_retained(g))return 0;
 if(!g->state_service.current_present)return 1;
 switch(g->state_service.current){
 case 1:case 2:case 3:case 4:case 6:case 10:case 13:case 14:case 15:case 16:return 1;
 case 5:return !g->cancellations.five.active;
 case 7:return !g->state_seven.script_owned&&!g->state_seven.script_pending;
 case 11:return g->course_phase.transport_loan||ssx3_gameplay_course_phase_from_ride(g);
 case 12:return !g->state_twelve.entry_stage;
 default:return 0;
 }
}
/* CC650 through CC98D. Cursors own already committed effects, including
 * native partial failures. The existing loader close is the real ordered
 * CC68F..CC96D graph; it keeps every parent until the child consumes it. */
static struct ssx3_native_game_state_result stop_step(struct ssx3_native_game_state *s,int *pending,int aborting)
{
 *pending=0;struct ssx3_native_game_state_result r=admit(s);if(r.native_error)return r;
 struct production_module *m=module(s);struct ssx3_native_gameplay_state *g=&m->gameplay;
 struct ssx3_native_game_process_context *p=g->process;
 int renderer_quiesced=aborting&&m->stop_failed_renderer&&m->stop_stage>=2&&p&&p->frontend&&
  p->frontend->renderer_owner==m->stop_failed_renderer&&m->stop_failed_renderer->fatal_quiesced;
 if(aborting&&m->abort_followup_error){r.native_error=m->abort_followup_error;return r;}
 if(aborting&&m->abort_error&&(!m->abort_renderer_failure||!renderer_quiesced)){r.native_error=m->abort_error;return r;}
 if(m->stop_error&&(!aborting||(!m->stop_admission_error&&!m->stop_error_operation&&!renderer_quiesced))){r.native_error=m->stop_error;return r;}
 if(m->stop_stage==7){r.native_error=m->frame_error?m->frame_error:m->start_error?m->start_error:m->cleanup_error;r.stopped=1;return r;}
 if(!p||!p->frontend||!p->frontend->services||!p->frontend->renderer_owner||!p->map_textures){r.native_error=ENODATA;return r;}
 int e=0,native=0;
 if(g->replay_restore_scope){struct ssx3_sound_cancel_outcome child={0};e=ssx3_replay_restore_scope_cancel_continue(g->replay_restore_scope,&child);
  module_capture_operation(m,child.operation_error);
  if(child.cleanup_error&&!m->cleanup_error)m->cleanup_error=child.cleanup_error;
  if(!child.completed){r.native_error=e?e:EBUSY;*pending=r.native_error==EBUSY||r.native_error==EAGAIN;return r;}}
 if(!m->worker_joined){e=ssx3_gameplay_loader_join_worker(&m->loader);
  if(e){r.native_error=e;return r;}m->worker_joined=1;
 }
 if(!m->stop_stage&&m->activated){struct ssx3_sound_cancel_outcome child={0};e=update_frame_abort(m,&child);
  if(child.operation_error&&!m->frame_error)m->frame_error=child.operation_error;
  if(child.cleanup_error&&!m->cleanup_error)m->cleanup_error=child.cleanup_error;
  if(!child.completed){r.native_error=e?e:EBUSY;*pending=(r.native_error==EBUSY||r.native_error==EAGAIN)&&!child.cleanup_error;return r;}
 }
 if(!m->stop_stage&&g->replay&&(g->replay->recording_pending||g->replay->recording_frame_error)){
  if(g->simulation_frame.stage||g->simulation_frame.error){r.native_error=EBUSY;return r;}
  struct ssx3_sound_cancel_outcome child={0};e=ssx3_native_replay_frame_abort_continue(g->replay,&child);
  module_capture_operation(m,child.operation_error);
  if(child.cleanup_error&&!m->cleanup_error)m->cleanup_error=child.cleanup_error;
  if(!child.completed){r.native_error=e?e:EBUSY;*pending=r.native_error==EBUSY||r.native_error==EAGAIN;return r;}
 }
 if(!m->stop_stage){
  ssx3_gameplay_overlay_release(&g->scene_frame.interval_overlay);
  ssx3_player_start_shadows_release(g);
  ssx3_player_event_history_release(g);
 }
 if(!m->stop_stage&&g->scene_frame.stage){struct ssx3_sound_cancel_outcome child={0};e=ssx3_native_gameplay_scene_prepare_retire_continue(g,&child);
  module_capture_operation(m,child.operation_error);
  if(child.cleanup_error&&!m->cleanup_error)m->cleanup_error=child.cleanup_error;
  if(!child.completed){r.native_error=e?e:EBUSY;*pending=child.pending&&!child.operation_error&&!child.cleanup_error;return r;}}
 if(!m->stop_stage&&(p->movie_overlay.movie||p->movie_overlay.active||p->movie_overlay.close_stage||p->movie_overlay.start_stage||p->movie_overlay.abort_stage)){
  if(aborting||g->scene_frame.retire_prepared||p->movie_overlay.start_stage||p->movie_overlay.abort_stage){struct ssx3_sound_cancel_outcome child={0};e=ssx3_native_movie_overlay_abort_continue(p,&child);
   module_capture_operation(m,child.operation_error);
   if(child.cleanup_error&&!m->cleanup_error)m->cleanup_error=child.cleanup_error;
   if(!child.completed){r.native_error=e?e:EBUSY;*pending=r.native_error==EBUSY||r.native_error==EAGAIN;return r;}}
  else{struct ssx3_sound_cancel_outcome child={0};e=ssx3_native_movie_overlay_close_continue(p,&child);
   module_capture_operation(m,child.operation_error);
   if(child.cleanup_error&&!m->cleanup_error)m->cleanup_error=child.cleanup_error;
   if(!child.completed){r.native_error=e?e:EBUSY;*pending=e==EBUSY||e==EAGAIN;return r;}}
 }
 if(!m->stop_stage){
  if(g->state_service.module_snapshot_active||g->restart_request.owner||g->course_restart.owner||ssx3_gameplay_map_contexts_active(g)||!ssx3_gameplay_state_ready_to_stop(g)||g->activation.stage||g->state_two.active||g->state_three.stage||g->state_three_update.stage||
     g->update_frame.stage||g->update_frame.error||g->simulation_frame.stage||g->simulation_frame.error||
     (g->replay&&(g->replay->recording_pending||g->replay->recording_frame_error))||
     g->stream_frame.stage||g->stream_frame.error||g->ui_frame.stage||g->message_sound.stage||
     g->pause_frame.stage||g->pause_frame.context||g->pause_frame.stack_owned||g->pause_frame.sound||g->pause_profile||g->pause_audio_menu||g->pause_request_menu||
     g->state_service.state_one_source_owner||g->state_service.state_one_update_error||g->state_service.state_four_stage||
     g->state_service.state_one_stage||g->state_service.state_one_update_stage||g->state_service.state_six_stage||
     g->state_service.course_transition_stage||g->state_service.course_entry_stage||
     g->state_service.course_caller_stage||(g->players&&g->players->sound_start_borrowers)){
   if(!m->stop_error){m->stop_error=EBUSY;m->stop_admission_error=1;}
   r.native_error=EBUSY;return r;
  }
  g->module_stop_active=1;
  if(!ssx3_game_services_select_provider(p->frontend->services,0,&native)){e=native?native:EIO;goto failed;}
  m->stop_stage=1;
 }
 if(m->stop_stage==1){e=ssx3_player_course_trigger_reset(&p->player.course_triggers);if(e)goto failed;m->stop_stage=2;}
 if(m->stop_stage==2){if(!ssx3_renderer_drain(p->frontend->renderer_owner)){
   m->stop_failed_renderer=p->frontend->renderer_owner;
   if(aborting&&m->stop_error&&!m->abort_error)m->abort_renderer_failure=1;
   e=p->frontend->renderer->native_error?p->frontend->renderer->native_error:EIO;goto failed;}
  ssx3_player_shadow_reset_view(p->frontend->renderer);
  m->stop_stage=3;
 }
 if(m->stop_stage==3){e=ssx3_map_textures_reset(p->map_textures);if(e)goto failed;m->stop_stage=4;}
 if(m->stop_stage==4){struct ssx3_sound_cancel_outcome child={0};e=ssx3_gameplay_course_phase_shutdown_channels_continue(g,&g->course_phase,&child);
  module_capture_operation(m,child.operation_error);
  if(child.cleanup_error&&!m->cleanup_error)m->cleanup_error=child.cleanup_error;
  if(!child.completed){r.native_error=e?e:EBUSY;*pending=e==EBUSY||e==EAGAIN;return r;}
  m->stop_stage=5;
 }
 if(m->stop_stage==5){g->module_stop_active=1;struct ssx3_grid_retirement_outcome child={0};
  e=ssx3_gameplay_loader_close_continue(&m->loader,&child);
  if(child.operation_error&&!m->start_error)m->start_error=child.operation_error;
  if(child.cleanup_error&&!m->cleanup_error)m->cleanup_error=child.cleanup_error;
  if(!child.completed){
   r.native_error=e?e:EBUSY;
   struct ssx3_native_sound_context *sound=m->loader.post_menu.sound;
   if((r.native_error==EBUSY||r.native_error==EAGAIN)&&!child.cleanup_error&&
      (!sound||(!sound->gameplay_retire.error&&!sound->gameplay_reset.error))) *pending=1;
   return r;
  }
  m->stop_stage=6;
 }
 if(m->stop_stage==6&&g->scene_frame.stage){struct ssx3_sound_cancel_outcome child={0};e=ssx3_native_gameplay_scene_abort_continue(g,&child);
  module_capture_operation(m,child.operation_error);
  if(child.cleanup_error&&!m->cleanup_error)m->cleanup_error=child.cleanup_error;
  if(!child.completed){r.native_error=e?e:EBUSY;*pending=r.native_error==EBUSY||r.native_error==EAGAIN;return r;}
 }
 if(m->stop_stage==6){ /* CC972: four real 1B2E20 deferred ownership advances. */
  if(!p->frontend->renderer_owner->world){r.native_error=ENODATA;return r;}
  while(m->stop_deferred_index<4){
   if(!ssx3_deferred_advance(&p->frontend->renderer_owner->world->deferred)){
    r.native_error=p->frontend->renderer->native_error?p->frontend->renderer->native_error:EBUSY;
    *pending=!p->frontend->renderer->native_error&&p->frontend->renderer_owner->world->deferred.draining;
    return r;
   }
   ++m->stop_deferred_index;
  }
  p->camera.frame_stack_index=0;p->engine->loop.draw_policy=0;
  m->stop_stage=7;m->activated=0;
 }
 r.native_error=m->frame_error?m->frame_error:m->start_error?m->start_error:m->cleanup_error;r.stopped=1;return r;
failed:
 /* These Source prelude helpers are synchronous. A refused admission or
  * failed native operation is not a promise of timer progress. */
 if(aborting&&m->stop_error){
  if(m->abort_error)m->abort_followup_error=e?e:EIO;else m->abort_error=e?e:EIO;
 }else {m->stop_error=e?e:EIO;m->stop_admission_error=0;m->stop_error_operation=0;}
 r.native_error=e?e:EIO;return r;
}
static struct ssx3_native_game_state_result stop_common(struct ssx3_native_game_state *s,int aborting)
{
 struct ssx3_native_game_state_result r=admit(s);if(r.native_error)return r;
 struct production_module *m=module(s);
 uint64_t close_started=0;
 for(;;){int pending=0;r=stop_step(s,&pending,aborting);
  if(!pending)return r;
  if(aborting){
   if(!m->frame_host_cancelled||m->stop_stage!=5||m->cleanup_error||m->independent_operation_error)return r;
   uint64_t now=0;
   if(ssx3_native_fixed_clock_now(&now)||!now)return r;
   if(!close_started){
    close_started=now;
    if(ssx3_frame_profile_enabled())ssx3_frame_profile_log("NATIVE_MODULE_CLOSE_WAIT course=%u post=%u sound=%u error=%d\n",
     m->loader.prefix.close_stage,m->loader.post_menu.retire_stage,m->loader.post_menu.sound_retire_stage,r.native_error);
   }
   if(now-close_started>=UINT64_C(2000000000))return r;
  }
  int native=0;struct ssx3_native_file_pump_outcome pump={0};
  if(!ssx3_native_file_pump_actor_continue(m->gameplay.process->frontend->files,&native,&pump)){
   int error=native?native:EIO;
   if(pump.operation_error&&!m->stop_pump_operation_error)m->stop_pump_operation_error=pump.operation_error;
   if(pump.cleanup_error&&!m->cleanup_error)m->cleanup_error=pump.cleanup_error;
   if(aborting&&m->stop_error){if(m->abort_error)m->abort_followup_error=error;else m->abort_error=error;}
   else {m->stop_error=error;m->stop_admission_error=0;m->stop_error_operation=pump.operation_error!=0;}
   r.native_error=error;return r;
  }
 }
}
static struct ssx3_native_game_state_result stop(struct ssx3_native_game_state *s)
{return stop_common(s,0);}
static void module_retirement_result(const struct production_module *m,struct ssx3_native_module_retirement_outcome *out)
{
 if(!out)return;out->operation_error=m->frame_error?m->frame_error:m->start_error?m->start_error:m->stop_pump_operation_error;
 out->frame_operation_error=m->frame_error;out->frame_host_cancelled=m->frame_host_cancelled;
 out->other_operation_error=m->independent_operation_error?m->independent_operation_error:m->start_error?m->start_error:m->stop_pump_operation_error;
 out->cleanup_error=m->cleanup_error?m->cleanup_error:m->abort_error?m->abort_error:m->abort_followup_error?m->abort_followup_error:m->stop_admission_error||m->stop_error_operation?0:m->stop_error;
}
static struct ssx3_native_game_state_result destroy_common(struct ssx3_native_game_state *s,int aborting,struct ssx3_native_module_retirement_outcome *out)
{
 struct ssx3_native_game_state_result r=admit(s);if(r.native_error)return r;
 struct production_module *m=module(s);
 if(m->gameplay.replay_restore_scope){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_replay_restore_scope_cancel_continue(m->gameplay.replay_restore_scope,&child);
  module_capture_operation(m,child.operation_error);
  if(child.cleanup_error&&!m->cleanup_error)m->cleanup_error=child.cleanup_error;
  if(!child.completed){r.native_error=e?e:EBUSY;return r;}}
 if(aborting&&(m->gameplay.update_frame.stage||m->gameplay.update_frame.error)){
  struct ssx3_sound_cancel_outcome child={0};int e=update_frame_abort(m,&child);
  if(child.operation_error&&!m->frame_error)m->frame_error=child.operation_error;
  if(child.cleanup_error&&!m->cleanup_error)m->cleanup_error=child.cleanup_error;
  if(!child.completed){r.native_error=e?e:EBUSY;return r;}
 }
 if(m->worker_joined&&m->stop_stage<7){
  /* A partial CA830 owns its real Sound continuation. Abort that attempt
   * before the normal stop prelude, then retain the original start failure. */
  if(m->gameplay.activation.stage){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_gameplay_abort_activation_continue(&m->gameplay,&child);
   if(child.operation_error&&!m->start_error)m->start_error=child.operation_error;
   if(child.cleanup_error&&!m->cleanup_error)m->cleanup_error=child.cleanup_error;
   if(!child.completed){r.native_error=e?e:EBUSY;return r;}
  }
  r=stop_common(s,aborting);if(m->stop_stage<7)return r;

 }
 if(m->loader.prefix.game){struct ssx3_grid_retirement_outcome child={0};
  int e=ssx3_gameplay_loader_close_continue(&m->loader,&child);
  if(child.operation_error&&!m->start_error)m->start_error=child.operation_error;
  if(child.cleanup_error&&!m->cleanup_error)m->cleanup_error=child.cleanup_error;
  if(!child.completed){r.native_error=e?e:EBUSY;return r;}
 }
 int e=ssx3_native_gameplay_owner_close(&m->gameplay);
 if(e){r.native_error=e;return r;}
 if(m->borrowed){e=ssx3_native_game_start_module_release(m->services);if(e){r.native_error=e;return r;}m->borrowed=0;}
 if(m->process->module_owner!=s){r.native_error=EINVAL;return r;}
 m->process->module_owner=NULL;
 r.native_error=m->frame_error?m->frame_error:m->start_error?m->start_error:m->cleanup_error?m->cleanup_error:m->abort_error?m->abort_error:m->stop_error;r.consumed=1;module_retirement_result(m,out);if(out)out->completed=1;free(m);return r;
}
static struct ssx3_native_game_state_result destroy(struct ssx3_native_game_state *s)
{return destroy_common(s,0,NULL);}
static void draw_failure(struct production_module *m,int e)
{
    if(e&&!m->frame_error){m->frame_error=e;
     struct ssx3_renderer *renderer=m->process&&m->process->frontend?m->process->frontend->renderer:NULL;
     if(e==ECANCELED&&m->gameplay.production_draw_error==ECANCELED&&renderer&&renderer->native_error==ECANCELED&&renderer->graphics&&renderer->graphics->failed&&
        renderer->graphics->first_failure.code==SSX3_NATIVE_GRAPHICS_HOST_CLOSED)m->frame_host_cancelled=1;}
}
static int paced_ride(const struct ssx3_native_gameplay_state *g)
{
 const struct ssx3_gameplay_schedule *s=&g->schedule;
 return s->active&&s->physics_hz==90&&s->frame_limit>90&&!s->uncapped&&!s->suspended&&
  !s->presentation_active&&!s->presentation_error&&!s->live_step&&g->players&&g->players->state==5&&
  !g->players->domain_timing.playback&&!g->replay_restore_active&&!g->replay_restore_damaged&&
  !g->state_service.pending&&!g->scene_frame.interval_overlay&&!g->scene_frame.event_state&&!g->pause_frame.stack_owned;
}
static uint64_t draw_begin(struct ssx3_native_gameplay_state *g)
{
 uint64_t start=0;
 if(!paced_ride(g)||ssx3_native_fixed_clock_now(&start)){
  g->schedule.draw_budget=(struct ssx3_native_draw_budget){0};return 0;
 }
 return start;
}
static void draw_complete(struct ssx3_native_gameplay_state *g,uint64_t start)
{
 if(!start)return;
 struct ssx3_gameplay_schedule *s=&g->schedule;
 struct ssx3_renderer *r=g->process->frontend->renderer;
 ssx3_frame_clock_frame f;
 if(!paced_ride(g)||!r||!r->graphics||!ssx3_startup_native_graphics_pacing(r->graphics->producer,&f)){
  s->draw_budget=(struct ssx3_native_draw_budget){0};return;
 }
 ssx3_native_draw_budget_update(&s->draw_budget,&f,start,g->players->domain_timing.clock.origin_ns,s->frame_limit);
 if(ssx3_frame_profile_enabled())ssx3_frame_profile_log("NATIVE_DRAW_BUDGET start_ns=%llu wait_start_ns=%llu deadline_ns=%llu next_ns=%llu draw_after_ns=%llu peak_ns=%llu\n",
  (unsigned long long)start,(unsigned long long)f.wait_started_ns,(unsigned long long)f.deadline_ns,
  (unsigned long long)s->draw_budget.deadline_ns,(unsigned long long)s->draw_budget.start_ns,
  (unsigned long long)s->draw_budget.work_ns);
}
static struct ssx3_native_game_state_result draw(struct ssx3_native_game_state *s)
{
 struct ssx3_native_game_state_result r=admit(s);if(r.native_error){fprintf(stderr,"native gameplay frame refused: method=draw owner=Source_actor error=%d\n",r.native_error);return r;}
 struct production_module *m=module(s);const char *boundary="operation_admission";
 if(!m->activated||m->stop_stage){r.native_error=EBUSY;fprintf(stderr,"native gameplay frame refused: method=draw owner=module_admission error=%d\n",r.native_error);return r;}
 if(m->gameplay.replay_restore_active&&ssx3_replay_restore_scope_current(&m->gameplay)){r.native_error=EBUSY;report_frame_failure(m,"draw","Replay_draw_admission",r.native_error);return r;}
 struct ssx3_native_actor_operation operation={0};
 int e=ssx3_native_actor_operation_begin(s->source_actor,&operation,NULL);if(e){r.native_error=e;report_frame_failure(m,"draw","operation_admission",e);return r;}
 if(m->gameplay.replay_draw_operation){r.native_error=EBUSY;goto release;}
 m->gameplay.replay_draw_operation=&operation;
 uint64_t start=draw_begin(&m->gameplay);
 for(;;){int value=0;boundary="activation_status";e=activation_status(m,1);if(e){if(!m->frame_error)m->frame_error=e;r.native_error=e;break;}
  boundary="Replay_frame_admission";
  if(!m->gameplay.replay_restore_active){if(m->gameplay.replay_restore_damaged){r.native_error=ENOTRECOVERABLE;if(!m->frame_error)m->frame_error=r.native_error;break;}boundary="scene_admission_and_draw";e=ssx3_gameplay_draw_frame(&m->gameplay,&m->fade,&value);r.value=value;
   if(m->gameplay.scene_frame.stage==1)boundary="Sound_frame";else if(m->gameplay.scene_frame.stage==2)boundary="world_audio_frame";
   if(!((e==EBUSY||e==EAGAIN)&&m->gameplay.scene_frame.stage&&!m->gameplay.production_draw_error)){
    draw_failure(m,e);
    r.native_error=e;break;}}
  boundary="file_callback_pump";int native=0;if(!ssx3_native_file_pump_actor(m->gameplay.process->frontend->files,&native)){r.native_error=native?native:EIO;if(!m->frame_error)m->frame_error=r.native_error;break;}
 }
 if(!r.native_error&&r.value)draw_complete(&m->gameplay,start);
release:if(m->gameplay.replay_draw_operation==&operation)m->gameplay.replay_draw_operation=NULL;
 e=ssx3_native_actor_operation_end(&operation);if(e&&!r.native_error){r.native_error=e;if(!m->frame_error)m->frame_error=e;boundary="operation_release";}
 else if(e&&m->frame_host_cancelled&&!m->independent_operation_error)m->independent_operation_error=e;
 if(r.native_error==ECANCELED&&m->frame_host_cancelled)
  ssx3_diagnostic("window closed during draw");
 else report_frame_failure(m,"draw",boundary,r.native_error);
 return r;
}
static int deadline(struct ssx3_native_game_state *s,uint64_t *value,int *armed,uint64_t *present_after)
{
 struct ssx3_native_game_state_result r=admit(s);if(r.native_error)return r.native_error;
 struct production_module *m=module(s);
 if(!value||!armed||!present_after)return EINVAL;*value=*present_after=0;*armed=0;
 if(!m->activated||m->stop_stage)return 0;
 struct ssx3_native_gameplay_state *g=&m->gameplay;
 int e=ssx3_gameplay_schedule_deadline(g,value,armed);
 const struct ssx3_gameplay_schedule *schedule=&g->schedule;
 if(!e&&schedule->active&&!schedule->suspended&&!schedule->presentation_active&&!schedule->presentation_error&&
    schedule->effects&&g->players&&!g->scene_frame.interval_overlay&&!g->replay_restore_active&&
    !m->frame_error&&!m->cancel_requested&&!g->production_draw_error){
  const struct ssx3_player_domain_timing *domain=&g->players->domain_timing;
  if(domain->owner==schedule&&!domain->error&&!domain->closing&&!domain->input_terminal&&
     domain->generation==g->players->physics_generation&&domain->epoch==g->players->physics_epoch&&
     domain->clock.completed==schedule->committed&&g->players->physics_steps==schedule->committed){
   *present_after=ssx3_native_present_after(&schedule->present_window,&domain->clock,domain->generation,
    domain->epoch,schedule->input_row,schedule->frame_limit);
   const struct ssx3_native_draw_budget *budget=&schedule->draw_budget;
   if(paced_ride(g)&&budget->origin_ns==domain->clock.origin_ns&&budget->rate==schedule->frame_limit&&
      budget->start_ns>*present_after)*present_after=budget->start_ns;
   if(*armed==SSX3_DEADLINE_REPLAY_STEP&&!domain->playback&&schedule->frame_limit==schedule->physics_hz&&
      schedule->presented_step&&schedule->presented_step==schedule->committed&&!g->state_service.pending)
    *present_after=*value;
  }
 }
 if(!e&&*armed==SSX3_DEADLINE_NONE&&m->physics_request==90)*armed=SSX3_DEADLINE_SEEDED;
 return e;
}
static struct ssx3_native_game_state_timing_result physics(struct ssx3_native_game_state *s)
{
 struct ssx3_native_game_state_timing_result result={0};
 struct ssx3_native_game_state_result r=admit(s);if(r.native_error){result.native_error=r.native_error;return result;}
 struct production_module *m=module(s);int done=0,e=activation_status(m,0);
 struct ssx3_frame_profile_stamp begin=ssx3_frame_profile_now();
 if(!e)e=ssx3_gameplay_schedule_step(&m->gameplay,&done);
 if(ssx3_frame_profile_enabled()){
  struct ssx3_frame_profile_stamp end=ssx3_frame_profile_now();
  const struct ssx3_native_gameplay_state *g=&m->gameplay;
  ssx3_frame_profile_log("NATIVE_SIM_STEP monotonic_ns=%llu step=%llu world=%llu tick=%u row=%llu wall_ns=%llu cpu_ns=%llu done=%d error=%d\n",
   (unsigned long long)end.wall_ns,(unsigned long long)g->schedule.committed,(unsigned long long)g->actor_registry->actors.physics_completed,
   g->players->tick,(unsigned long long)g->schedule.input_row,(unsigned long long)ssx3_frame_profile_delta(begin.wall_ns,end.wall_ns),
   (unsigned long long)ssx3_frame_profile_delta(begin.cpu_ns,end.cpu_ns),done,e);
 }
 result.completed=done;
 if((e==EAGAIN||e==EBUSY)&&!m->gameplay.schedule.error&&!m->gameplay.players->frame.error)result.pending=1;
 else result.native_error=e;
 return result;
}
static int present(struct ssx3_native_game_state *s,uint64_t *wake,int *submitted)
{
 if(!wake||!submitted)return EINVAL;
 *wake=0;*submitted=0;
 struct ssx3_native_game_state_result r=admit(s);if(r.native_error)return r.native_error;
 struct production_module *m=module(s);struct ssx3_native_gameplay_state *g=&m->gameplay;
 if(m->frame_error)return m->frame_error;
 int interval=g->scene_frame.interval_overlay!=NULL,paused=interval&&!g->scene_frame.event_state;
 if(!m->activated||m->stop_stage||g->schedule.frame_limit<=60||g->replay_draw_operation||g->replay_restore_active)return 0;
 if(!interval&&((!g->schedule.active&&!g->schedule.presentation_active)||g->schedule.suspended||!g->schedule.effects))return 0;
 int e=activation_status(m,0);if(e)return e;
 struct ssx3_native_actor_operation operation={0};
 e=ssx3_native_actor_operation_begin(s->source_actor,&operation,NULL);if(e)return e;
 g->replay_draw_operation=&operation;
 uint64_t start=draw_begin(g);
 e=ssx3_native_gameplay_scene_sample(g,g->schedule.frame_limit,1,wake);
 if(!e)draw_complete(g,start);
 if(ssx3_frame_profile_enabled())ssx3_frame_profile_log("NATIVE_EXTRA_FRAME monotonic_ns=%llu physics=%u limit=%u step=%llu row=%llu submitted=%d result=%d history_error=%d paused=%d event=%u wake_ns=%llu\n",
  (unsigned long long)ssx3_frame_profile_clock(CLOCK_MONOTONIC),g->schedule.physics_hz,g->schedule.frame_limit,
  (unsigned long long)g->schedule.committed,(unsigned long long)g->schedule.input_row,!e,e,g->schedule.presentation_error,paused,g->scene_frame.event_state,(unsigned long long)*wake);
 if(!e)*submitted=1;
 else if((e==EBUSY||e==EAGAIN||e==ESTALE||e==ENODATA||e==ENOTSUP)&&!g->production_draw_error){
  if(!interval&&g->schedule.presentation_error)*wake=0;
  e=0;
 }
 g->replay_draw_operation=NULL;
 int end=ssx3_native_actor_operation_end(&operation);if(!e)e=end;
 if(e){draw_failure(m,e);report_frame_failure(m,"present","sampled_scene",e);}
 return e;
}
static const struct ssx3_native_game_state_ops ops={
 .destroy=destroy,.stop=stop,.ready=ready,.start=start,.update=update,.draw=draw,.deadline=deadline,.physics=physics,.present=present};

int ssx3_native_production_game_module_is(struct ssx3_native_game_state *s)
{return s&&s->ops==&ops;}
int ssx3_native_production_game_module_cancel_activation(struct ssx3_native_game_state *s)
{
 if(!ssx3_native_production_game_module_is(s))return EINVAL;
 struct ssx3_native_game_state_result r=admit(s);if(r.native_error)return r.native_error;
 struct production_module *m=module(s);
 if(m->activated||m->stop_stage)return EBUSY;
 if(!m->process||m->process->module_owner!=s||m->gameplay.module_parent!=s)return EINVAL;
 /* This Source-owned flag may precede activation. The real load task still
  * finishes and joins; start observes cancellation after that join, or after
  * genuine activation work returns. No worker status/completion is forged. */
 m->cancel_requested=1;return 0;
}
struct ssx3_native_game_state_result ssx3_native_production_game_module_abort_continue(struct ssx3_native_game_state *s,struct ssx3_native_module_retirement_outcome *out)
{
 if(!out)return (struct ssx3_native_game_state_result){.native_error=EINVAL};
 *out=(struct ssx3_native_module_retirement_outcome){0};
 if(!ssx3_native_production_game_module_is(s))return (struct ssx3_native_game_state_result){.native_error=EINVAL};
 struct ssx3_native_game_state_result r=admit(s);if(r.native_error)return r;
 r=destroy_common(s,1,out);
 if(!r.consumed){
  struct production_module *m=module(s);
  module_retirement_result(m,out);
  if(r.native_error!=EAGAIN)fprintf(stderr,"MODULE_CLOSE_RETAINED error=%d stop=%u course=%u post=%u sound=%u players=%u replay=%u operation=%d cleanup=%d\n",
   r.native_error,m->stop_stage,m->loader.prefix.close_stage,m->loader.post_menu.retire_stage,m->loader.post_menu.sound_retire_stage,
   m->gameplay.players!=NULL,m->gameplay.replay!=NULL,out->other_operation_error,out->cleanup_error);
 }
 return r;
}
struct ssx3_native_game_state_result ssx3_native_production_game_module_abort(struct ssx3_native_game_state *s)
{struct ssx3_native_module_retirement_outcome out={0};return ssx3_native_production_game_module_abort_continue(s,&out);}

int ssx3_native_production_game_module_publish(struct ssx3_native_startup_state_context *context)
{
 if(!context||!context->frontend||!context->services)return EINVAL;
 struct ssx3_native_first_state_process *f=context->frontend;
 struct ssx3_native_game_process_context *p=f->process_context;
 if(!p||!p->engine||!p->callbacks||!ssx3_process_callbacks_is_actor(p->callbacks)||
    ssx3_native_game_process_current()!=p||context->startup!=p->startup||
    f->game_loop!=&p->engine->loop)return EINVAL;
 if(p->module_owner||p->gameplay||p->published_game_module||f->game_loop->next)return EBUSY;
 struct production_module *m=calloc(1,sizeof *m);int e=0;
 if(m){
  m->state.ops=&ops;m->state.task.run=load;m->state.source_actor=p->callbacks->actor;
  m->services=context->services;m->process=p;p->module_owner=&m->state;
  ssx3_native_game_state_fade_construct(&m->fade);
  e=ssx3_native_gameplay_owner_construct(&m->gameplay);
  if(!e){m->gameplay.module_parent=&m->state;e=ssx3_native_gameplay_owner_publish(&m->gameplay,p);}
 }
 /* 205410 stores even NULL. CDC90 runs afterwards on the same Source. */
 f->game_loop->next=m?&m->state:NULL;
 int mode_error=ssx3_native_game_process_open_game_modes(p);
 if(!m)return mode_error;
 if(e)return e;if(mode_error)return mode_error;
 struct ssx3_native_sound_process *sound_process=NULL;struct ssx3_native_sound_context *sound=NULL;
 e=ssx3_native_game_start_module_acquire(m->services,&sound_process,&sound);
 if(e)return e;m->borrowed=1;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 struct ssx3_game_services_owner *services=f->services;
 e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
 struct ssx3_native_script_runtime *script=ssx3_native_game_start_script(m->services);
 struct ssx3_player_lifecycle_inputs parents={.gameplay=&m->gameplay,.scripts=&script->observers,
  .sound=sound,.sound_process=sound_process,.services=services,.service_data=data,.characters=characters,
  .animation_assets=ssx3_native_game_start_animations(m->services),.script_sounds=ssx3_native_game_start_sounds(m->services)};
 e=ssx3_gameplay_loader_begin(&m->loader,&m->gameplay,&m->world,&p->scene_settings,&parents,
  f->animation,f->actions,f->file_priority,p->grid_pool_counts,p->grid_pool_sizes);
 if(e)return e;
 m->loader.prefix.live_pool_counts=p->grid_pool_counts;
 m->loader.prefix.live_pool_sizes=p->grid_pool_sizes;
 return ssx3_gameplay_loader_bind_worker(&m->loader,&m->state.task);
}
