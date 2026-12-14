#ifndef SSX3_NATIVE_PLAYER_SCRIPT_MOTION_H
#define SSX3_NATIVE_PLAYER_SCRIPT_MOTION_H
#include <stdint.h>
struct ssx3_player_script;struct ssx3_native_script_scope;struct ssx3_animation_process;
struct ssx3_menu_animation_catalog;struct ssx3_game_random;struct ssx3_game_mode_selection;
struct ssx3_render_world;struct ssx3_native_sound_context;
/* Operation-scoped borrows from the real process, Player and GameModule.
 * They must outlive this synchronous Source callback. */
struct ssx3_player_script_motion_inputs {
 struct ssx3_animation_process *animations;
 const struct ssx3_menu_animation_catalog *catalog;
 struct ssx3_game_random *random;
 const struct ssx3_game_mode_selection *mode;
 const struct ssx3_render_world *world;
 const float *identity,*origin,*zero,*axis,*refinement,*half;
 struct ssx3_native_sound_context *sound;
};
int ssx3_player_script_finish(struct ssx3_player_script *,struct ssx3_native_script_scope *,
 float time,float elapsed,uint32_t changed,const struct ssx3_player_script_motion_inputs *);
#endif
