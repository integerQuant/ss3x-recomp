#ifndef SSX3_NATIVE_EFFECT_GEOMETRY_H
#define SSX3_NATIVE_EFFECT_GEOMETRY_H
#include "rendering/renderer/internal.h"
#include "services/numeric/game_random.h"
#include <stdint.h>

/* The process-owned game RNG is shared with every other original consumer. */
struct ssx3_effect_geometry {
    struct ssx3_native_stream positions;
    uint16_t *indices;
};
int ssx3_effect_geometry_open(struct ssx3_effect_geometry *,struct ssx3_game_random *);
/* One operation admission validates the complete backing range. The caller
 * keeps this owner alive until the native draw has copied the source bytes. */
int ssx3_effect_geometry_admit(const struct ssx3_effect_geometry *,uint32_t first_word,
                               uint32_t count,uint32_t stride,const void **positions,
                               const uint16_t **sequence);
/* Caller owns the native interleaved copy until synchronous draw admission. */
int ssx3_effect_geometry_animated_vertices(const struct ssx3_effect_geometry *,
        uint32_t first_word,uint32_t count,struct ssx3_vk_animated_point_vertex **);
void ssx3_effect_geometry_close(struct ssx3_effect_geometry *);
#endif
