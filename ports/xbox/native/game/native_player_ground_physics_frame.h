#ifndef SSX3_NATIVE_PLAYER_GROUND_PHYSICS_FRAME_H
#define SSX3_NATIVE_PLAYER_GROUND_PHYSICS_FRAME_H
struct ssx3_player;struct ssx3_player_reset_services;
/* Complete 43D00/45880 component phases. 36290 is the preceding enclosing
 * Player operation; full Player and manager dispatch remain guarded. */
int ssx3_player_ground_physics_first(struct ssx3_player *,const struct ssx3_player_reset_services *);
int ssx3_player_ground_physics_second(struct ssx3_player *,const struct ssx3_player_reset_services *);
#endif
