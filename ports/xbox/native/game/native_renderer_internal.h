#ifndef SSX3_NATIVE_RENDERER_INTERNAL_H
#define SSX3_NATIVE_RENDERER_INTERNAL_H
#include "native_renderer.h"
#include "native_renderer_numeric.h"
#include "native_command_order.h"
#include "native_animated_points.h"
#include "native_mesh_owner.h"
#include "native_mesh_part_palette.h"
#include <stddef.h>

/* The command banks and matrix owners will be embedded here when their
 * native definitions are joined. This private draft is not wired to runtime. */
struct ssx3_quad_command {
    struct ssx3_command base;
    uint32_t first_vertex;
};
struct ssx3_glyph_command {
    struct ssx3_command base;
    struct ssx3_glyph_command *next;
    uint16_t mode;
    int16_t first_vertex;
};
extern const struct ssx3_command_ops ssx3_quad_command_ops;
extern const struct ssx3_command_ops ssx3_glyph_command_ops;
struct ssx3_strip_chain_command {
    struct ssx3_command base;
    struct ssx3_strip_chain_command *next;
    uint16_t count;
    uint16_t source_flags;
    uint32_t first_vertex;
    float scale;
};
extern const struct ssx3_command_ops ssx3_strip_chain_command_ops;
struct ssx3_line_command {
    struct ssx3_command base;
    struct ssx3_line_command *next;
    uint32_t vertex_count, first_vertex;
};
extern const struct ssx3_command_ops ssx3_line_command_ops;
/* Each wrapper names real CPU backing maintained by its resource owner.
 * Queued commands retain the owner until the renderer copies the bytes. */
struct ssx3_native_buffer { struct ssx3_native_stream *backing; };
struct ssx3_native_buffer_group { struct ssx3_native_buffer slots[3]; unsigned owned; };
struct ssx3_mesh_strip_instance {
    float uv_offset[4], intermediate_rows[16], final_rows[16];
    struct ssx3_native_stream backing;
    struct ssx3_native_buffer wrapper;
};
struct ssx3_buffer_slice {
    struct ssx3_native_buffer *buffer;
    size_t offset, length;
};
struct ssx3_indexed_strip_command {
    struct ssx3_command base;
    uint32_t index_count;
    /* The existing native arena/operation owns this backing until the actual
     * index copy. Admission establishes the direct view and byte range; this
     * field adds no game-visible retain or reference count. */
    struct ssx3_native_buffer *index_owner;
    const uint16_t *indices;
    struct ssx3_buffer_slice streams[3];
    float scale;
};
extern const struct ssx3_command_ops ssx3_indexed_strip_command_ops;
enum { SSX3_MESH_STRIP_SAMPLE_CAPACITY=40 };
struct ssx3_mesh_strip_command {
    struct ssx3_command base;
    uint32_t index_count;
    const uint16_t *indices;
    struct ssx3_native_buffer *index_owner;
    uint32_t primary_group;
    int32_t primary_selection;
    uint32_t sample_count;
    float sample[SSX3_MESH_STRIP_SAMPLE_CAPACITY][3];
    struct ssx3_buffer_slice secondary;
};
extern const struct ssx3_command_ops ssx3_mesh_strip_command_ops;
int ssx3_renderer_submit_screen_quad(struct ssx3_renderer *,uint32_t);
int ssx3_renderer_submit_indexed_strip(struct ssx3_renderer *,const struct ssx3_indexed_strip_command *);
int ssx3_renderer_submit_mesh_strip(struct ssx3_renderer *,const struct ssx3_mesh_strip_command *);
/* 1CC7C0 reads these values directly from its queued command. */
struct ssx3_quad_batch_command {
    struct ssx3_command base;
    float first_w, first_xyz[3], first_position_w;
    float second_w, second_xyz[3];
};
extern const struct ssx3_command_ops ssx3_quad_batch_command_ops;
struct ssx3_fullscreen_blit_vertex { float x,y,u,v; };
void ssx3_native_fullscreen_blit_vertices(struct ssx3_fullscreen_blit_vertex[4],
                                          int32_t width,int32_t height);
