#include "rendering/renderer_internal.h"
#include "rendering/renderer_owner.h"
#include <xmmintrin.h>
#include <string.h>

/* Preserve the original SSE destination/source order, including NaN operand
 * selection. The fixed thread MXCSR policy is established at thread entry. */
static __m128 ordered_mul(__m128 destination, __m128 source)
{
    __asm__ volatile ("mulps %1, %0" : "+x"(destination) : "x"(source));
    return destination;
}
static __m128 ordered_add(__m128 destination, __m128 source)
{
    __asm__ volatile ("addps %1, %0" : "+x"(destination) : "x"(source));
    return destination;
}

/* Original multiply uses four SSE products per row followed by three SSE
 * additions in this exact order. A temporary preserves input/output aliasing.
 * FP contraction and reassociation must remain disabled in the build. */
void ssx3_matrix_multiply(float out[16], const float left[16],
                          const float right[16])
{
    __m128 a0 = _mm_loadu_ps(left), a1 = _mm_loadu_ps(left + 4);
    __m128 a2 = _mm_loadu_ps(left + 8), a3 = _mm_loadu_ps(left + 12);
    float result[16];
    for (unsigned row = 0; row < 4; ++row) {
        const float *b = right + row * 4;
        __m128 p0 = ordered_mul(a0, _mm_set1_ps(ssx3_native_original_load_store_f32(b[0])));
        __m128 p1 = ordered_mul(a1, _mm_set1_ps(ssx3_native_original_load_store_f32(b[1])));
        __m128 sum = ordered_add(p1, p0);
        __m128 p2 = ordered_mul(a2, _mm_set1_ps(ssx3_native_original_load_store_f32(b[2])));
        sum = ordered_add(p2, sum);
        __m128 p3 = ordered_mul(a3, _mm_set1_ps(ssx3_native_original_load_store_f32(b[3])));
        sum = ordered_add(p3, sum);
        _mm_storeu_ps(result + row * 4, sum);
    }
    memcpy(out, result, sizeof result);
}

static int camera_matches(const struct ssx3_matrix_key *slot,
                          const struct ssx3_camera_state *camera,
                          const float matrix[16])
{
    if (!ssx3_native_float_equal(slot->projection, camera->projection)) return 0;
    if (!ssx3_native_float_equal(slot->near_depth, camera->near_depth)) return 0;
    if (!ssx3_native_float_equal(slot->far_depth, camera->far_depth)) return 0;
    for (unsigned i = 0; i < 4; ++i)
        if (slot->viewport[i] != ssx3_float_to_game_int(camera->viewport[i])) return 0;
    for (unsigned i = 0; i < 4; ++i)
        if (!ssx3_native_float_equal(slot->vector[i], camera->vector[i])) return 0;
    for (unsigned i = 0; i < 16; ++i)
        if (!ssx3_native_float_equal(slot->matrix[i], matrix[i])) return 0;
    return 1;
}

