#ifndef SSX3_NATIVE_PLAYER_LANDING_REALIGN_H
#define SSX3_NATIVE_PLAYER_LANDING_REALIGN_H
struct ssx3_player;struct ssx3_render_world;
/* 2D850 aligns the Player and live Rider nodes to the actual landing class. */
int ssx3_player_landing_realign(struct ssx3_player *,const struct ssx3_render_world *);
#endif
