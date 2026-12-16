/* Typed first-state worker and Source lifecycle. Publication uses the
 * authenticated283718 callbacks after the actual constructor succeeds. */
#include "frontend/startup/owner.h"
#include "gameplay/ui/overlay.h"
#include "services/process/game_process_context.h"
#include "services/game/game_services.h"
#include "frontend/riders/character_process.h"
#include "player/animation/runtime.h"
#include "scene/lighting/palette_file.h"
#include "rendering/frames/drain.h"
#include "rendering/textures/texture_table.h"
#include "rendering/renderer/owner.h"
#include "services/game/game_music.h"
#include "audio/process/sound_process.h"
#include "audio/process/sound_cancel_outcome.h"
#include "rendering/frames/source.h"
#include <errno.h>
#include <stddef.h>

struct first_state_audio_load_call {struct ssx3_native_game_audio *audio;struct ssx3_native_first_state *state;int error;};
/* 283718: the worker remains the execution task; all other callbacks
 * execute at their real Source game-loop calls. */
static const struct ssx3_native_game_state_ops first_state_ops={
 .destroy=ssx3_native_first_state_destroy,.stop=ssx3_native_first_state_unload,
 .ready=ssx3_native_first_state_ready,.start=ssx3_native_first_state_start,
 .present=ssx3_native_first_state_present,.update=ssx3_native_first_state_update,.draw=ssx3_native_first_state_draw
};
static void first_state_audio_load_on_source(void *argument)
{
 struct first_state_audio_load_call *call=argument;
 if(!call->audio||!call->audio->owner||!call->state){call->error=EINVAL;return;}
 struct ssx3_native_sound_context *owner=call->audio->owner;
 if(owner->first_state_load_phase||owner->first_state_load_error||owner->first_state_active||
    owner->first_state_stop_phase||owner->first_state_stop_error){call->error=EBUSY;return;}
 call->state->worker_audio_admitted=1;
 call->error=ssx3_native_sound_context_first_state_load(owner);
}

