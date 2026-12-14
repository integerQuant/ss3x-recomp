#ifndef SSX3_NATIVE_PLAYER_INITIAL_ANIMATION_H
#define SSX3_NATIVE_PLAYER_INITIAL_ANIMATION_H
#include <stdint.h>
struct ssx3_animation_process;
struct ssx3_game_random;
struct ssx3_menu_animation_catalog;
struct ssx3_menu_animation_owner;
struct ssx3_menu_mesh_scene;
struct ssx3_player;
/* Real RiderAnim allocation and its first 20E0B0/20E480 operation. The
 * enclosing Player owns the scene, selection mask and process owners. This
 * operation does not admit the later RiderAnim event callbacks. */
struct ssx3_player_initial_animation {
 struct ssx3_menu_animation_owner *animation;
 struct ssx3_player *player;
 uint32_t selected,result;
};
int ssx3_player_initial_animation_construct(struct ssx3_player_initial_animation *,
 struct ssx3_player *,struct ssx3_menu_mesh_scene *,const float identity[8]);
int ssx3_player_initial_animation_apply(struct ssx3_player_initial_animation *,struct ssx3_animation_process *,
 const struct ssx3_menu_animation_catalog *,struct ssx3_game_random *,
 uint32_t player_selection_mask,const float identity[8]);
/* The same actual 20E0B0 selection without 20E480 evaluation; 39310
 * uses it for its selection 0/1 after resetting RiderAnim. */
int ssx3_player_initial_animation_select(struct ssx3_player_initial_animation *,struct ssx3_animation_process *,
 const struct ssx3_menu_animation_catalog *,struct ssx3_game_random *,uint32_t,uint32_t,const float identity[8]);
/*20E0B0 with its actual restart byte; selection still uses the real RNG. */
int ssx3_player_initial_animation_select_restart(struct ssx3_player_initial_animation *,struct ssx3_animation_process *,
 const struct ssx3_menu_animation_catalog *,struct ssx3_game_random *,uint32_t,uint32_t,uint8_t,const float identity[8]);
/*20DFC0: run the real concrete selection resolver (including its RNG),
 *then return the selected bank clip's actual duration without installing it. */
int ssx3_player_initial_animation_duration(struct ssx3_player_initial_animation *,struct ssx3_animation_process *,
 const struct ssx3_menu_animation_catalog *,struct ssx3_game_random *,uint32_t mask,uint32_t selection,float *duration);
void ssx3_player_initial_animation_close(struct ssx3_player_initial_animation *);
#endif
