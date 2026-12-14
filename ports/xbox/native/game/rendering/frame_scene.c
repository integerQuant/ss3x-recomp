#include "rendering/renderer_owner.h"
#include "rendering/renderer_grid_scene.h"
#include <stddef.h>

/* The concrete process manager is selected before the frame lock. The scene
 * actor owns its live category array; an empty queue does not consult it. */
int ssx3_renderer_frame_scene_prepare(struct ssx3_renderer *r)
{
 if(!r||!r->owner||!r->owner->world||!r->owner->world->geometry_group)return 0;
 struct ssx3_renderer_owner *owner=r->owner;
 struct ssx3_renderer_grid_cache *cache=(void *)((unsigned char *)owner->world->geometry_group-
  offsetof(struct ssx3_renderer_grid_cache,group));
 return ssx3_renderer_grid_scene_submit(cache,owner->world->grid_scene,r,&owner->commands);
}
