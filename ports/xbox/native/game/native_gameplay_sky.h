#ifndef SSX3_NATIVE_GAMEPLAY_SKY_H
#define SSX3_NATIVE_GAMEPLAY_SKY_H
#include <stdint.h>
struct ssx3_native_gameplay_state;
struct ssx3_patch_source_world;
/* The actual GameModule+14 child, not a descriptor or a synthetic load state. */
int ssx3_native_gameplay_open_sky(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_select_sky(struct ssx3_native_gameplay_state *,int32_t category);
int ssx3_native_gameplay_draw_sky(struct ssx3_native_gameplay_state *,struct ssx3_patch_source_world *);
int ssx3_native_gameplay_close_sky(struct ssx3_native_gameplay_state *);
struct ssx3_native_game_camera;
int ssx3_native_gameplay_draw_sky_camera(struct ssx3_native_gameplay_state *,struct ssx3_patch_source_world *,
 const struct ssx3_native_game_camera *);
#endif
