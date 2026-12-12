#include "native_mesh_decode.h"
#include "native_mesh_owner.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

/* RNE integer conversion of a signed normalized source component, with no
 * floating-point operations or exceptions on the game thread. The pinned
 * NV2A reference maps the negative extra code to -1. Hardware last-bit
 * normalization remains to be qualified before this loader is activated. */
static inline float snorm_value(int32_t value,uint32_t denominator)
{
 uint32_t bits=0,sign=value<0?0x80000000u:0;
 uint32_t magnitude=value<0?(uint32_t)(-value):(uint32_t)value;
 if(magnitude>denominator)magnitude=denominator;
 if(magnitude){
  uint32_t numerator=magnitude;int exponent=0;
#if defined(__GNUC__) || defined(__clang__)
  unsigned shift=(unsigned)__builtin_clz(magnitude)-(unsigned)__builtin_clz(denominator);
  numerator<<=shift;exponent=-(int)shift;
  if(numerator<denominator){numerator<<=1;--exponent;}
#else
  while(numerator<denominator){numerator<<=1;--exponent;}
#endif
  uint64_t scaled=(uint64_t)numerator<<23;
  uint32_t significand=(uint32_t)(scaled/denominator),remainder=(uint32_t)(scaled%denominator);
  if((uint64_t)remainder*2u>denominator ||
     ((uint64_t)remainder*2u==denominator&&(significand&1u)))++significand;
  if(significand==(1u<<24)){significand>>=1;++exponent;}
  bits=sign|((uint32_t)(exponent+127)<<23)|(significand&0x7fffffu);
 }
 float result;memcpy(&result,&bits,sizeof result);return result;
}
static int32_t signed_field(uint32_t value,unsigned bits)
{
 uint32_t sign=1u<<(bits-1),mask=(1u<<bits)-1u;
 value&=mask;
 return (value&sign)?-(int32_t)((1u<<bits)-value):(int32_t)value;
}
int ssx3_native_mesh_decode_vertices(struct ssx3_vk_mesh_vertex *destination,
 size_t count,const unsigned char *first,size_t first_bytes,
 const unsigned char *morph,size_t morph_bytes,size_t morph_stride)
{
 if(!destination||!first||!morph||(morph_stride!=0&&morph_stride!=12)||
    count>SIZE_MAX/24||count*24>first_bytes||
    (count && (morph_bytes<12 || (morph_stride && count>(morph_bytes/12)))))return 0;
 for(size_t i=0;i<count;i++){
  const unsigned char *source=first+i*24,*delta=morph+i*morph_stride;
  uint32_t packed;uint16_t uv[2];
  memcpy(destination[i].position,source,12);memcpy(&packed,source+12,4);
  memcpy(uv,source+16,4);memcpy(&destination[i].palette_row,source+20,4);
  destination[i].normal[0]=snorm_value(signed_field(packed,11),1023);
  destination[i].normal[1]=snorm_value(signed_field(packed>>11,11),1023);
  destination[i].normal[2]=snorm_value(signed_field(packed>>22,10),511);
  destination[i].uv[0]=snorm_value(signed_field(uv[0],16),32767);
  destination[i].uv[1]=snorm_value(signed_field(uv[1],16),32767);
  memcpy(destination[i].morph_delta,delta,12);
 }
 return 1;
}

static int palette_row_admitted(float value,unsigned count)
{
 uint32_t bits;memcpy(&bits,&value,sizeof bits);
 uint32_t absolute=bits&0x7fffffffu,exponent=absolute>>23;
 if(exponent==255u || ((bits>>31)!=0u && exponent!=0u))return 0;
 unsigned row=0;
 if(exponent>=127u) {
  unsigned shift=exponent-127u;if(shift>=8u)return 0;
  row=((absolute&0x7fffffu)|0x800000u)>>(23u-shift);
 }
 return row<count && count-row>=4u;
}

