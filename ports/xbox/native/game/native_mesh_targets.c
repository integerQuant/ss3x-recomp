#include "native_mesh_owner.h"
#include <stdlib.h>
#include <string.h>

/* The source's inline previous-weight array has 64 elements.  The asset owner
 * admits each target's native delta backing for the lifetime of the mesh. */
int ssx3_native_mesh_targets_open(struct ssx3_native_mesh *mesh,float *weights,
 const struct ssx3_mesh_morph_target *targets)
{
 if(!mesh || mesh->owned_targets || mesh->owned_previous_weights ||
    mesh->morph.target_count<0 || mesh->morph.target_count>64 ||
    mesh->morph.vertex_count<0) return 0;
 size_t count=(size_t)mesh->morph.target_count;
 if(!count) { mesh->morph.weights=weights; return 1; }
 if(!weights || !targets)return 0;
 for(size_t i=0;i<count;++i) {
  if(targets[i].count>0 && !targets[i].delta)return 0;
  for(int32_t j=0;j<targets[i].count;++j)
   if(targets[i].delta[j].vertex>=(uint16_t)mesh->morph.vertex_count)return 0;
 }
 struct ssx3_mesh_morph_target *owned=malloc(count*sizeof *owned);
 float *previous=calloc(count,sizeof *previous);
 if(!owned || !previous) { free(owned);free(previous);return 0; }
 memcpy(owned,targets,count*sizeof *owned);
 memset(weights,0,count*sizeof *weights);
 mesh->owned_targets=owned;
 mesh->owned_previous_weights=previous;
 mesh->morph.weights=weights;
 mesh->morph.previous_weights=previous;
 mesh->morph.targets=owned;
 return 1;
}
void ssx3_native_mesh_targets_close(struct ssx3_native_mesh *mesh)
{
 if(!mesh)return;
 free(mesh->owned_targets);free(mesh->owned_previous_weights);
 mesh->owned_targets=NULL;mesh->owned_previous_weights=NULL;
 mesh->morph.targets=NULL;mesh->morph.weights=NULL;mesh->morph.previous_weights=NULL;
}
