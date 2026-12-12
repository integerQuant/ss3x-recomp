#ifndef SSX3_NATIVE_GAMEPLAY_WORLD_DRAW_H
#define SSX3_NATIVE_GAMEPLAY_WORLD_DRAW_H
#include <stddef.h>
struct ssx3_native_gameplay_state;
struct ssx3_gameplay_world;
struct ssx3_grid_object;
struct ssx3_renderer_grid_patch;
struct ssx3_grid_curve_instance;
struct ssx3_grid_spatial_marker;
struct ssx3_native_gameplay_world_draw {
 struct ssx3_gameplay_world *world;
 size_t objects_held[2],patches_held[2],curves_held[2],markers_held;
 unsigned active,terrain_detail;
 struct ssx3_grid_object *objects[2][2048];size_t object_count[2];
 struct ssx3_renderer_grid_patch *patches[2][2048];size_t patch_count[2];
 struct ssx3_grid_curve_instance *curves[2][128];size_t curve_count[2];
 struct ssx3_grid_spatial_marker *markers[256];size_t marker_count;
};
int ssx3_native_gameplay_world_draw_begin(struct ssx3_native_gameplay_state *,unsigned,struct ssx3_native_gameplay_world_draw *);
int ssx3_native_gameplay_world_draw_lens(struct ssx3_native_gameplay_state *,unsigned,const struct ssx3_native_gameplay_world_draw *);
int ssx3_native_gameplay_world_draw_terrain(struct ssx3_native_gameplay_state *,const struct ssx3_native_gameplay_world_draw *);
int ssx3_native_gameplay_world_draw_objects(struct ssx3_native_gameplay_state *,const struct ssx3_native_gameplay_world_draw *);
int ssx3_native_gameplay_world_draw_fog(struct ssx3_native_gameplay_state *,const struct ssx3_native_gameplay_world_draw *);
void ssx3_native_gameplay_world_draw_end(struct ssx3_native_gameplay_world_draw *);
struct ssx3_native_game_camera;
int ssx3_native_gameplay_world_draw_begin_camera(struct ssx3_native_gameplay_state *,unsigned,
 const struct ssx3_native_game_camera *,struct ssx3_native_gameplay_world_draw *);
#endif
