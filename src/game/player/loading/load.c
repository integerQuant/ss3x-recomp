#include "player/loading/load.h"
#include "audio/process/sound_cancel_outcome.h"
#include "player/state/owner.h"
#include "physics/contacts/contact_physics.h"
#include "frontend/scenes/particles.h"
#include "rendering/renderer/owner.h"
#include "player/state/reset.h"
#include "frontend/scenes/mesh_scene.h"
#include "frontend/scenes/scene_lifetime.h"
#include "gameplay/session/owner.h"
#include <errno.h>
int ssx3_player_load_adopt_scene(struct ssx3_player *p)
{
 if(!p||!p->attached_effects.collection||p->load_state!=6)return EINVAL;
 if(p->load_error)return p->load_error;
 int error=ssx3_player_scene_load_adopt(&p->scene_load,&p->scene_lifetime);
 if(error)return p->load_error=error;
 if(!ssx3_player_particles_publish_scene(p->attached_effects.collection))return p->load_error=EIO;
 return 0;
}
static int load_scene(struct ssx3_player *p,struct ssx3_character_process *characters,
 struct ssx3_native_file_channel *files,const float contact_origin[4],
 const float contact_axis[4],const float contact_defaults[2],int *ready,int *runnable,struct ssx3_sound_cancel_outcome *progress)
{
 if(!p||!characters||!files||!contact_origin||!contact_axis||!contact_defaults||!ready)return EINVAL;
 *ready=0;
 if(p->load_error)return p->load_error;
 if(p->scene_load.failure)return p->scene_load.failure;
 if(!p->resources_started||p->selection_index<0||!p->shadow.renderer||
    !p->attached_effects.collection)return EINVAL;
 struct ssx3_renderer *r=p->shadow.renderer;
 if(!r->owner||!r->owner->world||!r->effect_assets)return EINVAL;
 if(p->load_state==6){*ready=1;return 0;}
 if(p->load_state<0||p->load_state>6)return EINVAL;
 int error;
 if(p->load_state==0){
  error=ssx3_player_contact_physics_create(&p->contact_physics,contact_origin,
   contact_axis,contact_defaults);if(error)goto fail;
  error=ssx3_player_scene_load_begin(&p->scene_load,characters,(unsigned)p->selection_index,
   files,r,&r->owner->texture_registry,&p->shadow,r->effect_assets->environment_selectors,
   r->owner->world->zero_vector);if(error)goto fail;
  if(!ssx3_player_particles_bind_scene(p->attached_effects.collection)){error=EIO;goto fail;}
  p->load_state=1;
 }
 if(p->load_state==1){
  error=ssx3_player_scene_load_prepare(&p->scene_load);if(error)goto fail;
  p->load_state=2;
 }
 int complete=0,pending=0;
 error=progress?ssx3_player_scene_load_update_progress(&p->scene_load,&complete,&pending,runnable,&progress->operation_error,&progress->cleanup_error):
  ssx3_player_scene_load_update(&p->scene_load,&complete);
 p->load_state=(int32_t)p->scene_load.stage;
 /* Native asynchronous retirement keeps this same real operation alive. */
 if(progress)progress->pending=(unsigned)pending;
 if(!progress&&error==EBUSY&&!p->scene_load.failure)return 0;
 if(pending&&error)return error;
 if(error)goto fail;
 if(progress&&complete)*runnable=1;
 /* Source case4 publishes6 then returns. Case6 is admitted only on the
  * next actual caller invocation, even if all native work finished here. */
 return 0;
fail:
 p->load_error=error;return error;
}
int ssx3_player_load_scene(struct ssx3_player *p,struct ssx3_character_process *characters,
 struct ssx3_native_file_channel *files,const float contact_origin[4],const float contact_axis[4],
 const float contact_defaults[2],int *ready)
{return load_scene(p,characters,files,contact_origin,contact_axis,contact_defaults,ready,NULL,NULL);}

