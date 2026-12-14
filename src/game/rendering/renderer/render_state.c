#include "rendering/startup/graphics_owner.h"
#include "audio/movie/image.h"
#include <errno.h>
#include <string.h>

int ssx3_renderer_has_error(const struct ssx3_renderer *r)
{
    return r->native_error != 0;
}

void ssx3_renderer_native_fail(struct ssx3_renderer *r)
{
    if(r->native_error)return;
    r->native_error=r->graphics&&r->graphics->failed&&
      r->graphics->first_failure.code==SSX3_NATIVE_GRAPHICS_HOST_CLOSED?ECANCELED:1;
}

/* Comparator authenticates the three semantic game words in descending word
 * significance. Equal keys retain their original duplicate-chain behavior. */
int ssx3_render_state_compare(const struct ssx3_render_state *a,
                              const struct ssx3_render_state *b)
{
    if (a->sort_mode != b->sort_mode)
        return a->sort_mode < b->sort_mode ? -1 : 1;
    if (a->raster != b->raster)
        return a->raster < b->raster ? -1 : 1;
    if (a->flags != b->flags)
        return a->flags < b->flags ? -1 : 1;
    return 0;
}

/* 1C6EE0 initializes all four sampler modes. 231CC0 maps these
 * initial values to linear min/mag and linear mip interpolation. The live
 * device-dependent LOD bias is set separately at texture-state update. */
void ssx3_native_sampler_initial_filter(struct ssx3_native_raster *s,unsigned i)
{
        s->min_filter[i]=VK_FILTER_LINEAR;
        s->mag_filter[i]=VK_FILTER_LINEAR;
        s->mip_filter[i]=VK_SAMPLER_MIPMAP_MODE_LINEAR;
        s->requested_lod_bias[i]=0.0f;
        s->min_lod[i]=0.0f;
        s->max_lod[i]=VK_LOD_CLAMP_NONE;
}
void ssx3_native_sampler_initial_filters(struct ssx3_native_raster *s)
{
    for (unsigned i=0;i<4;i++) ssx3_native_sampler_initial_filter(s,i);
}

/* Stage bias and device bias are distinct live owners. Resolution is called
 * by the original dirty-state actor in source order, not on every draw. */
void ssx3_native_sampler_set_requested_bias(struct ssx3_native_raster *s,unsigned stage,float value)
{
    s->requested_lod_bias[stage]=value;
}
void ssx3_native_sampler_resolve_bias(struct ssx3_native_raster *s,unsigned stage,float device_bias)
{
    s->lod_bias[stage]=ssx3_native_original_lod_bias(s->requested_lod_bias[stage],device_bias);
}

/* Renderer-owned lighting snapshot, copied by source 1C31F0/1C3210. */
void ssx3_renderer_set_mesh_lighting(struct ssx3_renderer *r,const struct ssx3_quadratic_lighting *lighting)
{
    unsigned char *destination=(unsigned char *)&r->mesh_lighting;
    const unsigned char *source=(const unsigned char *)lighting;
    for (unsigned i=0;i<40;i++) {
        uint32_t word;
        memcpy(&word,source+4*i,sizeof word);
        memcpy(destination+4*i,&word,sizeof word);
    }
}
struct ssx3_quadratic_lighting *ssx3_renderer_get_mesh_lighting(struct ssx3_renderer *r)
{
    return &r->mesh_lighting;
}

/* Translate game raster bits directly to native draw state. This covers the
 * raster-word branches; complete state application additionally owns matrix,
 * sampler, texture and stream transitions. */
