#ifndef SSX3_NATIVE_PLAYER_EFFECTS_H
#define SSX3_NATIVE_PLAYER_EFFECTS_H
#include "physics/player_board_wake.h"
#include "physics/player_board_trail.h"
#include "physics/player_board_trail_tuning.h"
#include "player/effects/spark.h"
#include "player/effects/speed_boost.h"
#include "player/effects/air_planes.h"
#include "player/effects/air_streamer.h"
#include "player/effects/anger.h"
#include "player/effects/color_pulse.h"
#include "player/spray/spray.h"
#include "player/effects/forearm_glow.h"
#include "player/state/special_mode.h"
#include <stdint.h>
struct ssx3_player;struct ssx3_renderer;struct ssx3_scene_setting_world;struct ssx3_game_splash_views;
/* One process-lifetime owner for the actual mutable Source tuning cells.
 * Initialize once at process initialization, not once per Player. */
struct ssx3_player_effects_process {
 float wake_velocity_scale;
 struct ssx3_player_wake_tuning wake; /* Source mutable 3017E4..301820 */
 struct ssx3_player_board_trail_tuning trail;
 struct ssx3_player_spark_tuning spark;
 struct ssx3_player_speed_boost_tuning boost;
 struct ssx3_player_air_tuning air;
 struct ssx3_player_anger_tuning anger;
 struct ssx3_player_color_pulse_tuning pulse;
 struct ssx3_player_spray_tuning spray;
 struct ssx3_player_forearm_glow_tuning glow;
 struct ssx3_player_special_process special;
 struct ssx3_player_distance_tuning distance;
 struct ssx3_splash_tuning splash;
};
void ssx3_player_effects_process_initialize(struct ssx3_player_effects_process *);
/* The actual 11 children of the embedded 31130 Physics owner. */
struct ssx3_player_effects {
 struct ssx3_player_board_wake board_wake;
 struct ssx3_player_spark spark;
 struct ssx3_player_board_trail board_trail;
 struct ssx3_player_speed_boost boost;
 struct ssx3_player_air_planes planes;
 struct ssx3_player_air_streamer air;
 struct ssx3_player_anger anger;
 struct ssx3_player_color_pulse pulse;
 struct ssx3_player_spray spray;
 struct ssx3_player_forearm_glow glow;
 struct ssx3_player_special_mode special;
 /* Highest child entered; partial allocations remain owned for retirement. */
 uint8_t construction_stage;
};
/* Actual 31130 child order. On failure call close on the same Player; no
 * Player publication or readiness is implied by this phase. */
int ssx3_player_effects_construct(struct ssx3_player *,struct ssx3_renderer *,const struct ssx3_player_effects_process *);
/* Actual 309E0 ordering. Native errors retain all prior effects; a caller
 * must retire or otherwise handle that failed Source operation. */
int ssx3_player_effects_reset(struct ssx3_player *,struct ssx3_renderer *,const struct ssx3_player_effects_process *,struct ssx3_scene_setting_world *,const struct ssx3_game_splash_views *);
/* 1954x..19662 reverse destruction; queued rendering consumers must join. */
int ssx3_player_effects_close(struct ssx3_player *);
#endif
