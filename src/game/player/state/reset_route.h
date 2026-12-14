#ifndef SSX3_NATIVE_PLAYER_RESET_ROUTE_H
#define SSX3_NATIVE_PLAYER_RESET_ROUTE_H
#include <stdint.h>
struct ssx3_character_process;struct ssx3_game_services_data;
struct ssx3_game_mode_selection;struct ssx3_frontend_map_catalog;
enum ssx3_player_reset_route_kind {
 SSX3_PLAYER_RESET_STANDARD,SSX3_PLAYER_RESET_SPECIAL,SSX3_PLAYER_RESET_COURSE
};
struct ssx3_player_reset_route {
 enum ssx3_player_reset_route_kind kind;
 int32_t spawn_group,spawn_player;
};
/* 264E0's actual mode/course decision. Call after the real kind-0 and
 * kind-1 service getters and the preceding 35630 operation. */
int ssx3_player_select_reset_route(const struct ssx3_character_process *,
 const struct ssx3_game_services_data *,const struct ssx3_game_mode_selection *,
 const struct ssx3_frontend_map_catalog *,unsigned selection,
 struct ssx3_player_reset_route *);
#endif
