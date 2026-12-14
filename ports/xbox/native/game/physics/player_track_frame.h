#ifndef SSX3_NATIVE_PLAYER_TRACK_FRAME_H
#define SSX3_NATIVE_PLAYER_TRACK_FRAME_H
struct ssx3_player;struct ssx3_player_reset_services;
/* 36290: real nearest/ahead, path reselect, heading and borrowed cursor. */
int ssx3_player_track_reselect(struct ssx3_player *,const struct ssx3_player_reset_services *,unsigned char skip_current);
int ssx3_player_track_frame(struct ssx3_player *,const struct ssx3_player_reset_services *);
#endif
