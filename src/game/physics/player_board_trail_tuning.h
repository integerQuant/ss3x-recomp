#ifndef SSX3_NATIVE_PLAYER_BOARD_TRAIL_TUNING_H
#define SSX3_NATIVE_PLAYER_BOARD_TRAIL_TUNING_H
#include "physics/player_board_trail.h"
#include <stdint.h>
/* Process-lifetime mutable values initialized from the authenticated title's
 * data/BSS. Debug-property owners must bind these same cells when converted. */
struct ssx3_player_board_trail_tuning {
 float width_ac,width_b0,rate_b4,rate_b8;
 float surface_default,surface_1,surface_2,surface_3;
 float draw_parameter,random_range,clearance,join_distance;
 struct ssx3_player_board_trail_uv uv;
 int32_t history_limit,fade_count;
};
void ssx3_player_board_trail_tuning_initialize(struct ssx3_player_board_trail_tuning *);
#endif
