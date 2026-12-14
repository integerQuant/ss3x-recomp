#ifndef SSX3_NATIVE_PARTICLE_CURVE_H
#define SSX3_NATIVE_PARTICLE_CURVE_H
#include <stdint.h>
#include "services/numeric/game_random.h"
/* Native fields shared by the configured particle effect and its producers.
 * Inputs and outputs are owned by the effect; no serialized layout is used. */
struct ssx3_particle_curve {
 int32_t particle_count, additional_copies;
 float time_step, copy_fraction, scaled_lifetime, scale;
 float radius, radius_origin, radius_delta, phase_step, phase_origin;
 float elapsed; /* 1C8970 initializes +8; 1C8980/1C89D0 advance it. */
 uint32_t random_cursor;
 float scaled_vector[4], initial_vector[4], initial_uv[4];
 float color_origin[4], color_variation_a[4], color_variation_b[4], color_slope[4];
 float target_origin[4],target_variation[2][4],target_time_slope[4];
 float motion_origin[4],motion_variation[3][4];
};
void ssx3_particle_curve_initialize(struct ssx3_particle_curve *,int32_t count,
 int32_t copies,float duration,float lifetime,const float vector[4],float scale,
 const float initial_vector[4]);
/* 1C89D0: advance real curve and its circular random cursor. */
int ssx3_particle_curve_advance_loop(struct ssx3_particle_curve *,float elapsed);
void ssx3_particle_curve_set_radius(struct ssx3_particle_curve *,float center,float end,float radius);
void ssx3_particle_curve_set_phase(struct ssx3_particle_curve *,float start,float end);
struct ssx3_particle_vector_preset {
 float target_center[3], target_variation[2][3];
 float motion_center[3], motion_variation[3][3];
 float motion_divisor;
};
void ssx3_particle_curve_set_vectors(struct ssx3_particle_curve *,
 const struct ssx3_particle_vector_preset *,const float matrix[16],
 const float initial_vector[4]);
/* The asset owner decodes these semantic values once; color channels are ARGB. */
struct ssx3_particle_curve_preset {
 struct ssx3_particle_vector_preset vectors;
 int32_t samples_per_track,additional_copies,texture_frame_count;
 int32_t raster_mode,texture_selector_base;
 float texture_frame_rate,curve_lifetime,scale,initial_velocity[3];
 float radius_center, radius_end, radius;
 float phase_center, phase_width, duration;
 float color_start_argb[4],color_end_argb[4];
 float color_variation_a_argb[4],color_variation_b_argb[4];
};
/* First part of 1C9D50; final bounds construction follows separately. */
void ssx3_particle_curve_configure_values(struct ssx3_particle_curve *,
 const struct ssx3_particle_curve_preset *,const float matrix[16],
 const float initial_vector[4],float random_selector,struct ssx3_game_random *);
struct ssx3_particle_bounds { float minimum[4],maximum[4]; };
/* First part of 1C8F60; later trajectory extrema are still required. */
void ssx3_particle_curve_bounds_extents(const struct ssx3_particle_curve *,
 struct ssx3_particle_bounds *target,struct ssx3_particle_bounds *motion);
void ssx3_particle_curve_calculate_bounds(const struct ssx3_particle_curve *,struct ssx3_particle_bounds *);
void ssx3_particle_curve_set_color(struct ssx3_particle_curve *,const float start[4],
 const float end[4],const float variation_a[4],const float variation_b[4],float duration);
/* 15DFB0's original 56 scalar parameter cells. They are native values, not
 * packed pointers; target selects an actual World object at the caller. */
struct ssx3_particle_emitter_parameters {
 int32_t count,copies;float duration,scale,radius_center,phase_center,radius_end,phase_width,lifetime;
 float target_center[3],target_variation[2][3],motion_center[3],motion_variation[3][3];
 float velocity[3],color_start[4],color_end[4],color_variation_a[4],color_variation_b[4];
 int32_t texture_base,raster_mode;float radius;int32_t texture_limit;float texture_rate;
 int32_t target;uint32_t reserved;
};
struct ssx3_particle_emitter {
 struct ssx3_particle_curve curve;struct ssx3_particle_bounds bounds;
 float remaining,texture_frame,texture_rate;int32_t texture_base,raster_mode,texture_limit;
 uint8_t enabled,finished;
};
/* 1CA4A0 and 1E4A80/1CA5D0. The caller owns the real zero vector, matrix,
 * gameplay RNG and process frequency; invalid Source loops return ENOTSUP. */
int ssx3_particle_emitter_configure(struct ssx3_particle_emitter *,const struct ssx3_particle_emitter_parameters *,
 const float matrix[16],const float zero[4],struct ssx3_game_random *);
int ssx3_particle_emitter_frame(struct ssx3_particle_emitter *,int32_t frequency);
/* Spark direct writers; arguments are live original update vectors. */
void ssx3_particle_curve_set_target_direct(struct ssx3_particle_curve *,const float center[4],const float a[4],const float b[4]);
void ssx3_particle_curve_set_motion_direct(struct ssx3_particle_curve *,const float center[4],const float a[4],const float b[4],const float c[4]);
#endif
