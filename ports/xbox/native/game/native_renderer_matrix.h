#ifndef SSX3_NATIVE_RENDERER_MATRIX_H
#define SSX3_NATIVE_RENDERER_MATRIX_H
/* Owned native row arrays. The caller admits complete storage and excludes
 * concurrent mutation for the operation, including an aliased right operand. */
void ssx3_native_matrix_multiply(float left[16],const float right[16]);
void ssx3_native_matrix_rigid_inverse(float matrix[16],const float zero_vector[4]);
/* Source 5A7E0 and 5A750. Inputs are disjoint from the output matrix. */
void ssx3_native_matrix_quaternion(float matrix[16],const float quaternion[4]);
void ssx3_native_matrix_append_translation(float matrix[16],const float position[4]);
int ssx3_native_matrix_axis_angle(float matrix[16],const float axis[3],float angle);
/* 62660: rotate around the existing origin, retaining its translation once. */
int ssx3_native_matrix_rotate_axis(float matrix[16],const float axis[3],float angle,
 const float homogeneous_origin[4]);
#endif
