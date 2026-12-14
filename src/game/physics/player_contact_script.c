#include "physics/player_contact_script.h"
#include "player/player_owner.h"
#include "player/player_manager_contacts.h"
#include "player/player_manager.h"
#include "player/player_reset.h"
#include "physics/player_impact.h"
#include "grid/grid_object.h"
#include "grid/grid_actor_binding.h"
#include "scripts/wscript_process.h"
#include "gameplay/gameplay_owner.h"
#include <errno.h>
int ssx3_player_contact_script(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->module||!s->scripts)return EINVAL;
 struct ssx3_player_contact_order order={0};int present=0;
 int e=ssx3_player_impact_order_peek(&p->impact_publication,&order,&present);if(e)return e;
 struct ssx3_player_manager *m=p->manager_owner;
 if((m&&m->contact_completed&&(m->frame.active||m->state3_course_progress.stage))||(present&&order.manager)||p->impact_publication.order.manager){
  if(!m)return EINVAL;
  return ssx3_player_manager_contact_before_player(m,p,s);
 }
 return ssx3_player_impact_dispatch(p,s);
}
