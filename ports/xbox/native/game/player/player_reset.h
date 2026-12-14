#ifndef SSX3_NATIVE_PLAYER_RESET_H
#define SSX3_NATIVE_PLAYER_RESET_H
#include <stdint.h>
struct ssx3_player;struct ssx3_player_world_owner;struct ssx3_player_track_data;
struct ssx3_renderer;struct ssx3_render_world;struct ssx3_player_effects_process;
struct ssx3_scene_setting_world;struct ssx3_native_gameplay_state;struct ssx3_player_manager;
struct ssx3_character_process;struct ssx3_game_services_data;struct ssx3_game_mode_selection;
struct ssx3_frontend_map_catalog;struct ssx3_animation_process;struct ssx3_menu_animation_catalog;
struct ssx3_game_random;struct ssx3_course_progress;struct ssx3_surface_properties_cache;
struct ssx3_wscript_process;
struct ssx3_player_step;
/* Shared Player fields written by 25610/264E0, not a second packed Player.
 * A failed native reset is terminal until real destruction; it must not replay
 * preceding geometry, random selection, authored Sound events or WScript work. */
struct ssx3_player_reset_state {
 int failure,cleanup_error;unsigned running,aborting;
 int32_t value_150;float value_154,value_158;int32_t value_15c; /* 169B0 actual Player+15C. */
 uint8_t flag_168;uint32_t value_16c;int32_t value_170;
 float value_36c;uint32_t value_390,value_394;
 float vector_3a0[4];int32_t value_3b4;uint32_t value_3b8;
 float physics_3bc,physics_3c0;
 float vector_430[4],vector_440[4],value_450,value_454; /*29EF0/2ACE0 live accumulators. */
 uint32_t value_4d8,value_4dc,value_5fc,value_600;
 uint8_t flag_608;uint32_t value_60c;float scalar_acc;
};
/* Actual stable owner borrows for one serialized Source operation. Tuning
 * pointers refer to live process cells. PlayerManager owns the game tick. */
struct ssx3_player_reset_services {
 const struct ssx3_player_step *physics_step;uint64_t physics_step_sequence,physics_step_generation;
 struct ssx3_player_world_owner *world;
 struct ssx3_renderer *renderer;const struct ssx3_render_world *render_world;
 const struct ssx3_player_effects_process *effects;
 struct ssx3_scene_setting_world *settings;
 struct ssx3_native_gameplay_state *module;struct ssx3_player_manager *players;
 const struct ssx3_player_track_data *track;
 const struct ssx3_character_process *characters;
 const struct ssx3_game_services_data *service_data;
 const struct ssx3_game_mode_selection *mode;
 const struct ssx3_frontend_map_catalog *courses;
 struct ssx3_animation_process *animations;const struct ssx3_menu_animation_catalog *catalog;
 struct ssx3_game_random *random;struct ssx3_course_progress *course_progress;
 const struct ssx3_surface_properties_cache *surfaces;
 struct ssx3_wscript_process *scripts;
 const float *placement_radius,*special_lift,*contact_extent,*ground_min_factor;
};
int ssx3_player_reset_place(struct ssx3_player *,const struct ssx3_player_reset_services *,
 const float position[4],const float direction[4],float lift,uint32_t animation);
int ssx3_player_reset(struct ssx3_player *,const struct ssx3_player_reset_services *);
/* completed means the native attempt, including any failed Rider launch, has
 * been consumed. The returned error still distinguishes failure from success. */
int ssx3_player_reset_attempt(struct ssx3_player *,const struct ssx3_player_reset_services *,int *completed);
int ssx3_player_restart_event_spawn(struct ssx3_player *,const struct ssx3_player_reset_services *);
int ssx3_player_restart_event_spawn_index(struct ssx3_player *,const struct ssx3_player_reset_services *,int32_t);
int ssx3_player_enter_script_physics(struct ssx3_player *,const struct ssx3_player_reset_services *);
/*20CE0: actual Rider/velocity, effects, optional selected-camera reset and
 * WScript notification. The enclosing reset/recovery owns error continuation. */
int ssx3_player_resume_course(struct ssx3_player *,const struct ssx3_player_reset_services *,int reset_camera);
struct ssx3_sound_cancel_outcome;
int ssx3_player_reset_abort_continue(struct ssx3_player *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_reset_attempt_continue(struct ssx3_player *,const struct ssx3_player_reset_services *,struct ssx3_sound_cancel_outcome *);
#endif
