#ifndef SSX3_NATIVE_PLAYER_PRESENTATION_H
#define SSX3_NATIVE_PLAYER_PRESENTATION_H
#include "native_fixed_clock.h"
#include "native_physics_stamp.h"
struct ssx3_native_gameplay_state;
struct ssx3_player_presentation;
struct ssx3_player_effect_history;
void ssx3_player_effect_history_release(struct ssx3_player_effect_history **);
int ssx3_player_effect_history_publish(struct ssx3_native_gameplay_state *);
struct ssx3_renderer;
struct ssx3_command_banks;
unsigned ssx3_player_presentation_count(const struct ssx3_player_presentation *);
int ssx3_player_presentation_draw_view(struct ssx3_player_presentation *,struct ssx3_native_gameplay_state *);
int ssx3_player_presentation_acquire(struct ssx3_native_gameplay_state *,uint32_t,uint32_t,int,
 struct ssx3_player_presentation **,uint64_t *);
struct ssx3_game_view_snapshot;
int ssx3_player_presentation_cameras(const struct ssx3_player_presentation *,struct ssx3_native_gameplay_state *,
 struct ssx3_game_view_snapshot *);
void ssx3_player_presentation_release(struct ssx3_player_presentation **);
#endif
