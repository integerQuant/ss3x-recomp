#ifndef SSX3_NATIVE_PATCH_TILE_ASSET_H
#define SSX3_NATIVE_PATCH_TILE_ASSET_H
#include "scene/spatial/patch.h"
struct ssx3_renderer_grid_normals;
/* Native materialization of the three type-23 resource streams. The actual
 * section owns this tile until all queued readers have retired. */
struct ssx3_patch_tile_asset {
 struct ssx3_patch_tile tile;
 struct ssx3_patch_position *positions;
 struct ssx3_patch_normal_color *normal_colors;
 struct ssx3_patch_texcoord *texcoords;
 /* Exact signed source components for gameplay consumers such as 1C4250.
  * Renderer SNORM conversion remains independently owned above. */
 int16_t (*source_positions)[3],(*source_texcoords)[2];
 uint32_t *source_colors;
 struct ssx3_renderer_grid_normals *related_normals;
 size_t native_leases;
 unsigned owned_heap,retired;
};
enum ssx3_patch_tile_decode_result { SSX3_PATCH_TILE_OK,
 SSX3_PATCH_TILE_INVALID, SSX3_PATCH_TILE_NOMEM };
/* Spans are the actual admitted stream backings. Source positions are three
 * S1 components; the four-byte second stream can be consumed as CMP normal
 * or BGRA color; texture coordinates are two S1 components. */
enum ssx3_patch_tile_decode_result ssx3_patch_tile_decode(
 struct ssx3_patch_tile_asset *,const void *positions,size_t position_bytes,
 const void *normal_color,size_t normal_color_bytes,const void *uv,size_t uv_bytes);
/* Actual native backing leases are not game-visible reference counts. */
int ssx3_patch_tile_retain(struct ssx3_patch_tile_asset *);
int ssx3_patch_tile_release(struct ssx3_patch_tile_asset *);
int ssx3_patch_tile_close(struct ssx3_patch_tile_asset *);
/* The actual asset actor transfers a heap allocation to existing native
 * draw loans; final release disposes it without inventing a GPU completion. */
int ssx3_patch_tile_retire(struct ssx3_patch_tile_asset **);
#endif
