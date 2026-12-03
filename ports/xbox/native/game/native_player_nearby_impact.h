#ifndef SSX3_NATIVE_PLAYER_NEARBY_IMPACT_H
#define SSX3_NATIVE_PLAYER_NEARBY_IMPACT_H
#include <stdint.h>
struct ssx3_player_nearby_query;struct ssx3_player_collision_body;
struct ssx3_player_world_owner;struct ssx3_player_world_query;
/*1F45D0: enumerate actual retained nearby objects in their Source order.
 *Results borrow those objects and their part owners until nearby refresh. */
int ssx3_player_nearby_collect_impacts(const struct ssx3_player_nearby_query *,
 const struct ssx3_player_collision_body *,struct ssx3_player_world_owner *,
 const float zero_direction[4],struct ssx3_player_world_query *);
struct ssx3_player;struct ssx3_world_contact;struct ssx3_player_intersect_hint;struct ssx3_player_placement_shape;
/* 1F3F40 retained placement traversal, preserving all results for the
 * 43580 caller's distinct normal-preference selection. */
int ssx3_player_nearby_collect_placement(const struct ssx3_player_nearby_query *,
 const struct ssx3_player_placement_shape *,struct ssx3_player_world_owner *,
 struct ssx3_player_intersect_hint *,struct ssx3_player_world_query *);
/* 1F41A0 for a real 1F0CF0 swept placement query. */
int ssx3_player_nearby_select_placement(const struct ssx3_player_nearby_query *,
 const struct ssx3_player_placement_shape *,struct ssx3_player_world_owner *,
 struct ssx3_player_intersect_hint *,struct ssx3_world_contact *,int *found);
/* 1F41A0: retained nearby patches then objects; param2 is the actual
 * 1F7010 constructor flag and gate is NULL unless +15 was enabled. */
int ssx3_player_nearby_select_contact(const struct ssx3_player_nearby_query *,
 const struct ssx3_player_collision_body *,struct ssx3_player_world_owner *,
 const float zero_direction[4],uint8_t param2,const float *gate,
 struct ssx3_player_intersect_hint *,struct ssx3_world_contact *,int *found);
/*28FE0: Source-order selection and per-object key publication. */
int ssx3_player_nearby_select_impact(struct ssx3_player *,const struct ssx3_player_world_query *,
 struct ssx3_world_contact *,float *distance,int *found);
#endif
