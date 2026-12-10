#include "native_graphics_owner.h"
#include "native_renderer_owner.h"
#include "native_mesh_decode.h"
#include "native_widescreen.h"
#include <stdlib.h>
#include <string.h>

/* Exact UNORM8-to-binary32 RNE conversion using integer arithmetic, so
 * GPU color interpretation cannot raise inexact on the game CPU thread. */
static float unorm8_float(uint8_t value)
{
    uint32_t bits=0;
    if (value) {
        uint32_t numerator=value;
        int exponent=0;
        while (numerator<255u) {numerator<<=1;--exponent;}
        uint64_t scaled=(uint64_t)numerator<<23;
        uint32_t significand=(uint32_t)(scaled/255u),remainder=(uint32_t)(scaled%255u);
        if (remainder*2u>255u || (remainder*2u==255u && (significand&1u))) ++significand;
        if (significand==(1u<<24)) {significand>>=1;++exponent;}
        bits=((uint32_t)(exponent+127)<<23)|(significand&0x7fffffu);
    }
    float result;memcpy(&result,&bits,sizeof result);return result;
}

/* The renderer's native viewport is already clipped by the camera owner. The
 * vertex algorithms express game viewport scale/bias; Vulkan uses the full
 * target viewport and the genuine clipped rectangle as scissor. */
