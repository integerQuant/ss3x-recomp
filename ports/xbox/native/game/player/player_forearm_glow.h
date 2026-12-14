#ifndef SSX3_NATIVE_PLAYER_FOREARM_GLOW_H
#define SSX3_NATIVE_PLAYER_FOREARM_GLOW_H
#include <stdint.h>
struct ssx3_player;
struct ssx3_animation_process;
struct ssx3_render_world;
struct ssx3_renderer;
struct ssx3_command_banks;
struct ssx3_player_forearm_glow_tuning { float extent, size_low, size_high, color_scale, bone_offset; };
void ssx3_player_forearm_glow_tuning_initialize(struct ssx3_player_forearm_glow_tuning *);
/* 147940 / 147920; the source uses four positions, colors and sizes. */
struct ssx3_player_forearm_glow {
 float position[4][4],color[4][4],size[4];
 uint8_t active;
};
void ssx3_player_forearm_glow_reset(struct ssx3_player_forearm_glow *);
int ssx3_player_forearm_glow_update(struct ssx3_player_forearm_glow *,const struct ssx3_player *,const struct ssx3_animation_process *,const struct ssx3_player_forearm_glow_tuning *,struct ssx3_render_world *);
int ssx3_player_forearm_glow_draw(const struct ssx3_player_forearm_glow *,struct ssx3_renderer *,struct ssx3_command_banks *);
#endif
