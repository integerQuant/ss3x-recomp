#ifndef SSX3_NATIVE_PLAYER_AIR_STREAMER_H
#define SSX3_NATIVE_PLAYER_AIR_STREAMER_H
#include <stdint.h>
struct ssx3_player;
struct ssx3_player_air_vertex_pair {float first[4],second[4];};
struct ssx3_player_air_streamer {
 struct ssx3_player_air_vertex_pair *trail;
 int32_t cursor,count;
 float phase;
 int32_t limit;
};
/* Actual process cell 300CBC, initialized once and mutable by its owner. */
struct ssx3_player_air_tuning {float speed_scale,shade;uint32_t draw_option,force_37a18c;};
void ssx3_player_air_tuning_initialize(struct ssx3_player_air_tuning *);
/* 12DB70/12D930: allocate 25 actual trail entries, then reset the ring
 * against the Player's live local-human index. */
int ssx3_player_air_construct(struct ssx3_player_air_streamer *,const struct ssx3_player *);
int ssx3_player_air_reset(struct ssx3_player_air_streamer *,const struct ssx3_player *);
/* 12D960 reads the actual Player, its real scene matrices, and the current
 * PlayerManager tick supplied by the actual Source caller. */
int ssx3_player_air_update(struct ssx3_player_air_streamer *,const struct ssx3_player *,int32_t manager_tick,const struct ssx3_player_air_tuning *);
struct ssx3_renderer;struct ssx3_command_banks;
int ssx3_player_air_draw(const struct ssx3_player_air_streamer *,const struct ssx3_player *,
 struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_player_air_tuning *);
void ssx3_player_air_close(struct ssx3_player_air_streamer *);
#endif
