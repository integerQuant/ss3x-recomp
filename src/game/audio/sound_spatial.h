#ifndef SSX3_NATIVE_SOUND_SPATIAL_H
#define SSX3_NATIVE_SOUND_SPATIAL_H
#include <stdint.h>
struct ssx3_native_game_camera;
struct ssx3_native_game_view_layout;
struct ssx3_sound_context;
struct ssx3_native_gameplay_state;
struct ssx3_player;
struct ssx3_player_manager;
/*10BFF0: real manager arrays, rank selection, local-human identity search,
 * first-enabled selection and actual Human0 during Replay. NULL is an
 * original no-player result, distinct from a native admission failure. */
int ssx3_sound_select_player(const struct ssx3_player_manager *,int32_t replay_state,
 int32_t index,struct ssx3_player **);
/* 109B70 and FE980: camera is the actual GameView selected by this monitor's
 * viewport; position is its live admitted Sound attachment vector. mode is
 * Sound +5E60, the existing native constructor_mode. */
int ssx3_sound_spatial_distance(const struct ssx3_native_game_camera *,
 const float position[4],int32_t mode,uint8_t two_player_pan,int32_t two_player_side,
 uint16_t *pan,uint16_t *tilt,float *distance);
/* FE980 at real monitor admission: frame data and viewport are the actual
 * Sound context; views is the actual GameModule +84 owner. */
int ssx3_sound_spatial_initial(const struct ssx3_native_game_view_layout *,
 const struct ssx3_sound_context *,int32_t frame,int32_t mode,float *distance);
/* 10C690/10C5E0: gameplay and views are the actual GameModule and its +84
 * owner; a NULL gameplay pointer is the original frontend branch. */
int ssx3_sound_player_viewport(const struct ssx3_native_gameplay_state *,
 const struct ssx3_native_game_view_layout *,const struct ssx3_player *,int32_t *viewport);
/* 10C5E0 chooses from the actual live position without the Player-specific
 * 10C690 class shortcut; 10C950 speech uses this direct variant. */
int ssx3_sound_position_viewport(const struct ssx3_native_gameplay_state *,
 const struct ssx3_native_game_view_layout *,const float position[4],int32_t *viewport);
/* FDF30: actual volume falloff from an admitted distance and radius. */
int32_t ssx3_sound_spatial_volume(int32_t volume,float distance,float radius);
/* FDFD0: actual radial velocity factor. */
float ssx3_sound_spatial_velocity_factor(float delta,float elapsed);
#endif
