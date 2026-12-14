#ifndef SSX3_NATIVE_MESH_INDICES_H
#define SSX3_NATIVE_MESH_INDICES_H
#include <stddef.h>
#include <stdint.h>
/* The mesh asset owner supplies the writable native backing of the entire palette
 * prefix followed by strip indices. Bone mapping entries are decoded native
 * u16 selectors, not source offsets, and do not alias the writable backing. Shared source spans must remain shared. */
int ssx3_mesh_remap_part_palette(uint16_t *indices,size_t index_words,
 int16_t palette_count,int16_t strip_count,const uint16_t *bone_map,size_t bone_count);
#endif
