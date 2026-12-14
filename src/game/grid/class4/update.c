#include "grid/class4/owner.h"
#include "grid/objects/object.h"
#include "services/process/game_process_context.h"
#include <errno.h>
struct ssx3_wscript_process;
int ssx3_wscript_execute_object_lane5(struct ssx3_wscript_process *,struct ssx3_grid_object *);
/* 1E27C0: the script may delete or replace the actor. Retain its real owner
 * across execution, then recheck Source object+88 before marking it dirty. */
int ssx3_grid_class4_update(struct ssx3_grid_class4_actor *a)
{
 if(!a||!a->object||!a->process||!a->script)return EINVAL;
 if(a->update_failure)return a->update_failure;
 if(a->actor.contact_rate&&a->actor.contact_rate!=60)return EBUSY;
 float step;int e=ssx3_native_game_process_step(a->process,&step);if(e)return e;
 if(!ssx3_scene_spatial_lifetime_retain(&a->lifetime))return EBUSY;
 ssx3_grid_class4_integrate(a,step);a->motion_rate=0;
 e=ssx3_wscript_execute_object_lane5(a->script,a->object);
 if(e)a->update_failure=e;
 if(!e&&a->actor.bound&&a->object&&a->object->actor==&a->actor)a->actor.source_flags|=1u;
 ssx3_scene_spatial_lifetime_release(&a->lifetime);
 return e;
}

int ssx3_grid_class4_update_effects(struct ssx3_grid_class4_actor *a)
{
 if(!a||!a->object||!a->process||!a->script)return EINVAL;
 if(a->update_failure)return a->update_failure;
 if(!ssx3_scene_spatial_lifetime_retain(&a->lifetime))return EBUSY;
 int e=ssx3_wscript_execute_object_lane5(a->script,a->object);
 if(e)a->update_failure=e;
 if(!e&&a->actor.bound&&a->object&&a->object->actor==&a->actor)a->actor.source_flags|=1u;
 ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;
}
