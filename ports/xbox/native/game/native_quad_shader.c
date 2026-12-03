#include "native_renderer_internal.h"

/* Authenticated quad vertex program moves position, primary color and first
 * texture coordinate unchanged. Format decoding and clip/presentation rules
 * belong to the native stream and graphics owner respectively. */
void ssx3_native_quad_vertex_transform(struct ssx3_quad_vertex_attributes *out,
                                        const struct ssx3_quad_vertex_attributes *in)
{
    *out = *in;
}
