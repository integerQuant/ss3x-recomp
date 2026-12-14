#include "rendering/renderer_internal.h"
#include <string.h>
#include <xmmintrin.h>

static __m128 sse_sub(__m128 a, __m128 b)
{ __asm__ volatile ("subps %1, %0" : "+x"(a) : "x"(b)); return a; }
static __m128 sse_add(__m128 a, __m128 b)
{ __asm__ volatile ("addps %1, %0" : "+x"(a) : "x"(b)); return a; }
static __m128 sse_mul(__m128 a, __m128 b)
{ __asm__ volatile ("mulps %1, %0" : "+x"(a) : "x"(b)); return a; }
static __m128 sse_rsqrt(__m128 x)
{ __m128 out; __asm__ volatile ("rsqrtps %1, %0" : "=x"(out) : "x"(x)); return out; }

/* Original recomputes the SIMD normalization four times and takes successive
 * lanes. The host RSQRTPS estimate may differ from the original Pentium III;
 * numeric fidelity and the interleaving of exception flags need qualification
 * before this draft is activated. */
static __m128 normalized_direction(__m128 delta, __m128 three, __m128 half)
{
    __m128 square = sse_mul(delta, delta);
    __m128 sum = sse_add(square, _mm_shuffle_ps(square, square, 0xb1));
    sum = sse_add(sum, _mm_shuffle_ps(sum, sum, 0x4e));
    __m128 reciprocal = sse_rsqrt(sum);
    __m128 t = sse_mul(sum, reciprocal);
    t = sse_mul(t, reciprocal);
    t = sse_sub(three, t);
    t = sse_mul(t, reciprocal);
    t = sse_mul(t, half);
    return sse_mul(t, delta);
}

int ssx3_renderer_upload_environment(struct ssx3_renderer *r, const float value[24][4])
{
    memcpy(r->material_environment, value, 24 * 4 * sizeof(float));
    r->uploaded_environment_scale[0]=value[13][0];
    r->uploaded_environment_scale[1]=value[13][1];
    r->uploaded_grid_uv_scale=value[22][0];
    memcpy(r->uploaded_viewport_scale,value[2],sizeof r->uploaded_viewport_scale);
    memcpy(r->uploaded_viewport_bias,value[3],sizeof r->uploaded_viewport_bias);
    return 1;
}

/* Native environment values and constant storage have process lifetime; a
 * renderer lock covers the source globals, selected camera snapshot and copy.
 * Constants not written by the original remain at their preceding value. */
