#include "rendering/buffers/buffer_group_storage.h"
#include "rendering/renderer/internal.h"
#include <stdlib.h>
int ssx3_renderer_buffer_group_storage_open(struct ssx3_renderer *r)
{
 if(!r || r->buffer_groups)return 0;
 r->buffer_groups=malloc(512u*sizeof *r->buffer_groups);
 return r->buffer_groups!=NULL;
}
void ssx3_renderer_buffer_group_storage_initialize(struct ssx3_renderer *r)
{
 /* 1C6770 calls 1BBA10(NULL) for all three wrappers in each group. */
 for(unsigned i=0;i<512;i++) {
  for(unsigned j=0;j<3;j++)r->buffer_groups[i].slots[j].backing=NULL;
  r->buffer_groups[i].owned=0;
 }
}
int ssx3_renderer_buffer_group_storage_close(struct ssx3_renderer *r)
{
 if(!r || !r->buffer_groups)return 1;
 if(r->buffer_groups_live)return 0;
 free(r->buffer_groups);r->buffer_groups=NULL;
 return 1;
}
