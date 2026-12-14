#ifndef SSX3_NATIVE_PLAYER_CONTACT_QUERY_H
#define SSX3_NATIVE_PLAYER_CONTACT_QUERY_H
struct ssx3_player_world_owner;
struct ssx3_player_placement_shape;
struct ssx3_world_contact;
/* 1F07E0: the 14C20 call visits list-0 objects with filter 1. A miss
 * returns the original negative result and leaves the contact untouched. */
int ssx3_player_world_contact_nearest(struct ssx3_player_world_owner *,
 const struct ssx3_player_placement_shape *,struct ssx3_world_contact *,float *);
#endif
