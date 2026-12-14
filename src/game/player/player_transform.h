#ifndef SSX3_NATIVE_PLAYER_TRANSFORM_H
#define SSX3_NATIVE_PLAYER_TRANSFORM_H
/* 1E180/1E2F0 operate on disjoint native 32-byte transform records. Origin
 * and zero are the actual process vectors, not substituted Player poses. */
void ssx3_player_transform_inverse(float out[8],const float input[8],
 const float origin[4],const float zero[4]);
void ssx3_player_transform_multiply(float out[8],const float left[8],
 const float right[8],const float origin[4]);
#endif
