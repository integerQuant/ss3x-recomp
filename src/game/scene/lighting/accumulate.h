#ifndef SSX3_NATIVE_SCENE_LIGHT_ACCUMULATE_H
#define SSX3_NATIVE_SCENE_LIGHT_ACCUMULATE_H
struct ssx3_quadratic_lighting;
struct ssx3_scene_light;
#include <stdint.h>
/* Adds the source light's RGB directional response to the owned coefficients.
 * Color, direction and lighting are admitted as distinct native owners. */
void ssx3_scene_light_accumulate(struct ssx3_quadratic_lighting *,
 const float color_rgb[3],float scale,const float direction[3]);
/* 1B5660: apply an actual point/spot light to the selected coefficients. */
void ssx3_scene_light_apply(struct ssx3_quadratic_lighting *,
 const struct ssx3_scene_light *,const float point[3]);
/* 152420's four-light path; the region owner retains the array and lights. */
void ssx3_scene_lights_apply_four(struct ssx3_quadratic_lighting *,
 const struct ssx3_scene_light *const *,uint32_t count,const float point[3]);
#endif