struct mesh_strip {
 const uint16_t *source;
 uint16_t *rebased;
 uint32_t count,first;
 int16_t indices,palette;
};
struct ssx3_mesh_vertex_cache {
 const unsigned char *source;
 const struct ssx3_mesh_part *parts;
 size_t count,part_count;
 struct mesh_strip *strips;
 struct ssx3_vk_mesh_vertex vertices[];
};
static const unsigned char zero_delta[12]={0};
static int strip_range(const struct ssx3_mesh_part *part,size_t limit,struct mesh_strip *span)
{
 if(!part||part->palette_count<0||part->palette_count>32||part->index_count<=0||!part->palette_and_strip_indices||
    (size_t)part->index_count+(size_t)part->palette_count>part->palette_and_strip_count)return 0;
 const uint16_t *src=part->palette_and_strip_indices+part->palette_count;
 uint32_t lo=UINT16_MAX,hi=0;
 for(int i=0;i<part->index_count;i++){
  if(src[i]<lo)lo=src[i];
  if(src[i]>hi)hi=src[i];
 }
 if(hi>=limit)return 0;
 *span=(struct mesh_strip){.source=src,.count=hi-lo+1,.first=lo,.indices=part->index_count,.palette=part->palette_count};
 return 1;
}
static int palette_valid(const struct mesh_strip *span,const struct ssx3_vk_mesh_vertex *vertices)
{
 for(int i=0;i<span->indices;i++)
  if(!palette_row_admitted(vertices[span->source[i]].palette_row,(unsigned)span->palette*4u))return 0;
 return 1;
}
static void release_cache(struct ssx3_mesh_vertex_cache *cache)
{
 if(!cache)return;
 for(size_t i=0;i<cache->part_count;i++)free(cache->strips[i].rebased);
 free(cache->strips);free(cache);
}
int ssx3_mesh_vertex_cache_open(struct ssx3_native_mesh *mesh)
{
 if(!mesh||mesh->vertex_cache||!mesh->first_stream||mesh->part_count<0||(mesh->part_count&&!mesh->parts))return 0;
 const struct ssx3_native_stream *first=mesh->first_stream;
 if(!first->size)return 1;
 size_t count=first->size/24;
 if(!first->bytes||first->size%24||count>UINT16_MAX+1u)return 0;
 struct ssx3_mesh_vertex_cache *cache=malloc(sizeof *cache+count*sizeof *cache->vertices);
 if(!cache)return 0;
 *cache=(struct ssx3_mesh_vertex_cache){.source=first->bytes,.count=count,.parts=mesh->parts};
 if(!ssx3_native_mesh_decode_vertices(cache->vertices,count,first->bytes,first->size,zero_delta,sizeof zero_delta,0))goto fail;
 if(mesh->part_count){
  cache->strips=calloc((size_t)mesh->part_count,sizeof *cache->strips);
  if(!cache->strips)goto fail;
  cache->part_count=(size_t)mesh->part_count;
 }
 for(size_t i=0;i<cache->part_count;i++){
  struct mesh_strip *span=&cache->strips[i];
  if(!mesh->parts[i].index_count)continue;
  if(!strip_range(&mesh->parts[i],count,span)||!palette_valid(span,cache->vertices)){
   *span=(struct mesh_strip){0};continue;
  }
  if(!span->first)continue;
  span->rebased=malloc((size_t)span->indices*sizeof *span->rebased);
  if(!span->rebased)goto fail;
  for(int j=0;j<span->indices;j++)span->rebased[j]=(uint16_t)(span->source[j]-span->first);
 }
 mesh->vertex_cache=cache;return 1;
fail:
 release_cache(cache);return 0;
}
void ssx3_mesh_vertex_cache_close(struct ssx3_native_mesh *mesh)
{
 if(!mesh)return;
 release_cache(mesh->vertex_cache);mesh->vertex_cache=NULL;
}
int ssx3_mesh_geometry_select(const struct ssx3_native_mesh *mesh,size_t index,const struct ssx3_mesh_part *part,
 const struct ssx3_native_stream *first,const struct ssx3_native_stream *morph,size_t stride,
 struct ssx3_vk_mesh_vertex **scratch,size_t *capacity,struct ssx3_mesh_geometry *out)
{
 if(!mesh||!part||!first||!first->bytes||!morph||!morph->bytes||!scratch||!capacity||!out||
    (stride&&stride!=12)||morph->size<12)return 0;
 const struct ssx3_mesh_vertex_cache *cache=mesh->vertex_cache;
 const struct mesh_strip *span=NULL;
 struct mesh_strip live;
 if(cache&&first->bytes==cache->source&&first->size==cache->count*24&&index<cache->part_count&&
    mesh->parts==cache->parts&&part==cache->parts+index){
  const struct mesh_strip *s=&cache->strips[index];
  if(s->source&&s->indices==part->index_count&&s->palette==part->palette_count&&
     (size_t)s->indices+(size_t)s->palette<=part->palette_and_strip_count&&
     part->palette_and_strip_indices==s->source-s->palette)span=s;
 }
 if(!span){
  if(!strip_range(part,first->size/24,&live))return 0;
  live.count+=live.first;live.first=0;span=&live;
 }
 if(stride&&span->first+span->count>morph->size/12)return 0;
 const struct ssx3_vk_mesh_vertex *vertices=span==&live?NULL:cache->vertices+span->first;
 if(!vertices||stride||memcmp(morph->bytes,zero_delta,sizeof zero_delta)){
  if(span->count>*capacity||!*scratch){
   struct ssx3_vk_mesh_vertex *next=realloc(*scratch,span->count*sizeof *next);
   if(!next)return 0;
   *scratch=next;*capacity=span->count;
  }
  if(!vertices){
   if(!ssx3_native_mesh_decode_vertices(*scratch,span->count,first->bytes,first->size,morph->bytes,morph->size,stride)||
      !palette_valid(span,*scratch))return 0;
  }else for(size_t i=0;i<span->count;i++){
   struct ssx3_vk_mesh_vertex *v=*scratch+i;
   memcpy(v,vertices+i,offsetof(struct ssx3_vk_mesh_vertex,morph_delta));
   memcpy(v->morph_delta,morph->bytes+(span->first+i)*stride,sizeof v->morph_delta);
  }
  vertices=*scratch;
 }
 *out=(struct ssx3_mesh_geometry){vertices,span->rebased?span->rebased:span->source,span->count,span->first};
 return 1;
}