int ssx3_renderer_draw_request(struct ssx3_renderer *r,struct ssx3_vk_runtime_draw_request *q)
{
    struct ssx3_graphics *g=r->graphics;
    struct ssx3_render_globals *world=r->globals;
    if (world->fog_dirty) {
        const struct ssx3_native_fog_input fog={world->native_fog.enabled,world->native_fog.mode,
            world->native_fog.start,world->native_fog.end,world->native_fog.density};
        ssx3_graphics_update_fog(g,&fog);
        world->fog_dirty=0;
    }
    int32_t x=g->viewport[0],y=g->viewport[1],width=g->viewport[2],height=g->viewport[3];
    if (width<0 || height<0 || !g->target_width || !g->target_height) return 0;
    int logical=g->color_target==r->default_color_target;
    uint32_t logical_width=logical?640u:g->target_width,logical_height=logical?480u:g->target_height;
    int64_t x0=x>0?x:0,y0=y>0?y:0;
    int64_t x1=(int64_t)x+width,y1=(int64_t)y+height;
    if (x0>(int64_t)logical_width) x0=logical_width;
    if (y0>(int64_t)logical_height) y0=logical_height;
    if (x1<0) x1=0;if (y1<0) y1=0;
    if (x1>(int64_t)logical_width) x1=logical_width;
    if (y1>(int64_t)logical_height) y1=logical_height;
    if(x1<x0)x1=x0;if(y1<y0)y1=y0;
    q->width=g->target_width;q->height=g->target_height;
    q->logical_width=logical_width;q->logical_height=logical_height;
    q->canvas_x_scale=q->projection_x_scale=0.0f;
    q->texture_quality_eligible=r->actual_projection_known&&!r->actual_projection_ortho;
    if(logical&&r->actual_projection_known){
        if(r->actual_projection_ortho){if(!r->actual_projection_full_frame)q->canvas_x_scale=ssx3_widescreen_scale(g->target_width,g->target_height);}
        else if(r->actual_projection_default&&r->actual_projection_width&&r->actual_projection_height&&
            (uint64_t)r->actual_projection_width*g->target_height!=(uint64_t)r->actual_projection_height*g->target_width)
            q->projection_x_scale=ssx3_widescreen_scale(g->target_width,g->target_height)/ssx3_widescreen_scale(r->actual_projection_width,r->actual_projection_height);
    }
    uint32_t px0=(uint32_t)((uint64_t)x0*g->target_width/logical_width),py0=(uint32_t)((uint64_t)y0*g->target_height/logical_height);
    uint32_t px1=(uint32_t)((uint64_t)x1*g->target_width/logical_width),py1=(uint32_t)((uint64_t)y1*g->target_height/logical_height);
    q->scissor_x=px0;q->scissor_y=py0;q->scissor_width=px1-px0;q->scissor_height=py1-py0;
    q->viewport=(VkViewport){0,0,(float)g->target_width,(float)g->target_height,0,1};
    q->fog_enabled=g->fog_state.control[0];
    q->fog_curve=(enum ssx3_vk_fog_curve)g->fog_state.control[1];
    q->fog_bias=g->fog_state.parameters[0];q->fog_slope=g->fog_state.parameters[1];
    for (unsigned i=0;i<4;i++) q->fog_color[i]=unorm8_float(g->fog_rgba[i]);
    return 1;
}
static int submit_one(struct ssx3_graphics *g,struct ssx3_vk_runtime_draw_request *q,int textured)
{
    /* Admission owns the copied draw; flush performs the actual GPU work. */
    const struct ssx3_graphics_material_inputs inputs={.count=textured?1u:0u,.stage={0}};
    return ssx3_graphics_queue_draw(g,q,&inputs);
}
int ssx3_renderer_submit_glyph(struct ssx3_renderer *r,uint32_t first,uint32_t count,unsigned billboard)
{
    int32_t frame_slot=r->frame_number%3;
    if (frame_slot<0 || billboard>1 || !count) return 0;
    const struct ssx3_native_stream *stream=r->quad_streams[frame_slot];
    size_t stride=billboard?sizeof(struct ssx3_vk_billboard_vertex):sizeof(struct ssx3_vk_glyph_vertex);
    if (!stream || !stream->bytes || (uint64_t)first*stride>stream->size ||
        (uint64_t)count*stride>stream->size-(uint64_t)first*stride) return 0;
    struct ssx3_vk_glyph_uniforms uniforms={0};
    memcpy(uniforms.first_transform,r->special_first_rows,sizeof uniforms.first_transform);
    memcpy(uniforms.final_transform,r->special_final_rows,sizeof uniforms.final_transform);
    memcpy(uniforms.viewport_scale,r->uploaded_viewport_scale,sizeof uniforms.viewport_scale);
    memcpy(uniforms.viewport_bias,r->uploaded_viewport_bias,sizeof uniforms.viewport_bias);
    struct ssx3_vk_runtime_draw_request request={0};
    if (!ssx3_renderer_draw_request(r,&request)) return 0;
    request.vertices=stream->bytes+(size_t)first*stride;request.vertex_count=count;
    request.vertex_layout=billboard?SSX3_VK_VERTEX_BILLBOARD:SSX3_VK_VERTEX_GLYPH;
    request.glyph_uniforms=&uniforms;request.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
    request.fragment_kind=SSX3_VK_FRAGMENT_TEXTURE_MODULATE;
    return submit_one(r->graphics,&request,1);
}

int ssx3_renderer_submit_stream(struct ssx3_renderer *r,uint32_t first,uint32_t count,
                                VkPrimitiveTopology topology,int textured)
{
    int32_t frame_slot=r->frame_number%3;
    if (frame_slot<0 || !count) return 0;
    const struct ssx3_native_stream *stream=r->quad_streams[frame_slot];
    size_t stride=sizeof(struct ssx3_vk_glyph_vertex);
    if (!stream || !stream->bytes || (uint64_t)first*stride>stream->size ||
        (uint64_t)count*stride>stream->size-(uint64_t)first*stride) return 0;
    struct ssx3_vk_glyph_uniforms uniforms={0};
    memcpy(uniforms.final_transform,r->special_final_rows,sizeof uniforms.final_transform);
    memcpy(uniforms.viewport_scale,r->uploaded_viewport_scale,sizeof uniforms.viewport_scale);
    memcpy(uniforms.viewport_bias,r->uploaded_viewport_bias,sizeof uniforms.viewport_bias);
    struct ssx3_vk_runtime_draw_request request={0};
    if (!ssx3_renderer_draw_request(r,&request)) return 0;
    request.vertices=stream->bytes+(size_t)first*stride;request.vertex_count=count;
    request.vertex_layout=SSX3_VK_VERTEX_GLYPH;request.glyph_uniforms=&uniforms;
    request.topology=topology;
    request.fragment_kind=textured?SSX3_VK_FRAGMENT_TEXTURE_MODULATE:SSX3_VK_FRAGMENT_LINE_FOG;
    return submit_one(r->graphics,&request,textured);
}