struct ssx3_fullscreen_blit_command {
    struct ssx3_command base;
    struct ssx3_game_texture *target;
    uint32_t target_selector;
};
extern const struct ssx3_command_ops ssx3_fullscreen_blit_command_ops;
int ssx3_renderer_submit_capture_blit(struct ssx3_renderer *,
                                      const struct ssx3_fullscreen_blit_vertex[4]);
/* Wrapped point-sprite command owns the caller's captured values. Its
 * position stream is renderer-owned and resolved at execution. */
struct ssx3_wrapped_points_command {
    struct ssx3_command base;
    float offset[4], color[4];
    uint32_t point_count, first_word;
    float lower_bound_size[4], upper_bound[4];
    float local_transform[16];
};
extern const struct ssx3_command_ops ssx3_wrapped_points_command_ops;
int ssx3_renderer_bind_wrapped_points(struct ssx3_renderer *,
                                       const struct ssx3_wrapped_points_command *);
int ssx3_renderer_unbind_wrapped_points(struct ssx3_renderer *);
int ssx3_renderer_draw_wrapped_points(struct ssx3_renderer *,
                                       const struct ssx3_wrapped_points_command *);
/* Mutable particle-effect parameters are owned by the queued command. */
struct ssx3_animated_points_command {
    struct ssx3_command base;
    uint16_t point_count;
    struct ssx3_animated_point_effect effect;
    float motion_origin[4], target_origin[4], color_origin[3], color_alpha_scale;
    uint32_t first_word;
};
extern const struct ssx3_command_ops ssx3_animated_points_command_ops;
int ssx3_renderer_bind_animated_points(struct ssx3_renderer *, const struct ssx3_animated_points_command *);
int ssx3_renderer_draw_animated_points(struct ssx3_renderer *, const struct ssx3_animated_points_command *, float color_alpha);
int ssx3_renderer_unbind_animated_points(struct ssx3_renderer *);
struct ssx3_native_animated_tracks;
struct ssx3_animated_points_variant_command {
    struct ssx3_command base;
    struct ssx3_command *next;
    uint32_t point_count;
    uint8_t track_variant; /* Source +0xD60 selects the paired effect program. */
    struct ssx3_animated_point_effect effect;
    float motion_origin[4], target_origin[4], color_origin[3], color_alpha_scale;
    uint32_t first_word;
    struct ssx3_native_animated_tracks *tracks;
};
extern const struct ssx3_command_ops ssx3_animated_points_variant_command_ops;
int ssx3_renderer_prepare_animated_points_variant(struct ssx3_renderer *, const struct ssx3_animated_points_variant_command *);
int ssx3_renderer_bind_animated_points_variant(struct ssx3_renderer *, const struct ssx3_animated_points_variant_command *, float color_alpha);
int ssx3_renderer_draw_animated_points_variant(struct ssx3_renderer *, const struct ssx3_animated_points_variant_command *, float color_alpha);
int ssx3_renderer_unbind_animated_points_variant(struct ssx3_renderer *);
/* 1C0660 captures lighting and camera-dependent values, while mesh and
 * palette resources remain the native live owners through execution. */
struct ssx3_mesh_morph_snapshot;
struct ssx3_mesh_draw_command {
    struct ssx3_command base;
    struct ssx3_menu_scene_lifetime *scene_owner;
    struct ssx3_native_mesh *mesh;
    struct ssx3_mesh_morph_snapshot *morph_snapshot;
    uint32_t part_index;
    float camera_relative[4],viewport[4];
    uint32_t render_parameters[4];
    uint8_t effect_mode;
    uint32_t material_selector,palette_selector;
    struct ssx3_mesh_part_palette part_palette;
    struct ssx3_quadratic_lighting lighting;
};
extern const struct ssx3_command_ops ssx3_mesh_draw_command_ops;
struct ssx3_vk_runtime_draw_request;
int ssx3_renderer_draw_request(struct ssx3_renderer *,struct ssx3_vk_runtime_draw_request *);
float ssx3_renderer_current_effect_density(const struct ssx3_renderer *);
int ssx3_renderer_submit_mesh(struct ssx3_renderer *,const struct ssx3_mesh_draw_command *,int reflected,
 const struct ssx3_mesh_part *,const struct ssx3_native_stream *,const struct ssx3_native_stream *,size_t);
