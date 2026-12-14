#include "rendering/effects/effect_geometry.h"
#include <stdlib.h>
#include <string.h>

/* 1C7090 creates 32768 random F32 words and sequential u16 indices; the
 * remaining words duplicate the first half and wrap its first word. The
 * original PC24 chain ((u-1)*1+0)+1 is exact for u=1.mantissa. */
int ssx3_effect_geometry_open(struct ssx3_effect_geometry *geometry,
                               struct ssx3_game_random *random)
{
    if (!geometry || !random || geometry->positions.bytes || geometry->indices) return 0;
    float *positions=malloc(65537u*sizeof *positions);
    if (!positions) return 0;
    uint16_t *indices=malloc(32768u*sizeof *indices);
    if (!indices) {free(positions);return 0;}
    for (uint32_t i=0;i<32768u;i++) {
        uint32_t bits=(ssx3_game_random_next(random)&0x007fffffu)|0x3f800000u;
        memcpy(&positions[i],&bits,sizeof bits);
        indices[i]=(uint16_t)i;
    }
    memcpy(positions+32768,positions,32768u*sizeof *positions);
    positions[65536]=positions[0];
    geometry->positions.bytes=(unsigned char *)positions;
    geometry->positions.size=65537u*sizeof *positions;
    geometry->indices=indices;
    return 1;
}
int ssx3_effect_geometry_admit(const struct ssx3_effect_geometry *geometry,
                               uint32_t first_word,uint32_t count,uint32_t stride,
                               const void **positions,const uint16_t **sequence)
{
    if (!geometry || !geometry->positions.bytes || !geometry->indices || !positions ||
        !sequence || !stride || count>32768u) return 0;
    /* The original shift is uint32 arithmetic, including wrap. */
    uint32_t offset=first_word<<2;
    size_t bytes=(size_t)count*(size_t)stride;
    if ((size_t)offset>geometry->positions.size || bytes>geometry->positions.size-(size_t)offset) return 0;
    *positions=geometry->positions.bytes+offset;
    *sequence=geometry->indices;
    return 1;
}
int ssx3_effect_geometry_animated_vertices(const struct ssx3_effect_geometry *geometry,
        uint32_t first_word,uint32_t count,struct ssx3_vk_animated_point_vertex **out)
{
    const void *backing;
    const uint16_t *sequence;
    if (!out || *out || !count || !ssx3_effect_geometry_admit(geometry,first_word,count,36,&backing,&sequence)) return 0;
    struct ssx3_vk_animated_point_vertex *vertices=malloc((size_t)count*sizeof *vertices);
    if (!vertices) return 0;
    const unsigned char *source=backing;
    for (uint32_t i=0;i<count;i++) {
        memcpy(&vertices[i],source+(size_t)i*36,36);
        vertices[i].sequence=(int16_t)sequence[i];
        vertices[i].padding=0;
    }
    *out=vertices;
    return 1;
}
void ssx3_effect_geometry_close(struct ssx3_effect_geometry *geometry)
{
    free(geometry->indices);free(geometry->positions.bytes);
    geometry->indices=NULL;geometry->positions.bytes=NULL;geometry->positions.size=0;
}
