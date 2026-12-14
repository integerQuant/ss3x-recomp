#include "services/process/outer_process.h"
#include "audio/world/event.h"
#include "audio/world/group.h"
#include "services/process/game_process_context.h"
#include "rendering/textures/map_textures.h"
#include "frontend/startup/owner.h"
#include "services/process/game_process_input.h"
#include "services/process/process_startup.h"
#include "services/game/game_services.h"
#include "services/game/game_start_services.h"
#include "services/process/system_timezone.h"
#include "rendering/startup/process.h"
#include "rendering/frames/source.h"
#include "rendering/startup/process_lights.h"
#include "services/process/process_services.h"
#include "input/process_input.h"
#include "services/process/execution_manager.h"
#include "services/process/process_ui.h"
#include "services/saves/autoload_context.h"
#include <errno.h>
#include <stdio.h>

static void close_signing(struct ssx3_native_outer_process *o)
{
 if(o->signing_published){
  o->in.frontend->save_signature_key=o->previous_save_key;
  o->in.frontend->save_signature_key_bytes=o->previous_save_key_bytes;
  o->signing_published=0;o->previous_save_key=NULL;o->previous_save_key_bytes=0;
 }
 ssx3_native_save_signing_key_close(&o->signing);
}
int ssx3_native_outer_process_construct(struct ssx3_native_outer_process *o,const struct ssx3_native_outer_inputs *in)
{
 if(!o||!in||o->attempted||!in->process||!in->frontend||!in->engine||!in->startup||!in->renderer||
    !in->preferences||!in->files||!in->priority||!in->configuration||!in->services_data||!in->score_defaults||
    !in->world||!in->graphics||!in->graphics_producer||!in->executable||
    !in->executable_bytes||!in->view_backing||!in->view_capacity||!in->gamma||!in->geometry_slots||
    !ssx3_host_directory_valid(in->save_dir_fd)||(in->save_signature_key?in->save_signature_key_bytes!=16:in->save_signature_key_bytes!=0)||
    (in->save_platform_key?in->save_platform_key_bytes!=16:in->save_platform_key_bytes!=0))return EINVAL;
 if(!in->engine->services||!in->engine->input||!in->startup->constructed)return EINVAL;
 if(in->frontend->save_device||in->frontend->save_manager||in->frontend->save_context)return EBUSY;
 if(in->frontend->start_services||in->frontend->audio||(in->frontend->light_palette&&in->frontend->light_palette!=&o->light_palette))return EBUSY;
 struct ssx3_process_callbacks *callbacks=ssx3_native_process_services_callbacks(in->engine->services);
 if(!callbacks||!ssx3_process_callbacks_is_actor(callbacks))return EPERM;
 struct ssx3_native_game_scheduler *scheduler=ssx3_native_process_services_scheduler(in->engine->services);
 if(!scheduler||ssx3_native_game_scheduler_callbacks(scheduler)!=callbacks||in->engine->loop.callbacks!=callbacks)return EINVAL;
 if(in->frontend->shared_state_initialized&&in->frontend->shared_render_world!=in->world)return EBUSY;
 int signing_error=ssx3_native_save_signing_key_initialize(&o->signing,in->executable,in->executable_bytes,
  in->save_signature_key,in->save_signature_key_bytes,in->save_platform_key,in->save_platform_key_bytes);
 if(signing_error)return signing_error;
 o->attempted=1;o->in=*in;o->callbacks=callbacks;
 o->previous_save_key=in->frontend->save_signature_key;o->previous_save_key_bytes=in->frontend->save_signature_key_bytes;
 in->frontend->save_dir_fd=in->save_dir_fd;
 in->frontend->save_signature_key=o->signing.present?o->signing.bytes:NULL;
 in->frontend->save_signature_key_bytes=o->signing.present?sizeof o->signing.bytes:0;o->signing_published=1;
 int shared_error=ssx3_native_first_state_process_shared_construct(in->frontend,in->world);
 if(shared_error)return shared_error;
 o->sound.scheduler=scheduler;o->sound.world=in->world;
 o->frontend_loop_before_bind=in->frontend->game_loop;
 int error=ssx3_native_game_process_context_bind(in->process,in->frontend,in->engine,in->startup,callbacks);
 if(error)return error;
 o->context_bound=1;
 error=ssx3_native_game_process_context_publish(in->process);if(error)return error;
 o->context_published=1;
 error=ssx3_native_game_process_open_system_preferences(in->process,in->preferences);
 if(error==ENOMEM&&!in->process->constructing_system_manager)o->system_allocation_error=error;
 else if(error)return error;
 error=ssx3_map_texture_catalog_decode(&o->map_catalog,in->executable,in->executable_bytes);if(error)return error;
 /* Native service owner is passive until 4BD20's actual lazy operation. */
 if(!ssx3_game_services_create(&o->services,in->files,in->priority,in->process,in->configuration,
    in->services_data,in->score_defaults,&o->map_catalog,&error))return error?error:EIO;
 /* The real engine already owns this execution manager. Both workers must
  * rendezvous with that same live Source owner, never a copied manager slot. */
 error=ssx3_game_services_bind_execution(o->services,&in->engine->loop.execution);
 if(error)return error;
 in->frontend->services=o->services;in->frontend->files=in->files;in->frontend->file_priority=in->priority;
 in->frontend->animation=&o->animation;
 struct ssx3_native_game_process_input_result input_result;
 if(!ssx3_native_game_process_replay_open(in->engine,in->focus,in->refresh,in->duration,&input_result))
  return input_result.native_error?input_result.native_error:EIO;
 error=ssx3_renderer_process_open(in->renderer,in->world,in->graphics,in->graphics_producer,callbacks,
  in->files,o->services,in->executable,in->executable_bytes,in->view_backing,in->view_capacity,in->gamma,in->geometry_slots);
 if(error)return error;
 if(!ssx3_renderer_bind_source_execution(&in->renderer->renderer->renderer,&in->engine->loop.execution))return EINVAL;
 in->frontend->renderer_owner=in->renderer->renderer;
 in->frontend->renderer=&in->renderer->renderer->renderer;
 /* Original379730 survives individual frontend allocations. Its actual
  * worker loads irr.dat and unloads it before actor/process retirement. */
 in->frontend->light_palette=&o->light_palette;
 error=ssx3_native_process_startup_open(in->startup,in->engine,in->renderer,in->argc,in->argv,in->executable,in->executable_bytes);
 if(error)return error;
 o->sound_binding=(struct ssx3_native_sound_start_bindings){&o->sound,in->sound_exit_callbacks,in->sound_random,in->sound_output,&o->world_audio};
 if(!ssx3_native_game_start_services_create(&o->start_services,in->engine,in->frontend,in->files,in->priority,
    &o->animation,&o->sound_binding,o->services,&error))return error?error:EIO;
 in->frontend->start_services=o->start_services;
 o->state_context=(struct ssx3_native_startup_state_context){in->startup,in->frontend,o->start_services};
 if(!ssx3_native_prestart_construct(&o->prestart,&o->state_context,&error)&&error!=ENOMEM)return error?error:EIO;
 /* 205410 publishes even the original allocation-failure NULL. */
 in->engine->loop.next=o->prestart;
 if(!in->process->player.computer_tuning_prepared){
  error=ssx3_player_computer_tuning_initialize(&in->process->player);if(error)return error;
 }
 error=ssx3_native_game_process_open_game_modes(in->process);if(error)return error;
 if(!in->process->game_mode.prepared){
  error=ssx3_game_mode_prepare(&in->process->game_mode,in->executable,in->executable_bytes);if(error)return error;
 }
 error=ssx3_native_game_process_open_map_textures(in->process,in->files,&in->renderer->renderer->renderer,&o->map_catalog,in->priority);
 if(error)return error;
 o->complete=1;return 0;
}

