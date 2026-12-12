#ifndef SSX3_NATIVE_ANIMATED_POINTS_H
#define SSX3_NATIVE_ANIMATED_POINTS_H
#include <stdint.h>
/* Two genuine streams: generated float values and the generated index value. */
struct ssx3_vk_animated_point_vertex {
    float color_seed[4], velocity_seed[3], position_seed[2];
    int16_t sequence;
    uint16_t padding;
};
struct ssx3_animated_point_effect {
    float color_scale[4], time_control[4], destination[4], motion_curve[4];
    float motion_basis[3][4], target_basis[3][4], color_basis[3][4];
    float size_envelope[4], lifetime_gate[4];
};
struct ssx3_vk_animated_point_uniforms {
    struct ssx3_animated_point_effect effect;
    float motion_origin[4], target_origin[4], color_origin[4], point_draw[4];
    float final_transform[4][4], point_size_denominator[4];
    float viewport_scale[4], viewport_bias[4];
};
#endif
