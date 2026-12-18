#include "frontend/startup/owner.h"
#include "gameplay/ui/overlay.h"
#include "rendering/renderer/owner.h"
#include "rendering/textures/texture_table.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

int ssx3_native_first_state_construct(struct ssx3_native_first_state **out,struct ssx3_native_first_state_process *process,int *error)
{
 if(!error)return 0;
 if(!process||!process->renderer||!process->renderer->owner||!process->renderer->owner->world){*error=EINVAL;return 0;}
 if(!ssx3_native_first_state_storage_open(out,process,error))return 0;
 struct ssx3_native_first_state *state=*out;
 struct ssx3_render_world *world=process->renderer->owner->world;
 ssx3_native_game_camera_construct(&state->camera,world->unit_axes[0]);
 if(!ssx3_menu_actor_pair_construct(state->actors,world->initial_actor_transform)){*error=EINVAL;return 0;}
 state->actors_constructed=1;
 enum ssx3_native_scene_lookup_status status=ssx3_native_first_state_scene_construct(state);
 if(status!=SSX3_SCENE_LOOKUP_OK){*error=status==SSX3_SCENE_LOOKUP_NOMEM?ENOMEM:EINVAL;return 0;}
 /*711D0 permits a NULL UI allocation and continues camera/effect setup. */
 state->ui_engine=malloc(sizeof *state->ui_engine);
 if(state->ui_engine){ssx3_ui_engine_construct(state->ui_engine);state->ui_engine->autosave_notice=&process->autosave_notice;state->ui_constructed=1;}
 uint32_t fov_bits=0x3f490fdbu;float fov;memcpy(&fov,&fov_bits,sizeof fov);
 ssx3_native_game_camera_configure(&state->camera,fov,5.0f,5000.0f,world->unit_axes[0],world->game_camera_basis);
 if(!ssx3_native_first_state_effect_construct(state)){
  *error=state->effect_result&&state->effect_result->file.native_error?state->effect_result->file.native_error:EIO;return 0;
 }
 /*7E470's derived fields are already fresh native storage, but these are
  * their actual post-base-construction source stores. */
 state->movie=NULL;state->movie_pending=0;state->movie_update_suppressed=0;
 state->members_complete=1;
 return 1;
}

int ssx3_native_first_state_close_members(struct ssx3_native_first_state *state,int *error)
{
 if(!state||!state->process||!error){if(error)*error=EINVAL;return 0;}*error=0;
 /*80230 must have consumed the movie before the actual state destructor.
  * Do not move movie shutdown into71280 or free a live worker-owned state. */
 ssx3_gameplay_overlay_release(&state->overlay);
 if(state->movie){*error=EBUSY;return 0;}
 if(state->base_close_phase==0){
  if(state->ui_constructed&&!ssx3_native_first_state_ui_destroy(state,error))return 0;
  /*71298 frees the separately allocated UI only after1A78A0 finishes. */
  free(state->ui_engine);state->ui_engine=NULL;
  state->ui_constructed=0;state->base_close_phase=1;
 }
 if(state->base_close_phase==1){
  /* A native constructor failure has not reached an ordinary game-state
   * destructor and cannot claim an older process cleanup snapshot. Its
   * actual partial UI/effect allocations retire through their own owners. */
  if(state->members_complete&&!ssx3_renderer_texture_cleanup_snapshot(state->process->renderer)){*error=EIO;return 0;}
  state->base_close_phase=2;
 }
 if(state->base_close_phase==2){
  if(!ssx3_native_first_state_effect_destroy(state,error))return 0;
  state->base_close_phase=3;
 }
 if(state->base_close_phase==3){
  if(!ssx3_native_first_state_scene_destruct(state)){*error=EIO;return 0;}
  state->base_close_phase=4;
 }
 if(state->base_close_phase==4){
  if(state->actors_constructed&&!ssx3_menu_actor_pair_destroy_fields(state->actors,state->process->renderer)){*error=EIO;return 0;}
  state->actors_constructed=0;state->base_close_phase=5;
 }
 return 1;
}

struct ssx3_native_game_state_result ssx3_native_first_state_destroy(struct ssx3_native_game_state *base)
{
 struct ssx3_native_first_state *state=(struct ssx3_native_first_state *)base;
 struct ssx3_native_game_state_result result={0};
 if(!ssx3_native_first_state_close_members(state,&result.native_error))return result;
 free(state);result.consumed=1;return result;
}
