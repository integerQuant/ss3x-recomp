#include "scripts/world/process.h"
#include "gameplay/world/game_world_parent.h"
#include "grid/resources/metadata_parent.h"
#include "grid/objects/object.h"
#include "grid/actors/actor_binding.h"
#include "player/state/owner.h"
#include "physics/contacts/impact.h"
#include "gameplay/session/owner.h"
#include <errno.h>
/* 166E80: Player selector and object/impact/contact are synchronous borrows.
 * A selected LUN uses its actual section or retained mission map. */
int ssx3_wscript_object_collision(struct ssx3_wscript_process *p,struct ssx3_player *player,
 const struct ssx3_world_contact *contact,const struct ssx3_player_impact *impact,
 struct ssx3_native_gameplay_state *game)
{
 if(!p||!player||!contact||!contact->object||!impact||!p->map_process||!p->map_process->parent||!game)return EINVAL;
 if(p->collectible_error)return p->collectible_error; /* retained partial native39 */
 if(p->current_object||p->current_impact||p->current_contact)return EBUSY;
 if(player->view_icon_class&&(!game->state_service.initialized||!game->state_service.current_present||game->state_service.entry_incomplete||game->state_service.hud_closing))return ENODATA;
 struct ssx3_grid_object *object=contact->object;int32_t previous=p->selected_player;
 p->selected_player=player->selection_index;p->current_object=object;p->current_impact=impact;p->current_contact=contact;
 int e=0;
 if(player->view_icon_class){
  if(game->state_service.current!=4&&player->score_disqualified_4e0)goto done;
  e=ssx3_wscript_process_enqueue_object(p,object->draw.lighting_subject.handle);if(e)goto done;
 }
 uint32_t selector=UINT32_MAX;
 e=ssx3_grid_metadata_parent_select(&p->map_process->parent->metadata,object,2,&selector);if(e)goto done;
 if(selector!=UINT32_MAX){e=ssx3_wscript_execute_selected(p,selector);if(e)goto done;}
 if(object->actor)e=ssx3_grid_actor_collision_delay(object->actor,0.5f);
 done:p->current_object=NULL;p->current_impact=NULL;p->current_contact=NULL;p->selected_player=previous;return e;
}
