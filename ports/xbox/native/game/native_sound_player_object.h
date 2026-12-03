#ifndef SSX3_NATIVE_SOUND_PLAYER_OBJECT_H
#define SSX3_NATIVE_SOUND_PLAYER_OBJECT_H
#include <stdint.h>
struct ssx3_player;struct ssx3_grid_object;struct ssx3_player_reset_services;
/* 112250: real property event, positional launch and object-keyed queue. */
int ssx3_sound_player_object_collision(struct ssx3_player *,struct ssx3_grid_object *,int32_t,const struct ssx3_player_reset_services *);
#endif
