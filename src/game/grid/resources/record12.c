#include "grid/resources/record12.h"
#include "grid/world/collision_cache.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static uint16_t u16(const unsigned char *p){return (uint16_t)(p[0]|(unsigned)p[1]<<8);}
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float f32(const unsigned char *p)
{uint32_t bits=u32(p);float value;memcpy(&value,&bits,sizeof value);return value;}
static const unsigned char *resolve(const struct ssx3_grid_record12 *r,size_t base,uint32_t offset)
{if(offset==UINT32_MAX)return NULL;if(base>r->size||offset>r->size-base)return NULL;return r->bytes+base+offset;}
static int mesh_span(const struct ssx3_grid_record12 *r,const unsigned char *p,size_t count,size_t stride)
{size_t at=(size_t)(p-r->bytes);return at<=r->size&&count<=(r->size-at)/stride;}
static int decode_mesh(struct ssx3_grid_record12 *r,struct ssx3_grid_record12_entry *entry)
{
 struct ssx3_grid_collision_mesh *m=&entry->mesh;size_t count=entry->count;
 if(!mesh_span(r,entry->fields[0],count,3)||!mesh_span(r,entry->fields[3],count,16))return EINVAL;
 m->partition_count=count>10?(count+9)/10:0;
 if(!mesh_span(r,entry->fields[1],m->partition_count,24))return EINVAL;
 /* The original indices are bytes, not serialized pointers. Only referenced
  * vertices are consumed; the largest index establishes the admitted span. */
 for(size_t i=0;i<count*3;i++){
  size_t needed=(size_t)entry->fields[0][i]+1;
  if(needed>m->vertex_count)m->vertex_count=needed;
 }
 if(!mesh_span(r,entry->fields[2],m->vertex_count,16))return EINVAL;
 if(count){
  m->triangles=malloc(count*sizeof *m->triangles);
  m->planes=malloc(count*sizeof *m->planes);
  if(!m->triangles||!m->planes)return ENOMEM;
 }
 if(m->vertex_count){m->vertices=malloc(m->vertex_count*sizeof *m->vertices);if(!m->vertices)return ENOMEM;}
 if(m->partition_count){m->partitions=malloc(m->partition_count*sizeof *m->partitions);if(!m->partitions)return ENOMEM;}
 for(size_t i=0;i<count;i++){
  memcpy(m->triangles[i].vertex,entry->fields[0]+i*3,3);
  for(unsigned lane=0;lane<4;lane++)m->planes[i][lane]=f32(entry->fields[3]+i*16+lane*4);
 }
 for(size_t i=0;i<m->vertex_count;i++)for(unsigned lane=0;lane<4;lane++)
  m->vertices[i][lane]=f32(entry->fields[2]+i*16+lane*4);
 for(size_t i=0;i<m->partition_count;i++)for(unsigned lane=0;lane<3;lane++){
  m->partitions[i].minimum[lane]=f32(entry->fields[1]+i*24+lane*4);
  m->partitions[i].maximum[lane]=f32(entry->fields[1]+i*24+12+lane*4);
 }
 return 0;
}
int ssx3_grid_record12_open_with_context(struct ssx3_grid_record12 *r,uint32_t selector,
 struct ssx3_grid_collision_cache *cache,const void *data,size_t size)
{
 if(!r||r->bytes||!data||size<16)return EINVAL;
 const unsigned char *input=data;uint16_t subtype=u16(input),count=u16(input+2);
 if(subtype==3&&count&&(!cache||!cache->ready))return ENODEV;
 r->bytes=malloc(size);if(!r->bytes)return ENOMEM;memcpy(r->bytes,data,size);r->size=size;r->subtype=subtype;r->count=count;
 for(unsigned i=0;i<3;i++){uint32_t off=u32(r->bytes+4+i*4);r->header_fields[i]=resolve(r,0,off);
  if(off!=UINT32_MAX&&!r->header_fields[i])return EINVAL;}
 r->output.subtype=subtype;r->output.count=count;
 if(subtype!=1&&subtype!=3){r->output.value.raw=r->header_fields[1];r->ready=1;return 0;}
 if(!r->header_fields[1]||(count&&(!r->header_fields[0]||!r->header_fields[2])))return EINVAL;
 size_t output=(size_t)(r->header_fields[1]-r->bytes);
 size_t array=r->header_fields[2]?(size_t)(r->header_fields[2]-r->bytes):size;
 if(size-output<8)return EINVAL;
 if(subtype==3){
  if((size_t)count>(size-array)/0x140)return EINVAL;
  if(count&&cache->actor_owners==SIZE_MAX)return EOVERFLOW;
  r->actors=count?calloc(count,sizeof *r->actors):NULL;if(count&&!r->actors)return ENOMEM;
  if(count){r->cache=cache;++cache->actor_owners;}r->output.value.actors=r->actors;
  size_t at=count?(size_t)(r->header_fields[0]-r->bytes):0;
  for(unsigned i=0;i<count;i++){
   if(at>size)return EINVAL;size_t used=0;
   int e=ssx3_grid_collision_actor_open(&r->actors[i],selector,cache,r->bytes+at,size-at,&used);
   if(e)return e;++r->actor_count;at+=used;
  }
 }else {
  if(size-array<(size_t)count*4)return EINVAL;
  r->entries=count?calloc(count,sizeof *r->entries):NULL;if(count&&!r->entries)return ENOMEM;
  r->output.value.entries=r->entries;size_t at=count?(size_t)(r->header_fields[0]-r->bytes):0;
  for(unsigned i=0;i<count;i++){
   if(at>size||size-at<20)return EINVAL;
   struct ssx3_grid_record12_entry *entry=&r->entries[i];entry->count=u16(r->bytes+at);
   for(unsigned j=0;j<4;j++){uint32_t off=u32(r->bytes+at+4+j*4);
    if(off==UINT32_MAX||!(entry->fields[j]=resolve(r,at,off)))return EINVAL;}
   size_t end=(size_t)(entry->fields[3]-r->bytes),tail=(size_t)entry->count*16;
   if(end>size||tail>size-end)return EINVAL;
   int error=decode_mesh(r,entry);if(error)return error;
   at=end+tail;
  }
 }
 r->ready=1;return 0;
}
int ssx3_grid_record12_open(struct ssx3_grid_record12 *r,const void *data,size_t size)
{return ssx3_grid_record12_open_with_context(r,0,NULL,data,size)==0;}
const struct ssx3_grid_record12_output *ssx3_grid_record12_output(const struct ssx3_grid_record12 *r)
{return r&&r->ready?&r->output:NULL;}
int ssx3_grid_record12_read_retain(struct ssx3_grid_record12 *r)
{
 if(!r||!r->ready)return EINVAL;if(r->metadata_readers==SIZE_MAX)return EOVERFLOW;++r->metadata_readers;return 0;
}
void ssx3_grid_record12_read_release(struct ssx3_grid_record12 *r)
{
 if(!r||!r->metadata_readers)return;
 if(!--r->metadata_readers&&!r->published){ssx3_grid_record12_close(r);free(r);}
}
int ssx3_grid_record12_replay_export(const struct ssx3_grid_record12 *r,uint32_t *selector,const void **bytes,size_t *size)
{
 if(!r||!selector||!bytes||!size||!r->ready||r->subtype!=3||!r->count||r->actor_count!=r->count||!r->actors||!r->bytes||r->size<16)return EINVAL;
 *selector=r->actors[0].selector;*bytes=r->bytes;*size=r->size;return 0;
}
int ssx3_grid_record12_replay_import(struct ssx3_grid_record12 **out,struct ssx3_grid_collision_cache *cache,uint32_t selector,const void *bytes,size_t size)
{
 if(!out||*out||!bytes||size<16)return EINVAL;struct ssx3_grid_record12 *r=calloc(1,sizeof *r);if(!r)return ENOMEM;
 int e=ssx3_grid_record12_open_with_context(r,selector,cache,bytes,size);if(!e&&(r->subtype!=3||!r->count))e=EILSEQ;
 if(!e)e=ssx3_grid_record12_read_retain(r);if(e){ssx3_grid_record12_close(r);free(r);return e;}*out=r;return 0;
}
int ssx3_grid_record12_close(struct ssx3_grid_record12 *r)
{
 if(!r||r->metadata_readers)return 0;
 for(size_t i=0;i<r->actor_count;i++){ssx3_grid_collision_cache_forget(r->cache,r->actors[i].tree_data);ssx3_grid_collision_actor_close(&r->actors[i]);}
 if(r->cache)--r->cache->actor_owners;
 if(r->entries)for(size_t i=0;i<r->count;i++){
  struct ssx3_grid_collision_mesh *m=&r->entries[i].mesh;
  free(m->triangles);free(m->vertices);free(m->planes);free(m->partitions);
 }
 free(r->actors);free(r->entries);free(r->bytes);memset(r,0,sizeof *r);return 1;
}