static int input_retirement_error(const struct ssx3_native_game_process_input_result *result)
{
 return result->native_error?result->native_error:
  result->input.native_error?result->input.native_error:
  result->lifecycle.native_error?result->lifecycle.native_error:EIO;
}

/* E2070: clear the actual frontend borrows only after the real renderer
 * owner has been consumed. The common operation is also used by component
 * owners which execute the same outer destruction boundary. */
int ssx3_native_outer_renderer_close(struct ssx3_native_first_state_process *frontend,struct ssx3_renderer_process *renderer)
{
 if(!frontend||!renderer)return EINVAL;
 if(renderer->renderer){
  if((frontend->renderer_owner&&frontend->renderer_owner!=renderer->renderer)||
     (frontend->renderer&&frontend->renderer!=&renderer->renderer->renderer))return EBUSY;
 }else if(frontend->renderer_owner||frontend->renderer)return EBUSY;
 int error=ssx3_renderer_process_close(renderer);
 if(!renderer->renderer){frontend->renderer_owner=NULL;frontend->renderer=NULL;frontend->light_palette=NULL;}
 return error;
}

int ssx3_native_outer_process_retire_renderer(struct ssx3_native_outer_process *o)
{
 if(!o||!o->attempted||!o->in.process||!o->in.process->bound||!o->in.process->published||
    ssx3_native_game_process_current()!=o->in.process)return EINVAL;
 const struct ssx3_native_outer_inputs *in=&o->in;
 if(!ssx3_process_callbacks_is_actor(in->process->callbacks))return EPERM;
 /* These are genuine borrowers, not evidence rows. An unavailable cleanup
  * body must retain its owner rather than destroy backing underneath it. */
 struct ssx3_native_execution_manager *manager=ssx3_native_process_input_execution(in->engine->input);
 if((manager&&ssx3_native_execution_manager_pending(manager))||in->engine->loop.current||in->engine->loop.next||
    in->process->module_owner||in->process->gameplay||in->process->effect_buckets.opened||in->frontend->published_frontend||in->frontend->published_next_frontend||
    in->frontend->constructing_frontend)return EBUSY;
 int error=0;
 struct ssx3_native_game_process_input_result result;
 while(o->renderer_retirement_step<6){
  switch(o->renderer_retirement_step){
  case 0:
   if(!ssx3_native_game_process_actions_close(in->engine,&result))return input_retirement_error(&result);
   if(in->frontend->actions==&in->engine->actions)in->frontend->actions=NULL;
   break;
  case 1:
   if(in->frontend->fonts&&!ssx3_native_process_fonts_close(in->frontend,&error))return error?error:EIO;
   break;
  case 2:
   if(!in->engine->replay_retired||!in->engine->session_detached){
    if(!ssx3_native_game_process_input_release(in->engine,&result))return input_retirement_error(&result);
   }
   if(in->engine->retirement_error&&!o->retirement_error)o->retirement_error=in->engine->retirement_error;
   o->prestart=NULL; /* Borrowed initial-state pointer; actual loop retired it. */
   break;
  case 3:
   if(o->start_services){struct ssx3_sound_cancel_outcome child={0};error=ssx3_native_game_start_services_close_script_continue(o->start_services,&child);
    if(child.operation_error&&!o->retirement_operation_error)o->retirement_operation_error=child.operation_error;
    if(child.cleanup_error&&!o->retirement_error)o->retirement_error=child.cleanup_error;
    if(!child.completed)return error?error:EBUSY;}
   /* Failed load/cleanup retains real process-owned file/backing here. No
    * frontend, worker or scene borrower remains at this shutdown boundary. */
   if(in->process->map_textures){
    error=ssx3_map_textures_release_all(in->process->map_textures);if(error)return error;
    error=ssx3_map_textures_reset(in->process->map_textures);if(error)return error;
   }
   if(o->light_palette.asset.opened||o->light_palette.source.bytes||o->light_palette.source.file){
    if(!ssx3_scene_light_palette_file_close(&o->light_palette,in->files))
     return o->light_palette.source.result.native_error?o->light_palette.source.result.native_error:EIO;
   }
   break;
  case 4:
   error=ssx3_native_outer_renderer_close(in->frontend,in->renderer);
   if(error)return error;
   break;
  case 5:
   if(o->start_services&&!ssx3_native_game_start_services_close_data(o->start_services,&error))return error?error:EIO;
   if(o->start_services&&!o->retirement_error)o->retirement_error=ssx3_native_game_start_services_retirement_error(o->start_services);
   break;
  }
  ++o->renderer_retirement_step;
 }
 return 0;
}

