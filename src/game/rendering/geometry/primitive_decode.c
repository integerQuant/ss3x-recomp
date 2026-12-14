#include "rendering/geometry/primitive_shader.h"
#include <string.h>

int ssx3_native_screen_quad_decode(struct ssx3_vk_screen_quad_vertex out[4],
 const void *backing,size_t backing_size,uint32_t first_vertex)
{
    /* Last source fetch extends four bytes beyond the fourth stride. */
    uint64_t start=(uint64_t)first_vertex*24u;
    if (!backing || start>backing_size || 100u>backing_size-start) return 0;
    const unsigned char *source=(const unsigned char *)backing+(size_t)start;
    for (unsigned i=0;i<4;i++) {
        memcpy(out[i].position,source+i*24,16);
        memcpy(&out[i].color_bgra,source+i*24+16,4);
        memcpy(out[i].uv,source+i*24+20,8);
    }
    return 1;
}

int ssx3_native_indexed_strip_decode(struct ssx3_vk_indexed_strip_vertex *out,
 size_t count,const void *positions,size_t position_bytes,
 const void *colors,size_t color_bytes,const void *uv,size_t uv_bytes)
{
    /* Admit all three entire source spans once before any destination write. */
    if (!out || !positions || !colors || !uv || count>position_bytes/12u ||
        count>color_bytes/4u || count>uv_bytes/4u) return 0;
    const unsigned char *p=positions,*c=colors,*t=uv;
    for (size_t i=0;i<count;i++) {
        memcpy(out[i].position,p+i*12,12);
        memcpy(&out[i].color_bgra,c+i*4,4);
        memcpy(out[i].uv,t+i*4,4);
    }
    return 1;
}
