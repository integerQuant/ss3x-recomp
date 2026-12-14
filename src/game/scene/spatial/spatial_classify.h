#ifndef SSX3_NATIVE_SCENE_SPATIAL_CLASSIFY_H
#define SSX3_NATIVE_SCENE_SPATIAL_CLASSIFY_H
#include <stdint.h>
/* These are live native octree cell coordinates and the admitted query box;
 * original signed game coordinates remain 32-bit integers. */
struct ssx3_scene_spatial_cell {int32_t level,x,y,z;};
struct ssx3_scene_spatial_box {float minimum[4],maximum[4];};
enum ssx3_scene_spatial_relation {
 SSX3_SCENE_SPATIAL_INSIDE=0,SSX3_SCENE_SPATIAL_OUTSIDE=1,
 SSX3_SCENE_SPATIAL_PARTIAL=2
};
enum ssx3_scene_spatial_relation ssx3_scene_spatial_classify(
 const struct ssx3_scene_spatial_cell *,const struct ssx3_scene_spatial_box *);
#endif