void ssx3_native_raster_word(struct ssx3_native_raster *s,
                             uint32_t old, uint32_t value)
{
    uint32_t changed = old ^ value;
    if (changed & 0x18000u) {
        static const VkCompareOp tests[4] = {
            VK_COMPARE_OP_NEVER, VK_COMPARE_OP_EQUAL,
            VK_COMPARE_OP_LESS, VK_COMPARE_OP_GREATER
        };
        unsigned a = (value >> 15) & 3u;
        s->alpha_test = a != 0;
        if (a) s->alpha_compare = tests[a];
    }
    if (changed & 0x7f80u)
        s->alpha_reference = (uint8_t)(value >> 7);
    if (changed & 0x7cu) {
        unsigned mode = (value >> 2) & 31u;
        /* The source resets the write mask before the blend switch, including
         * switch values that leave blend factors untouched. */
        s->color_write = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                         VK_COLOR_COMPONENT_B_BIT;
        switch (mode) {
        case 0: s->blend_source=VK_BLEND_FACTOR_ZERO; s->blend_destination=VK_BLEND_FACTOR_ZERO; break;
        case 1: s->blend_source=VK_BLEND_FACTOR_ONE; s->blend_destination=VK_BLEND_FACTOR_ZERO; break;
        case 2: s->blend_source=VK_BLEND_FACTOR_ONE; s->blend_destination=VK_BLEND_FACTOR_ONE; break;
        case 3: case 20: s->blend_source=VK_BLEND_FACTOR_ZERO; s->blend_destination=VK_BLEND_FACTOR_ONE; break;
        case 4: s->blend_source=VK_BLEND_FACTOR_ZERO; s->blend_destination=VK_BLEND_FACTOR_SRC_ALPHA; break;
        case 5: s->blend_source=VK_BLEND_FACTOR_SRC_ALPHA; s->blend_destination=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; break;
        case 6: s->blend_source=VK_BLEND_FACTOR_ZERO; s->blend_destination=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; break;
        case 7: case 10: s->blend_source=VK_BLEND_FACTOR_SRC_ALPHA; s->blend_destination=VK_BLEND_FACTOR_ONE; break;
        case 8: case 22: s->blend_source=VK_BLEND_FACTOR_SRC_ALPHA; s->blend_destination=VK_BLEND_FACTOR_SRC_ALPHA; break;
        case 9: s->blend_source=VK_BLEND_FACTOR_ZERO; s->blend_destination=VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR; break;
        case 15: s->blend_source=VK_BLEND_FACTOR_SRC_ALPHA; s->blend_destination=VK_BLEND_FACTOR_ZERO; break;
        case 16: s->blend_source=VK_BLEND_FACTOR_DST_ALPHA; s->blend_destination=VK_BLEND_FACTOR_ZERO; break;
        case 19: s->blend_source=VK_BLEND_FACTOR_ZERO; s->blend_destination=VK_BLEND_FACTOR_DST_ALPHA; break;
        case 23: s->blend_source=VK_BLEND_FACTOR_ONE; s->blend_destination=VK_BLEND_FACTOR_CONSTANT_COLOR; break;
        default: goto unchanged_blend;
        }
        s->blend_operation = mode == 22 ? VK_BLEND_OP_SUBTRACT : VK_BLEND_OP_ADD;
    }
unchanged_blend:
    if (changed & 0x1c0000u) {
        static const VkCompareOp depth[5] = {
            VK_COMPARE_OP_LESS, VK_COMPARE_OP_LESS_OR_EQUAL,
            VK_COMPARE_OP_GREATER, VK_COMPARE_OP_GREATER_OR_EQUAL,
            VK_COMPARE_OP_ALWAYS
        };
        unsigned d = (value >> 18) & 7u;
        if (d < 5) s->depth_compare = depth[d];
    }
    if (changed & 0x20000u) s->depth_write = !((value >> 17) & 1u);
    if (changed & 3u) {
        switch (value & 3u) {
        case 0: s->cull=SSX3_CULL_NONE; break;
        case 1: s->cull=SSX3_CULL_CLOCKWISE; break;
        case 2: s->cull=SSX3_CULL_COUNTERCLOCKWISE; break;
        }
    }
}

/* 1D3B10: bind immediately even if the cached selector is unchanged.
 * The caller has admitted stage 0..3; selector 2048 aliases a nontexture
 * source field and cannot be admitted as a native texture object. */
