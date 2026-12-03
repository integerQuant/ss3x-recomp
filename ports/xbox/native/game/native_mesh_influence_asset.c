#include "native_mesh_influence_asset.h"
#include <stdlib.h>
#include <string.h>
struct ssx3_mesh_influence_range {
 size_t offset,count;
 const unsigned char *source;
 struct ssx3_mesh_influence *values;
};
static int span(size_t n,size_t at,size_t len){return at<=n&&len<=n-at;}
static uint32_t u32(const unsigned char *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
void ssx3_mesh_influence_asset_close(struct ssx3_mesh_influence_asset *a)
{
 if(!a)return;
 for(size_t i=0;i<a->range_count;i++)free(a->ranges[i].values);
 free(a->ranges);free(a->descriptors);memset(a,0,sizeof *a);
}
enum ssx3_mesh_influence_asset_result ssx3_mesh_influence_asset_decode(
 struct ssx3_mesh_influence_asset *out,const void *data,size_t bytes,size_t table,int16_t signed_count)
{
 if(!out||!data||out->descriptors||out->ranges||signed_count<0)return SSX3_INFLUENCE_ASSET_INVALID;
 size_t count=(size_t)signed_count;
 if(count>SIZE_MAX/12||(count&&!span(bytes,table,count*12)))return SSX3_INFLUENCE_ASSET_INVALID;
 const unsigned char *p=data;struct ssx3_mesh_influence_asset c={0};
 if(count){c.descriptors=calloc(count,sizeof *c.descriptors);c.ranges=calloc(count,sizeof *c.ranges);
  if(!c.descriptors||!c.ranges)goto nomem;}
 c.count=count;
 for(size_t i=0;i<count;i++){
  int32_t n=(int32_t)u32(p+table+i*12);size_t offset=u32(p+table+i*12+4);
  if(n<0||n>3||(n&&!span(bytes,offset,(size_t)n*4)))goto invalid;
  c.descriptors[i].view.count=n;
  if(!n)continue;
  if(offset<table+count*12&&table<offset+(size_t)n*4)goto overlap;
  /* Serialized offsets exist only during this load-boundary decode. */
  c.descriptors[i].mapped_index=(uint32_t)offset;
  struct ssx3_mesh_influence_range range={.offset=offset,.count=(size_t)n,.source=p+offset};
  size_t j=c.range_count++;
  while(j&&c.ranges[j-1].offset>offset){c.ranges[j]=c.ranges[j-1];--j;}
  c.ranges[j]=range;
 }
 size_t merged=0;
 for(size_t i=0;i<c.range_count;i++){
  struct ssx3_mesh_influence_range range=c.ranges[i];
  if(merged){struct ssx3_mesh_influence_range *prior=&c.ranges[merged-1];
   size_t end=prior->offset+prior->count*4;
   if(range.offset<=end){
    if((range.offset-prior->offset)&3u)goto overlap;
    size_t next=range.offset+range.count*4;
    if(next>end)prior->count=(next-prior->offset)/4;
    continue;
   }
  }
  c.ranges[merged++]=range;
 }
 c.range_count=merged;
 for(size_t i=0;i<c.range_count;i++){
  struct ssx3_mesh_influence_range *range=&c.ranges[i];
  range->values=malloc(range->count*sizeof *range->values);if(!range->values)goto nomem;
  for(size_t j=0;j<range->count;j++){
   const unsigned char *v=range->source+j*4;uint16_t bits=(uint16_t)(v[0]|((uint16_t)v[1]<<8));
   memcpy(&range->values[j].value,&bits,2);range->values[j].palette=v[2];range->values[j].group=v[3];
  }
 }
 for(size_t i=0;i<count;i++){
  struct ssx3_mesh_influence_descriptor *descriptor=&c.descriptors[i];
  if(!descriptor->view.count)continue;
  size_t offset=descriptor->mapped_index,j=0;
  while(j<c.range_count&&offset>=c.ranges[j].offset+c.ranges[j].count*4)++j;
  if(j==c.range_count||offset<c.ranges[j].offset)goto invalid;
  descriptor->view.values=c.ranges[j].values+(offset-c.ranges[j].offset)/4;
  descriptor->view.admitted_count=(size_t)descriptor->view.count;descriptor->mapped_index=0;
 }
 *out=c;return SSX3_INFLUENCE_ASSET_OK;
overlap:ssx3_mesh_influence_asset_close(&c);return SSX3_INFLUENCE_ASSET_OVERLAP_UNSUPPORTED;
invalid:ssx3_mesh_influence_asset_close(&c);return SSX3_INFLUENCE_ASSET_INVALID;
nomem:ssx3_mesh_influence_asset_close(&c);return SSX3_INFLUENCE_ASSET_NOMEM;
}
/* Native presentation keeps the authored weights. The per-part index maps
 * exact nominal lanes to a GPU palette entry; no source cache tail is read. */
enum ssx3_mesh_influence_asset_result ssx3_mesh_influence_asset_apply(
 struct ssx3_mesh_influence_asset *a,struct ssx3_mesh_local_influences *local,
 const uint32_t *offsets,size_t offset_count)
{
 if(!a||!local||local->count>local->capacity||local->capacity>UINT32_MAX||
    (local->capacity&&!local->entries))return SSX3_INFLUENCE_ASSET_INVALID;
 for(size_t i=0;i<a->count;i++){
  const struct ssx3_mesh_influence_view *v=&a->descriptors[i].view;
  for(int32_t j=0;j<v->count;j++)
   if(!offsets||v->values[j].group>=offset_count)return SSX3_INFLUENCE_ASSET_INVALID;
 }
 /* Bind each physical native lane once, from its unchanged authored source.
  * Shared descriptors see the same native lane; cached packed bytes stay intact. */
 for(size_t i=0;i<a->range_count;i++){
  struct ssx3_mesh_influence_range *range=&a->ranges[i];
  for(size_t j=0;j<range->count;j++)range->values[j].palette=(uint8_t)(
   range->source[j*4+2]+(uint8_t)offsets[range->values[j].group]);
 }
 for(size_t i=0;i<a->count;i++){
  struct ssx3_mesh_influence_view *v=&a->descriptors[i].view;
  size_t j=0;
  for(;j<local->count;j++){
   const struct ssx3_mesh_influence_view *q=&local->entries[j];
   if(q->count==v->count && (!v->count || !memcmp(v->values,q->values,(size_t)v->count*sizeof *v->values)))break;
  }
  if(j==local->count){if(local->count==local->capacity)return SSX3_INFLUENCE_ASSET_INVALID;local->entries[local->count++]=*v;}
  a->descriptors[i].mapped_index=(uint32_t)j;
 }
 return SSX3_INFLUENCE_ASSET_OK;
}
