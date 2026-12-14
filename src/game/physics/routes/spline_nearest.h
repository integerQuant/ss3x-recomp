#ifndef SSX3_NATIVE_PLAYER_SPLINE_NEAREST_H
#define SSX3_NATIVE_PLAYER_SPLINE_NEAREST_H
#include <stdint.h>
struct ssx3_grid_path;struct ssx3_grid_object;struct ssx3_render_world;struct ssx3_player_ground_contact;
/* 1E5930 after 1E58D0 resolves the real dynamic object's current part and
 * local transform. The borrowed path and object remain under their actual
 * owners until the surrounding retained nearby-query loan ends. */
int ssx3_player_spline_nearest_transformed(struct ssx3_grid_path *,
 struct ssx3_grid_object *,int32_t part,const float transform[16],
 const struct ssx3_render_world *,const float center[4],unsigned filter,
 float *best,int *found,struct ssx3_player_ground_contact *);
#endif
