#ifndef SSX3_NATIVE_BUFFER_GROUPS_H
#define SSX3_NATIVE_BUFFER_GROUPS_H
#include "rendering/renderer/internal.h"
/* These operations run on the renderer resource actor. The caller retires
 * every queued CPU reader before replacing or destroying a group. A failed
 * open can leave a partial group in *id for the same owner to close. */
int ssx3_renderer_buffer_group_open(struct ssx3_renderer *,size_t bytes,
                                    unsigned triple,uint32_t *id);
int ssx3_renderer_buffer_group_close(struct ssx3_renderer *,uint32_t id);
#endif