static int player_load(struct ssx3_player *p,struct ssx3_character_process *characters,
 struct ssx3_native_file_channel *files,const struct ssx3_player_reset_services *s,int *ready,int *runnable,struct ssx3_sound_cancel_outcome *progress)
{
 if(!ready)return EINVAL;*ready=0;
 if(!p||!characters||!files||!s||s->characters!=characters||!s->render_world)return EINVAL;
 if(p->load_error)return p->load_error;
 if(p->load_finalizing)return EBUSY;
 const struct ssx3_render_world *w=s->render_world;
 if(p->load_state<6){
  int resources_ready=0;
  /*Case4 publishes6 and returns. Do not collapse that boundary into case6. */
  /*14A00 copies37E0A0, the zero vector, not37E000's homogeneous origin. */
  return load_scene(p,characters,files,w->zero_vector,w->unit_axes[2],
   w->contact_coordinates_default,&resources_ready,runnable,progress);
 }
 if(p->load_state==7&&!p->load_reset_pending){*ready=1;return 0;}
 if(p->load_state!=7){
  if(p->load_state!=6||!p->physics.constructed||!p->metrics||
     (p->local_human_index>=0&&!p->focus_box))return EINVAL;
  if(p->load_prefix.started)return EBUSY;
  struct ssx3_menu_mesh_scene *scene=p->scene_lifetime?
   ssx3_menu_scene_lifetime_scene(p->scene_lifetime):p->scene_load.scene;
  if(!scene||!scene->ready)return ENODATA;
  p->load_finalizing=1;
  int error=ssx3_player_load_prepare_prefix(&p->load_prefix,p,&p->motion,p->bounds_center,&p->shadow,
   &p->nearby,scene,characters,s->mode,(unsigned)p->selection_index,s->animations,s->catalog,s->random,
   w->identity_transform,w->unit_axes[2],p->transform,p->transform+4,p->transform+8,w);
  if(!error)error=ssx3_player_nearby_complete(&p->nearby,s->module?s->module->dynamic_objects:NULL);
  if(!error&&!p->scene_lifetime)error=ssx3_player_load_adopt_scene(p);
  if(error){p->load_finalizing=0;p->load_error=error;return error;}
  p->load_state=7;p->load_reset_pending=1;p->load_finalizing=0;
 }
 p->load_finalizing=1;struct ssx3_sound_cancel_outcome outcome={0};
 int error=ssx3_player_reset_attempt_continue(p,s,&outcome);p->load_finalizing=0;
 if(progress)*progress=outcome;
 if(outcome.completed)p->load_reset_pending=0;
 if(outcome.operation_error||outcome.cleanup_error){p->load_error=outcome.operation_error?outcome.operation_error:outcome.cleanup_error;return p->load_error;}
 if(error){if(!progress&&(error==EBUSY||error==EAGAIN)&&!outcome.completed)return 0;
  if(progress&&outcome.pending)return error;p->load_error=error;return error;}
 if(!outcome.completed)return 0;
 *ready=1;return 0;
}
int ssx3_player_load(struct ssx3_player *p,struct ssx3_character_process *characters,
 struct ssx3_native_file_channel *files,const struct ssx3_player_reset_services *s,int *ready)
{return player_load(p,characters,files,s,ready,NULL,NULL);}
int ssx3_player_load_progress(struct ssx3_player *p,struct ssx3_character_process *characters,
 struct ssx3_native_file_channel *files,const struct ssx3_player_reset_services *s,int *runnable,struct ssx3_sound_cancel_outcome *out)
{
 if(!runnable||!out)return EINVAL;*runnable=0;*out=(struct ssx3_sound_cancel_outcome){0};int ready=0;
 int e=player_load(p,characters,files,s,&ready,runnable,out);if(ready)out->completed=1;
 if(p&&e&&out->cleanup_error&&!out->operation_error){p->load_error_is_cleanup=1;
  if(!p->resource_retirement_error)p->resource_retirement_error=out->cleanup_error;}
 return e;
}