int ssx3_renderer_apply_environment(struct ssx3_renderer *r,
                                    const struct ssx3_viewport_override *v)
{
    struct ssx3_render_globals *g = r->globals;
    const struct ssx3_environment_inputs *e = &g->environment;
    float *u = &g->shader_environment[0][0];
    const struct ssx3_matrix_slot *slot = r->selected_matrix;
    u[0] = ssx3_native_original_div_f32(e->aspect_numerator, e->aspect_denominator);
    u[1]=0; u[2]=0.5f; u[3]=1.0f;
    u[4] = ssx3_native_original_div_f32(ssx3_native_original_i32_f32(e->display_height),
                                         ssx3_native_original_i32_f32(e->display_width));
    u[5]=2.0f; u[6]=0;
    u[7] = ssx3_native_original_mul_f32(e->fog_scale, 30000.0f);
    if (ssx3_native_float_equal(v->enabled, 0.0f)) {
        if (slot) {
            float width = ssx3_native_original_i32_f32(slot->key.viewport[2]);
            float height = ssx3_native_original_i32_f32(slot->key.viewport[3]);
            u[8] = ssx3_native_original_mul_f32(width, 0.5f);
            u[9] = ssx3_native_original_mul_f32(height, -0.5f);
            u[10] = ssx3_native_original_sub_mul_div_f32(slot->key.far_depth,
                        slot->key.near_depth, 16777215.0f, slot->key.far_depth);
            u[11]=0; u[12]=ssx3_native_original_mul_f32(width,0.5f);
            u[13]=ssx3_native_original_mul_f32(height,0.5f);
            u[14]=ssx3_native_original_mul_div_f32(slot->key.near_depth,16777215.0f,slot->key.far_depth);
            u[15]=0;
            if (!ssx3_native_float_equal(slot->key.projection,0.0f)) {
                u[12]=ssx3_native_original_add_f32(ssx3_native_original_i32_f32(slot->key.viewport[0]),u[12]);
                u[13]=ssx3_native_original_add_f32(ssx3_native_original_i32_f32(slot->key.viewport[1]),u[13]);
            }
        }
    } else {
        /* The original dereferences the selected slot in this branch. */
        u[8]=ssx3_native_original_mul_f32(v->width,0.5f);
        u[9]=ssx3_native_original_mul_f32(v->height,-0.5f);
        u[10]=ssx3_native_original_sub_mul_div_f32(v->far_depth,v->near_depth,16777215.0f,v->far_depth);
        u[11]=0;
        if (ssx3_native_float_equal(slot->key.projection,0.0f)) {
            u[12]=u[8]; u[13]=ssx3_native_original_mul_f32(v->height,0.5f);
        } else {
            u[12]=ssx3_native_original_add_f32(u[8],v->x);
            u[13]=ssx3_native_original_mul_add_f32(v->height,0.5f,v->y);
        }
        u[14]=ssx3_native_original_mul_div_f32(v->near_depth,16777215.0f,v->far_depth);
        u[15]=0;
    }
    memcpy(u+16,e->material,13*sizeof(float));
    u[29]=u[30]=u[31]=1.0f;
    if (slot) {
        memcpy(u+32,slot->camera_constants+1,3*sizeof(float));
        float camera_fog_density;
        memcpy(&camera_fog_density, &slot->camera_constants[0], sizeof camera_fog_density);
        u[35]=e->fog_enabled?ssx3_native_original_div_f32(camera_fog_density,100000.0f):0.0f;
    } else {
        memcpy(u+32,g->fog_color+1,3*sizeof(float));
        u[35]=e->fog_enabled?ssx3_native_original_div_f32(e->fog_density,100000.0f):0.0f;
    }
    u[36]=ssx3_native_original_div_f32(-1.0f,e->depth_divisor);
    u[37]=ssx3_native_original_div_f32(e->depth_offset_valid?e->depth_offset:-999999.0f,e->depth_divisor);
    u[38]=0;u[39]=1.0f;
    memcpy(u+40,r->transform_vector,4*sizeof(float));
    g->native_fog.mode=e->fog_mode;
    g->native_fog.start=e->fog_start;g->native_fog.end=e->fog_end;
    g->native_fog.density=u[35];g->fog_dirty=1;
    u[44]=0;u[45]=1;u[46]=2;u[47]=3;u[48]=u[49]=0;u[50]=640;u[51]=480;
    u[52]=e->environment_scale[0];u[53]=e->environment_scale[1];u[54]=255;u[55]=256;
    u[56]=r->environment_dimensions[0];u[57]=r->environment_dimensions[1];u[58]=u[59]=0;
    memcpy(u+60,e->material_tail,7*sizeof(float));u[67]=e->material_extra;
    __m128 delta=sse_sub(_mm_loadu_ps(e->direction_target),_mm_loadu_ps(e->direction_origin));
    __m128 three=_mm_loadu_ps(e->normal_three),half=_mm_loadu_ps(e->normal_half);
    for (unsigned i=0;i<4;++i) {
        float lanes[4];_mm_storeu_ps(lanes,normalized_direction(delta,three,half));u[68+i]=lanes[i];
    }
    memcpy(u+72,e->world_vector,4*sizeof(float));
    for (unsigned i=0;i<8;++i) u[76+i]=ssx3_native_original_div_f32(e->ratio_numerator[i],e->ratio_denominator[i]);
    for (unsigned i=0;i<3;++i) u[88+i]=ssx3_native_original_mul_div_f32(e->extra_numerator[i],e->extra_scale[i],e->extra_denominator[i]);
    u[91]=ssx3_native_original_div_f32(e->terminal_numerator,e->terminal_denominator);
    memcpy(u+92,e->source_words,4*sizeof(float));
    return ssx3_renderer_upload_environment(r,g->shader_environment);
}
int ssx3_renderer_update_projection_constants(struct ssx3_renderer *r)
{
    const struct ssx3_viewport_override zero={0};
    return ssx3_renderer_apply_environment(r,&zero);
}
