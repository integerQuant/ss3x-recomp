#include "gameplay/session/loader.h"
#include "gameplay/session/owner.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "gameplay/world/world.h"
#include "rendering/renderer/owner.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services_data.h"
#include "services/game/game_services.h"
#include "player/animation/assets.h"
#include "player/animation/runtime.h"
#include "scripts/runtime/script_runtime.h"
#include "audio/process/sound_process.h"
#include "services/process/execution_manager.h"
#include "services/process/process_callbacks.h"
#include "services/io/file_channel.h"
#include <errno.h>
#include <string.h>

int ssx3_gameplay_loader_begin(struct ssx3_gameplay_loader *o,
 struct ssx3_native_gameplay_state *g,struct ssx3_gameplay_world *world,struct ssx3_scene_setting_world *settings,
 const struct ssx3_player_lifecycle_inputs *parents,struct ssx3_animation_runtime *animation,
 struct ssx3_native_game_action_owner *actions,const int *priority,const uint32_t counts[3],const uint32_t sizes[3])
{
 if(!o||!g||!world||!settings||!parents||!animation||!actions||!priority||!counts||!sizes)return EINVAL;
 if(o->stage||o->closing||o->error||o->cleanup_error||o->prefix.game||o->prefix.course.game||
    o->prefix.stage||o->prefix.close_stage||o->prefix.course.stage||
    o->roster.game||o->roster.course||o->roster.stage||o->roster.closing||o->roster.effects_owned||
    o->post_menu.stage||o->post_menu.closing||o->post_menu.game||
    o->post_menu.ui_owner||o->post_menu.final_ai||o->post_menu.final_visual||o->post_menu.final_stats||
    o->parents.gameplay||o->reset.module||o->animation||o->actions||o->priority)return EBUSY;
 if(!g->process||!g->process->frontend||parents->gameplay!=g||!parents->sound||!parents->sound_process||
    !parents->scripts||!parents->services||!parents->service_data||!parents->characters||
    !parents->animation_assets||!parents->script_sounds||!animation->mapping||!animation->selection||
    parents->services!=g->process->frontend->services||parents->sound->process!=parents->sound_process||
    parents->sound_process->published!=parents->sound||
    g->process->frontend->actions!=actions||
    g->process->frontend->file_priority!=priority||!g->process->script_runtime||
    parents->scripts!=&g->process->script_runtime->observers)return EINVAL;
 int e=ssx3_gameplay_cc990_prefix_begin(&o->prefix,g,world,settings,parents->sound_process,
  g->process->script_runtime,counts,sizes);
 if(e)return e;
 o->parents=*parents;o->animation=animation;o->actions=actions;o->priority=priority;o->stage=1;return 0;
}
static int fail(struct ssx3_gameplay_loader *o,int e){o->error=e?e:EIO;return o->error;}
int ssx3_gameplay_loader_bind_worker(struct ssx3_gameplay_loader *o,struct ssx3_native_execution_task *task)
{
 if(!o||o->stage!=1||o->closing||o->error)return EINVAL;
 return ssx3_gameplay_cc990_prefix_bind_worker(&o->prefix,task);
}
int ssx3_gameplay_loader_join_roster_worker(struct ssx3_gameplay_loader *o)
{
 if(!o||!o->prefix.worker_task||!o->prefix.worker_manager)return EINVAL;
 if(ssx3_native_execution_manager_pending(o->prefix.worker_manager)==o->prefix.worker_task)return EBUSY;
 if(o->error)return o->error;
 if(o->stage!=4||o->roster.stage!=10||o->closing)return EBUSY;
 return ssx3_gameplay_cc990_prefix_join_worker(&o->prefix);
}
int ssx3_gameplay_loader_join_worker(struct ssx3_gameplay_loader *o)
{
 if(!o||!o->prefix.worker_task||!o->prefix.worker_manager)return EINVAL;
 if(ssx3_native_execution_manager_pending(o->prefix.worker_manager)==o->prefix.worker_task)return EBUSY;
 if(o->error)return o->error;
 struct ssx3_native_gameplay_state *g=o->prefix.game;
 if(o->closing||o->stage!=7||o->post_menu.stage!=15||o->post_menu.initial_phase_stage!=4||
    !g||g->post_menu!=&o->post_menu||g->state_service.pending!=(o->roster.playback?16:10)||g->state_service.pending_argument||g->process->published_game_module!=g)return EBUSY;
 return ssx3_gameplay_cc990_prefix_join_worker(&o->prefix);
}
static int loader_step(struct ssx3_gameplay_loader *o,int *ready,int roster_only)
{
 if(!o||!ready)return EINVAL;*ready=0;
 if(o->prefix.worker_task&&!ssx3_gameplay_prefix_is_worker(o->prefix.game))return EPERM;
 if(!o->stage||!o->prefix.game)return EINVAL;
 if(o->closing)return ECANCELED;if(o->error)return o->error;
 struct ssx3_native_gameplay_state *g=o->prefix.game;int e,done=0;
 if(o->stage==1){e=ssx3_gameplay_cc990_prefix_step(&o->prefix,&done);if(e)return fail(o,e);if(!done)return 0;o->stage=2;return 0;}
 if(o->stage==2){
  struct ssx3_native_game_process_context *p=g->process;struct ssx3_render_world *render=g->world->render;
  struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
  e=ssx3_game_services_player_state_borrow_marshaled(o->parents.services,&characters,&data);
  if(e)return fail(o,e);
  if(characters!=o->parents.characters||data!=o->parents.service_data||
     data->mode_selection!=&p->game_mode.selection||!o->animation->registry||
     o->animation->mapping->registry!=o->animation->registry||
     o->animation->front_end.mapping!=o->animation->mapping||
     o->animation->front_end.registry!=o->animation->registry||
     o->parents.animation_assets->registry!=o->animation->registry||
     o->animation->selection->catalog.selections!=o->animation->selection->selections||
     o->animation->selection->catalog.choices!=o->animation->selection->choices)return fail(o,EINVAL);
  o->reset=(struct ssx3_player_reset_services){.world=g->player_world,.renderer=render->renderer,
   .render_world=render,.effects=&render->player_effects_tuning,.settings=o->prefix.settings,
   .module=g,.track=&p->ai_paths.data,.characters=o->parents.characters,.service_data=o->parents.service_data,
   .mode=o->parents.service_data->mode_selection,.courses=&p->game_mode.map_catalog,
   .animations=o->animation->mapping,.catalog=&o->animation->selection->catalog,.random=&p->gameplay_random,
   .course_progress=&p->course_progress,.placement_radius=&p->player.placement_radius,
   .special_lift=&p->player.special_lift,.contact_extent=&p->player.contact_extent,
   .ground_min_factor=&p->player.ground_min_factor,.surfaces=g->surfaces,.scripts=g->wscript_queue};
  e=ssx3_gameplay_cc990_roster_begin(&o->roster,&o->prefix.course,&o->reset,&o->parents,o->actions,o->animation,o->priority);
  if(e)return fail(o,e);o->stage=3;return 0;
 }
 if(o->stage==3){e=ssx3_gameplay_cc990_roster_step(&o->roster,&done);if(e)return fail(o,e);if(!done)return 0;o->stage=4;return 0;}
 if(roster_only){if(o->stage==4){*ready=1;return 0;}return EBUSY;}
 if(o->stage==4){
  if(!g->wscript_full_constructed||!g->wscript_queue)return fail(o,ENODATA);
  if(!g->actor_registry){e=ssx3_native_gameplay_open_actor_registry(g);if(e)return fail(o,e);}
  if(!g->actor_registry->script_loan){e=ssx3_native_gameplay_bind_actor_script(g,g->wscript_queue);if(e)return fail(o,e);}
  else if(g->actor_registry->script_loan!=g->wscript_queue)return fail(o,EBUSY);
  e=ssx3_native_gameplay_open_menu_component(g,o->parents.scripts,o->actions);if(e)return fail(o,e);o->stage=5;return 0;
 }
 if(o->stage==5){e=ssx3_gameplay_post_menu_begin(&o->post_menu,&o->roster,o->parents.sound,o->parents.scripts);if(e)return fail(o,e);o->stage=6;return 0;}
 if(o->stage==6){e=ssx3_gameplay_post_menu_step(&o->post_menu,&done);if(e)return fail(o,e);if(!done)return 0;o->stage=7;}
 if(o->stage==7){*ready=1;return 0;}return fail(o,EINVAL);
}
int ssx3_gameplay_loader_step(struct ssx3_gameplay_loader *o,int *ready)
{return loader_step(o,ready,0);}
int ssx3_gameplay_loader_step_roster(struct ssx3_gameplay_loader *o,int *ready)
{return loader_step(o,ready,1);}
int ssx3_gameplay_loader_close_continue(struct ssx3_gameplay_loader *o,struct ssx3_grid_retirement_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_grid_retirement_outcome){0};if(!o)return EINVAL;
 out->operation_error=o->error;out->cleanup_error=o->cleanup_error;
 if(o->prefix.worker_task&&(!o->prefix.worker_manager||ssx3_native_execution_manager_pending(o->prefix.worker_manager)==o->prefix.worker_task))return EBUSY;
 if(!o->stage&&!o->prefix.game){out->completed=1;return out->cleanup_error;}
 struct ssx3_native_gameplay_state *g=o->prefix.game;
 if(!g||!g->process||!g->process->frontend||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks)||!ssx3_native_file_is_designated_actor(g->process->frontend->files))return EPERM;
 o->closing=1;struct ssx3_grid_retirement_outcome child={0};int error=ssx3_gameplay_cc990_prefix_close_continue(&o->prefix,&child);
 if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
 out->operation_error=o->error;out->cleanup_error=o->cleanup_error;if(!child.completed)return error?error:EBUSY;
 out->completed=1;memset(o,0,sizeof *o);return out->cleanup_error;
}
int ssx3_gameplay_loader_close(struct ssx3_gameplay_loader *o)
{
 struct ssx3_grid_retirement_outcome out={0};return ssx3_gameplay_loader_close_continue(o,&out);
}