void ssx3_renderer_set_mesh_lighting(struct ssx3_renderer *,const struct ssx3_quadratic_lighting *);
struct ssx3_quadratic_lighting *ssx3_renderer_get_mesh_lighting(struct ssx3_renderer *);
struct ssx3_weather_command;
struct ssx3_patch_command;
struct ssx3_mesh_secondary_command;
struct ssx3_game_query_slot {
    uint32_t state;
    uint32_t samples;
    float samples_per_pixel;
    unsigned available;
};
struct ssx3_occlusion_command {
    struct ssx3_command base;
    struct ssx3_game_query_slot *slot;
    float rectangle[4];
    uint32_t first_vertex;
};
extern const struct ssx3_command_ops ssx3_occlusion_command_ops;
/* Native grid metadata and its backing are retained by the geometry owner
 * across enqueue and execution; the first vertex is read at execution. */
struct ssx3_native_grid_range { uint32_t first_vertex; };
struct ssx3_native_grid_lod { uint32_t first_index, dimension; };
struct ssx3_native_grid_geometry {
    struct ssx3_native_stream *streams[3];
    const uint16_t *indices;
    size_t index_count;
    const struct ssx3_native_grid_lod *lods;
    size_t lod_count;
    unsigned rotates;
};
struct ssx3_native_grid_selection {
    struct ssx3_native_grid_geometry *geometry;
    struct ssx3_native_stream *stream;
};
enum ssx3_grid_material { SSX3_GRID_STANDARD, SSX3_GRID_ALTERNATE, SSX3_GRID_TRANSFORMED };
/* These operations resolve and bind the real frame-selected geometry owner,
 * submit the indexed native draw, then restore stream state. */
int ssx3_renderer_grid_resolve(struct ssx3_renderer *, struct ssx3_native_grid_selection *);
int ssx3_renderer_grid_bind(struct ssx3_renderer *, const struct ssx3_native_grid_selection *,
                            uint32_t byte_offset, enum ssx3_grid_material,
                            const float transform_or_null[16]);
int ssx3_renderer_grid_draw(struct ssx3_renderer *, struct ssx3_native_grid_geometry *, uint32_t grid_index);
int ssx3_renderer_grid_unbind(struct ssx3_renderer *);
struct ssx3_geometry_chain_command {
    struct ssx3_command base;
    struct ssx3_geometry_chain_command *next;
    const struct ssx3_native_grid_range *range;
    uint32_t grid_index;
    uint8_t mode;
};
extern const struct ssx3_command_ops ssx3_geometry_chain_command_ops;
struct ssx3_indexed_grid_command {
    struct ssx3_command base;
    const struct ssx3_native_grid_range *range;
    uint32_t grid_index;
    float transform[16];
};
extern const struct ssx3_command_ops ssx3_indexed_grid_command_ops;
struct ssx3_clear_command {
    struct ssx3_command base;
    float color[4];
};
struct ssx3_target_command {
    struct ssx3_command base;
    /* Established at command admission; the slot remains owned by renderer. */
    struct ssx3_native_texture **texture_slot;
    struct ssx3_game_texture *captured_target;
};
extern const struct ssx3_command_ops ssx3_clear_command_ops;
extern const struct ssx3_command_ops ssx3_texture_target_command_ops;
extern const struct ssx3_command_ops ssx3_default_target_command_ops;
struct ssx3_native_surface;
struct ssx3_native_buffer_group;
int ssx3_renderer_streams_open(struct ssx3_renderer *);
/* The owner has already discarded the selected bank and its CPU readers. */
int ssx3_renderer_streams_select(struct ssx3_renderer *);
/* Owner calls close only after banks have executed/discarded their consumers
 * before freeing these CPU backings. Actual Vulkan draws own copied buffers. */
