#ifndef SSX3_NATIVE_WRAPPED_POINTS_H
#define SSX3_NATIVE_WRAPPED_POINTS_H
/* Immutable draw snapshot for the game's wrapped point-sprite effect. */
struct ssx3_vk_wrapped_vertex { float position[3]; };
struct ssx3_vk_wrapped_uniforms {
    float offset[4],color[4],lower_bound_size[4],upper_bound[4];
    float local_transform[4][4],final_transform[4][4];
    float point_size_denominator[4],viewport_scale[4],viewport_bias[4];
};
#endif
