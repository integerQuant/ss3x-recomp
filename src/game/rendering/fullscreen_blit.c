#include "rendering/renderer_internal.h"

/* 1CD890 writes four XY/texel-coordinate tuples to its real 16-byte stream.
 * The original FILD stores are signed and use the native numeric policy. */
void ssx3_native_fullscreen_blit_vertices(struct ssx3_fullscreen_blit_vertex out[4],
                                          int32_t width,int32_t height)
{
    float x=ssx3_native_original_i32_f32(width);
    float y=ssx3_native_original_i32_f32(height);
    out[0]=(struct ssx3_fullscreen_blit_vertex){0,0,0,0};
    out[1]=(struct ssx3_fullscreen_blit_vertex){x,0,640,0};
    out[2]=(struct ssx3_fullscreen_blit_vertex){0,y,0,480};
    out[3]=(struct ssx3_fullscreen_blit_vertex){x,y,640,480};
}