int ssx3_renderer_bind_texture_selector(struct ssx3_renderer *r,unsigned stage,int32_t selector)
{
    if (selector>2048) selector=0;
    if (selector==2048) return 0;
    struct ssx3_native_texture *texture=selector<0?NULL:
        ssx3_renderer_texture_image(&r->textures,(unsigned)selector);
    if (selector>=0 && r->textures.entry[selector] &&
        r->textures.entry[selector]->movie_image &&
        ssx3_native_movie_image_consume(r->textures.entry[selector]->movie_image)) return 0;
    if (!ssx3_graphics_bind_texture(r->graphics,stage,texture)) return 0;
    uint16_t low=(uint16_t)(uint32_t)selector;
    memcpy(&r->current.texture_id[stage],&low,sizeof low);
    return 1;
}

int ssx3_native_apply_textures(struct ssx3_graphics *graphics,
                               const struct ssx3_texture_table *textures,
                               const struct ssx3_render_state *old,
                               const struct ssx3_render_state *next)
{
    for (unsigned slot = 0; slot < 4; ++slot) {
        int id = next->texture_id[slot];
        /* Source index 2048 aliases its allocator head, not an entry. The
         * native table admits only actual owned texture objects. */
        if (id == 2048) return 0;
        if (id>=0 && id<2048 && textures->entry[id] && textures->entry[id]->movie_image &&
            ssx3_native_movie_image_consume(textures->entry[id]->movie_image)) return 0;
        if (id > 2048) id = 0;
        struct ssx3_native_texture *texture = id < 0 ? 0 : ssx3_renderer_texture_image(textures,(unsigned)id);
        if (old->texture_id[slot] == next->texture_id[slot] && graphics->bound_texture[slot] == texture) continue;
        if (!ssx3_graphics_bind_texture(graphics, slot, texture)) return 0;
    }
    return 1;
}

static void apply_state(struct ssx3_renderer *renderer,const struct ssx3_render_state *next,
                        struct ssx3_game_texture *const *captured)
{
    if (renderer->native_error) return;
    if ((renderer->current.sort_mode & 31u) != (next->sort_mode & 31u)) {
        if (!ssx3_renderer_select_matrix(renderer, next->sort_mode & 31u)) {
            ssx3_renderer_native_fail(renderer);
            return;
        }
    }
    /* Matrix selection can update the current state; read it afterwards. */
    if (renderer->current.raster != next->raster) {
        ssx3_native_raster_word(&renderer->graphics->raster,
                                 renderer->current.raster, next->raster);
    }
    if (!ssx3_renderer_apply_flags(renderer, renderer->current.flags, next->flags)) {
        ssx3_renderer_native_fail(renderer);return;
    }
    if(captured){
        for(unsigned slot=0;slot<4;slot++){
            struct ssx3_game_texture *t=captured[slot];
            /* A selector not yet published at admission keeps its original
             * late-publication behavior; existing entries retain identity. */
            if(!t){int id=next->texture_id[slot];if(id>2048)id=0;if(id==2048){ssx3_renderer_native_fail(renderer);return;}if(id>=0)t=renderer->textures.entry[id];}
            if(t&&t->movie_image&&ssx3_native_movie_image_consume(t->movie_image)){ssx3_renderer_native_fail(renderer);return;}
            if(!ssx3_graphics_bind_texture(renderer->graphics,slot,t?t->image:NULL)){ssx3_renderer_native_fail(renderer);return;}
        }
    }else if(!ssx3_native_apply_textures(renderer->graphics,&renderer->textures,&renderer->current,next)){
        ssx3_renderer_native_fail(renderer);return;
    }
    renderer->current = *next;
}
void ssx3_renderer_apply_state(struct ssx3_renderer *renderer,const struct ssx3_render_state *next)
{apply_state(renderer,next,NULL);}
void ssx3_renderer_apply_state_captured(struct ssx3_renderer *renderer,const struct ssx3_render_state *next,struct ssx3_game_texture *const captured[4])
{apply_state(renderer,next,captured);}

/* Equivalent to the ordered FUCOMPP comparisons in the original lookup:
 * NaNs fail equality and positive/negative zero compare equal. Preserve the
 * left-to-right short circuit because signaling NaNs can raise exceptions. */
