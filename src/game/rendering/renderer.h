#ifndef SSX3_NATIVE_RENDERER_H
#define SSX3_NATIVE_RENDERER_H
#include <stdint.h>
#include <vulkan/vulkan.h>

/* Game state words are values, not guest addresses. The first three words
 * participate in the original unsigned ordering; the four texture selectors drive real bindings. Names intentionally remain provisional. */
struct ssx3_render_state {
    uint32_t flags;
    uint32_t raster;
    uint32_t sort_mode;
    /* Signed texture table selectors; negative means no texture. */
    int16_t texture_id[4];
};
struct ssx3_renderer;
struct ssx3_command;
struct ssx3_command_ops {
    void (*execute)(struct ssx3_command *, struct ssx3_renderer *);
};
struct ssx3_command { const struct ssx3_command_ops *ops; };

struct ssx3_game_texture;
/* Object and resource lifetime is held by the renderer's active bank. */
int ssx3_renderer_has_error(const struct ssx3_renderer *);
int ssx3_renderer_bind_texture_selector(struct ssx3_renderer *,unsigned stage,int32_t selector);
void ssx3_renderer_native_fail(struct ssx3_renderer *);
int ssx3_render_state_compare(const struct ssx3_render_state *,
                              const struct ssx3_render_state *);
void ssx3_renderer_apply_state(struct ssx3_renderer *,
                               const struct ssx3_render_state *);
void ssx3_renderer_apply_state_captured(struct ssx3_renderer *,const struct ssx3_render_state *,struct ssx3_game_texture *const [4]);
enum ssx3_game_texture_kind {
 SSX3_GAME_TEXTURE_RGBA8, SSX3_GAME_TEXTURE_RGB565, SSX3_GAME_TEXTURE_RGBA5551,
 SSX3_GAME_TEXTURE_RGBA4444, SSX3_GAME_TEXTURE_BC1, SSX3_GAME_TEXTURE_BC2,
 SSX3_GAME_TEXTURE_BC3, SSX3_GAME_TEXTURE_YUY2
};
struct ssx3_native_texture;
struct ssx3_graphics;
/* The texture table owns its entries; graphics owns the binding reference.
 * A backend failure is returned to the renderer, not treated as a binding. */
struct ssx3_game_texture;
struct ssx3_texture_free_node {struct ssx3_texture_free_node *next;uint16_t id;unsigned available;};
struct ssx3_texture_table {
 struct ssx3_game_texture *entry[2048];
 struct ssx3_game_texture *retired;
 struct ssx3_texture_free_node dynamic_nodes[512],*free_head;
 uint32_t static_count,dynamic_count;
 uint32_t live[2048],cleanup_snapshot[2048];
};
struct ssx3_native_texture *ssx3_renderer_texture_image(const struct ssx3_texture_table *,unsigned);
int ssx3_graphics_bind_texture(struct ssx3_graphics *, unsigned,
                               struct ssx3_native_texture *);
int ssx3_native_apply_textures(struct ssx3_graphics *,
                               const struct ssx3_texture_table *,
                               const struct ssx3_render_state *,
                               const struct ssx3_render_state *);
/* Native dynamic state retained by the renderer and consumed by real draws. */
enum ssx3_cull_winding { SSX3_CULL_NONE, SSX3_CULL_CLOCKWISE, SSX3_CULL_COUNTERCLOCKWISE };
struct ssx3_native_raster {
    unsigned alpha_test;
    VkCompareOp alpha_compare;
    uint8_t alpha_reference;
    uint8_t blend_constant_rgba[4];
    uint32_t depth_mode;
    unsigned stencil_requested;
    VkStencilOpState stencil;
    unsigned blend_enabled;
    VkBlendFactor blend_source, blend_destination;
    VkBlendOp blend_operation;
    VkCompareOp depth_compare;
    unsigned depth_write;
    enum ssx3_cull_winding cull;
    VkColorComponentFlags color_write;
    VkSamplerAddressMode address_u[4], address_v[4];
    VkFilter min_filter[4], mag_filter[4];
    VkSamplerMipmapMode mip_filter[4];
    float min_lod[4], max_lod[4], lod_bias[4];
    float requested_lod_bias[4];
};
/* Applies the raster-word portion only. Owner must also process flags,
 * textures and matrix selection before committing the complete state. */
void ssx3_native_raster_word(struct ssx3_native_raster *, uint32_t, uint32_t);
void ssx3_native_sampler_initial_filters(struct ssx3_native_raster *);
void ssx3_native_sampler_initial_filter(struct ssx3_native_raster *, unsigned);
void ssx3_native_sampler_set_requested_bias(struct ssx3_native_raster *,unsigned stage,float);
void ssx3_native_sampler_resolve_bias(struct ssx3_native_raster *,unsigned stage,float device_bias);
void ssx3_native_stencil_init(struct ssx3_native_raster *);
void ssx3_native_stencil_flags(struct ssx3_native_raster *, uint32_t, uint32_t);
void ssx3_native_color_and_address(struct ssx3_native_raster *, uint32_t, uint32_t);
#endif
