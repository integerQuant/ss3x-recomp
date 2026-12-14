#ifndef SSX3_NATIVE_PLAYER_OBJECT_TRANSFORM_H
#define SSX3_NATIVE_PLAYER_OBJECT_TRANSFORM_H
#include <stdint.h>
struct ssx3_grid_object;
/* The static-object path of 1D6A50. Part -1 uses the object transform;
 * an actual model part composes its scaled parent chain. A dynamic actor's
 * virtual pose must be resolved by its own native actor owner. */
int ssx3_player_object_static_part_transform(const struct ssx3_grid_object *,int32_t part,float out[16]);
int ssx3_player_object_part_transform_root(const struct ssx3_grid_object *,int32_t part,const float root[16],float out[16]);
#endif
