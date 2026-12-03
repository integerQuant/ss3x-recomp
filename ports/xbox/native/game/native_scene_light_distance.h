#ifndef SSX3_NATIVE_SCENE_LIGHT_DISTANCE_H
#define SSX3_NATIVE_SCENE_LIGHT_DISTANCE_H
/* Source-owned point/directional light parameters used by the scene's real
 * contribution calculation. Output pointers denote distinct caller locals. */
struct ssx3_scene_light_range {
 float radius;
 float position[3];
 float direction[3];
};
/* Returns zero outside the light's radius. On acceptance, writes the source
 * distance and reciprocal; when cosine is nonnull also writes its directional
 * projection before those two results, as the title does. */
int ssx3_scene_light_distance(const struct ssx3_scene_light_range *,const float point[3],
 float *distance,float *reciprocal,float *cosine);
/* 1B4EF0 and 1B4DC0 produce an owned unit direction for coefficient
 * application. The point path intentionally has no zero-distance shortcut;
 * the spot path uses the title's distinct ordered-zero shortcut. */
int ssx3_scene_point_direction(const struct ssx3_scene_light_range *,const float point[3],
 float direction[4],float *distance,float *reciprocal);
int ssx3_scene_spot_direction(const struct ssx3_scene_light_range *,const float point[3],
 float direction[4],float *distance,float *reciprocal,float *cosine);
#endif
