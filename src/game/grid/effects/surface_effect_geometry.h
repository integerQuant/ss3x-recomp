#ifndef SSX3_NATIVE_GRID_SURFACE_EFFECT_GEOMETRY_H
#define SSX3_NATIVE_GRID_SURFACE_EFFECT_GEOMETRY_H
#include <stddef.h>
struct ssx3_grid_object_quad;struct ssx3_surface_effect_configuration;
/* 1D8C70's fixed width and its two actual row counts (2 or 5). */
struct ssx3_surface_effect_geometry {
 size_t rows;float positions[40][3],colors[40][4],uv[40][2];
};
int ssx3_surface_effect_geometry_initial(struct ssx3_surface_effect_geometry *,
 const struct ssx3_grid_object_quad *,size_t rows);
int ssx3_surface_effect_geometry_animate(const struct ssx3_surface_effect_geometry *,
 const struct ssx3_surface_effect_configuration *,const float phase[4],float current,
 float wave,const float sine[640],float out[40][3]);
#endif
