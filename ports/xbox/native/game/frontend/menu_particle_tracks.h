#ifndef SSX3_NATIVE_MENU_PARTICLE_TRACKS_H
#define SSX3_NATIVE_MENU_PARTICLE_TRACKS_H
/* 1C3BD1..1C3C3D. Four-vectors are admitted and disjoint from outputs;
 * the two F32 inputs are loaded and stored in source order before SIMD. */
float ssx3_menu_particle_interpolate_tracks(float first[4],float second[4],
 const float first_start[4],const float first_end[4],
 const float second_start[4],const float second_end[4],float fraction,float time);
#endif
