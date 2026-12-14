#include "rendering/startup/graphics_owner.h"
#include "rendering/geometry/primitive_shader.h"
#include "rendering/display/widescreen.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* Source buffers and their owning actors remain live through the actual
 * graphics rendezvous. The Vulkan operation copies both inputs before the
 * rendezvous returns and retains its own copies through its real fence. */
static int draw(struct ssx3_renderer *r,struct ssx3_vk_runtime_draw_request *q)
{
    const struct ssx3_graphics_material_inputs material={.count=q->fragment_kind==SSX3_VK_FRAGMENT_LINE_FOG?0u:1u,.stage={0}};
    return ssx3_graphics_queue_draw(r->graphics,q,&material);
}

static int indices_admit(const struct ssx3_native_buffer *owner,const uint16_t *indices,
                         uint32_t count,size_t *vertex_count)
{
    if (!owner || !owner->backing || !owner->backing->bytes || !indices || !count) return 0;
    const struct ssx3_native_stream *s=owner->backing;
    uintptr_t start=(uintptr_t)s->bytes,at=(uintptr_t)indices;
    if (at<start || at-start>s->size || (size_t)count>(s->size-(at-start))/2u) return 0;
    uint16_t maximum=0;
    for (uint32_t i=0;i<count;i++) {
        uint16_t value;memcpy(&value,(const unsigned char *)indices+(size_t)i*2,2);
        if (value>maximum) maximum=value;
    }
    *vertex_count=(size_t)maximum+1u;
    return 1;
}

static const unsigned char *slice_admit(const struct ssx3_buffer_slice *slice,size_t need)
{
    if (!slice->buffer || !slice->buffer->backing) return NULL;
    const struct ssx3_native_stream *s=slice->buffer->backing;
    if (!s->bytes || slice->offset>s->size || slice->length>s->size-slice->offset ||
        need>slice->length) return NULL;
    return s->bytes+slice->offset;
}

static void viewport_snapshot(const struct ssx3_renderer *r,struct ssx3_vk_shader_viewport *v)
{
    memcpy(v->scale,r->uploaded_viewport_scale,sizeof v->scale);
    memcpy(v->bias,r->uploaded_viewport_bias,sizeof v->bias);
}

int ssx3_renderer_submit_screen_quad(struct ssx3_renderer *r,uint32_t first)
{
    int32_t slot=r->frame_number%3;
    if (slot<0 || !r->quad_streams[slot]) return 0;
    const struct ssx3_native_stream *s=r->quad_streams[slot];
    struct ssx3_vk_screen_quad_vertex vertices[4];
    if (!ssx3_native_screen_quad_decode(vertices,s->bytes,s->size,first)) return 0;
    struct ssx3_vk_runtime_draw_request q={0};
    if (!ssx3_renderer_draw_request(r,&q)) return 0;
    q.vertices=vertices;q.vertex_count=4;
    q.vertex_layout=SSX3_VK_VERTEX_SCREEN_QUAD;
    if(r->graphics->color_target==r->default_color_target){
        q.projection_x_scale=0.0f;q.canvas_x_scale=ssx3_widescreen_scale(q.width,q.height);
        float left=vertices[0].position[0],right=left,top=vertices[0].position[1],bottom=top;
        for(unsigned i=1;i<4;i++){float x=vertices[i].position[0],y=vertices[i].position[1];if(x<left)left=x;if(x>right)right=x;if(y<top)top=y;if(y>bottom)bottom=y;}
        if(left<=0.0f&&right>=640.0f&&top<=0.0f&&bottom>=480.0f)q.canvas_x_scale=0.0f;
    }
    q.fragment_kind=SSX3_VK_FRAGMENT_SCREEN_QUAD;
    q.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
    return draw(r,&q);
}

