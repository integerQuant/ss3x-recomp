#include "frontend/startup/abort.h"
#include "frontend/startup/owner.h"
#include "gameplay/ui/overlay.h"
#include "services/process/game_process_context.h"
#include "services/process/process_callbacks.h"
#include "player/animation/runtime.h"
#include "scene/lighting/palette_file.h"
#include "rendering/frames/drain.h"
#include "audio/process/sound_process.h"
#include "services/game/game_music.h"
#include <errno.h>

struct ssx3_native_game_state_result ssx3_native_first_state_abort_for_process_close(
 struct ssx3_native_first_state *s)
{
 struct ssx3_native_game_state_result result={0};
 if(!s||!s->process||!s->process->process_context||
    !ssx3_process_callbacks_is_actor(s->process->process_context->callbacks)){
  result.native_error=EPERM;return result;
 }
 struct ssx3_native_first_state_process *p=s->process;
 ssx3_gameplay_overlay_release(&s->overlay);
 if(s->movie){
  int error=0;
  if(!ssx3_native_movie_close(&s->movie,&error)){
   result.native_error=error?error:EIO;return result;
  }
  if(error&&!s->movie_cleanup_error)s->movie_cleanup_error=error;
 }
 /* The published state's process movie request is a borrowed live global.
  * Its owner is gone even if close reported a consumed native error. A
  * partial, unpublished constructor must not clear another state's request. */
 if(p->published_frontend==s){
  s->movie_pending=0;
  if(p->movie_requests)*p->movie_requests=0;
  s->movie_update_suppressed=0;
 }
 /* 80230 closes the state-owned preferences before its stop; on a failed
  * start the actual allocation, if any, is still the decisive owner. */
 if(s->start_phase>=4&&p->menu_preferences.values&&
    !ssx3_native_first_state_preferences_close(s)){result.native_error=EIO;return result;}
 if(s->unload_phase==0){
  if((s->worker_phase||s->start_phase)&&p->renderer_owner&&
     !ssx3_renderer_drain(p->renderer_owner)){result.native_error=EIO;return result;}
  s->unload_phase=1;
 }
 if(s->unload_phase==1){
  if(s->worker_animation_admitted){
   if(!p->animation||!p->files){result.native_error=EINVAL;return result;}
   enum ssx3_animation_runtime_result r=ssx3_animation_runtime_unload_front_end(p->animation,p->files);
   if(r==SSX3_ANIMATION_RUNTIME_OK)r=ssx3_animation_runtime_cleanup_archive(p->animation,p->files);
   if(r!=SSX3_ANIMATION_RUNTIME_OK){result.native_error=p->animation->native_error?p->animation->native_error:EIO;return result;}
   s->worker_animation_admitted=0;
  }
  s->unload_phase=2;
 }
 if(s->unload_phase==2){
  if(s->actors_constructed&&(!p->renderer||!ssx3_menu_actor_pair_stop(s->actors,p->renderer))){result.native_error=EBUSY;return result;}
  s->unload_phase=3;
 }
 if(s->unload_phase==3){
  if(!ssx3_native_first_state_scene_destroy(s)){result.native_error=EBUSY;return result;}
  s->unload_phase=4;
 }
 if(s->unload_phase==4){
  if(s->worker_palette_admitted){
   if(!p->light_palette||!p->files||!ssx3_scene_light_palette_file_close(p->light_palette,p->files)){
    result.native_error=p->light_palette&&p->light_palette->source.result.native_error?
     p->light_palette->source.result.native_error:EIO;return result;
   }
   s->worker_palette_admitted=0;
  }
  s->unload_phase=5;
 }
 if(s->unload_phase==5)s->unload_phase=6;
 if(s->unload_phase==6){
  /* A completed 1046B0 load has its real stop operation. Any partial load
   * remains sound-process owned and is closed by outer-process teardown. */
  if(s->worker_audio_admitted&&p->audio&&p->audio->owner&&p->audio->owner->first_state_load_phase==14){
   int error=ssx3_native_sound_context_first_state_stop(p->audio->owner);
   if(error){result.native_error=error;return result;}
  }
  s->unload_phase=7;
 }
 int movie_cleanup_error=s->movie_cleanup_error;
 struct ssx3_native_game_state *base=&s->state;
 result=ssx3_native_first_state_destroy(base);
 if(!result.native_error)result.native_error=movie_cleanup_error;
 if(result.consumed){
  if(p->published_frontend==s)p->published_frontend=NULL;
  if(p->published_next_frontend==base)p->published_next_frontend=NULL;
 }
 return result;
}