/* The capture source is already an actual sample-capable native image. Its
 * stable borrowed surface view replaces the original temporary SDK header
 * reinterpretation; the Vulkan backend performs the real layout barrier. */
int ssx3_renderer_submit_capture_blit(struct ssx3_renderer *r,
                                      const struct ssx3_fullscreen_blit_vertex vertices[4])
{
    struct ssx3_vk_runtime_draw_request request={0};
    if (!vertices || !ssx3_renderer_draw_request(r,&request)) return 0;
    request.vertices=vertices;request.vertex_count=4;
    request.vertex_layout=SSX3_VK_VERTEX_BLIT;
    request.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
    request.fragment_kind=SSX3_VK_FRAGMENT_TEXTURE_OPAQUE;
    return submit_one(r->graphics,&request,1);
}

/* The process sphere is real admitted native geometry. The original quad
 * sequence becomes two same-winding Vulkan triangles per four vertices. */
int ssx3_renderer_submit_sphere(struct ssx3_renderer *r,const struct ssx3_quad_batch_command *command)
{
    if (!r->owner || !r->owner->world || !command) return 0;
    const struct ssx3_native_sphere *sphere=&r->owner->world->sphere;
    if (!sphere->vertices || sphere->count!=256) return 0;
    uint16_t indices[384];
    for (unsigned quad=0;quad<64;quad++) {
        uint16_t first=(uint16_t)(quad*4);
        indices[quad*6+0]=(uint16_t)(first+1);indices[quad*6+1]=(uint16_t)(first+2);
        indices[quad*6+2]=first;indices[quad*6+3]=(uint16_t)(first+2);
        indices[quad*6+4]=(uint16_t)(first+3);indices[quad*6+5]=first;
    }
    struct ssx3_vk_sphere_uniforms uniforms={0};
    memcpy(uniforms.center_radius,command->first_xyz,3*sizeof(float));
    uniforms.center_radius[3]=command->first_w;
    memcpy(uniforms.color_rgba,command->second_xyz,3*sizeof(float));
    uniforms.color_rgba[3]=command->second_w;
    memcpy(uniforms.view_origin_offset,r->transform_vector,sizeof uniforms.view_origin_offset);
    memcpy(uniforms.facing_parameters,r->uploaded_environment_scale,sizeof r->uploaded_environment_scale);
    memcpy(uniforms.final_transform,r->special_final_rows,sizeof uniforms.final_transform);
    memcpy(uniforms.viewport_scale,r->uploaded_viewport_scale,sizeof uniforms.viewport_scale);
    memcpy(uniforms.viewport_bias,r->uploaded_viewport_bias,sizeof uniforms.viewport_bias);
    struct ssx3_vk_runtime_draw_request request={0};
    if (!ssx3_renderer_draw_request(r,&request)) return 0;
    request.vertices=sphere->vertices;request.vertex_count=sphere->count;
    request.indices=indices;request.index_count=384;
    request.vertex_layout=SSX3_VK_VERTEX_SPHERE;request.sphere_uniforms=&uniforms;
    request.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    request.fragment_kind=SSX3_VK_FRAGMENT_SPHERE_FOG;
    return submit_one(r->graphics,&request,1);
}

