#ifndef SSX3_NATIVE_ANIMATION_POSE_MATH_H
#define SSX3_NATIVE_ANIMATION_POSE_MATH_H
/* 1D670/1D920: disjoint actual native vector operands. */
void ssx3_animation_quaternion_product(float out[4],const float a[4],const float b[4]);
void ssx3_animation_rotate_vector(float out[4],const float q[4],const float v[4]);
/* 20A110: destination is read and written, input is a separate snapshot. */
void ssx3_animation_blend_quaternion(float destination[4],const float value[4],float weight);
void ssx3_animation_sample_rotation(float out[4],const float input[3]);
/*1D7C0/1DE20: actual native axis/quaternion conversions. The near-identity
 * axis is the live process37E0F0 vector supplied by its owning caller. */
int ssx3_animation_quaternion_from_axis(float out[4],const float axis[4],float angle);
void ssx3_animation_quaternion_to_axis(const float value[4],float *angle,float axis[4],const float fallback[4]);
#endif
