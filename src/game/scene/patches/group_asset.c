#include "scene/patches/group_asset.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

static int span(size_t size,size_t at,size_t n)
{return at<=size && n<=size-at;}
static uint16_t u16(const unsigned char *p)
{return (uint16_t)((uint16_t)p[0]|((uint16_t)p[1]<<8));}
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static float f32(const unsigned char *p)
{uint32_t bits=u32(p);float value;memcpy(&value,&bits,sizeof value);return value;}
static int add_offset(size_t base,int32_t offset,size_t *out)
{
 if(offset<0) { size_t n=(size_t)(-(int64_t)offset);if(n>base)return 0;*out=base-n; }
 else { if((size_t)offset>SIZE_MAX-base)return 0;*out=base+(size_t)offset; }
 return 1;
}
void ssx3_patch_group_close(struct ssx3_patch_group_asset *owner)
{
 if(!owner)return;
 for(size_t i=0;i<owner->source.draw.admitted_count;i++)
  free((void *)owner->strips[i].draw.indices);
 free(owner->strips);free(owner->source.draw.strips);
 memset(owner,0,sizeof *owner);
}
enum ssx3_patch_group_decode_result ssx3_patch_group_decode(
 struct ssx3_patch_group_asset *out,const void *data,size_t size,size_t group,
 size_t binding_count)
{
 if(!out||!data||out->strips||out->source.draw.strips||!span(size,group,0x24))
  return SSX3_PATCH_GROUP_INVALID;
 const unsigned char *p=data;
 int32_t signed_count=(int32_t)u32(p+group+0x1c);
 /* Source skips the loop for nonpositive signed counts. */
 size_t count=signed_count>0?(size_t)signed_count:0;
 size_t list=(size_t)u32(p+group+0x20);
 if(count>SIZE_MAX/4 || (count && !span(size,list,count*4)) ||
    count>SIZE_MAX/sizeof *out->strips ||
    count>SIZE_MAX/sizeof *out->source.draw.strips)
  return SSX3_PATCH_GROUP_INVALID;
 struct ssx3_patch_group_asset candidate={0};
 for(unsigned i=0;i<3;i++){
  candidate.source.minimum[i]=f32(p+group+i*4);
  candidate.source.maximum[i]=f32(p+group+12+i*4);
 }
 candidate.source.flags=u32(p+group+0x18);
 candidate.source.draw.count=signed_count;
 if(count) {
  candidate.strips=calloc(count,sizeof *candidate.strips);
  candidate.source.draw.strips=calloc(count,sizeof *candidate.source.draw.strips);
  if(!candidate.strips||!candidate.source.draw.strips)goto nomem;
 }
 candidate.source.draw.admitted_count=count;
 for(size_t i=0;i<count;i++) {
  size_t offset=(size_t)u32(p+list+4*i),index;
  if(!span(size,offset,8))goto invalid;
  struct ssx3_patch_strip_source *s=&candidate.strips[i];
  s->draw.binding=(int16_t)u16(p+offset);
  s->flags=u16(p+offset+2);
  if(s->draw.binding<0 || (size_t)s->draw.binding>=binding_count)goto invalid;
  uint32_t relative=u32(p+offset+4);
  if(!relative || !add_offset(offset,(int32_t)relative,&index) || !span(size,index,4))goto invalid;
  size_t n=u16(p+index+2);
  if(!span(size,index+4,n*2))goto invalid;
  s->metric_count=(int16_t)n;
  uint16_t low=UINT16_MAX,high=0;
  for(size_t j=0;j<n;j++){
   uint16_t value=u16(p+index+4+2*j);
   if(value<low)low=value;
   if(value>high)high=value;
  }
  uint16_t *indices=malloc((n?n*(low?2u:1u):1u)*sizeof *indices);
  if(!indices)goto nomem;
  for(size_t j=0;j<n;j++){
   indices[j]=u16(p+index+4+2*j);
   if(low)indices[n+j]=(uint16_t)(indices[j]-low);
  }
  s->draw.indices=indices;s->draw.index_count=(uint16_t)n;
  s->draw.admitted_index_count=n;
  s->draw.render_indices=low?indices+n:indices;
  s->draw.min_index=n?low:0;s->draw.max_index=high;
  candidate.source.draw.strips[i]=&s->draw;
 }
 *out=candidate;return SSX3_PATCH_GROUP_OK;
invalid:
 ssx3_patch_group_close(&candidate);return SSX3_PATCH_GROUP_INVALID;
nomem:
 ssx3_patch_group_close(&candidate);return SSX3_PATCH_GROUP_NOMEM;
}