int ssx3_renderer_grid_draw(struct ssx3_renderer *r,struct ssx3_native_grid_geometry *geometry,
                             uint32_t grid_index)
{
    struct ssx3_graphics *g=r->graphics;
    if (!geometry || geometry!=g->grid_binding.geometry || !g->grid_binding.stream ||
        grid_index>=geometry->lod_count || !geometry->lods || !geometry->indices) return 0;
    const struct ssx3_native_grid_lod *lod=&geometry->lods[grid_index];
    /* Original arithmetic is modulo 32 bits. The real source index backing
     * and the complete referenced vertex range are admitted once here. */
    uint32_t index_count=(lod->dimension-1u)*lod->dimension*2u;
    if (!index_count || (size_t)lod->first_index>geometry->index_count ||
        (size_t)index_count>geometry->index_count-(size_t)lod->first_index) return 0;
    const uint16_t *indices=geometry->indices+lod->first_index;
    uint32_t maximum=0;
    for (uint32_t i=0;i<index_count;i++) if (indices[i]>maximum) maximum=indices[i];
    uint32_t vertex_count=maximum+1u;
    const struct ssx3_native_stream *stream=g->grid_binding.stream;
    size_t offset=g->grid_binding.byte_offset;
    if (!stream->bytes || offset>stream->size ||
        (uint64_t)vertex_count*sizeof(struct ssx3_vk_grid_vertex)>stream->size-offset) return 0;
    struct ssx3_vk_grid_uniforms uniforms={0};
    memcpy(uniforms.final_transform,r->special_final_rows,sizeof uniforms.final_transform);
    memcpy(uniforms.viewport_scale,r->uploaded_viewport_scale,sizeof uniforms.viewport_scale);
    memcpy(uniforms.viewport_bias,r->uploaded_viewport_bias,sizeof uniforms.viewport_bias);
    memcpy(uniforms.projected_uv_rows,g->grid_binding.projected_uv_rows,sizeof uniforms.projected_uv_rows);
    uniforms.parameters[0]=r->uploaded_grid_uv_scale;
    uniforms.parameters[1]=0.5f; /* Source constant c0.z. */
    struct ssx3_vk_runtime_draw_request request={0};
    if (!ssx3_renderer_draw_request(r,&request)) return 0;
    request.vertices=stream->bytes+offset;request.vertex_count=vertex_count;
    request.indices=indices;request.index_count=index_count;
    request.grid_uniforms=&uniforms;request.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
    struct ssx3_graphics_material_inputs inputs;
    if (!ssx3_renderer_grid_material_inputs(g->grid_binding.material,&inputs)) return 0;
    switch (g->grid_binding.material) {
    case SSX3_GRID_STANDARD:
        request.vertex_layout=SSX3_VK_VERTEX_GRID_STANDARD;
        request.fragment_kind=SSX3_VK_FRAGMENT_GRID_STANDARD;break;
    case SSX3_GRID_ALTERNATE:
        request.vertex_layout=SSX3_VK_VERTEX_GRID_REFLECTED;
        request.fragment_kind=SSX3_VK_FRAGMENT_GRID_REFLECTED;break;
    case SSX3_GRID_TRANSFORMED:
        request.vertex_layout=SSX3_VK_VERTEX_GRID_PROJECTED;
        request.fragment_kind=SSX3_VK_FRAGMENT_GRID_PROJECTED;break;
    default:return 0;
    }
    return ssx3_graphics_queue_draw(g,&request,&inputs);
}

/* Original ARL floors the float palette row. This integer-only admission
 * checks just the vertices actually fetched by this indexed part, without
 * raising floating-point exceptions on the Source actor. */
static int mesh_palette_row(float value,unsigned row_count)
{
    uint32_t bits;memcpy(&bits,&value,sizeof bits);
    uint32_t absolute=bits&0x7fffffffu,exponent=absolute>>23;
    if (exponent==255u || ((bits>>31)!=0u && exponent!=0u)) return 0;
    unsigned row=0;
    if (exponent>=127u) {
        unsigned shift=exponent-127u;
        if (shift>=8u) return 0;
        row=((absolute&0x7fffffu)|0x800000u)>>(23u-shift);
    }
    return row<row_count && row_count-row>=4u;
}

