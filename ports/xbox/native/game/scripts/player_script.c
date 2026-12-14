#include "scripts/player_script.h"
#include "rendering/renderer_owner.h"
#include "scripts/script_scope.h"
#include "player/animation_assets.h"
#include "scripts/script_sound_resources.h"
#include <errno.h>
#include <string.h>

/* These are the actual Player module/handler bodies, defined with the
 * connected FA5B0, Player reset and sound operations. There is intentionally
 * no fallback callback when those real owners have not been converted. */
extern const struct ssx3_native_script_module_ops ssx3_player_script_module_ops;
extern const struct ssx3_native_script_handler_ops ssx3_player_script_handler_ops;

void ssx3_player_script_bind_process(struct ssx3_player_script *o,struct ssx3_player_manager *players,
 struct ssx3_character_process *characters,struct ssx3_game_services_data *data,
 struct ssx3_animation_assets *animations,struct ssx3_script_sound_resources *sounds)
{o->players=players;o->characters=characters;o->service_data=data;o->animations=animations;o->sounds=sounds;}

void ssx3_player_script_bind_speech(struct ssx3_player_script *o,struct ssx3_game_services_owner *services,
 struct ssx3_native_sound_process *sound,const float *listener_range)
{o->services=services;o->sound_process=sound;o->speech_listener_range=listener_range;}

int ssx3_player_script_bind_lifecycle(struct ssx3_player_script *o,
 const struct ssx3_player_script_lifecycle_inputs *lifecycle,const struct ssx3_player_script_motion_inputs *motion)
{
 if(!o||!o->constructed||!lifecycle||!motion)return EINVAL;
 if(o->handler.scope||o->handler.join_busy||o->module.removing)return EBUSY;
 o->lifecycle=lifecycle;o->motion=motion;return 0;
}

void ssx3_player_script_clear_transform(struct ssx3_player_script *o)
{
 memcpy(o->relative_matrix,o->world->identity_matrix,sizeof o->relative_matrix);
 memset(o->rotation,0,sizeof o->rotation);
  if(o->settings){--o->settings->scope_users;o->settings=NULL;}
  if(o->aux_settings){--o->aux_settings->scope_users;o->aux_settings=NULL;}
}

int ssx3_player_script_construct_core(struct ssx3_player_script *o,struct ssx3_player *p,
 struct ssx3_render_world *world)
{
 if(!o||!p||!world)return EINVAL;if(o->constructed)return EBUSY;
 o->constructed=1;o->player=p;o->world=world;
 o->scope_retirement=(struct ssx3_runtime_cancel){0};o->close_retirement=(struct ssx3_runtime_cancel){0};
 memcpy(o->relative_matrix,world->identity_matrix,sizeof o->relative_matrix);
 memset(o->rotation,0,sizeof o->rotation);o->settings=NULL;o->aux_settings=NULL;
 o->handler.ops=&ssx3_player_script_handler_ops;o->handler.registry_slot=SIZE_MAX;
 o->handlers[0]=&o->handler;o->module.handlers=o->handlers;o->module.count=1;
 o->module.kind=3;o->module.registry_slot=SIZE_MAX;o->module.ops=&ssx3_player_script_module_ops;
 return 0;
}
int ssx3_player_script_register(struct ssx3_player_script *o,struct ssx3_native_script_observer_registry *registry)
{
 if(!o||!o->constructed||!registry)return EINVAL;
 if(o->retiring||(o->registry&&o->registry!=registry))return EBUSY;
 o->registry=registry;size_t slot=SIZE_MAX;int error=0;
 if(!ssx3_native_script_observer_module_register(registry,&o->module,&slot,&error))return error?error:EIO;
 return 0;
}
int ssx3_player_script_retire_admit(struct ssx3_player_script *o)
{
 if(!o)return EINVAL;if(!o->constructed)return 0;
 if(o->handler.join_busy||(o->handler.scope&&o->handler.scope->dispatching))return EBUSY;
 o->retiring=1;o->module.removing=1;return 0;
}
int ssx3_player_script_retire_sound_continue(struct ssx3_player_script *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o)return EINVAL;
 if(!o->constructed||(!o->sound_launch.active&&!o->sound_launch.fault)){out->completed=1;return 0;}
 if(!o->retiring)return EBUSY;
 return ssx3_player_animation_sound_abort_continue(&o->sound_launch,out);
}
int ssx3_player_script_retire_scope_continue(struct ssx3_player_script *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o)return EINVAL;
 if(!o->constructed){out->completed=1;return 0;}
 struct ssx3_runtime_cancel *c=&o->scope_retirement;ssx3_runtime_cancel_begin(c,0);
 int e=ssx3_player_script_retire_admit(o);if(e)return ssx3_runtime_cancel_pending(c,out,e);
 if(c->cursor==0){if(o->handler.scope){
   if(!o->registry)return ssx3_runtime_cancel_pending(c,out,EINVAL);
   struct ssx3_sound_cancel_outcome child={0};e=ssx3_native_script_observer_detach_continue(o->registry,&o->handler,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);
  }c->cursor=1;
 }
 if(o->handler.scope||o->handler.join_busy||o->module.active_groups||o->scope_entity||o->entry_stage||o->leave_active)return ssx3_runtime_cancel_pending(c,out,EBUSY);
 return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_script_close_continue(struct ssx3_player_script *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o)return EINVAL;
 if(!o->constructed){out->completed=1;return 0;}
 struct ssx3_runtime_cancel *c=&o->close_retirement;ssx3_runtime_cancel_begin(c,0);
 int e=ssx3_player_script_retire_admit(o);if(e)return ssx3_runtime_cancel_pending(c,out,e);
 if(c->cursor==0){struct ssx3_sound_cancel_outcome child={0};e=ssx3_player_script_retire_scope_continue(o,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);c->cursor=1;
 }
 if(c->cursor==1){struct ssx3_sound_cancel_outcome child={0};e=ssx3_player_script_retire_sound_continue(o,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);c->cursor=2;
 }
 if(c->cursor==2){if(o->module.registry_slot!=SIZE_MAX){
   if(!o->registry)return ssx3_runtime_cancel_pending(c,out,EINVAL);
   struct ssx3_sound_cancel_outcome child={0};e=ssx3_native_script_observer_module_remove_continue(o->registry,o->module.registry_slot,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);
  }c->cursor=3;
 }
 e=ssx3_runtime_cancel_complete(c,out);memset(o,0,sizeof *o);return e;
}
int ssx3_player_script_retire_sound(struct ssx3_player_script *o,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_player_script_retire_sound_continue(o,&out);*consumed=out.completed;return out.operation_error?out.operation_error:e;
}
int ssx3_player_script_retire_scope(struct ssx3_player_script *o,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_player_script_retire_scope_continue(o,&out);*consumed=out.completed;return out.operation_error?out.operation_error:e;
}
int ssx3_player_script_close(struct ssx3_player_script *o,int *error)
{
 if(!error)return 0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_player_script_close_continue(o,&out);
 *error=out.operation_error?out.operation_error:e;return out.completed;
}