int ssx3_renderer_streams_close(struct ssx3_renderer *);
struct ssx3_matrix_slot;
struct ssx3_camera_state;
struct ssx3_environment_inputs {
    float aspect_numerator, aspect_denominator;
    int32_t display_width, display_height;
    float fog_scale;
    /* Source-order material inputs from the game's environment owner. */
    float material[13];
    unsigned fog_enabled;
    float fog_density, depth_divisor, depth_offset;
    unsigned depth_offset_valid;
    float direction_target[4], direction_origin[4];
    float normal_three[4], normal_half[4];
    float world_vector[4];
    float environment_scale[2], material_tail[7], material_extra;
    float ratio_numerator[8], ratio_denominator[8];
    float extra_numerator[3], extra_scale[3], extra_denominator[3];
    float terminal_numerator, terminal_denominator;
    float source_words[4];
    uint32_t fog_mode;
    float fog_start, fog_end;
};
struct ssx3_viewport_override {
    float enabled, x, y, width, height, near_depth, far_depth;
};
struct ssx3_render_globals {
    unsigned glyph_disable_flags;
    uint32_t projected_glyph_disabled;
    uint32_t line_disabled;
    uint32_t geometry_chain_disabled;
    uint8_t grid_draw_enabled;
    unsigned strip_disable_flags;
    unsigned mesh_disable_flags;
    uint32_t animated_points_disabled;
    uint32_t animated_tracks_disabled, force_software_effects;
    uint32_t occlusion_disabled; /* process-owned original 378C30 */
    uint32_t occlusion_force_visible; /* process-owned original 37D484 */
    uint32_t mesh_base_texture_enabled, mesh_detail_texture_enabled, mesh_reflection_texture_enabled;
    uint32_t patch_disabled,patch_reflection_disabled;
    struct ssx3_render_state default_state;
    uint32_t clear_alpha;
    float effect_size_scale; /* process-owned 30A0B8 value */
    float fog_color[4];
    struct ssx3_environment_inputs environment;
    float shader_environment[24][4];
    struct { uint32_t enabled, mode; float start, end, density; } native_fog;
    unsigned fog_dirty;
};
enum { SSX3_EFFECT_ASSET_WAKE = 56, SSX3_EFFECT_ASSET_MIST = 69, SSX3_EFFECT_ASSET_COUNT = 81 };
struct ssx3_effect_assets {
 int32_t selectors[SSX3_EFFECT_ASSET_COUNT]; int32_t environment_selectors[10];
 /* The renderer's live particle source and current texture selector. */
 int32_t particle_selector_index,particle_next_index,particle_current_selector,particle_next_selector;
 int32_t trail_selector_index;
};
void ssx3_effect_assets_initialize(struct ssx3_effect_assets *);
struct ssx3_renderer_target_slot {
    float visibility_transform[16];
    float draw_transform[16];
    int16_t texture_id;
    int32_t source_texture_id;float origin[4];struct ssx3_game_texture *target_hold;
};
/* Real per-view properties have process renderer lifetime. The +C8 source
 * field scales weather; the four remaining values are copied raw into a
 * newly selected matrix snapshot for fog/environment consumers. */
