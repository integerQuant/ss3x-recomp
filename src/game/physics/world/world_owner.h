#ifndef SSX3_NATIVE_PLAYER_WORLD_OWNER_H
#define SSX3_NATIVE_PLAYER_WORLD_OWNER_H
#include "physics/world/world_surface_cache.h"
struct ssx3_gameplay_world;
struct ssx3_player_collision_body;struct ssx3_world_contact;
/* Nash's real collision-surface cache, started by CC4F6 and retired at CC70D.
 * The containing gameplay owner joins its worker before stopping this owner. */
struct ssx3_player_world_owner {
 struct ssx3_gameplay_world *world;
 struct ssx3_world_surface_cache surfaces;
};
int ssx3_player_world_owner_start(struct ssx3_player_world_owner *,struct ssx3_gameplay_world *);
void ssx3_player_world_owner_stop(struct ssx3_player_world_owner *);
/* Synchronous 1F7010(mode 0) → 1F0320. A miss leaves contact untouched;
 * the actual Player sphere and the world's resources remain caller-owned. */
int ssx3_player_world_overlap(struct ssx3_player_world_owner *,const struct ssx3_player_collision_body *,const float[4],struct ssx3_world_contact *,int *);
#endif
