#ifndef SSX3_NATIVE_GAME_VIEW_LAYOUT_H
#define SSX3_NATIVE_GAME_VIEW_LAYOUT_H
#include <stdint.h>
struct ssx3_native_game_camera;struct ssx3_grid_sections;struct ssx3_renderer;
struct ssx3_game_view_chase_controller;
struct ssx3_game_view;struct ssx3_native_gameplay_state;struct ssx3_gameplay_world;
/* Actual GameViewMan-owned layout and native camera identities. */
struct ssx3_native_game_view_layout {
 struct ssx3_native_game_camera *cameras[2];
 uint32_t camera_count,active_count,current_view;
 int32_t previous_mode;
 float viewport[2][4];
 struct ssx3_game_view_chase_controller *controllers[2];
 /* CA500/C9AC0 outer owner. The layout-only component initializer above
  * does not create these children or claim GameViewMan construction. */
 struct ssx3_game_view *owned_views[2];
 struct ssx3_native_gameplay_state *game;
 struct ssx3_gameplay_world *world;
 int construction_error;
 unsigned closing;
};
int ssx3_native_game_view_layout_initialize(struct ssx3_native_game_view_layout *,struct ssx3_renderer *,struct ssx3_native_game_camera *,struct ssx3_native_game_camera *,unsigned count);
int ssx3_native_game_view_layout_update(struct ssx3_native_game_view_layout *,struct ssx3_renderer *,struct ssx3_grid_sections *,int32_t mode,int32_t state,unsigned second_camera_index);
int ssx3_game_view_layout_stream_update(struct ssx3_native_game_view_layout *);
int ssx3_game_view_layout_stream_ready(const struct ssx3_native_game_view_layout *,int *);
#endif
