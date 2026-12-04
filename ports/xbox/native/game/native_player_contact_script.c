#include "native_player_contact_script.h"
#include "native_player_owner.h"
#include "native_player_reset.h"
#include "native_player_impact.h"
#include "native_grid_object.h"
#include "native_grid_actor_binding.h"
#include "native_wscript_process.h"
#include "native_gameplay_owner.h"
#include <errno.h>
int ssx3_player_contact_script(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->module||!s->scripts)return EINVAL;
 struct ssx3_player_impact_publication *v=&p->impact_publication;
 if(!v->contact.object)return 0;
 int e=v->contact.object->actor?ssx3_grid_actor_collision_notify(v->contact.object->actor,p,&v->contact,&v->impact):ssx3_wscript_object_collision(s->scripts,p,&v->contact,&v->impact,s->module);
 return e?e:ssx3_player_impact_complete(v,s->module->dynamic_objects);
}
