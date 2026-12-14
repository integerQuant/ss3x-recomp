#ifndef SSX3_NATIVE_PLAYER_AIR_PLANES_H
#define SSX3_NATIVE_PLAYER_AIR_PLANES_H
#include <stdint.h>
struct ssx3_player;
struct ssx3_player_air_tuning;
/* 1506E0 owns three quadrilaterals and two current board endpoints. */
struct ssx3_player_air_planes {int32_t count,cursor;float quads[3][4][4],endpoints[2][4];};
void ssx3_player_air_planes_reset(struct ssx3_player_air_planes *);
int ssx3_player_air_planes_update(struct ssx3_player_air_planes *,struct ssx3_player *,const struct ssx3_player_air_tuning *);
struct ssx3_renderer;struct ssx3_command_banks;
int ssx3_player_air_planes_draw(const struct ssx3_player_air_planes *,struct ssx3_renderer *,struct ssx3_command_banks *);
#endif
