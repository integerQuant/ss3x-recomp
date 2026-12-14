#include "rendering/renderer_initial_pools.h"
#include "rendering/renderer_resources.h"
#include "rendering/renderer_owner.h"
#include "scene/mesh_secondary_pool.h"
#include "player/presentation/animated_variant_pool.h"
#include "scene/mesh_strip_producer.h"
#include "scene/weather_producer.h"
#include "scene/patch.h"
#include "rendering/occlusion.h"
#include "rendering/geometry_chain_producer.h"
#include "rendering/glyph_producer.h"
#include "player/presentation/animated_points_producer.h"
#include "rendering/indexed_producer.h"
#include "rendering/strip_producer.h"
#include "rendering/line_producer.h"
#include "scene/mesh_producer.h"
#include "rendering/quad_batch_producer.h"
#include "rendering/blit_producer.h"
#include "scene/wrapped_points_producer.h"
#include "rendering/clear_producer.h"
#include "rendering/indexed_grid_producer.h"

/* 1C60A4..1C66E0: source allocation and construction order. Each actual
 * owner is retained for teardown on failure; frame rotation selects cursors. */
int ssx3_renderer_initialize_command_pools(struct ssx3_renderer *r)
{
 if (!r) return 0;
 return ssx3_renderer_geometry_chain_pools_open(r) &&
  ssx3_renderer_glyph_pools_open(r) &&
  ssx3_renderer_weather_pools_open(r) &&
  ssx3_renderer_quad_pools_open(r) &&
  ssx3_renderer_patch_pools_open(r) &&
  ssx3_renderer_occlusion_pools_open(r) &&
  ssx3_renderer_animated_points_pools_open(r) &&
  ssx3_renderer_animated_points_variant_pools_open(r) &&
  ssx3_renderer_mesh_strip_pools_open(r) &&
  ssx3_renderer_indexed_pools_open(r) &&
  ssx3_renderer_strip_pools_open(r) &&
  ssx3_renderer_line_pools_open(r) &&
  ssx3_renderer_mesh_draw_pools_open(r) &&
  ssx3_renderer_mesh_secondary_pools_open(r) &&
  ssx3_renderer_quad_batch_pools_open(r) &&
  ssx3_renderer_blit_pools_open(r) &&
  ssx3_renderer_wrapped_points_pools_open(r) &&
  ssx3_renderer_texture_target_pools_open(r) &&
  ssx3_renderer_default_target_pools_open(r) &&
  ssx3_renderer_clear_pools_open(r) &&
  ssx3_renderer_grid_pools_open(r);
}

/* 1BCDE9 onward releases the palette followed by the command allocations in
 * source order. This operation is not a frame drain or a GPU-completion test. */
int ssx3_renderer_release_palette_and_command_pools(struct ssx3_renderer_owner *owner)
{
 if (!owner || owner->commands.traversal_depth) return 0;
 struct ssx3_renderer *r=&owner->renderer;
 if(r->weather_pools[0])for(unsigned i=0;i<4;i++)if(r->weather_pools[0][i].owned)return 0;
 ssx3_renderer_palette_storage_close(owner);
 ssx3_renderer_geometry_chain_pools_close(r);
 ssx3_renderer_glyph_pools_close(r);
 if(!ssx3_renderer_weather_pools_close(r))return 0;
 ssx3_renderer_quad_pools_close(r);
 ssx3_renderer_patch_pools_close(r);
 ssx3_renderer_occlusion_pools_close(r);
 ssx3_renderer_animated_points_pools_close(r);
 ssx3_renderer_animated_points_variant_pools_close(r);
 ssx3_renderer_mesh_strip_pools_close(r);
 ssx3_renderer_indexed_pools_close(r);
 ssx3_renderer_strip_pools_close(r);
 ssx3_renderer_line_pools_close(r);
 if(!ssx3_renderer_mesh_draw_pools_close(r))return 0;
 if(!ssx3_renderer_mesh_secondary_pools_close(r))return 0;
 ssx3_renderer_quad_batch_pools_close(r);
 ssx3_renderer_blit_pools_close(r);
 ssx3_renderer_wrapped_points_pools_close(r);
 ssx3_renderer_texture_target_pools_close(r);
 ssx3_renderer_default_target_pools_close(r);
 ssx3_renderer_clear_pools_close(r);
 ssx3_renderer_grid_pools_close(r);
 return 1;
}
