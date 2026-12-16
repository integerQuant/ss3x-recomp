#ifndef SSX3_NATIVE_PLAYER_PRESENTATION_H
#define SSX3_NATIVE_PLAYER_PRESENTATION_H
#include "services/process/fixed_clock.h"
#include "player/physics/physics_stamp.h"
struct ssx3_native_gameplay_state;
struct ssx3_player_presentation;
struct ssx3_grid_draw_time;
int ssx3_player_presentation_grid_time(const struct ssx3_player_presentation *,struct ssx3_grid_draw_time *);
struct ssx3_rider_pose;
struct ssx3_player;
void ssx3_player_capture_rider_pose(const struct ssx3_player *,struct ssx3_rider_pose *);
int ssx3_player_presentation_interval(struct ssx3_native_gameplay_state *,int,struct ssx3_player_presentation **);
void ssx3_player_start_shadows_release(struct ssx3_native_gameplay_state *);
void ssx3_player_event_history_release(struct ssx3_native_gameplay_state *);
struct ssx3_player_effect_history;
void ssx3_player_effect_history_release(struct ssx3_player_effect_history **);
int ssx3_player_effect_history_publish(struct ssx3_native_gameplay_state *);
struct ssx3_renderer;
struct ssx3_command_banks;
unsigned ssx3_player_presentation_count(const struct ssx3_player_presentation *);
int ssx3_player_presentation_draw_view(struct ssx3_player_presentation *,struct ssx3_native_gameplay_state *);
int ssx3_player_presentation_anchor(struct ssx3_native_gameplay_state *);
int ssx3_player_presentation_acquire(struct ssx3_native_gameplay_state *,uint32_t,uint32_t,int,
 struct ssx3_player_presentation **,uint64_t *);
struct ssx3_game_view_snapshot;
int ssx3_player_presentation_cameras(const struct ssx3_player_presentation *,struct ssx3_native_gameplay_state *,
 struct ssx3_game_view_snapshot *);
void ssx3_player_presentation_release(struct ssx3_player_presentation **);
#endif
