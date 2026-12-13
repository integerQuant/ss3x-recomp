#ifndef SSX3_NATIVE_GRID_DEFORM_SEGMENTS_H
#define SSX3_NATIVE_GRID_DEFORM_SEGMENTS_H
#include <stddef.h>
#include <stdint.h>
/* Source 1EB860/1EB790 node records are 0x50 bytes. The three vectors and
 * scalar cells listed here are initialized there; other cells are produced by
 * the owning actor before use. */
struct ssx3_grid_deform_segment {
 float position[4],velocity[4];
 float angle,angular_velocity,other_28,other_2c;
 float force[4];float value_40,other_44,other_48,other_4c;
};
struct ssx3_grid_deform_parameters {
 float value[7];int32_t count;
};
struct ssx3_grid_deform_segments {
 int32_t count;float value[7],spacing;
 struct ssx3_grid_deform_segment *nodes;
 float (*acceleration)[4],*torque;
};
/* Complete owned segment initialization. Original parameters and the real
 * process zero vector are supplied by the enclosing actor constructor. */
int ssx3_grid_deform_segments_allocate(struct ssx3_grid_deform_segments *,const float zero[4]);
int ssx3_grid_deform_segments_open(struct ssx3_grid_deform_segments *,
 const struct ssx3_grid_deform_parameters *,float length,const float zero[4]);
void ssx3_grid_deform_segments_close(struct ssx3_grid_deform_segments *);
/* 1EB280 advances the actual segment owner with the live process frequency. */
struct ssx3_player_step_time;
int ssx3_grid_deform_segments_frame_time(struct ssx3_grid_deform_segments *,const struct ssx3_player_step_time *,const float zero[4]);
int ssx3_grid_deform_segments_frame(struct ssx3_grid_deform_segments *,int32_t frequency,const float zero[4]);
#endif