enum ssx3_matrix_lookup_result ssx3_matrix_lookup_camera(
    const struct ssx3_matrix_key slots[32], const struct ssx3_camera_state *camera,
    const float matrix[16], unsigned previous, unsigned *selected)
{
    for (unsigned i = 0; i < 32; ++i) {
        if (camera_matches(&slots[i], camera, matrix)) {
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

/* Matrix selection is bank-owned; the game may disable selection for a bank.
 * A negative signed bank is intentionally an explicit unsupported result until
 * its real storage semantics are reconstructed, rather than unsigned wrapping. */
int ssx3_renderer_select_matrix(struct ssx3_renderer *r, unsigned selector)
{
    int32_t bank = r->frame_number % 2;
    if (bank < 0) return 0;
    if (!r->matrix_bank_enabled[bank]) return 1;
    struct ssx3_matrix_slot *slot = &r->matrix_banks[bank][selector];
    r->selected_matrix = slot;
    if (!ssx3_graphics_set_viewport(r->graphics, slot->viewport, 0.0f, 1.0f)) return 0;
    ssx3_renderer_set_first_projection(r,slot->first_transform,slot->projection_kind,slot->aspect_width,slot->aspect_height,slot->perspective_default);
    ssx3_renderer_set_second_transform(r, slot->key.matrix);
    ssx3_renderer_set_transform_vector(r, slot->transformed_vector);
    if (!ssx3_renderer_reset_derived_state(r)) return 0;
    r->current.sort_mode = (r->current.sort_mode & ~31u) | selector;
    return 1;
}

static void transpose(float out[16], const float in[16])
{
    for (unsigned row = 0; row < 4; ++row)
        for (unsigned col = 0; col < 4; ++col)
            out[row * 4 + col] = in[col * 4 + row];
}

/* Shader rows are genuine four-float arrays. Preserve their native bounds
 * while transposing across four rows. */
static void transpose_rows(float out[4][4], const float in[16])
{
    for (unsigned row = 0; row < 4; ++row)
        for (unsigned col = 0; col < 4; ++col)
            out[row][col] = in[col * 4 + row];
}

/* 1BB220: update the projection and its derived shader matrices. */
void ssx3_renderer_set_first_transform(struct ssx3_renderer *r, const float in[16])
{
    r->actual_projection_known=0;r->actual_projection_ortho=0;r->actual_projection_default=0;r->actual_projection_full_frame=0;
    r->actual_projection_width=r->actual_projection_height=0;
    memmove(r->first_transform, in, sizeof r->first_transform);
    ssx3_matrix_multiply(r->final_transform, r->first_transform,
                          r->combined_transform);
    transpose(r->transposed_final, r->final_transform);
    transpose_rows(r->glyph_constants+4, r->first_transform);
}
void ssx3_renderer_set_first_projection(struct ssx3_renderer *r,const float in[16],unsigned kind,uint32_t width,uint32_t height,unsigned target_default)
{
    ssx3_renderer_set_first_transform(r,in);
    if(kind!=SSX3_PROJECTION_ORTHOGRAPHIC&&kind!=SSX3_PROJECTION_PERSPECTIVE&&kind!=SSX3_PROJECTION_ORTHOGRAPHIC_FRAME)return;
    r->actual_projection_known=1;r->actual_projection_ortho=kind==SSX3_PROJECTION_ORTHOGRAPHIC||kind==SSX3_PROJECTION_ORTHOGRAPHIC_FRAME;
    r->actual_projection_full_frame=kind==SSX3_PROJECTION_ORTHOGRAPHIC_FRAME;
    r->actual_projection_default=kind==SSX3_PROJECTION_PERSPECTIVE&&target_default;
    r->actual_projection_width=width;r->actual_projection_height=height;
}

/* 1BB040: update the second matrix and recompute both products and their
 * transposed shader constants, retaining the source's operand order. */
void ssx3_renderer_set_second_transform(struct ssx3_renderer *r, const float in[16])
{
    memmove(r->second_transform, in, sizeof r->second_transform);
    ssx3_matrix_multiply(r->combined_transform, r->second_transform,
                          r->base_transform);
    ssx3_matrix_multiply(r->final_transform, r->first_transform,
                          r->combined_transform);
    transpose_rows(r->glyph_constants, r->combined_transform);
    transpose(r->transposed_final, r->final_transform);
}

void ssx3_renderer_set_transform_vector(struct ssx3_renderer *r, const float in[4])
{
    memmove(r->transform_vector, in, sizeof r->transform_vector);
}

/* The command paths select the renderer's shared identity object. Preserve
 * the original identity-specific copy shortcut rather than multiplying by it. */
void ssx3_renderer_restore_standard_transform(struct ssx3_renderer *r)
{
    memcpy(r->base_transform, r->owner->world->identity_matrix, sizeof r->base_transform);
    memcpy(r->transposed_base, r->owner->world->identity_matrix, sizeof r->transposed_base);
    memcpy(r->combined_transform, r->second_transform, sizeof r->combined_transform);
    ssx3_matrix_multiply(r->final_transform, r->first_transform,
                          r->combined_transform);
    transpose_rows(r->glyph_constants, r->combined_transform);
    transpose(r->transposed_final, r->final_transform);
}

int ssx3_renderer_reset_derived_state(struct ssx3_renderer *r)
{
    if (r->selected_matrix && !ssx3_renderer_update_projection_constants(r)) return 0;
    memcpy(r->special_first_rows[2],r->glyph_constants[2],4*sizeof(float));
    memcpy(r->special_final_rows,r->transposed_final,sizeof r->special_final_rows);
    return 1;
}

/* 1CBBB0: select or build a bank-owned camera snapshot. The renderer owner
 * supplies the camera and matrix under its real synchronization. The finite
 * PC24 transform is incomplete for exceptional operands, so this draft must
 * not be activated before native numeric qualification. */
unsigned ssx3_renderer_select_state_snapshot(struct ssx3_renderer *r)
{
    if (!r->matrix_dirty || r->native_error) return r->matrix_previous;
    int32_t bank = r->frame_number % 2;
    if (bank < 0) { r->native_error = 1; return r->matrix_previous; }
    struct ssx3_matrix_slot *slots = r->matrix_banks[bank];
    const struct ssx3_camera_state *camera = r->camera;
    uint32_t aspect_width=camera->aspect_width?camera->aspect_width:4;
    uint32_t aspect_height=camera->aspect_height?camera->aspect_height:3;
    for (unsigned i = 0; i < 32; ++i) {
        struct ssx3_matrix_slot *slot = &slots[i];
        if (slot->projection_kind==camera->projection_kind&&slot->perspective_default==camera->perspective_default&&
            (uint64_t)slot->aspect_width*aspect_height==(uint64_t)aspect_width*slot->aspect_height&&
            slot->aspect_height&&camera_matches(&slot->key, camera, r->camera_matrix)) {
            r->matrix_previous = i;
            r->matrix_dirty = 0;
            return i;
        }
        if (!ssx3_native_float_equal(slot->key.projection, -1.0f)) continue;
        slot->aspect_width=aspect_width;slot->aspect_height=aspect_height;
        slot->perspective_default=camera->perspective_default;
        slot->projection_kind=camera->projection_kind;
        slot->key.projection = camera->projection;
        slot->key.near_depth = camera->near_depth;
        slot->key.far_depth = camera->far_depth;
        for (unsigned j = 0; j < 4; ++j)
            slot->key.viewport[j] = ssx3_float_to_game_int(camera->viewport[j]);
        for (unsigned j = 0; j < 4; ++j)
            slot->viewport[j] = ssx3_float_to_game_int(camera->additional_viewport[j]);
        memcpy(slot->key.vector, camera->vector, sizeof slot->key.vector);
        memcpy(slot->key.matrix, r->camera_matrix, sizeof slot->key.matrix);
        slot->snapshot_parameter = 0.0f;
        memcpy(slot->camera_constants, r->views[r->current_view].fog_snapshot,
               sizeof slot->camera_constants);
        float vector[4];
        memcpy(vector, r->camera_matrix + 12, sizeof vector);
        if (!ssx3_native_pc24_transform(slot->transformed_vector, vector,
                                         r->camera_matrix)) {
            r->native_error = 1;
            return r->matrix_previous;
        }
        slot->transformed_vector[3] = 1.0f;
        memcpy(slot->first_transform, camera->first_transform, sizeof slot->first_transform);
        r->matrix_previous = i;
        ++r->matrix_bank_enabled[bank];
        r->matrix_dirty = 0;
        return i;
    }
    r->matrix_dirty = 0;
    return r->matrix_previous;
}

/* Renderer state setter: the selected snapshot owns the value used by later
 * strip commands. Snapshot selection retains its original side effects. */
void ssx3_renderer_set_snapshot_parameter(struct ssx3_renderer *r, float value)
{
    unsigned slot = ssx3_renderer_select_state_snapshot(r);
    if (r->native_error) return;
    int32_t bank = r->frame_number % 2;
    if (bank < 0) { r->native_error = 1; return; }
    r->matrix_banks[bank][slot].snapshot_parameter = value;
}

/* The source reads the live +C8 property selected by renderer +278 on each
 * weather item. The renderer owner admits the selected view before use. */
float ssx3_renderer_current_effect_density(const struct ssx3_renderer *r)
{
    return r->views[r->current_view].effect_density;
}