static int load_worker(struct ssx3_native_first_state *s)
{
 struct ssx3_native_first_state_process *p=s->process;
 if(!p||!p->game_loop||!p->services||!p->renderer||!p->files||!p->file_priority||!p->animation)return EINVAL;
 struct ssx3_native_game_loop *loop=p->game_loop;
 if(s->worker_phase==0){
  ssx3_native_game_transition_begin(&loop->transition,3.5f);
  ssx3_native_game_transition_set_target(&loop->transition,20.0f,&loop->game_updates);
  s->worker_phase=1;
 }
 if(s->worker_phase==1){
  struct ssx3_character_process *characters=NULL;
  /* 4BD20/4BB70: the actual lazy service performs catalog + 4A5A0.
   * 4CE50's 57C80 sees the loaded catalog and returns without reloading. */
  int error=0;
  if(!ssx3_game_services_characters(p->services,&characters,&error))return error?error:EIO;
  error=ssx3_character_process_restore_active(characters);if(error)return error;s->worker_phase=2;
 }
 if(s->worker_phase==2){
  int error=0;if(!ssx3_native_first_state_locale_frontend(s,&error))return error?error:EIO;
  ssx3_native_game_transition_set_target(&loop->transition,50.0f,&loop->game_updates);
  /* 1D2600(0): native texture allocations use their real native owner;
   * this clears the source's live texture marks at the original point. */
  int marks_error=ssx3_renderer_texture_marks_reset(p->renderer);
  if(marks_error)return marks_error;s->worker_phase=3;
 }
 if(s->worker_phase==3){
  s->ui_textures.load_failure=SSX3_UI_LOAD_OTHER;
  if(!ssx3_native_first_state_ui_load(s)){
   if(s->ui_textures.load_failure==SSX3_UI_LOAD_XSH_CLOSE)
    return s->ui_textures.temporary_xsh.result.native_error?s->ui_textures.temporary_xsh.result.native_error:EIO;
   if(s->ui_textures.load_failure==SSX3_UI_LOAD_TEXTURE&&
      s->ui_textures.texture_error.service.code==SSX3_NATIVE_GRAPHICS_HOST_CLOSED&&
      s->ui_textures.texture_error.service.native_error==ECANCELED){s->worker_host_cancelled=1;return ECANCELED;}
   return EIO;
  }
  ssx3_native_game_transition_set_target(&loop->transition,75.0f,&loop->game_updates);
  s->worker_phase=4;
 }
 if(s->worker_phase==4){
  if(!s->worker_animation_admitted){
   struct ssx3_animation_runtime *a=p->animation;
   if(!a->mapping||!a->registry||a->front_end.bank||a->front_end.file.bytes||a->front_end.file.file||
      a->front_end.archive||a->front_end.archive_request_live)return EIO;
   int error=ssx3_animation_registry_enter(a->registry);if(error)return error;
   int occupied=a->registry->bank[0]!=NULL;
   error=ssx3_animation_registry_leave(a->registry);if(error)return error;
   if(occupied)return EIO;
   s->worker_animation_admitted=1;
  }
  enum ssx3_animation_runtime_result r=ssx3_animation_runtime_load_front_end(p->animation,p->files,p->file_priority);
  if(r!=SSX3_ANIMATION_RUNTIME_OK)return p->animation->native_error?p->animation->native_error:(r==SSX3_ANIMATION_RUNTIME_NOMEM?ENOMEM:EIO);
  if(ssx3_native_first_state_scene_reset_worker(s)!=SSX3_SCENE_LOOKUP_OK)return EBUSY;
  /* 82C20 writes the two existing actors' independent resource categories. */
  s->actors[0].asset_category=0;s->actors[1].asset_category=1;
  s->worker_phase=5;
 }
 if(s->worker_phase==5){
  /* E1A72 publishes the frontend before the worker; this is distinct from
   * the loop current slot, which changes only after worker completion. */
  struct ssx3_native_first_state *current=p->published_frontend;
  if(!current||!p->renderer->owner||!p->renderer->owner->world)return ENOTSUP;
  struct ssx3_native_game_camera *camera=&current->camera;
  camera->position[0]=0.0f;camera->position[1]=0.0f;camera->position[2]=-195.0f;camera->position[3]=0.0f;
  camera->orientation[0]=0.0f;camera->orientation[1]=1.0f;camera->orientation[2]=0.0f;camera->orientation[3]=1.0f;
  ssx3_native_game_camera_update_view(camera,p->renderer->owner->world->game_camera_basis);
  ssx3_native_game_transition_set_target(&loop->transition,99.0f,&loop->game_updates);
  if(!ssx3_native_first_state_ui_input_install(s))return EINVAL;
  s->worker_phase=6;
 }
 if(s->worker_phase==6){
  if(!p->ui_object_initial)return ENOTSUP;
  enum ssx3_ui_engine_status status=ssx3_native_first_state_fe_input_construct(s,p->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK)return EIO;
  s->worker_phase=7;
 }
 if(s->worker_phase==7){
  if(!p->audio||!p->renderer)return EINVAL;
  p->audio->source_renderer=p->renderer;
  int error=0;if(!ssx3_native_first_state_ui_sound_install(s,&error))return error?error:EIO;
  ssx3_native_first_state_bind_locale(s);ssx3_native_first_state_bind_fonts(s);
  s->worker_phase=8;
 }
 if(s->worker_phase==8){
  if(!p->light_palette)return EIO;
  if(!s->worker_palette_admitted){
   if(p->light_palette->asset.opened||p->light_palette->source.bytes||p->light_palette->source.file)return EIO;
   s->worker_palette_admitted=1;
  }
  if(!ssx3_scene_light_palette_file_open(p->light_palette,p->files,*p->file_priority))return EIO;
  s->worker_phase=9;
 }
 if(s->worker_phase==9){
  struct first_state_audio_load_call call={p->audio,s,0};int error=0;
  if(!ssx3_renderer_source_call(p->renderer,first_state_audio_load_on_source,&call,&error))return error?error:EIO;
  if(call.error)return call.error;s->worker_phase=10;
 }
 return 0;
}
/* E1A40 constructs the real state, publishes outer +6C, then 205410
 * places its task owner in the loop next slot. Execution-manager submission
 * remains at 2058F0. Failed construction keeps its real partial owner. */
