#include "physics/player_world_owner.h"
#include "gameplay/gameplay_world.h"
#include "physics/player_world_query.h"
#include "rendering/renderer_owner.h"
#include <errno.h>
#include <limits.h>
int ssx3_player_world_owner_start(struct ssx3_player_world_owner *owner,struct ssx3_gameplay_world *world)
{
 if(!owner||!world||owner->world||!world->constructing||world->closing)return EINVAL;
 if(world->contact_cache_borrowers==UINT_MAX)return EOVERFLOW;
 ++world->contact_cache_borrowers;owner->world=world;
 return ssx3_world_surface_cache_open(&owner->surfaces);
}
void ssx3_player_world_owner_stop(struct ssx3_player_world_owner *owner)
{
 if(!owner)return;ssx3_world_surface_cache_close(&owner->surfaces);
 if(owner->world){--owner->world->contact_cache_borrowers;owner->world=NULL;}
}
int ssx3_player_world_overlap(struct ssx3_player_world_owner *owner,
 const struct ssx3_player_collision_body *body,const float zero_direction[4],
 struct ssx3_world_contact *out,int *hit)
{
 if(!owner||!owner->world||!owner->world->render||!owner->surfaces.entries||!owner->surfaces.hash||!body||!body->configured||!zero_direction||!out||!hit)return EINVAL;
 struct ssx3_player_world_query q;
 int error=ssx3_player_world_query_initialize(&q,body,&owner->surfaces,owner->world->render->zero_vector,zero_direction);if(error)return error;
 error=ssx3_player_world_query_roots(&q,owner->world->spatial.roots);if(error)return error;
 return ssx3_world_contact_select(q.records,q.count,-1.0f,out,hit);
}