struct ssx3_renderer_view {
    int32_t detail_selector_index;
    float effect_density;
    uint32_t fog_snapshot[4];
    uint32_t course_auto;float far_depth,fog_start,fog_end,flash_color[3],secondary_color[3];
};
struct ssx3_renderer_owner;
struct ssx3_renderer {
    struct ssx3_renderer_owner *owner;
    struct ssx3_render_state current;
    struct ssx3_texture_table textures;
    struct ssx3_graphics *graphics;
    int native_error;
    uint32_t player_draw_parameters[2][32];
    int32_t frame_number,source_frame_number;
    enum ssx3_render_layer command_layer;
    struct ssx3_matrix_slot *matrix_banks[2];
    struct ssx3_matrix_slot *selected_matrix;
    unsigned matrix_bank_enabled[2];
    struct ssx3_camera_state *camera;
    const float *camera_matrix;
    struct ssx3_renderer_view views[8];
    uint32_t view_count, current_view;
    uint32_t matrix_previous;
    unsigned matrix_dirty;
    int32_t warp_enabled;
    unsigned alternate_transform_active;
    struct ssx3_native_stream *quad_streams[3];
    /* Original constructor creates 512 groups of three resource wrappers. */
    struct ssx3_native_buffer_group *buffer_groups;
    uint32_t buffer_groups_live,buffer_groups_peak;
    struct ssx3_mesh_strip_instance *mesh_strip_instances[3];
    uint32_t mesh_strip_instances_used;
    struct ssx3_glyph_command *glyph_pools[2];
    struct ssx3_glyph_command *glyph_cursor;
    struct ssx3_line_command *line_pools[2];
    struct ssx3_line_command *line_cursor;
    struct ssx3_strip_chain_command *strip_pools[2];
    struct ssx3_strip_chain_command *strip_cursor;
    struct ssx3_indexed_grid_command *grid_pools[2];
    struct ssx3_indexed_grid_command *grid_cursor;
    struct ssx3_geometry_chain_command *geometry_chain_pools[2];
    struct ssx3_geometry_chain_command *geometry_chain_cursor;
    struct ssx3_quad_command *quad_pools[2], *quad_cursor;
    struct ssx3_weather_command *weather_pools[2], *weather_cursor;
    struct ssx3_patch_command *patch_pools[2], *patch_cursor;
    struct ssx3_vk_patch_vertex *patch_scratch;
    uint32_t patch_scratch_cap;
    struct ssx3_occlusion_command *occlusion_pools[2], *occlusion_cursor;
    struct ssx3_game_query_slot query_slots[512];
    uint32_t query_next;
    struct ssx3_mesh_strip_command *mesh_strip_pools[2], *mesh_strip_cursor;
    struct ssx3_mesh_secondary_command *mesh_secondary_pools[2], *mesh_secondary_cursor;
    struct ssx3_target_command *texture_target_pools[2], *texture_target_cursor;
    struct ssx3_mesh_draw_command *mesh_draw_pools[2];
    struct ssx3_mesh_draw_command *mesh_draw_cursor;
    struct ssx3_vk_mesh_vertex *mesh_scratch;
    size_t mesh_scratch_cap;
    struct ssx3_animated_points_variant_command *animated_points_variant_pools[2];
    struct ssx3_animated_points_variant_command *animated_points_variant_cursor;
    struct ssx3_animated_points_command *animated_points_pools[2];
    struct ssx3_animated_points_command *animated_points_cursor;
    struct ssx3_wrapped_points_command *wrapped_points_pools[2];
    struct ssx3_wrapped_points_command *wrapped_points_cursor;
    struct ssx3_quad_batch_command *quad_batch_pools[2];
    struct ssx3_quad_batch_command *quad_batch_cursor;
    struct ssx3_fullscreen_blit_command *blit_pools[2];
    struct ssx3_fullscreen_blit_command *blit_cursor;
    struct ssx3_target_command *default_target_pools[2];
    struct ssx3_target_command *default_target_cursor;
    struct ssx3_clear_command *clear_pools[2];
    struct ssx3_clear_command *clear_cursor;
    int16_t target_sort_id;
    struct ssx3_effect_assets *effect_assets;
    struct ssx3_renderer_target_slot *target_slots,*owned_target_slots;
    size_t target_slot_capacity;
    uint32_t target_slot_count;
    struct ssx3_indexed_strip_command *indexed_strip_pools[2];
    struct ssx3_indexed_strip_command *indexed_strip_cursor;
    /* Bank-owned CPU stream. GPU admission copies its bytes into a distinct
     * leased Vulkan buffer before returning to this producer. */
    void *mapped_quad_vertices;
    unsigned quad_vertices_used;
    uint32_t glyph_draw_count;
    uint32_t line_draw_count;
    struct ssx3_render_globals *globals;
    struct ssx3_render_state *current_draw_state;
    struct ssx3_render_state saved_render_state;
    struct ssx3_render_state previous_saved_render_state;
    uint32_t frame_sequence, previous_frame_sequence;
    unsigned skip_present_once;
    unsigned clear_color_enabled;
    float clear_color_rgb[3];
    void (*frame_tail_callback)(void *);
    void *frame_tail_context;
    struct ssx3_effect_geometry *effect_geometry;
    struct ssx3_quadratic_lighting mesh_lighting;
    /* Last actual shared lighting upload, distinct from the live producer
     * lighting above. The original terrain and mesh draws share these values. */
    struct ssx3_quadratic_lighting uploaded_lighting;
    unsigned uploaded_lighting_valid;
    struct ssx3_render_state previous_patch_state;
    struct ssx3_patch_command *previous_patch_command;
    struct ssx3_command_record *previous_patch_record;
    uint64_t previous_patch_sequence;
    uint32_t previous_patch_snapshot;
    uint32_t mesh_render_parameters[4];
    struct ssx3_mesh_palette *mesh_palettes;
    size_t mesh_palette_count;
    uint32_t mesh_palette_selector;
    uint8_t mesh_effect_mode;
    float blend_colors[2][4], blend_colors_cached[2][4];
    float glyph_constants[8][4];
    float primitive_parameters[4];
    float sphere_first[4], sphere_second[4], sphere_transform[4];
    float special_first_rows[4][4], special_final_rows[4][4];
    float material_environment[24][4];
    float uploaded_environment_scale[2];
    float uploaded_grid_uv_scale;
    float uploaded_viewport_scale[4], uploaded_viewport_bias[4];
    float base_transform[16], second_transform[16], combined_transform[16];
    float transposed_base[16];
    float first_transform[16], final_transform[16], transposed_final[16];
    unsigned actual_projection_known,actual_projection_ortho,actual_projection_default,actual_projection_full_frame;
    uint32_t actual_projection_width,actual_projection_height;
    float transform_vector[4];
    float environment_dimensions[2];
    struct ssx3_native_surface *default_color_target, *default_depth_target;
    struct ssx3_native_texture *capture_source;
    struct ssx3_native_grid_geometry *grid_geometry;
};
/* Matrix-cache lookup key: float comparisons are ordered equality, while
 * the four viewport components are signed integer conversion results. */
