#ifndef SSX3_NATIVE_SCENE_LIGHT_WEIGHT_H
#define SSX3_NATIVE_SCENE_LIGHT_WEIGHT_H
#include "native_scene_light_distance.h"
#include "native_scene_spatial_query.h"
#include <stdint.h>
/* Actual light owner fields used by 151FB0; the scene's region retains this
 * object while the four-light contribution selection and application run. */
struct ssx3_scene_light {
 struct ssx3_scene_spatial_item spatial;
 uint32_t subtype;
 float scale,brightness;
 float color_rgb[3];
 struct ssx3_scene_light_range range;
 float inner_cone,outer_cone;
 int8_t distance_exponent,cone_exponent;
};
/* The 152130 caller immediately stores the original x87 return to F32. */
float ssx3_scene_light_weight(const struct ssx3_scene_light *,const float point[3]);
/* The live region owner admits this pointer array and its light lifetimes
 * before selection. Its count is captured once, as in 152130. */
void ssx3_scene_light_select_four(const struct ssx3_scene_light *const *lights,
 uint32_t count,const float point[3],const struct ssx3_scene_light *out[4]);
void ssx3_scene_light_select_eight(const struct ssx3_scene_light *const *lights,
 uint32_t count,const float point[3],const struct ssx3_scene_light *out[8]);
#endif
