#ifndef SSX3_NATIVE_PLAYER_SCRIPT_VELOCITY_H
#define SSX3_NATIVE_PLAYER_SCRIPT_VELOCITY_H
struct ssx3_player;
/* 2551D..25569: the caller passes board-root positions captured from the
 * real Player scene before and after animation/24630, in that order. */
int ssx3_player_script_finish_velocity(struct ssx3_player *,const float before[4],const float after[4],float elapsed);
#endif