int ssx3_matrix_key_equal(const struct ssx3_matrix_key *a,
                          const struct ssx3_matrix_key *b)
{
    if (!ssx3_native_float_equal(a->projection, b->projection)) return 0;
    if (!ssx3_native_float_equal(a->near_depth, b->near_depth)) return 0;
    if (!ssx3_native_float_equal(a->far_depth, b->far_depth)) return 0;
    for (unsigned i = 0; i < 4; ++i)
        if (a->viewport[i] != b->viewport[i]) return 0;
    for (unsigned i = 0; i < 4; ++i)
        if (!ssx3_native_float_equal(a->vector[i], b->vector[i])) return 0;
    for (unsigned i = 0; i < 16; ++i)
        if (!ssx3_native_float_equal(a->matrix[i], b->matrix[i])) return 0;
    return 1;
}

/* An empty slot is established at bank initialization using projection = -1.
 * A complete match is checked first, as in the original bank search. */
enum ssx3_matrix_lookup_result ssx3_matrix_lookup(
    const struct ssx3_matrix_key slots[32], const struct ssx3_matrix_key *key,
    unsigned previous, unsigned *selected)
{
    for (unsigned i = 0; i < 32; ++i) {
        if (ssx3_matrix_key_equal(&slots[i], key)) {
            *selected = i;
            return SSX3_MATRIX_MATCH;
        }
        if (ssx3_native_float_equal(slots[i].projection, -1.0f)) {
            *selected = i;
            return SSX3_MATRIX_EMPTY;
        }
    }
    *selected = previous;
    return SSX3_MATRIX_FULL;
}

/* The first flag-word branches change the color write mask and per-stage
 * addressing. Other flag branches still belong to the full apply operation. */
void ssx3_native_color_and_address(struct ssx3_native_raster *s,
                                   uint32_t old, uint32_t value)
{
    uint32_t changed = old ^ value;
    if (changed & 0x03800000u) {
        static const VkColorComponentFlags masks[7] = {
            0,
            VK_COLOR_COMPONENT_A_BIT,
            VK_COLOR_COMPONENT_A_BIT | VK_COLOR_COMPONENT_R_BIT,
            VK_COLOR_COMPONENT_A_BIT | VK_COLOR_COMPONENT_G_BIT,
            VK_COLOR_COMPONENT_A_BIT | VK_COLOR_COMPONENT_B_BIT,
            VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT,
            VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT
        };
        unsigned mask = (value >> 23) & 7u;
        if (mask < 7) s->color_write = masks[mask];
    }
    for (unsigned stage = 0; stage < 4; ++stage) {
        unsigned shift = 2 * stage;
        if (!(changed & (3u << shift))) continue;
        unsigned mode = (value >> shift) & 3u;
        s->address_u[stage] = (mode & 2u) ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : VK_SAMPLER_ADDRESS_MODE_REPEAT;
        s->address_v[stage] = (mode & 1u) ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : VK_SAMPLER_ADDRESS_MODE_REPEAT;
    }
}

void ssx3_renderer_restore_saved_state(struct ssx3_renderer *r,
                                        const struct ssx3_render_state *saved)
{
    r->saved_render_state=*saved;
}
void ssx3_renderer_pop_camera(struct ssx3_renderer *r)
{
    /* Stack ownership and nonempty admission are established by caller. */
    --r->camera;
    ssx3_renderer_set_first_projection(r,r->camera->first_transform,r->camera->projection_kind,r->camera->aspect_width,r->camera->aspect_height,r->camera->perspective_default);
    r->matrix_dirty=1;
}

/* 1B7030 writes one of the renderer's two source colors in ARGB order. */
void ssx3_renderer_set_blend_color(struct ssx3_renderer *r, unsigned index,
                                    const float color[4])
{
    memcpy(r->blend_colors[index],color,4*sizeof(float));
}
/* 1BDC90 compares packed source/cache values when the selected color did
 * not change, preserving the original conversion count and FP effects. */
