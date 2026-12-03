#ifndef SSX3_NATIVE_PLAYER_POST_FRAME_H
#define SSX3_NATIVE_PLAYER_POST_FRAME_H
struct ssx3_player;
struct ssx3_player_reset_services;
/* 1F330: the Manager retains phase through actual errors/abort. Neither
 * operation advances Manager time or supplies a completed frame. */
int ssx3_player_post_frame(struct ssx3_player *,const struct ssx3_player_reset_services *,unsigned *phase);
#endif
