#ifndef SSX3_NATIVE_WEATHER_POINTS_H
#define SSX3_NATIVE_WEATHER_POINTS_H
struct ssx3_vk_weather_point_vertex {
 float cell_seed[4],opacity_seed[4];
};
/* The source 64-vertex patch is decoded into genuine positions at operation
 * admission. The three following source constants have semantic native fields;
 * this is not a shader-register upload contract. */
struct ssx3_vk_weather_point_uniforms {
 float patch_positions[64][4];
 float point_size_limits[4],patch_sampling[4],opacity_direction[4];
 float final_transform[4][4],point_size_denominator[4];
 float viewport_scale[4],viewport_bias[4];
};
#endif
