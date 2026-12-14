#ifndef SSX3_NATIVE_ACTION_MATH_H
#define SSX3_NATIVE_ACTION_MATH_H
/* All arguments are already stored F32 values, as in 1FF950. These native
 * x64 instructions use the one fixed, masked thread FP environment. */
float ssx3_action_atan2(float left,float right);
float ssx3_action_atan(float value);
float ssx3_action_sin(float value);
float ssx3_action_cos(float value);
float ssx3_action_log(float value);
float ssx3_action_sqrt(float value);
float ssx3_action_floor(float value);
float ssx3_action_ceil(float value);
float ssx3_action_wrap_angle(float value);
#endif
