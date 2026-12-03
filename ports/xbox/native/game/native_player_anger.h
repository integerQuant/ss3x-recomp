#ifndef SSX3_NATIVE_PLAYER_ANGER_H
#define SSX3_NATIVE_PLAYER_ANGER_H
#include <stdint.h>
struct ssx3_player;struct ssx3_native_gameplay_state;struct ssx3_game_services_owner;
struct ssx3_renderer;struct ssx3_command_banks;
struct ssx3_player_anger_tuning { float colors[4][4]; };
void ssx3_player_anger_tuning_initialize(struct ssx3_player_anger_tuning *);
/* The real 0x58 cAngerFX allocation is two live 0x2C per-view records.
 * 12E1D0 writes intensity, color, two scales, level and three animation cursors. */
struct ssx3_player_anger_view {
 float intensity,color[4],scale[2];
 int32_t level,animation[3];
};
struct ssx3_player_anger {struct ssx3_player_anger_view *views;};
/* 12E460/12E160. The actual Player owns this allocation. */
int ssx3_player_anger_construct(struct ssx3_player_anger *);
int ssx3_player_anger_reset(struct ssx3_player_anger *);
int ssx3_player_anger_update(struct ssx3_player_anger *,const struct ssx3_player *,const struct ssx3_player_anger_tuning *,const struct ssx3_native_gameplay_state *,struct ssx3_game_services_owner *);
int ssx3_player_anger_draw(const struct ssx3_player_anger *,const struct ssx3_player *,const struct ssx3_native_gameplay_state *,struct ssx3_renderer *,struct ssx3_command_banks *);
void ssx3_player_anger_close(struct ssx3_player_anger *);
#endif
