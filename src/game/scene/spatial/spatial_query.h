#ifndef SSX3_NATIVE_SCENE_SPATIAL_QUERY_H
#define SSX3_NATIVE_SCENE_SPATIAL_QUERY_H
#include "scene/spatial/spatial_classify.h"
#include <stddef.h>
/* Nodes and linked items are owned by the actual scene. Their lifetime and
 * sufficient destination capacity are established before entering the query. */
/* An allocation-owning scene resource may be retained by a real cached
 * query. Source owns these references; no per-access observer is involved. */
struct ssx3_scene_spatial_lifetime {size_t references;void (*destroy)(void *);void *owner;};
static inline int ssx3_scene_spatial_lifetime_retain(struct ssx3_scene_spatial_lifetime *life)
{if(!life)return 1;if(!life->references||life->references==SIZE_MAX)return 0;++life->references;return 1;}
static inline void ssx3_scene_spatial_lifetime_release(struct ssx3_scene_spatial_lifetime *life)
{if(life&&!--life->references)life->destroy(life->owner);}
struct ssx3_scene_spatial_item {
 struct ssx3_scene_spatial_item *next;
 struct ssx3_scene_spatial_item *previous;
 uint32_t kind;
 struct ssx3_scene_spatial_lifetime *lifetime;
};
struct ssx3_scene_spatial_node {
 struct ssx3_scene_spatial_node *children[8];
 struct ssx3_scene_spatial_item *items[3];
};
struct ssx3_scene_spatial_output {
 struct ssx3_scene_spatial_item **items;
 uint32_t count;
};
struct ssx3_scene_spatial_root {
 struct ssx3_scene_spatial_cell cell;
 struct ssx3_scene_spatial_node *node;
};
void ssx3_scene_spatial_query_roots(struct ssx3_scene_spatial_output *,
 const struct ssx3_scene_spatial_root roots[8],const struct ssx3_scene_spatial_box *);
void ssx3_scene_spatial_collect(struct ssx3_scene_spatial_output *,
 const struct ssx3_scene_spatial_node *);
void ssx3_scene_spatial_query_partial(struct ssx3_scene_spatial_output *,
 const struct ssx3_scene_spatial_node *,const struct ssx3_scene_spatial_cell *,
 const struct ssx3_scene_spatial_box *);
/* 6B170/6B1D0 own the real intrusive item and its actual 3-kind tree. The
 * Source actor serializes insertion, query, removal and resource teardown. */
int ssx3_scene_spatial_insert(struct ssx3_scene_spatial_root roots[8],
 struct ssx3_scene_spatial_item *,unsigned kind,const struct ssx3_scene_spatial_box *);
int ssx3_scene_spatial_remove(struct ssx3_scene_spatial_root roots[8],
 struct ssx3_scene_spatial_item *,unsigned kind,const struct ssx3_scene_spatial_box *);
/* 1F81C0: same source cell preserves list order. On relocation the
 * operation reports failure after removal if native allocation fails. */
int ssx3_scene_spatial_move(struct ssx3_scene_spatial_root roots[8],
 struct ssx3_scene_spatial_item *,unsigned kind,const struct ssx3_scene_spatial_box *old_box,
 const struct ssx3_scene_spatial_box *new_box,int *removed);
#endif
