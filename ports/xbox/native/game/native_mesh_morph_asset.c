#include "native_mesh_morph_asset.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_mesh_morph_range {size_t offset,count;struct ssx3_mesh_morph_delta *data;};
static int range(size_t n,size_t at,size_t length){return at<=n&&length<=n-at;}
static uint16_t u16(const unsigned char *p){return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
static uint32_t u32(const unsigned char *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
void ssx3_mesh_morph_asset_close(struct ssx3_mesh_morph_asset *o)
{
 if(!o)return;
 if(o->mesh)ssx3_native_mesh_targets_close(o->mesh);
 for(size_t i=0;i<o->range_count;i++)free(o->ranges[i].data);
 free(o->ranges);memset(o,0,sizeof *o);
}
enum ssx3_mesh_morph_asset_result ssx3_mesh_morph_asset_open(
 struct ssx3_mesh_morph_asset *out,struct ssx3_native_mesh *mesh,const void *base,size_t bytes,
 size_t table,float *weights,size_t weight_count)
{
 if(!out||!mesh||!base||out->ranges||out->mesh||mesh->owned_targets||mesh->owned_previous_weights||
    mesh->morph.target_count<0||mesh->morph.target_count>64||mesh->morph.vertex_count<0)
  return SSX3_MORPH_ASSET_INVALID;
 size_t count=(size_t)mesh->morph.target_count;
 if((count&&!weights)||weight_count<count||count>SIZE_MAX/8||(count&&!range(bytes,table,count*8)))
  return SSX3_MORPH_ASSET_INVALID;
 const unsigned char *p=base;
 struct ssx3_mesh_morph_asset candidate={0};
 struct ssx3_mesh_morph_target targets[64]={{0}};
 size_t mapping[64]={0};
 if(count && !(candidate.ranges=calloc(count,sizeof *candidate.ranges)))return SSX3_MORPH_ASSET_NOMEM;
 for(size_t i=0;i<count;i++){
  int32_t n=(int32_t)u32(p+table+8*i);size_t start=u32(p+table+8*i+4);
  targets[i].count=n;
  if(n<=0)continue;
  size_t length=(size_t)n;
  if(length>SIZE_MAX/8||!range(bytes,start,length*8))goto invalid;
  size_t end=start+length*8,j=0;
  for(;j<candidate.range_count;j++){
   struct ssx3_mesh_morph_range *r=&candidate.ranges[j];size_t old_end=r->offset+r->count*8;
   if(start==r->offset){if(length>r->count)r->count=length;break;}
   if(start<old_end&&r->offset<end)goto overlap;
  }
  if(j==candidate.range_count){candidate.ranges[j].offset=start;candidate.ranges[j].count=length;++candidate.range_count;}
  mapping[i]=j;
 }
 /* Growing an equal-start range can introduce a later overlap. */
 for(size_t i=0;i<candidate.range_count;i++)for(size_t j=0;j<i;j++){
  size_t a=candidate.ranges[i].offset,b=candidate.ranges[j].offset;
  if(a<b+candidate.ranges[j].count*8&&b<a+candidate.ranges[i].count*8)goto overlap;
 }
 for(size_t i=0;i<candidate.range_count;i++){
  struct ssx3_mesh_morph_range *r=&candidate.ranges[i];
  if(r->count>SIZE_MAX/sizeof *r->data || !(r->data=malloc(r->count*sizeof *r->data)))goto nomem;
  for(size_t j=0;j<r->count;j++){
   const unsigned char *d=p+r->offset+j*8;
   for(unsigned k=0;k<3;k++){uint16_t v=u16(d+k*2);memcpy(&r->data[j].xyz[k],&v,2);}
   r->data[j].vertex=u16(d+6);
   if(r->data[j].vertex>=(uint16_t)mesh->morph.vertex_count)goto invalid;
  }
 }
 for(size_t i=0;i<count;i++)if(targets[i].count>0)targets[i].delta=candidate.ranges[mapping[i]].data;
 if(!ssx3_native_mesh_targets_open(mesh,weights,targets))goto nomem;
 candidate.mesh=mesh;*out=candidate;return SSX3_MORPH_ASSET_OK;
overlap:ssx3_mesh_morph_asset_close(&candidate);return SSX3_MORPH_ASSET_OVERLAP_UNSUPPORTED;
invalid:ssx3_mesh_morph_asset_close(&candidate);return SSX3_MORPH_ASSET_INVALID;
nomem:ssx3_mesh_morph_asset_close(&candidate);return SSX3_MORPH_ASSET_NOMEM;
}
