#ifndef SSX3_NATIVE_PLAYER_BOUNDS_H
#define SSX3_NATIVE_PLAYER_BOUNDS_H
struct ssx3_player_motion;
/* 20E80. All vectors are the actual disjoint fields of the owning Player;
 * position_override may be NULL to use that Player's live +180 position. */
void ssx3_player_update_bounds(struct ssx3_player_motion *,float center_480[4],
 const float axis_210[4],const float axis_220[4],const float axis_230[4],
 const float *position_override);
#endif
