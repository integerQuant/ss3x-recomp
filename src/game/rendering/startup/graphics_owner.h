#ifndef SSX3_NATIVE_GRAPHICS_OWNER_H
#define SSX3_NATIVE_GRAPHICS_OWNER_H
#include "rendering/renderer/internal.h"
#include "startup/graphics.h"
#include "rendering/textures/image_call.h"
#include "rendering/renderer/clear.h"
#include "rendering/scene/fog.h"
#include "rendering/frames/frame_packet.h"

#define SSX3_GRAPHICS_TEX_CACHE_SIZE 512u
struct ssx3_shadow_target {
    struct ssx3_native_texture *texture;
    struct ssx3_native_surface *surface;
    uint32_t width,height,samples;
};
struct ssx3_graphics_tex_cache_entry {
    struct ssx3_native_texture *texture;
    uint32_t bind_refs;
    uint64_t last_used;
};
/* One native graphics owner is created with the live producer endpoint. The
 * renderer publishes semantic state here; each submitted draw snapshots it. */
struct ssx3_graphics {
    ssx3_startup_native_graphics_producer *producer;
    void *live_targets_context;
    struct ssx3_native_raster raster;
    int32_t viewport[4];
    uint32_t target_width, target_height, target_samples;
    uint32_t default_width,default_height;
    unsigned live_attach_stage;
    struct ssx3_native_surface *live_front_check;
    uint32_t default_scale;
    float min_depth, max_depth;
    uint8_t fog_rgba[4];
    struct ssx3_native_fog_uniforms fog_state;
    struct ssx3_native_texture *bound_texture[4], *pending_texture, *retired_texture;
    struct ssx3_graphics_tex_cache_entry tex_cache[SSX3_GRAPHICS_TEX_CACHE_SIZE];
    uint64_t tex_cache_clock;
    unsigned tex_cache_count;
    uint64_t profile_flush_batches,profile_flush_packets,profile_flush_reason[5],profile_mixed_batches,profile_overlapped_batches,profile_tail_packets,profile_async_clears,profile_joined_shadows,profile_recorded_tails,profile_tail_fence_pending,profile_glyph_joins;
    uint64_t profile_cache_hits,profile_cache_misses,profile_cache_evictions;
    unsigned profile_cache_max;
    struct {
        unsigned mesh,shadow,grid,patch,projected,billboards,animated,points;
        unsigned grid_rejected,grid_occluded,grid_selected,grid_outside,grid_repeated,grid_misses;
        unsigned patch_prepasses,patch_shadows;
        uint64_t patch_vertices,patch_skipped;
        uint64_t vertices,skipped;
    } frame_geometry;
    struct ssx3_native_surface *color_target, *depth_target;
    struct ssx3_native_surface *readback_surface,*copy_destination;
    struct ssx3_vk_transfer readback_transfer;
    struct ssx3_native_surface *pending_color, *pending_depth, *retired_color, *retired_depth;
    unsigned clear_active;
    /* Outcome of the current real cleanup pass, not a gameplay reset. */
    unsigned cleanup_active,cleanup_retryable;
    struct ssx3_native_image_clear clear_work;
    struct {
        struct ssx3_native_grid_geometry *geometry;
        struct ssx3_native_stream *stream;
        uint32_t byte_offset;
        enum ssx3_grid_material material;
        float projected_uv_rows[2][4];
    } grid_binding;
    struct ssx3_native_surface *draw_color_hold, *draw_depth_hold;
    struct ssx3_native_texture *draw_texture_hold[3];
    unsigned draw_active;
    unsigned aa_active,aa_cached;
    struct ssx3_native_frame_packet *packets[SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT];
    struct ssx3_native_frame_packet_arena packet_arena;
    unsigned packet_count,packet_submitted,packet_active,packet_flushing,frame_bound;
    unsigned target_batch_clear,shadow_target;
    struct ssx3_native_texture *target_texture;
    struct ssx3_native_surface *saved_color,*saved_depth;
    uint32_t saved_width,saved_height,saved_samples;
    struct ssx3_shadow_target shadow_targets[SSX3_VK_SHADOW_PASS_LIMIT],queued_targets[SSX3_VK_SHADOW_PASS_LIMIT];
    unsigned shadow_target_count,prefix_count;
    struct ssx3_game_query_slot *prefix_queries[SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT];
    uint64_t profile_target_hits,profile_prefixes,profile_prefix_packets,profile_prefix_following;
    uint64_t prefix_start_ns,profile_prefix_work_ns,profile_prefix_close_ns;
    struct ssx3_native_shadow_pass shadows[SSX3_VK_SHADOW_PASS_LIMIT];
    const struct ssx3_vk_runtime_draw_request *shadow_requests[SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT];
    unsigned shadow_count,shadow_draws;
    uint64_t profile_shadow_batches,profile_shadow_passes,profile_repeated_targets;
    ssx3_native_graphics_clear packet_clear;
    uint64_t profile_batch_clears;
    struct ssx3_native_render_frame_version *frame_candidate;
    struct ssx3_native_surface *packet_color,*packet_depth;
    struct ssx3_native_texture *packet_draw_textures[SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT][3];
    const struct ssx3_vk_runtime_draw_request *packet_requests[SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT];
    struct ssx3_game_query_slot *packet_visibility_slots[SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT];
    struct ssx3_native_batch_visibility packet_visibility_results[SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT];
    unsigned display_reset_active;
    unsigned present_active;
    unsigned visibility_available;
    uint64_t visibility_samples;
    struct ssx3_vk_error first_image_failure;
    ssx3_native_graphics_outcome first_failure;
    unsigned failed;
    unsigned lighting_mode_ready,lighting_mode,lighting_stats_emitted;
    uint32_t vrs_single_sample_mask;
    uint8_t patch_beam_ineligible_reason;
    uint64_t lighting_variant_counts[6];
    uint64_t lighting_rate_2x2_count;
    uint64_t lighting_fallback_counts[13];

};
void ssx3_graphics_profile_snapshot(struct ssx3_graphics *,const struct ssx3_renderer *,uint32_t);
void ssx3_graphics_update_fog(struct ssx3_graphics *,const struct ssx3_native_fog_input *);
int ssx3_graphics_retry_cleanup(struct ssx3_graphics *);
int ssx3_graphics_clear_texture_bindings(struct ssx3_graphics *);
int ssx3_graphics_evict_cached_texture(struct ssx3_graphics *,struct ssx3_native_texture *);
int ssx3_renderer_bind_texture_target(struct ssx3_renderer *, struct ssx3_native_texture *);
/* Each named input identifies an existing bound texture stage; unused inputs
 * are omitted by count. The leases survive until actual draw close. */
