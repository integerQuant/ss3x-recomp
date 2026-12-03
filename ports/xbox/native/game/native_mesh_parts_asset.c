#include "native_mesh_parts_asset.h"
#include "native_mesh_indices.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_mesh_index_range {size_t start,end;uint16_t *values;};
static int span(size_t n,size_t at,size_t len){return at<=n&&len<=n-at;}
static uint16_t u16(const unsigned char *p){return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
static uint32_t u32(const unsigned char *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static int16_t s16(const unsigned char *p){uint16_t v=u16(p);int16_t s;memcpy(&s,&v,2);return s;}
void ssx3_mesh_parts_close(struct ssx3_mesh_parts_asset *a)
{
 if(!a)return;
 if(a->mesh&&a->mesh->parts==a->parts){a->mesh->parts=NULL;a->mesh->part_count=0;}
 for(size_t i=0;i<a->range_count;i++)free(a->ranges[i].values);
 free(a->ranges);free(a->parts);free(a->names);free(a->auxiliary);memset(a,0,sizeof *a);
}
enum ssx3_mesh_parts_result ssx3_mesh_parts_decode(struct ssx3_mesh_parts_asset *out,
 struct ssx3_native_mesh *mesh,const void *data,size_t bytes,size_t table,int16_t count)
{
 if(!out||!mesh||!data||out->parts||out->ranges||out->mesh||mesh->parts||count<0)
  return SSX3_MESH_PARTS_INVALID;
 size_t n=(size_t)count;if(n>SIZE_MAX/24||(n&&!span(bytes,table,n*24)))return SSX3_MESH_PARTS_INVALID;
 const unsigned char *p=data;struct ssx3_mesh_parts_asset c={0};
 if(n){c.parts=calloc(n,sizeof *c.parts);c.names=malloc(n*sizeof *c.names);c.ranges=calloc(n,sizeof *c.ranges);c.auxiliary=malloc(n*sizeof *c.auxiliary);
  if(!c.parts||!c.names||!c.ranges||!c.auxiliary)goto nomem;}
 c.part_count=n;
 /* Temporary source offsets live only during admission. */
 size_t *starts=n?malloc(n*sizeof *starts):NULL;
 if(n&&!starts)goto nomem;
 for(size_t i=0;i<n;i++){
  size_t at=table+i*24;int16_t indices=s16(p+at+8),palette=s16(p+at+10),material=s16(p+at+14);
  if(indices<0||palette<0||material<0){free(starts);goto invalid;}
  size_t name=(size_t)material*32,words=(size_t)indices+(size_t)palette,start=u32(p+at);
  size_t auxiliary=u32(p+at+4);
  if(auxiliary>bytes){free(starts);goto invalid;}
  c.auxiliary[i]=p+auxiliary;
  if(!span(bytes,name,20)||words>SIZE_MAX/2||!span(bytes,start,words*2)){free(starts);goto invalid;}
  memcpy(c.names[i],p+name,20);c.parts[i].index_count=indices;c.parts[i].palette_count=palette;
  c.parts[i].palette_and_strip_count=words;starts[i]=start;
  if(!words)continue;
  c.ranges[c.range_count].start=start;
  c.ranges[c.range_count].end=start+words*2;
  ++c.range_count;
 }
 /* Merge to a fixed point: an expanded interval can reach an earlier one. */
 for (;;) {
  int merged=0;
  for(size_t i=0;i<c.range_count && !merged;i++) {
   for(size_t j=i+1;j<c.range_count;j++) {
    struct ssx3_mesh_index_range *a=&c.ranges[i],*b=&c.ranges[j];
    if(a->start<b->end && b->start<a->end) {
     if(((a->start^b->start)&1u)!=0){free(starts);goto overlap;}
     if(b->start<a->start)a->start=b->start;
     if(b->end>a->end)a->end=b->end;
     c.ranges[j]=c.ranges[--c.range_count];
     merged=1;
     break;
    }
   }
  }
  if(!merged)break;
 }
 for(size_t i=0;i<c.range_count;i++){
  struct ssx3_mesh_index_range *r=&c.ranges[i];size_t words=(r->end-r->start)/2;
  r->values=malloc(words*sizeof *r->values);if(!r->values){free(starts);goto nomem;}
  for(size_t j=0;j<words;j++)r->values[j]=u16(p+r->start+2*j);
 }
 for(size_t i=0;i<n;i++)if(c.parts[i].palette_and_strip_count){
  size_t end=starts[i]+c.parts[i].palette_and_strip_count*2,j=0;
  while(j<c.range_count && !(starts[i]>=c.ranges[j].start&&end<=c.ranges[j].end))++j;
  if(j==c.range_count){free(starts);goto invalid;}
  c.parts[i].palette_and_strip_indices=c.ranges[j].values+(starts[i]-c.ranges[j].start)/2;
 }
 free(starts);c.mesh=mesh;mesh->parts=c.parts;mesh->part_count=count;*out=c;return SSX3_MESH_PARTS_OK;
overlap:ssx3_mesh_parts_close(&c);return SSX3_MESH_PARTS_OVERLAP_UNSUPPORTED;
invalid:ssx3_mesh_parts_close(&c);return SSX3_MESH_PARTS_INVALID;
nomem:ssx3_mesh_parts_close(&c);return SSX3_MESH_PARTS_NOMEM;
}
enum ssx3_mesh_parts_result ssx3_mesh_parts_apply(struct ssx3_mesh_parts_asset *a,
 struct ssx3_renderer *r,struct ssx3_texture_registry *registry,
 const struct ssx3_mesh_influence_asset *influences,const int32_t environment[10],
 struct ssx3_texture_load_outcome *outcome,int32_t *partial_texture)
{
 if(!a||!a->mesh||!r||!registry||!influences||!environment||influences->count>65536)
  return SSX3_MESH_PARTS_INVALID;
 size_t n=influences->count;uint16_t *map=n?malloc(n*sizeof *map):NULL;
 if(n&&!map)return SSX3_MESH_PARTS_NOMEM;
 for(size_t i=0;i<n;i++){
  if(influences->descriptors[i].mapped_index>UINT16_MAX){free(map);return SSX3_MESH_PARTS_INVALID;}
  map[i]=(uint16_t)influences->descriptors[i].mapped_index;
 }
 for(size_t i=0;i<a->part_count;i++){
  struct ssx3_mesh_part *part=&a->parts[i];
  if(!ssx3_mesh_resolve_part_material(r,registry,part,a->names[i],environment,outcome,partial_texture)){
   free(map);return SSX3_MESH_PARTS_EFFECT_FAILED;
  }
  int32_t id=part->texture_selector[0];
  if(id>=2048){free(map);return SSX3_MESH_PARTS_INVALID;}
  part->primary_texture_slot=id>=0?&r->textures.entry[id]:NULL;
  if(!ssx3_mesh_remap_part_palette((uint16_t *)part->palette_and_strip_indices,
    part->palette_and_strip_count,part->palette_count,part->index_count,map,n)){
   free(map);return SSX3_MESH_PARTS_INVALID;
  }
 }
 free(map);return SSX3_MESH_PARTS_OK;
}
