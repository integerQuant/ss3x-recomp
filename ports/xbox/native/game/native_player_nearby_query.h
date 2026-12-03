#ifndef SSX3_NATIVE_PLAYER_NEARBY_QUERY_H
#define SSX3_NATIVE_PLAYER_NEARBY_QUERY_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_scene_spatial_owner;
struct ssx3_scene_spatial_box;
struct ssx3_grid_object;
struct ssx3_renderer_grid_patch;
struct ssx3_scene_spatial_item;
struct ssx3_scene_light;
/* Player's actual OverlapList (+830): three retained result lists. The real
 * scene owner and Source actor outlive this owner and its synchronous query. */
struct ssx3_player_nearby_query {
 struct ssx3_scene_spatial_owner *scene;
 uint32_t revision;
 struct ssx3_grid_object *objects[64];int32_t object_count;
 struct ssx3_renderer_grid_patch *patches[64];int32_t patch_count;
 struct ssx3_scene_spatial_item *other[512];int32_t other_count;
};
/* As with 24320, open is admitted only for fresh or closed Player storage. */
int ssx3_player_nearby_open(struct ssx3_player_nearby_query *,struct ssx3_scene_spatial_owner *);
int ssx3_player_nearby_refresh(struct ssx3_player_nearby_query *,const struct ssx3_scene_spatial_box *);
/* 22560 -> 152130 selects from the real retained list-2 lights. Returned
 * pointers borrow q's result loans and end at its next refresh or close. */
int ssx3_player_nearby_select_lights(const struct ssx3_player_nearby_query *,
 const float position[4],const struct ssx3_scene_light *out[8]);
void ssx3_player_nearby_close(struct ssx3_player_nearby_query *);
#endif
