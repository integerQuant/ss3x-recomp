#include "physics/player_placement_query.h"
#include "physics/player_placement_shape.h"
#include "physics/player_world_owner.h"
#include "physics/player_world_query.h"
#include "gameplay/gameplay_world.h"
#include "rendering/renderer_owner.h"
#include <errno.h>
#include <string.h>
int ssx3_player_world_placement(struct ssx3_player_world_owner *owner,
 const struct ssx3_player_placement_shape *shape,struct ssx3_world_contact *out,float *result)
{return ssx3_player_world_placement_hint(owner,shape,out,result,NULL);}
int ssx3_player_world_placement_hint(struct ssx3_player_world_owner *owner,
 const struct ssx3_player_placement_shape *shape,struct ssx3_world_contact *out,float *result,struct ssx3_world_placement_hint *hint)
{
 if(!owner||!owner->world||!owner->world->render||!owner->surfaces.entries||!owner->surfaces.hash||!shape||!out||!result)return EINVAL;
 struct ssx3_player_world_query q={0};q.placement=shape;q.surfaces=&owner->surfaces;q.placement_hint=hint;
 q.capacity=64;q.object_filter=2;q.zero=owner->world->render->zero_vector;q.zero_direction=q.zero;
 memcpy(q.bounds.minimum,shape->minimum,sizeof q.bounds.minimum);memcpy(q.bounds.maximum,shape->maximum,sizeof q.bounds.maximum);
 memcpy(q.center,shape->center,sizeof q.center);
 int e=ssx3_player_world_query_roots(&q,owner->world->spatial.roots);if(e)return e;
 int hit=0;e=ssx3_world_contact_select(q.records,q.count,shape->radius,out,&hit);if(e)return e;
 *result=hit?out->distance:-1.0f;return 0;
}
