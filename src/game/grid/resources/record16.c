#include "grid/resources/record16.h"
#include "grid/resources/metadata_parent.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
int ssx3_grid_record16_open(struct ssx3_grid_record16 *r,struct ssx3_grid_metadata_parent *p,
 unsigned category,const void *data,size_t size)
{
 if(!r||!p||(!data&&size)||(data&&!size))return EINVAL;if(r->attempted)return r->error;
 if(size){r->bytes=malloc(size);if(!r->bytes)return ENOMEM;memcpy(r->bytes,data,size);}r->size=size;
 r->attempted=1;r->error=ssx3_grid_metadata_parent_publish(p,category,r->bytes,size);
 if(!r->error)r->ready=1;return r->error;
}
void ssx3_grid_record16_close(struct ssx3_grid_record16 *r)
{if(!r)return;free(r->bytes);memset(r,0,sizeof *r);}
