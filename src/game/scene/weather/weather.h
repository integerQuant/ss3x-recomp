#ifndef SSX3_NATIVE_WEATHER_H
#define SSX3_NATIVE_WEATHER_H
#include "rendering/renderer/internal.h"
#include "scene/weather/weather_points.h"
/* These are the same live kind-1 objects used by the geometry cache. The
 * scene actor retains each object through the actual weather operation. */
struct ssx3_renderer_grid_patch;
struct ssx3_renderer_grid_cache;
struct ssx3_renderer_grid_cache_entry;
struct ssx3_native_weather {
 struct ssx3_renderer_grid_patch *patches[512];uint32_t count;
 struct ssx3_renderer_grid_cache_entry *entries[512];
 struct ssx3_renderer_grid_cache *cache;
 uint32_t pending_commands;
 uint32_t enabled,suppressed;
 float density,size_scale,minimum_size,maximum_size,angle_scale;
};
void ssx3_native_weather_initialize(struct ssx3_native_weather *);
void ssx3_native_weather_clear(struct ssx3_native_weather *);
void ssx3_native_weather_dispose(struct ssx3_native_weather *);
int ssx3_native_weather_append(struct ssx3_native_weather *,struct ssx3_renderer_grid_patch *);
int ssx3_native_weather_bind_patch(struct ssx3_native_weather *,struct ssx3_renderer_grid_cache *,
 struct ssx3_renderer_grid_cache_entry *,const struct ssx3_renderer_grid_patch *);
void ssx3_native_weather_render(struct ssx3_renderer *,struct ssx3_native_weather *);
int ssx3_renderer_submit_weather(struct ssx3_renderer *,const void *,uint32_t,
 const struct ssx3_vk_weather_point_uniforms *);
#endif
