#ifndef SSX3_NATIVE_PLAYER_SCRIPT_TARGET_H
#define SSX3_NATIVE_PLAYER_SCRIPT_TARGET_H
#include <stdint.h>
struct ssx3_player;
struct ssx3_player_manager;
struct ssx3_computer_rider;
struct ssx3_character_process;
struct ssx3_game_services_data;
struct ssx3_native_script_scope;
struct ssx3_grid_object;
struct ssx3_grid_world;
struct ssx3_player_track_data;
struct ssx3_player_world_owner;
struct ssx3_player_script_markers;
/* F8FC0: roles borrows the three real task-associated signed indices. A
 * successful NULL output is an original no-target result, not an error. */
int ssx3_player_script_target(const struct ssx3_player_manager *,const int32_t roles[3],
 int32_t selector,struct ssx3_player **out);
/* F6450: metadata selector 0 means all; 1..21 resolve via F8FC0. */
int ssx3_player_script_target_matches(const struct ssx3_player_manager *,const int32_t roles[3],
 int32_t selector,const struct ssx3_player *,int *matches);
int ssx3_player_script_accept(const struct ssx3_player *,const struct ssx3_character_process *,
 const struct ssx3_game_services_data *,const struct ssx3_player_manager *,const int32_t roles[3],
 const struct ssx3_native_script_scope *,uint32_t command,int *accepted);
/* F9280: the real Player view's +180 position and +220 forward row. */
int ssx3_player_script_target_frame(const struct ssx3_player *,float position[4],float rotation[3]);
/* F7E50: authored group-1 AIPaths spawn for the actual Player selection. */
int ssx3_player_script_spawn_frame(const struct ssx3_player_track_data *,const struct ssx3_player *,
 float position[4],float rotation[3]);
/* F9330 after the actual 1A680 object resolution. offset is the optional
 * real caller vector; its W lane is forced to zero by the source. */
int ssx3_player_script_object_frame(const struct ssx3_grid_object *,const float offset[4],
 float position[4],float rotation[3]);
/* 1A680's kind-3 lookup. The real grid owner serializes the Source operation
 * against slot retirement. A vacant original slot returns NULL. */
int ssx3_player_script_grid_object(const struct ssx3_grid_world *,uint32_t selector,
 struct ssx3_grid_object **out);
/* FA5B0. All owners are the live gameplay/Source borrows. */
int ssx3_player_script_relative_frame(int8_t frame,uint8_t program_mode,const int32_t *course_id,
 const struct ssx3_player_manager *,const int32_t roles[3],const struct ssx3_player_track_data *,
 const struct ssx3_player_script_markers *,const struct ssx3_grid_world *,struct ssx3_player_world_owner *,
 float position[4],float rotation[3]);
#endif