int ssx3_native_first_state_publish(struct ssx3_native_first_state_process *p,int frontend_enabled,int *error)
{
 if(!p||!p->process_context||ssx3_native_game_process_current()!=p->process_context||
    !p->process_context->state_slots_initialized){if(error)*error=EINVAL;return 0;}
 if(!p||!error||!p->game_loop||!p->startup_flag||p->published_frontend||p->constructing_frontend||p->game_loop->next){if(error)*error=EINVAL;return 0;}
 *error=0;*p->startup_flag=0;
 if(!frontend_enabled){*error=ENOTSUP;return 0;}
 struct ssx3_native_first_state *state=NULL;
 if(!ssx3_native_first_state_construct(&state,p,error)){p->constructing_frontend=state;return 0;}
 state->state.task.run=ssx3_native_first_state_worker;
 state->state.ops=&first_state_ops;
 p->published_frontend=state;p->game_loop->next=&state->state;return 1;
}
void ssx3_native_first_state_worker(struct ssx3_native_execution_task *task)
{
 struct ssx3_native_first_state *s=(void *)((char *)task-
  offsetof(struct ssx3_native_first_state,state)-offsetof(struct ssx3_native_game_state,task));
 task->native_error=load_worker(s);
}
struct ssx3_native_game_state_result ssx3_native_first_state_unload(struct ssx3_native_game_state *base)
{
 struct ssx3_native_first_state *s=(void *)((char *)base-offsetof(struct ssx3_native_first_state,state));
 struct ssx3_native_first_state_process *p=s->process;
 struct ssx3_native_game_state_result result={0};
 if(!p||!p->renderer_owner||!p->animation||!p->files){result.native_error=EINVAL;return result;}
 ssx3_gameplay_overlay_release(&s->overlay);
 if(s->unload_phase==0){if(!ssx3_renderer_drain(p->renderer_owner)){result.native_error=EIO;return result;}s->unload_phase=1;}
 if(s->unload_phase==1){if(ssx3_animation_runtime_unload_front_end(p->animation,p->files)!=SSX3_ANIMATION_RUNTIME_OK){result.native_error=p->animation->native_error?p->animation->native_error:EIO;return result;}s->unload_phase=2;}
 if(s->unload_phase==2){if(!ssx3_menu_actor_pair_stop(s->actors,p->renderer)){result.native_error=EBUSY;return result;}s->unload_phase=3;}
 if(s->unload_phase==3){if(!ssx3_native_first_state_scene_destroy(s)){result.native_error=EBUSY;return result;}s->unload_phase=4;}
 if(s->unload_phase==4){if(!p->light_palette||!ssx3_scene_light_palette_file_close(p->light_palette,p->files)){result.native_error=EIO;return result;}s->unload_phase=5;}
 if(s->unload_phase==5){p->published_frontend=NULL;p->published_next_frontend=NULL;s->unload_phase=6;}
 if(s->unload_phase==6){
  if(!p->audio||!p->audio->owner){result.native_error=EINVAL;return result;}
  struct ssx3_sound_cancel_outcome child={0};
  int error=ssx3_native_sound_context_first_state_stop_continue(p->audio->owner,&child);
  if(child.operation_error&&!s->unload_error)s->unload_error=child.operation_error;
  if(child.cleanup_error&&!s->unload_error)s->unload_error=child.cleanup_error;
  if(!child.completed){result.native_error=error?error:EBUSY;return result;}
  s->unload_phase=7;
 }
 result.native_error=s->unload_error;result.stopped=s->unload_phase==7;return result;
}