int ssx3_renderer_submit_indexed_strip(struct ssx3_renderer *r,
                                       const struct ssx3_indexed_strip_command *command)
{
    size_t count;
    if (!indices_admit(command->index_owner,command->indices,command->index_count,&count) ||
        count>SIZE_MAX/sizeof(struct ssx3_vk_indexed_strip_vertex)) return 0;
    const unsigned char *position=slice_admit(&command->streams[0],count*12u);
    const unsigned char *color=slice_admit(&command->streams[1],count*4u);
    const unsigned char *uv=slice_admit(&command->streams[2],count*4u);
    if (!position || !color || !uv) return 0;
    struct ssx3_vk_indexed_strip_vertex *vertices=malloc(count*sizeof *vertices);
    if (!vertices) return 0;
    int ok=ssx3_native_indexed_strip_decode(vertices,count,position,count*12u,color,count*4u,uv,count*4u);
    struct ssx3_vk_indexed_strip_uniforms uniforms={0};
    struct ssx3_vk_shader_viewport viewport;
    memcpy(uniforms.transform,r->special_final_rows,sizeof uniforms.transform);
    memcpy(uniforms.depth_offset,r->primitive_parameters,sizeof uniforms.depth_offset);
    uniforms.uv_scales[0]=r->material_environment[22][1];
    uniforms.uv_scales[1]=r->material_environment[22][2];
    viewport_snapshot(r,&viewport);
    struct ssx3_vk_runtime_draw_request q={0};
    if (ok) ok=ssx3_renderer_draw_request(r,&q);
    if (ok) {
        q.vertices=vertices;q.vertex_count=(uint32_t)count;
        q.indices=command->indices;q.index_count=command->index_count;
        q.vertex_layout=SSX3_VK_VERTEX_INDEXED_STRIP;
        q.fragment_kind=SSX3_VK_FRAGMENT_INDEXED_STRIP;
        if(r->current.texture_id[0]<0&&!r->graphics->bound_texture[0]&&
           r->graphics->raster.blend_enabled&&r->graphics->raster.blend_source==VK_BLEND_FACTOR_ZERO&&
           r->graphics->raster.blend_destination==VK_BLEND_FACTOR_ONE&&r->graphics->raster.blend_operation==VK_BLEND_OP_ADD)
            q.fragment_kind=SSX3_VK_FRAGMENT_LINE_FOG;
        q.indexed_strip_uniforms=&uniforms;q.shader_viewport=&viewport;
        q.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
        ok=draw(r,&q);
    }
    free(vertices);
    return ok;
}

int ssx3_renderer_submit_mesh_strip(struct ssx3_renderer *r,
                                    const struct ssx3_mesh_strip_command *command)
{
    size_t count;
    if (!r->buffer_groups || !indices_admit(command->index_owner,command->indices,command->index_count,&count) ||
        command->primary_group>=512) return 0;
    const struct ssx3_native_buffer_group *group=&r->buffer_groups[command->primary_group];
    int32_t slot=command->primary_selection;
    if (slot<0) slot=group->slots[1].backing?r->frame_number%3:0;
    if (slot<0 || slot>=3 || !group->slots[slot].backing) return 0;
    const struct ssx3_native_stream *primary=group->slots[slot].backing;
    const unsigned char *instance=slice_admit(&command->secondary,144);
    if (!primary->bytes || count>primary->size/24u || !instance) return 0;
    struct ssx3_vk_mesh_strip_uniforms uniforms={0};
    memcpy(uniforms.uv_offset,instance,16);
    memcpy(uniforms.transform,instance+80,64);
    uniforms.alpha=r->material_environment[0][3];
    struct ssx3_vk_shader_viewport viewport;viewport_snapshot(r,&viewport);
    struct ssx3_vk_runtime_draw_request q={0};
    if (!ssx3_renderer_draw_request(r,&q)) return 0;
    unsigned char sampled[SSX3_MESH_STRIP_SAMPLE_CAPACITY][24];
    q.vertices=primary->bytes;q.vertex_count=(uint32_t)count;
    if(command->sample_count){
        if(command->sample_count!=count||count>SSX3_MESH_STRIP_SAMPLE_CAPACITY)return 0;
        memcpy(sampled,primary->bytes,count*sizeof sampled[0]);
        for(size_t i=0;i<count;i++)memcpy(sampled[i],command->sample[i],sizeof command->sample[i]);
        q.vertices=sampled;
    }
    q.indices=command->indices;q.index_count=command->index_count;
    q.vertex_layout=SSX3_VK_VERTEX_MESH_STRIP;
    q.fragment_kind=SSX3_VK_FRAGMENT_MESH_STRIP;
    q.mesh_strip_uniforms=&uniforms;q.shader_viewport=&viewport;
    q.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
    return draw(r,&q);
}
