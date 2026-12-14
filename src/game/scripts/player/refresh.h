#ifndef SSX3_NATIVE_PLAYER_SCRIPT_REFRESH_H
#define SSX3_NATIVE_PLAYER_SCRIPT_REFRESH_H
struct ssx3_player_script;
/* 255B9..2560B: actual head-based 20E80 bounds and 28D50 Rider spheres. */
int ssx3_player_script_refresh_bounds(struct ssx3_player_script *);
#endif
