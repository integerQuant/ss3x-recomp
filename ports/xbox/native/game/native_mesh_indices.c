#include "native_mesh_indices.h"

int ssx3_mesh_remap_part_palette(uint16_t *indices,size_t index_words,
 int16_t palette_count,int16_t strip_count,const uint16_t *bone_map,size_t bone_count)
{
 if(palette_count<0 || strip_count<0) return 0;
 size_t palette=(size_t)palette_count, strip=(size_t)strip_count;
 if(palette>index_words || strip>index_words-palette ||
    ((palette || strip) && !indices) || (palette && !bone_map)) return 0;
 /* Validate the entire palette before publishing any converted entry. */
 for(size_t i=0;i<palette;++i) if(indices[i]>=bone_count) return 0;
 for(size_t i=0;i<palette;++i) indices[i]=bone_map[indices[i]];
 return 1;
}
