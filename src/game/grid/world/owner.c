#include "rendering/startup/graphics_owner.h"
#include <string.h>

/* The load/asset owner admits the persistent geometry and index data. Frame
 * rotation selects the real backing before command execution, as 1C28F0 did. */
int ssx3_renderer_grid_resolve(struct ssx3_renderer *r,
                                struct ssx3_native_grid_selection *out)
{
    if (!out || !r->grid_geometry) return 0;
    struct ssx3_native_grid_geometry *geometry=r->grid_geometry;
    int32_t slot=geometry->rotates?r->frame_number%3:0;
    if (slot<0 || !geometry->streams[slot] || !geometry->streams[slot]->bytes) return 0;
    out->geometry=geometry;out->stream=geometry->streams[slot];return 1;
}
int ssx3_renderer_grid_bind(struct ssx3_renderer *r,const struct ssx3_native_grid_selection *selection,
                            uint32_t byte_offset,enum ssx3_grid_material material,
                            const float transform[16])
{
    struct ssx3_graphics *g=r->graphics;
    if (!selection || !selection->geometry || !selection->stream ||
        byte_offset>selection->stream->size ||
        (material==SSX3_GRID_TRANSFORMED && !transform)) return 0;
    g->grid_binding.geometry=selection->geometry;
    g->grid_binding.stream=selection->stream;
    g->grid_binding.byte_offset=byte_offset;g->grid_binding.material=material;
    if (material==SSX3_GRID_TRANSFORMED)
        memcpy(g->grid_binding.projected_uv_rows,transform,sizeof g->grid_binding.projected_uv_rows);
    return 1;
}
int ssx3_renderer_grid_unbind(struct ssx3_renderer *r)
{
    /* Binding is native owner state; queued/submitted Vulkan work owns its
     * own copied vertex/index bytes and its actual GPU fence. */
    memset(&r->graphics->grid_binding,0,sizeof r->graphics->grid_binding);
    return 1;
}

/* Material selection names the texture inputs consumed by the three
 * authenticated fragment programs. Draw admission takes independent leases
 * for these bound stages before publishing any Vulkan work. */
int ssx3_renderer_grid_material_inputs(enum ssx3_grid_material material,
                                       struct ssx3_graphics_material_inputs *inputs)
{
    if (!inputs) return 0;
    switch (material) {
    case SSX3_GRID_STANDARD:
        *inputs=(struct ssx3_graphics_material_inputs){.count=2,.stage={0,1}};
        return 1;
    case SSX3_GRID_ALTERNATE:
        *inputs=(struct ssx3_graphics_material_inputs){.count=3,.stage={0,1,2}};
        return 1;
    case SSX3_GRID_TRANSFORMED:
        *inputs=(struct ssx3_graphics_material_inputs){.count=1,.stage={0}};
        return 1;
    }
    return 0;
}
