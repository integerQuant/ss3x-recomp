#include "rendering/startup/graphics_owner.h"
#include <stdlib.h>

/* Three persistent 0x8000-vertex source allocations correspond to the real
 * rotating stream resources. Mapping/admission is a separate frame operation. */
int ssx3_renderer_streams_open(struct ssx3_renderer *r)
{
    if (r->quad_streams[0] || r->quad_streams[1] || r->quad_streams[2]) return 0;
    for (unsigned i=0;i<3;i++) {
        struct ssx3_native_stream *s=malloc(sizeof *s);
        if (!s) goto fail;
        s->bytes=malloc(0xc0000u);
        if (!s->bytes) {free(s);goto fail;}
        s->size=0xc0000u;
        r->quad_streams[i]=s;
    }
    return 1;
fail:
    for (unsigned i=0;i<3;i++) if (r->quad_streams[i]) {
        free(r->quad_streams[i]->bytes);free(r->quad_streams[i]);r->quad_streams[i]=NULL;
    }
    return 0;
}
/* The renderer owner first closes all real GPU work and retires the banks;
 * frame-number rotation alone is not evidence of either condition. */
int ssx3_renderer_streams_close(struct ssx3_renderer *r)
{
    if (r->graphics && r->graphics->draw_active) return 0;
    r->mapped_quad_vertices=NULL;r->quad_vertices_used=0;
    for (unsigned i=0;i<3;i++) if (r->quad_streams[i]) {
        free(r->quad_streams[i]->bytes);free(r->quad_streams[i]);r->quad_streams[i]=NULL;
    }
    return 1;
}

/* The bank owner has retired its CPU readers. Draw admission synchronously
 * copies this CPU stream to a different, fence-owned Vulkan buffer; the GPU
 * never reads this allocation. The old SDK lock's invalidate/resource wait
 * therefore has no remaining alias here. Real HOST->VERTEX barriers and
 * buffer retirement belong to the copied draw, not to frame-number rotation. */
int ssx3_renderer_streams_select(struct ssx3_renderer *r)
{
    int32_t slot=r->frame_number%3;
    if (slot<0 || !r->graphics || !r->quad_streams[slot]) return 0;
    r->mapped_quad_vertices=r->quad_streams[slot]->bytes;
    r->quad_vertices_used=0;
    return 1;
}
