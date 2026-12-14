#ifndef SSX3_NATIVE_MENU_SCENE_LIFETIME_H
#define SSX3_NATIVE_MENU_SCENE_LIFETIME_H
#include "audio/process/sound_cancel_outcome.h"
#include "frontend/scenes/mesh_scene.h"
#include "services/io/scene_backing.h"
struct ssx3_menu_scene_lifetime;
/* Transfers the complete heap-owned native scene, group/pass arrays and group
 * hierarchy owners on success. Every mesh asset and group source must have an
 * actual scene backing in the caller's admitted source-backing array. */
int ssx3_menu_scene_lifetime_adopt(struct ssx3_menu_scene_lifetime **,
 struct ssx3_menu_mesh_scene *,struct ssx3_renderer *,
 struct ssx3_scene_backing *const *,size_t);
/* The caller holds an already valid strong actor loan while acquiring; a raw
 * pointer alone is not a lifetime. New submissions are refused after stop. A borrow from an
 * already-held command-slot or operation loan remains legal after actor teardown. */
/* Caller holds a strong operation loan before accessing the scene. */
struct ssx3_menu_mesh_scene *ssx3_menu_scene_lifetime_scene(struct ssx3_menu_scene_lifetime *);
int ssx3_menu_scene_lifetime_retain(struct ssx3_menu_scene_lifetime *);
int ssx3_menu_scene_lifetime_retain_existing(struct ssx3_menu_scene_lifetime *);
void ssx3_menu_scene_lifetime_release(struct ssx3_menu_scene_lifetime **);
/* 2095E0 game-visible selector releases run at the actual actor stop. On
 * failure the actor retains its owner and exact current release for retry.
 * Last native owner release closes CPU backing; GPU copies have separate fences. */
int ssx3_menu_scene_lifetime_actor_stop(struct ssx3_menu_scene_lifetime **);
/* A failed, unpublished load has no queue loans. It retains all partial real
 * owners until this source-ordered cleanup succeeds. */
int ssx3_menu_scene_lifetime_dispose_unpublished(struct ssx3_menu_mesh_scene **,
                                                  struct ssx3_renderer *);
int ssx3_menu_scene_lifetime_actor_stop_continue(struct ssx3_menu_scene_lifetime **,struct ssx3_sound_cancel_outcome *);
int ssx3_menu_scene_lifetime_dispose_unpublished_continue(struct ssx3_menu_mesh_scene **,struct ssx3_renderer *,int *,struct ssx3_sound_cancel_outcome *);
#endif
