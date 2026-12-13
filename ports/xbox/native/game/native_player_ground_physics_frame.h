#ifndef SSX3_NATIVE_PLAYER_GROUND_PHYSICS_FRAME_H
#define SSX3_NATIVE_PLAYER_GROUND_PHYSICS_FRAME_H
#include <stdint.h>
struct ssx3_player;struct ssx3_player_reset_services;struct ssx3_player_step_time;
int ssx3_player_ground_filter_due(const struct ssx3_player_step_time *,uint64_t,int *);
void ssx3_player_ground_filter_axis(float [4],const float [4],const float [4],const float [4]);
void ssx3_player_ground_filter_velocity(float [4],const float [4]);
/* Complete 43D00/45880 component phases. 36290 is the preceding enclosing
 * Player operation; full Player and manager dispatch remain guarded. */
int ssx3_player_ground_physics_first(struct ssx3_player *,const struct ssx3_player_reset_services *);
int ssx3_player_ground_physics_second(struct ssx3_player *,const struct ssx3_player_reset_services *);
#endif