/* Original getters 1C3130/40/50 select corrected FOV, near and far;
 * requested FOV is a distinct camera property and is not a cache key. */
struct ssx3_matrix_key {
    float projection, near_depth, far_depth;
    int32_t viewport[4];
    float vector[4];
    float matrix[16];
};
int ssx3_matrix_key_equal(const struct ssx3_matrix_key *,
                          const struct ssx3_matrix_key *);
enum ssx3_native_projection_kind {SSX3_PROJECTION_UNKNOWN,SSX3_PROJECTION_ORTHOGRAPHIC,SSX3_PROJECTION_PERSPECTIVE,SSX3_PROJECTION_ORTHOGRAPHIC_FRAME};
struct ssx3_camera_state {
    float first_transform[16];
    float viewport[4];
    float additional_viewport[4];
    float vector[4];
    float projection, raw_field_of_view, near_depth, far_depth;
    uint32_t aspect_width,aspect_height;
    float perspective_base_aspect;
    unsigned perspective_default,perspective_depth_mode,projection_kind;
};
/* F32-only conversion: matches the original helper's low word; exception
 * fidelity remains contingent on the fixed per-thread FP policy. */
int ssx3_native_box_visibility(const float minimum[3], const float maximum[3], const float matrix[16]);
unsigned ssx3_renderer_select_state_snapshot(struct ssx3_renderer *);
void ssx3_renderer_set_snapshot_parameter(struct ssx3_renderer *, float);
int32_t ssx3_float_to_game_int(float);
float ssx3_native_original_mul_f32(float, float);
struct ssx3_matrix_slot {
    struct ssx3_matrix_key key;
    uint32_t aspect_width,aspect_height;
    unsigned perspective_default,projection_kind;
    float first_transform[16];
    float transformed_vector[4];
    float snapshot_parameter;
    uint32_t camera_constants[4];
    int32_t viewport[4];
};
int ssx3_graphics_set_viewport(struct ssx3_graphics *, const int32_t[4], float, float);
void ssx3_renderer_set_first_transform(struct ssx3_renderer *, const float[16]);
void ssx3_renderer_set_first_projection(struct ssx3_renderer *,const float[16],unsigned,uint32_t,uint32_t,unsigned);
void ssx3_renderer_set_second_transform(struct ssx3_renderer *, const float[16]);
void ssx3_renderer_set_transform_vector(struct ssx3_renderer *, const float[4]);
enum ssx3_matrix_lookup_result {
    SSX3_MATRIX_MATCH, SSX3_MATRIX_EMPTY, SSX3_MATRIX_FULL
};
enum ssx3_matrix_lookup_result ssx3_matrix_lookup(
    const struct ssx3_matrix_key slots[32], const struct ssx3_matrix_key *key,
    unsigned previous, unsigned *selected);
