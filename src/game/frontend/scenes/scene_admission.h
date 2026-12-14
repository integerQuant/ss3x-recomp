#ifndef SSX3_NATIVE_MENU_SCENE_ADMISSION_H
#define SSX3_NATIVE_MENU_SCENE_ADMISSION_H
#include "frontend/scenes/mesh_scene.h"
/* Establishes native backing ranges once, before any 20A200 mutation. It
 * rejects cross-kind aliases and unsupported partial overlap, then calls the
 * real four-pass loader. It does not establish the separate scene actor or
 * queued-reader lifetime, and does not admit unconverted auxiliary consumers. */
enum ssx3_menu_mesh_scene_result ssx3_menu_mesh_scene_load_admitted(
    struct ssx3_menu_mesh_scene *,struct ssx3_renderer *,
    struct ssx3_texture_registry *,const int32_t environment[10],const float zero_vector[4],
    struct ssx3_texture_load_outcome *,int32_t *partial_texture);
#endif
