#ifndef SSX3_NATIVE_RENDERER_GRID_CACHE_H
#define SSX3_NATIVE_RENDERER_GRID_CACHE_H
#include "rendering/renderer/internal.h"
#include "rendering/commands/geometry_caller.h"
#include "scene/spatial/spatial_query.h"
#include <stddef.h>
#include <stdint.h>
#include <stdatomic.h>

struct ssx3_renderer_grid_cache_entry;
struct ssx3_renderer_grid_normals;
struct ssx3_renderer_grid_patch;
struct ssx3_render_world;
struct ssx3_renderer_grid_category {
 struct ssx3_renderer_grid_cache_entry **entries;
 size_t count;
 unsigned admitted;
};
struct ssx3_renderer_grid_cache_entry {
 struct ssx3_renderer_grid_cache_entry *previous,*next;
 struct ssx3_native_grid_range range;
 uint32_t asset_key;
 int16_t texture_selector[3];
 size_t queued_readers;
 uint64_t profile_submission;
 float edge_min_x[4];
};
struct ssx3_renderer_grid_cache {
 struct ssx3_native_stream vertices;
 struct ssx3_renderer_grid_cache_entry *entries;
 size_t entry_count;
 struct ssx3_renderer_grid_cache_entry ring;
 struct ssx3_renderer_grid_category category[64];
 const float (*normal_table)[3];
 size_t normal_count;
 struct ssx3_renderer_grid_normals *normal_owner;
 uint16_t *indices;
 size_t index_count;
 size_t index_offset[16],index_length[16];
 struct ssx3_native_grid_lod lods[16];
 struct ssx3_native_grid_geometry geometry;
 struct ssx3_native_geometry_entry *queue_entries;
 size_t queue_capacity;
 struct ssx3_native_geometry_group group;
 float fade_input,distance_limit;
 struct ssx3_render_world *world;
 size_t queued_readers;
 uint64_t profile_submission;
};
/* Source/renderer actor serializes admission and root retirement. */
int ssx3_renderer_grid_cache_retain_reader(struct ssx3_renderer_grid_cache *,struct ssx3_renderer_grid_cache_entry *);
void ssx3_renderer_grid_cache_release_reader(struct ssx3_renderer_grid_cache *,struct ssx3_renderer_grid_cache_entry *);
int ssx3_renderer_grid_cache_key_has_readers(const struct ssx3_renderer_grid_cache *,uint32_t);

/* Source actor owns the initially zeroed cache. The process's live configured slot count is
 * admitted once; current title initialization supplies 1500. The caller
 * must retain partial allocations on failure and close them after readers. */
int ssx3_renderer_grid_cache_open(struct ssx3_renderer_grid_cache *,size_t slots);
/* 1B79D0 publishes the real group before 1B8CC0 allocates its backing.
 * This storage operation does not qualify the still-unconverted miss path. */
int ssx3_renderer_grid_cache_publish_storage(struct ssx3_renderer_grid_cache *,
 struct ssx3_render_world *,size_t slots);
void ssx3_renderer_grid_cache_unpublish(struct ssx3_renderer_grid_cache *,
 struct ssx3_render_world *);
/* 1B80F0 clears category associations and reinitializes the same owned
 * stream/index cache. Queued CPU readers must already have been joined. */
int ssx3_renderer_grid_cache_reset(struct ssx3_renderer_grid_cache *);
/* Renderer +1AC's 1B9AC2 manager reset. Source's four empty SDK stream
 * wrappers have no native draw consumer; the real cache reset remains. */
int ssx3_renderer_reset_grid_cache(struct ssx3_renderer *);
int ssx3_renderer_grid_scene_release(struct ssx3_renderer *);
int ssx3_renderer_grid_cache_close(struct ssx3_renderer_grid_cache *);
/* 1B8220: count comes from the admitted live scene category metadata. */
int ssx3_renderer_grid_category_open(struct ssx3_renderer_grid_cache *,unsigned category,size_t count,
 const float (*normal_table)[3],size_t normal_count);
int ssx3_renderer_grid_category_has_readers(const struct ssx3_renderer_grid_cache *,unsigned);
/* 1B8300: invalidate this category's cached associations before its release. */
int ssx3_renderer_grid_category_close(struct ssx3_renderer_grid_cache *,unsigned category);
/* 1B8B90 cache-hit path. Misses require the real 1B86C0/1B7F40 scene
 * geometry generation and are deliberately reported to the caller. */