enum ssx3_matrix_lookup_result ssx3_matrix_lookup_camera(
    const struct ssx3_matrix_key slots[32], const struct ssx3_camera_state *,
    const float matrix[16], unsigned previous, unsigned *selected);
struct ssx3_quad_vertex_attributes {
    float position[4];
    float color[4];
    float texcoord[4];
};
void ssx3_native_quad_vertex_transform(struct ssx3_quad_vertex_attributes *out,
                                        const struct ssx3_quad_vertex_attributes *in);
/* Finite-only draft for the x87 PC24 vector transform. A zero return is an
 * explicit unsupported nonfinite input pending NaN/exception semantics. */
int ssx3_native_pc24_transform(float out[4], const float vector[4],
                                const float matrix[16]);
/* Native SSE matrix operation; thread FP policy must be authenticated before
 * this draft is admitted into the game. */
void ssx3_matrix_multiply(float out[16], const float left[16],
                          const float right[16]);
void ssx3_renderer_restore_standard_transform(struct ssx3_renderer *);
int ssx3_renderer_upload_environment(struct ssx3_renderer *, const float[24][4]);
int ssx3_renderer_apply_environment(struct ssx3_renderer *, const struct ssx3_viewport_override *);
void ssx3_renderer_restore_saved_state(struct ssx3_renderer *, const struct ssx3_render_state *);
void ssx3_renderer_pop_camera(struct ssx3_renderer *);
int ssx3_renderer_update_projection_constants(struct ssx3_renderer *);
int ssx3_renderer_reset_derived_state(struct ssx3_renderer *);
void ssx3_native_game_color(const float[4], uint8_t rgba[4]);
int ssx3_renderer_clear(struct ssx3_renderer *, const uint8_t rgba[4], float, uint8_t);
int ssx3_renderer_set_color_write(struct ssx3_renderer *, VkColorComponentFlags);
int ssx3_texture_level_surface(struct ssx3_graphics *, struct ssx3_native_texture *, unsigned,
                               struct ssx3_native_surface **);
int ssx3_renderer_bind_texture_target(struct ssx3_renderer *, struct ssx3_native_texture *);
int ssx3_renderer_set_targets(struct ssx3_renderer *, struct ssx3_native_surface *,
                              struct ssx3_native_surface *);
int ssx3_surface_release(struct ssx3_graphics *, struct ssx3_native_surface **);
int ssx3_renderer_submit_occlusion(struct ssx3_renderer *, const struct ssx3_occlusion_command *);
int ssx3_renderer_submit_glyph(struct ssx3_renderer *,uint32_t first,uint32_t count,unsigned billboard);
int ssx3_renderer_submit_sphere(struct ssx3_renderer *,const struct ssx3_quad_batch_command *);
int ssx3_renderer_submit_stream(struct ssx3_renderer *,uint32_t first,uint32_t count,
                                VkPrimitiveTopology topology,int textured);
/* These are native renderer/graphics operations with real resource effects;
 * definitions belong to the matrix, raster and device ownership work. */
int ssx3_renderer_select_matrix(struct ssx3_renderer *, unsigned selector);
void ssx3_renderer_set_depth_mode(struct ssx3_renderer *, uint32_t);
void ssx3_renderer_set_stencil_requested(struct ssx3_renderer *, uint32_t);
void ssx3_renderer_set_blend_color(struct ssx3_renderer *, unsigned, const float[4]);
void ssx3_renderer_apply_blend_constant(struct ssx3_renderer *, uint32_t, uint32_t);
int ssx3_renderer_apply_flags(struct ssx3_renderer *, uint32_t old_flags,
                              uint32_t new_flags);
#endif