int ssx3_native_outer_process_close(struct ssx3_native_outer_process *o)
{
 if(!o||!o->attempted)return EINVAL;
 if(o->closed)return 0;
 if(!o->callbacks||!ssx3_process_callbacks_is_actor(o->callbacks))return EPERM;
 /* Binding/publishing precedes every owned game resource. A failed bind
  * owns nothing; a failed publication must undo only this native binding,
  * preserving another process and the caller's prior loop borrow. */
 if(!o->context_published){
  if(o->context_bound){
   struct ssx3_native_game_process_context *p=o->in.process;
   if(p->published||ssx3_native_game_process_current()==p)return EBUSY;
   if(!p->bound||p->frontend!=o->in.frontend||p->engine!=o->in.engine||p->startup!=o->in.startup||
      p->frontend->process_context!=p||p->startup->process_context!=p)return EINVAL;
   p->frontend->process_context=NULL;p->frontend->game_loop=o->frontend_loop_before_bind;
   p->startup->process_context=NULL;
   p->frontend=NULL;p->engine=NULL;p->startup=NULL;p->callbacks=NULL;p->bound=0;
   o->context_bound=0;
  }
  close_signing(o);o->closed=1;return 0;
 }
 int error=0;
 while(o->close_step<9){
  switch(o->close_step){
  case 0:
   error=ssx3_native_outer_process_retire_renderer(o);if(error)return error;
   break;
  case 1: /* E20BC: separate spatial singleton, before the sound context. */
   if(o->sound.published){int consumed=0;
    if(o->sound.published->events.event_groups){
     error=ssx3_world_audio_group_quiesce(o->sound.published->events.event_groups,&consumed);
     if(!consumed)return error?error:EBUSY;if(error&&!o->retirement_error)o->retirement_error=error;
    }
    consumed=0;
    error=ssx3_world_audio_group_retire_all(o->sound.published,&o->world_audio,&consumed);
    if(!consumed)return error?error:EBUSY;if(error&&!o->retirement_error)o->retirement_error=error;
   }
   if(o->sound.world_audio){error=ssx3_world_audio_unbind_sound(&o->world_audio,&o->sound);if(error)return error;}
   error=ssx3_world_audio_triggers_close(&o->world_audio);if(error)return error;
   break;
  case 2: /* E20C1/108710: stop actual Source borrows, then retire audio. */
   if(o->sound.published){
    if(!o->music_retired){struct ssx3_native_game_audio *audio=&o->sound.published->game_audio;int done=0;
     if(audio->stop_resume_error||audio->stop_abort_active){struct ssx3_sound_cancel_outcome outcome={0};
      error=ssx3_native_game_audio_stop_music_owned_abort_continue(audio,o,&outcome);done=(int)outcome.completed;
      if(outcome.operation_error&&!o->retirement_operation_error)o->retirement_operation_error=outcome.operation_error;
      if(outcome.cleanup_error&&!o->retirement_error)o->retirement_error=outcome.cleanup_error;
     }else {int admitted=0;struct ssx3_sound_cancel_outcome outcome={0};error=ssx3_native_game_audio_stop_music_owned_outcome_continue(audio,o,&admitted,&outcome);done=(int)outcome.completed;
      if(outcome.operation_error&&!o->retirement_operation_error)o->retirement_operation_error=outcome.operation_error;
      if(outcome.cleanup_error&&!o->retirement_error)o->retirement_error=outcome.cleanup_error;
      if(!done&&admitted&&audio->stop_resume_error){struct ssx3_sound_cancel_outcome outcome={0};
       error=ssx3_native_game_audio_stop_music_owned_abort_continue(audio,o,&outcome);done=(int)outcome.completed;
       if(outcome.operation_error&&!o->retirement_operation_error)o->retirement_operation_error=outcome.operation_error;
       if(outcome.cleanup_error&&!o->retirement_error)o->retirement_error=outcome.cleanup_error;
      }
     }
     if(!done){fprintf(stderr,"sound music retirement pending: error=%d phase=%u resume=%u abort=%u owner=%u sequence=%u\n",
       error,audio->stop_phase,audio->stop_resume_phase,audio->stop_abort_active,audio->stop_owner==o,audio->music->current_sequence!=NULL);return error?error:EBUSY;}
     if(error&&!o->retirement_error)o->retirement_error=error;o->music_retired=1;
    }
    error=ssx3_native_sound_context_stop_source(o->sound.published);if(error){
     if(!o->sound.published->source_stopped){fprintf(stderr,"sound retirement Source stop: error=%d executing=%u flash=%u\n",error,o->sound.published->source_executing,o->sound.published->source_flash_state);return error;}
     if(!o->retirement_error)o->retirement_error=error;
    }
   }
   {struct ssx3_sound_cancel_outcome child={0};error=ssx3_native_sound_process_close_continue(&o->sound,&child);
    if(child.operation_error&&!o->retirement_operation_error)o->retirement_operation_error=child.operation_error;
    if(child.cleanup_error&&!o->retirement_error)o->retirement_error=child.cleanup_error;
    if(!o->sound.published)o->in.frontend->audio=NULL;
    if(!child.completed)return error?error:EBUSY;}
   break;
  case 3:
   if(!ssx3_autoload_process_close(o->in.frontend,&error))return error?error:EIO;
   if(o->start_services){
    if(!ssx3_native_game_start_services_close_audio_archives(o->start_services,&error))return error?error:EIO;
    if(!o->retirement_error)o->retirement_error=ssx3_native_game_start_services_retirement_error(o->start_services);
    if(!ssx3_native_game_start_services_close(&o->start_services,&error))return error?error:EIO;
   }
   o->in.frontend->start_services=NULL;
   o->state_context.services=NULL;
   break;
  case 4: /* E211A: all real sound/renderer consumers have retired. */
   if(!ssx3_game_services_close(&o->services,&error))return error?error:EIO;
   o->in.frontend->services=NULL;
   break;
  case 5:
   if(o->in.process->game_mode.manager||o->in.process->game_mode.partial){
    error=ssx3_native_game_process_close_game_modes(o->in.process);if(error)return error;
   }
   break;
  case 6:
   error=ssx3_native_game_process_close_map_textures(o->in.process);if(error)return error;
   break;
  case 7:
   error=ssx3_native_game_process_close_system(o->in.process);if(error)return error;
   break;
  case 8:
   error=ssx3_native_game_process_context_unpublish(o->in.process);if(error)return error;
   o->context_published=0;
   break;
  }
  ++o->close_step;
 }
 close_signing(o);o->closed=1;o->complete=0;return 0;
}