struct ssx3_renderer_grid_cache_entry *ssx3_renderer_grid_cache_find(
 struct ssx3_renderer_grid_cache *,uint32_t key);
/* 1B83C0 reads the current mapping without promoting its LRU entry. */
int ssx3_renderer_grid_cache_lookup(const struct ssx3_renderer_grid_cache *,uint32_t key,int32_t *first_vertex);
/* 1B83A0 selects this manager's real stream and index backing for renderer
 * grid consumers. The Source actor joins queued readers before unbinding or
 * destroying the cache. */
int ssx3_renderer_grid_cache_bind(struct ssx3_renderer_grid_cache *,struct ssx3_renderer *);
void ssx3_renderer_grid_cache_unbind(struct ssx3_renderer_grid_cache *,struct ssx3_renderer *);
/* 1B85B0 publishes one real group entry after its state snapshot and fade
 * conversion. `mask` is the original four-byte object classification. */
int ssx3_renderer_grid_enqueue(struct ssx3_renderer_grid_cache *,struct ssx3_renderer *,
 struct ssx3_renderer_grid_patch *,uint32_t mask);
void ssx3_renderer_grid_set_fade(struct ssx3_renderer_grid_cache *,float);
/* The real 1B86C0 consumer prepares its process-owned cubic basis lazily. */
void ssx3_renderer_grid_prepare_basis(struct ssx3_render_world *);
/* Position part of 1B86C0; the actual decoded scene patch owns the four
 * admitted coefficient matrices. Normals and UV generation are separate
 * source operations and must complete before publishing a cache miss. */
void ssx3_renderer_grid_evaluate_positions(struct ssx3_render_world *,
 void *destination,const float coefficients[4][4][4]);
/* Optional normal table from the live category. Its owner admits all signed
 * indices against the table before this operation; NULL preserves prior data. */
void ssx3_renderer_grid_copy_normals(void *destination,
 const int16_t normal_indices[8][8],const float (*normals)[3]);
struct ssx3_renderer_grid_patch_uv {
 float lightmap_origin[2],lightmap_extent[2];
 /* Source order: top-left, bottom-left, top-right, bottom-right. */
 float corner[4][2];
};
struct ssx3_renderer_grid_patch {
 /* Native geometry dispatch borrows this base pointer; keep it first. */
 struct ssx3_native_geometry_object geometry;
 struct ssx3_scene_spatial_item spatial;
 unsigned spatial_registered;
 _Atomic size_t native_references;
 unsigned actor_stopped;
 uint32_t resource_key;
 uint8_t surface_category;
 int16_t surface_index;
 int16_t texture_selector[3];
 float coefficients[4][4][4];
 float draw_sphere[4],draw_detail[12];
 int16_t normal_indices[8][8];
 unsigned has_normal_indices;
 struct ssx3_renderer_grid_patch_uv uv;
 struct ssx3_world_placement_hint *placement_hints;
 struct ssx3_player_intersect_hint *player_intersect_hints;
};
/* The actual XDB resource owner supplies the admitted serialized patch.
 * Native fields retain no packed or serialized pointers. */
int ssx3_renderer_grid_patch_create(struct ssx3_renderer_grid_patch **,
 const void *bytes,size_t size,uint16_t world_texture_base);
/* The Source actor admits new submissions before stop; an already-owned slot
 * can still borrow its object through actual consumption after stop. */
int ssx3_renderer_grid_patch_retain_new(struct ssx3_renderer_grid_patch *);
int ssx3_renderer_grid_patch_retain_existing(struct ssx3_renderer_grid_patch *);
void ssx3_renderer_grid_patch_stop(struct ssx3_renderer_grid_patch *);
void ssx3_renderer_grid_patch_release(struct ssx3_renderer_grid_patch **);
/* 1B8B90: the live category and actual decoded patch must be owned for this
 * synchronous operation. Queue readers retain the cache's backing. */
struct ssx3_renderer_grid_cache_entry *ssx3_renderer_grid_cache_resolve(
 struct ssx3_renderer_grid_cache *,uint32_t key,
 const struct ssx3_renderer_grid_patch *,const int16_t texture_selector[3]);
/* 1B7F40/1B7E00 operate on the already admitted 64-vertex backing. */
void ssx3_renderer_grid_generate_uv(void *destination,const struct ssx3_renderer_grid_patch_uv *);
#endif
