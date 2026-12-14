#ifndef SSX3_NATIVE_GAME_VIEW_TARGET_H
#define SSX3_NATIVE_GAME_VIEW_TARGET_H
#include <stdint.h>
struct ssx3_player;
/* 5F300 target is a real borrow from the Player retained by its manager.
 * The base, Human, and AI tables all dispatch +4 to 11830.
 * Both camera and target retire before that Player is destroyed. */
struct ssx3_game_view_target {struct ssx3_player *player;};
int ssx3_game_view_target_bind(struct ssx3_game_view_target *,struct ssx3_player *);
int ssx3_game_view_target_replace(struct ssx3_game_view_target *,struct ssx3_player *);
int ssx3_game_view_target_close(struct ssx3_game_view_target *);
/* 5F330 dispatches actual Player virtual +4 (11830), returning +250;
 * 5F580 returns +220, the second row of 1F050's published matrix.
 * Returned views are live Player storage, not copied frontend transforms. */
const float *ssx3_game_view_target_velocity(const struct ssx3_game_view_target *);
const float *ssx3_game_view_target_direction(const struct ssx3_game_view_target *);
int32_t ssx3_game_view_target_identity(const struct ssx3_game_view_target *);
#endif
