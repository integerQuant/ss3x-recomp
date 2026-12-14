#ifndef SSX3_NATIVE_TERRAIN_LOD_H
#define SSX3_NATIVE_TERRAIN_LOD_H
#include "platform/common/video_quality.h"
#include <stdint.h>
struct ssx3_terrain_lod {
 float slope,offset,detail_slope,detail_offset;
 enum ssx3_host_terrain_detail detail;
};
int ssx3_terrain_lod_init(struct ssx3_terrain_lod *,float,enum ssx3_host_terrain_detail);
void ssx3_terrain_lod_select(const struct ssx3_terrain_lod *,const float [12],const float [4],uint32_t *,uint32_t *,float *);
#endif
