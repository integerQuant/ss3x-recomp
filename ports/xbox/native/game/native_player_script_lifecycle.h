#ifndef SSX3_NATIVE_PLAYER_SCRIPT_LIFECYCLE_H
#define SSX3_NATIVE_PLAYER_SCRIPT_LIFECYCLE_H
#include <stdint.h>
struct ssx3_sound_cancel_outcome;
struct ssx3_player_script;struct ssx3_player;struct ssx3_native_script_scope;struct ssx3_player_track_data;
struct ssx3_player_script_markers;struct ssx3_grid_world;struct ssx3_player_world_owner;
struct ssx3_animation_process;struct ssx3_menu_animation_catalog;struct ssx3_game_random;
struct ssx3_renderer;struct ssx3_player_effects_process;struct ssx3_scene_setting_world;
struct ssx3_game_splash_views;struct ssx3_bolt_catalog;struct ssx3_bolt_equipment;
struct ssx3_native_sound_context;struct ssx3_sound_player_special;struct ssx3_player_reset_services;
/* Real process and gameplay owners admitted for this actual Source call. */
struct ssx3_player_script_lifecycle_inputs {
 const struct ssx3_player_track_data *paths;const struct ssx3_player_script_markers *markers;
 const struct ssx3_grid_world *grid;struct ssx3_player_world_owner *world;const int32_t *course_id;
 struct ssx3_animation_process *animations;const struct ssx3_menu_animation_catalog *catalog;
 struct ssx3_game_random *random;const float *identity,*refinement,*half,*zero;
 struct ssx3_renderer *renderer;const struct ssx3_player_effects_process *effects;
 struct ssx3_scene_setting_world *settings;const struct ssx3_game_splash_views *splash;
 const struct ssx3_bolt_catalog *bolt;const struct ssx3_bolt_equipment *equipment;unsigned equipment_mode;
 struct ssx3_native_sound_context *sound;struct ssx3_sound_player_special *sound_special;
 const struct ssx3_player_reset_services *reset;
};
/* The owner retains these receipts only for a real interrupted leave. */
struct ssx3_player_script_leave {unsigned stage,handle_cursor;int first_error,operation_error;};
int ssx3_player_script_enter(struct ssx3_player_script *,struct ssx3_native_script_scope *,const struct ssx3_player_script_lifecycle_inputs *);
void ssx3_player_script_pose_trace(const char *,struct ssx3_player *,const struct ssx3_native_script_scope *);
int ssx3_player_script_leave_continue(struct ssx3_player_script *,struct ssx3_native_script_scope *,const struct ssx3_player_script_lifecycle_inputs *,struct ssx3_player_script_leave *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_script_leave(struct ssx3_player_script *,struct ssx3_native_script_scope *,const struct ssx3_player_script_lifecycle_inputs *,struct ssx3_player_script_leave *);
#endif
