#define _POSIX_C_SOURCE 200112L
#include "platform/common/aligned.h"
#include "services/process/grid_capacity.h"
#include <stdlib.h>
#include <string.h>
#include <errno.h>
int ssx3_grid_capacity_open(struct ssx3_grid_capacity *a,const uint32_t counts[3],const uint32_t sizes[3])
{
 if(!a||!counts||!sizes)return EINVAL;
 if(a->opened)return EBUSY;
 a->opened=1;
 for(unsigned i=0;i<3;i++){
  struct ssx3_grid_capacity_pool *p=&a->pools[i];p->count=counts[i];p->block_size=sizes[i];
  if(!p->count)continue;
  if(!p->block_size||p->count>SIZE_MAX/sizeof *p->blocks)return EINVAL;
  p->blocks=calloc(p->count,sizeof *p->blocks);if(!p->blocks)return ENOMEM;
  for(size_t j=0;j<p->count;j++){
   void *memory=NULL;int e=ssx3_host_allocate_128(&memory,p->block_size);if(e)return e;
   p->blocks[j].bytes=memory;
   p->blocks[j].size=p->block_size;p->blocks[j].next=j+1<p->count?&p->blocks[j+1]:NULL;
   ++p->available;
  }
  p->free=p->blocks;
 }
 return 0;
}
int ssx3_grid_capacity_open_section(struct ssx3_grid_capacity *a,unsigned index,const char *name)
{
 if(!a||!a->opened||index>=255||!name||a->sections[index].pool)return EINVAL;
 int sky=!strncmp(name,"ASKY",4)||!strncmp(name,"BSKY",4)||!strncmp(name,"CSKY",4)||!strncmp(name,"DSKY",4)||!strncmp(name,"ESKY",4);
 a->sections[index].pool=&a->pools[sky?1:2];return 0;
}
static struct ssx3_grid_capacity_block *take(struct ssx3_grid_capacity_section *s)
{
 struct ssx3_grid_capacity_block *b=s->pool->free;if(!b)return NULL;
 s->pool->free=b->next;--s->pool->available;b->used=0;b->next=s->blocks;s->blocks=b;s->current=b;return b;
}
void *ssx3_grid_capacity_allocate(struct ssx3_grid_capacity *a,unsigned index,size_t size,unsigned shift)
{
 if(!a||index>=255||shift>15||!a->sections[index].pool)return NULL;
 struct ssx3_grid_capacity_section *s=&a->sections[index];size_t alignment=(size_t)4<<shift;
 struct ssx3_grid_capacity_block *start=s->current?s->current:take(s);if(!start)return NULL;
 struct ssx3_grid_capacity_block *b=start;
 size_t padding=(alignment-(b->used%alignment))%alignment;
 if(b->used<=SIZE_MAX-padding&&size<SIZE_MAX-b->used-padding&&b->used+padding+size<b->size){
  unsigned char *out=b->bytes+b->used+padding;b->used+=padding+size;return out;
 }
 for(b=s->blocks;b;b=b->next){
  if(b==start)continue;
  padding=(alignment-(b->used%alignment))%alignment;
  if(b->used<=SIZE_MAX-padding&&size<SIZE_MAX-b->used-padding&&b->used+padding+size<b->size){
   unsigned char *out=b->bytes+b->used+padding;b->used+=padding+size;s->current=b;return out;
  }
 }
 b=take(s);if(!b)return NULL;
 /* Source takes a fresh block and stores the requested size immediately. */
 if(size>b->size){s->blocks=b->next;b->next=s->pool->free;s->pool->free=b;++s->pool->available;s->current=s->blocks;return NULL;}
 b->used=size;return b->bytes;
}
int ssx3_grid_capacity_close_section(struct ssx3_grid_capacity *a,unsigned index)
{
 if(!a||index>=255)return EINVAL;struct ssx3_grid_capacity_section *s=&a->sections[index];
 if(!s->pool)return 0;
 while(s->blocks){struct ssx3_grid_capacity_block *b=s->blocks;s->blocks=b->next;b->next=s->pool->free;s->pool->free=b;++s->pool->available;}
 memset(s,0,sizeof *s);return 0;
}
int ssx3_grid_capacity_close(struct ssx3_grid_capacity *a)
{
 if(!a)return EINVAL;for(unsigned i=0;i<255;i++)if(a->sections[i].pool)return EBUSY;
 for(unsigned i=0;i<3;i++){
  struct ssx3_grid_capacity_pool *p=&a->pools[i];
  if(p->blocks){for(size_t j=0;j<p->count;j++)ssx3_host_release_128(p->blocks[j].bytes);free(p->blocks);}
 }
 memset(a,0,sizeof *a);return 0;
}