/* 1CCF20: source-backed mesh and live selected palette are admitted for the
 * duration of this operation. The Vulkan owner copies vertex and index bytes
 * at begin and owns its separate buffers through the actual submission. */
int ssx3_renderer_submit_mesh(struct ssx3_renderer *r,const struct ssx3_mesh_draw_command *c,int reflected,
 const struct ssx3_mesh_part *part,const struct ssx3_native_stream *first,
 const struct ssx3_native_stream *morph,size_t morph_stride)
{
    if (!r || !c || !part || part->palette_count<0 || part->palette_count>32 || part->index_count<=0 ||
        !part->palette_and_strip_indices ||
        (size_t)part->palette_count+(size_t)part->index_count>part->palette_and_strip_count ||
        !first || !first->bytes || !morph || !morph->bytes || (morph_stride!=0 && morph_stride!=12)) return 0;
    if(c->part_palette.count!=(size_t)part->palette_count)return 0;
    struct ssx3_vk_mesh_uniforms uniforms={0};
    for (unsigned i=0;i<(unsigned)part->palette_count;i++)
        memcpy((unsigned char *)&uniforms+offsetof(struct ssx3_vk_mesh_uniforms,palette_rows)+i*16*sizeof(float),
               c->part_palette.matrices[i],16*sizeof(float));
    const uint16_t *indices=part->palette_and_strip_indices+part->palette_count;
    uint32_t maximum=0;
    for (int i=0;i<part->index_count;i++) if(indices[i]>maximum)maximum=indices[i];
    size_t vertex_count=(size_t)maximum+1u;
    if (vertex_count>SIZE_MAX/sizeof(struct ssx3_vk_mesh_vertex)) return 0;
    if (vertex_count>r->mesh_scratch_cap) {
        struct ssx3_vk_mesh_vertex *grown=realloc(r->mesh_scratch,vertex_count*sizeof *grown);
        if (!grown) return 0;
        r->mesh_scratch=grown;r->mesh_scratch_cap=vertex_count;
    }
    struct ssx3_vk_mesh_vertex *vertices=r->mesh_scratch;
    int ok=ssx3_native_mesh_decode_vertices(vertices,vertex_count,first->bytes,
                                            first->size,morph->bytes,morph->size,morph_stride);
    if (ok)for(int i=0;i<part->index_count;i++)
        if(!mesh_palette_row(vertices[indices[i]].palette_row,(unsigned)part->palette_count*4u)){ok=0;break;}
    if (ok) {
        memcpy((unsigned char *)&uniforms+offsetof(struct ssx3_vk_mesh_uniforms,lighting_constant),
               &c->lighting,sizeof c->lighting);
        memcpy(uniforms.projected_normal_rows,r->combined_transform,sizeof uniforms.projected_normal_rows);
        memcpy(uniforms.final_transform,r->special_final_rows,sizeof uniforms.final_transform);
        memcpy(uniforms.viewport_scale,r->uploaded_viewport_scale,sizeof uniforms.viewport_scale);
        memcpy(uniforms.viewport_bias,r->uploaded_viewport_bias,sizeof uniforms.viewport_bias);
        struct ssx3_vk_runtime_draw_request request={0};
        ok=ssx3_renderer_draw_request(r,&request);
        if(ok){
            request.vertices=vertices;request.vertex_count=(uint32_t)vertex_count;
            request.indices=indices;request.index_count=(uint32_t)part->index_count;
            request.vertex_layout=SSX3_VK_VERTEX_MESH;request.mesh_uniforms=&uniforms;
            request.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
            request.fragment_kind=reflected?SSX3_VK_FRAGMENT_MESH_REFLECTED:SSX3_VK_FRAGMENT_MESH_BASIC;
            const struct ssx3_graphics_material_inputs inputs={.count=reflected?3u:1u,.stage={0,1,2}};
            ok=ssx3_graphics_queue_draw(r->graphics,&request,&inputs);
        }
    }
    return ok;
}
