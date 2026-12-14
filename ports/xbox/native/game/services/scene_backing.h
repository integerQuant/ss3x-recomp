#ifndef SSX3_NATIVE_SCENE_BACKING_H
#define SSX3_NATIVE_SCENE_BACKING_H
#include <stddef.h>
struct ssx3_scene_backing;
/* One actual allocation is shared by the asset entry and admitted native
 * scene/bank owners. No game-visible reference count is changed. */
struct ssx3_scene_backing *ssx3_scene_backing_create(size_t size);
void *ssx3_scene_backing_data(struct ssx3_scene_backing *);
size_t ssx3_scene_backing_size(const struct ssx3_scene_backing *);
int ssx3_scene_backing_retain(struct ssx3_scene_backing *);
void ssx3_scene_backing_release(struct ssx3_scene_backing **);
#endif
