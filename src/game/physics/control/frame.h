#ifndef SSX3_NATIVE_PLAYER_FRAME_H
#define SSX3_NATIVE_PLAYER_FRAME_H
struct ssx3_player;struct ssx3_player_reset_services;
/*24B70: actual first pose phase. The manager must run each complete phase
 *across its Players; this operation does not admit the full frame. */
int ssx3_player_frame_pose(struct ssx3_player *,const struct ssx3_player_reset_services *);
#endif