struct ssx3_graphics_material_inputs {
    unsigned count;
    unsigned stage[3]; /* base, lightmap, reflection */
};
int ssx3_renderer_grid_material_inputs(enum ssx3_grid_material, struct ssx3_graphics_material_inputs *);
int ssx3_graphics_flush(struct ssx3_graphics *);
int ssx3_graphics_submit_early(struct ssx3_graphics *);
int ssx3_graphics_antialias(struct ssx3_graphics *,unsigned,unsigned,const uint32_t [4]);
int ssx3_graphics_antialias_dispose(struct ssx3_graphics *);
int ssx3_graphics_readback_color(struct ssx3_graphics *,struct ssx3_native_surface *,void *,size_t);
int ssx3_graphics_copy_color(struct ssx3_graphics *,struct ssx3_native_surface *,struct ssx3_native_surface *);
int ssx3_graphics_frame_capture_begin(struct ssx3_graphics *);
int ssx3_graphics_queue_draw(struct ssx3_graphics *,const struct ssx3_vk_runtime_draw_request *,const struct ssx3_graphics_material_inputs *);
int ssx3_graphics_resolve_query(struct ssx3_graphics *,const struct ssx3_game_query_slot *);
int ssx3_graphics_queue_occlusion(struct ssx3_graphics *,const struct ssx3_vk_runtime_draw_request *,struct ssx3_game_query_slot *);
int ssx3_graphics_draw_begin_material(struct ssx3_graphics *, const struct ssx3_vk_runtime_draw_request *, const struct ssx3_graphics_material_inputs *);
int ssx3_graphics_draw_begin(struct ssx3_graphics *, const struct ssx3_vk_runtime_draw_request *, unsigned);
int ssx3_graphics_draw_resume(struct ssx3_graphics *);
int ssx3_graphics_draw_close(struct ssx3_graphics *);
int ssx3_graphics_clear_finish(struct ssx3_graphics *);
int ssx3_graphics_clear_dispose(struct ssx3_graphics *);
int ssx3_graphics_forget_target_texture(struct ssx3_graphics *,struct ssx3_native_texture *);
#endif
