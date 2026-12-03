#include "native_mesh_owner.h"
#include <stdlib.h>
#include <string.h>
/* Source 1C2697/1C26E2: both morph buffers share one real allocation; the
 * no-target case instead shares one persistent zero float3. */
int ssx3_native_mesh_morph_buffers_open(struct ssx3_native_mesh *mesh)
{
 if(!mesh || mesh->owned_morph_backing || mesh->second_stream[0] || mesh->second_stream[1] ||
    mesh->morph.target_count<0 || mesh->morph.vertex_count<0)return 0;
 size_t one=mesh->morph.target_count?(size_t)mesh->morph.vertex_count*12u:12u;
 if(!one || (mesh->morph.target_count && one>SIZE_MAX/2u))return 0;
 size_t total=mesh->morph.target_count?one*2u:one;
 void *backing=calloc(1,total);if(!backing)return 0;
 mesh->owned_morph_backing=backing;
 mesh->owned_morph_streams[0]=(struct ssx3_native_stream){backing,one};
 mesh->owned_morph_streams[1]=(struct ssx3_native_stream){
    mesh->morph.target_count?(unsigned char *)backing+one:backing,one};
 mesh->second_stream[0]=&mesh->owned_morph_streams[0];
 mesh->second_stream[1]=&mesh->owned_morph_streams[1];
 mesh->morph.positions[0]=(float (*)[3])mesh->owned_morph_streams[0].bytes;
 mesh->morph.positions[1]=(float (*)[3])mesh->owned_morph_streams[1].bytes;
 mesh->morph.active=0;mesh->morph.dirty=0;
 return 1;
}
void ssx3_native_mesh_morph_buffers_close(struct ssx3_native_mesh *mesh)
{
 if(!mesh)return;
 free(mesh->owned_morph_backing);mesh->owned_morph_backing=NULL;
 mesh->second_stream[0]=mesh->second_stream[1]=NULL;
 mesh->morph.positions[0]=mesh->morph.positions[1]=NULL;
 memset(mesh->owned_morph_streams,0,sizeof mesh->owned_morph_streams);
}