void ssx3_renderer_apply_blend_constant(struct ssx3_renderer *r,
                                         uint32_t old_flags, uint32_t flags)
{
    unsigned index=(flags>>29)&1u;
    uint8_t selected[4],previous[4];
    if ((old_flags^flags)&0x20000000u) {
        ssx3_native_game_color(r->blend_colors[index],selected);
        memcpy(r->graphics->raster.blend_constant_rgba,selected,4);
        memcpy(r->blend_colors_cached[index],r->blend_colors[index],4*sizeof(float));
    }
    ssx3_native_game_color(r->blend_colors[index],selected);
    ssx3_native_game_color(r->blend_colors_cached[index],previous);
    if (!memcmp(selected,previous,4)) return;
    ssx3_native_game_color(r->blend_colors[index],selected);
    memcpy(r->graphics->raster.blend_constant_rgba,selected,4);
    memcpy(r->blend_colors_cached[index],r->blend_colors[index],4*sizeof(float));
}

/* 1BDC90 flag-word effects in source order. Original226DE0/226680 selects
 * CONTROL0 CrYCb-to-RGB conversion (bit28); the cleared state is direct RGB,
 * which is the authored native fragment-output contract. The enabled color
 * conversion still needs its actual native algorithm and callers.
 * Register meaning reference (definitions only; no external code imported):
 * https://github.com/XboxDev/nxdk/blob/004fefbfe8fd93a5ea8ee9a95ff187b0f58ec8ed/lib/pbkit/nv_regs.h
 */
int ssx3_renderer_apply_flags(struct ssx3_renderer *r,uint32_t old_flags,
                              uint32_t flags)
{
    struct ssx3_native_raster *raster=&r->graphics->raster;
    ssx3_native_color_and_address(raster,old_flags,flags);
    if (flags & 0x10000000u) return 0;
    ssx3_native_stencil_flags(raster,old_flags,flags);
    ssx3_renderer_apply_blend_constant(r,old_flags,flags);
    return 1;
}

/* 1BDC90's requested stencil fields. The native graphics owner derives the
 * effective enable from the actual bound depth target and 226CE0 inputs. */
void ssx3_native_stencil_flags(struct ssx3_native_raster *s,uint32_t old,uint32_t flags)
{
    uint32_t changed=old^flags;
    if (changed & 0x100u) s->stencil_requested=(flags>>8)&1u;
    if (changed & 0x600u) {
        switch ((flags>>9)&3u) {
        case 0: s->stencil.compareOp=VK_COMPARE_OP_ALWAYS;break;
        case 1: s->stencil.compareOp=VK_COMPARE_OP_EQUAL;break;
        case 2: s->stencil.compareOp=VK_COMPARE_OP_NOT_EQUAL;break;
        }
    }
    if (changed & 0x3800u) {
        static const VkStencilOp ops[7]={VK_STENCIL_OP_ZERO,VK_STENCIL_OP_INCREMENT_AND_WRAP,
            VK_STENCIL_OP_INCREMENT_AND_CLAMP,VK_STENCIL_OP_DECREMENT_AND_WRAP,
            VK_STENCIL_OP_DECREMENT_AND_CLAMP,VK_STENCIL_OP_REPLACE,VK_STENCIL_OP_KEEP};
        unsigned op=(flags>>11)&7u;
        if (op<7) s->stencil.passOp=ops[op];
    }
    if (changed & 0x3fc000u) s->stencil.reference=(flags>>14)&255u;
    if (changed & 0x400000u) s->stencil.compareMask=(flags&0x400000u)?255u:1u;
}

/* 1C6F7C–1C6FD9: initialization sets both failure operations to KEEP,
 * reference to 1, and all eight bits in the compare/write masks. */
void ssx3_native_stencil_init(struct ssx3_native_raster *s)
{
    s->stencil.failOp=VK_STENCIL_OP_KEEP;
    s->stencil.depthFailOp=VK_STENCIL_OP_KEEP;
    s->stencil.reference=1;
    s->stencil.compareMask=255;
    s->stencil.writeMask=255;
}
