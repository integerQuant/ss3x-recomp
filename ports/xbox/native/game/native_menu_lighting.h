#ifndef SSX3_NATIVE_MENU_LIGHTING_H
#define SSX3_NATIVE_MENU_LIGHTING_H
#include "native_mesh_owner.h"
struct ssx3_renderer;
/* 1B4330: accumulate a palette response with the source RGBA tint and
 * scale. Each tint product has its own original binary32 store. */
void ssx3_menu_lighting_accumulate(struct ssx3_quadratic_lighting *destination,
 const struct ssx3_quadratic_lighting *source,float scale,const float tint_argb[4]);
/* 1B45B0 adds only the alpha coefficient of each basis row. */
void ssx3_menu_lighting_add_alpha(struct ssx3_quadratic_lighting *,
 const struct ssx3_quadratic_lighting *,float scale);
/* 1B4A30 source channel 3, exact ordered PC24 operations and stores. */
void ssx3_menu_lighting_rotate_alpha(struct ssx3_quadratic_lighting *,
 const float rotation[9]);
/* Actual 1B52A0, using the live renderer camera and process intensity. */
int ssx3_menu_lighting_add_camera_direction(struct ssx3_renderer *,
 struct ssx3_quadratic_lighting *,const float point[4],float scale,
 const float *directional_intensity);
#endif
