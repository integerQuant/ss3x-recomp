#include "scripts/world/mission_asset.h"
#include "grid/resources/metadata.h"
#include "gameplay/world/game_world_parent.h"
#include "grid/resources/metadata_parent.h"
#include "grid/resources/metadata.h"
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int span(const struct ssx3_grid_metadata *m,const unsigned char *p,size_t count,size_t stride)
{
 if(!m||!m->bytes||!p)return 0;
 uintptr_t base=(uintptr_t)m->bytes,addr=(uintptr_t)p;if(addr<base||addr-base>m->size)return 0;
 return !stride||count<=(m->size-(size_t)(addr-base))/stride;
}
/* 165730 -> 1A2D00: -1 means a real absent program; state other than 3
 * also yields NULL. The source slot and metadata body remain authoritative. */
int ssx3_wscript_mission_program_resolve(const struct ssx3_game_world_parent *world,uint32_t selector,struct ssx3_wscript_mission_program_ref *out)
{
 memset(out,0,sizeof *out);if(selector==UINT32_MAX)return 0;
 unsigned category=selector&255u,index=selector>>8;const struct ssx3_grid_metadata_parent *p=&world->metadata;
 if(category>=p->count||!p->slots)return ERANGE;
 const struct ssx3_grid_metadata_slot *slot=&p->slots[category];if(slot->state!=3)return 0;
 struct ssx3_grid_metadata *m=slot->value;if(!m)return ENODATA;
 if(index>=m->table3c_count||!m->table3c)return ERANGE;
 const unsigned char *data=m->table3c[index];if(!span(m,data,0,1))return ERANGE;
 if(!ssx3_grid_metadata_script_retain(m))return EOVERFLOW;
 out->owner=m;out->data=data;out->available=m->size-(size_t)((uintptr_t)data-(uintptr_t)m->bytes);return 0;
}
int ssx3_wscript_mission_program_retain(struct ssx3_wscript_mission_program_ref *ref)
{if(!ref||!ref->owner)return 0;return ssx3_grid_metadata_script_retain(ref->owner)?0:EOVERFLOW;}
void ssx3_wscript_mission_program_release(struct ssx3_wscript_mission_program_ref *ref)
{if(!ref)return;if(ref->owner)ssx3_grid_metadata_script_release(ref->owner);memset(ref,0,sizeof *ref);}
static int open_asset(struct ssx3_wscript_mission_asset *asset,const struct ssx3_game_world_parent *world,unsigned section,int challenge)
{
 if(!asset||asset->records||asset->count||!world)return EINVAL;
 const struct ssx3_grid_metadata_parent *p=&world->metadata;
 if(section>=p->count||!p->slots)return ERANGE;
 const struct ssx3_grid_metadata_slot *slot=&p->slots[section];if(slot->state!=3||!slot->value)return 0;
 const struct ssx3_grid_metadata *m=slot->value;if(!m->bytes||m->size<0x30)return ENODATA;
 size_t count=challenge?m->table24_count:m->table2c_count,offset=u32(m->bytes+(challenge?0x24:0x2c)),stride=challenge?0x54u:0x40u;
 const unsigned char **child_table=challenge?m->table24:m->table2c;
 if(offset>m->size||count>(m->size-offset)/stride)return ERANGE;
 if(count>SIZE_MAX/sizeof *asset->records)return EOVERFLOW;
 if(count){asset->records=calloc(count,sizeof *asset->records);if(!asset->records)return ENOMEM;}
 asset->count=count;asset->challenge_records=(uint8_t)challenge;
 for(size_t i=0;i<count;i++){
  const unsigned char *record=m->bytes+offset+i*stride;struct ssx3_wscript_mission_definition *out=&asset->records[i];
  uint32_t bits=u32(record);memcpy(&out->source_kind,&bits,4);int32_t children;bits=u32(record+4);memcpy(&children,&bits,4);
  if(children>0){out->child_count=(size_t)children;if(!child_table||!span(m,child_table[i],out->child_count,0x38))return ERANGE;
   if(out->child_count>SIZE_MAX/sizeof *out->children)return EOVERFLOW;out->children=calloc(out->child_count,sizeof *out->children);if(!out->children)return ENOMEM;}
  asset->constructed=i+1;
  for(unsigned j=0;j<13;j++){int e=ssx3_wscript_mission_program_resolve(world,u32(record+12+4*j),&out->handlers[j]);if(e)return e;}
  if(challenge){bits=u32(record+0x50);memcpy(&out->challenge_kind,&bits,4);for(unsigned j=0;j<4;j++){int e=ssx3_wscript_mission_program_resolve(world,u32(record+0x40+4*j),&out->challenge_handlers[j]);if(e)return e;}}
  for(size_t k=0;k<out->child_count;k++){
   const unsigned char *child=child_table[i]+k*0x38u;struct ssx3_wscript_mission_child *dst=&out->children[k];
   bits=u32(child);memcpy(&dst->source_kind,&bits,4);
   for(unsigned j=0;j<13;j++){int e=ssx3_wscript_mission_program_resolve(world,u32(child+4+4*j),&dst->handlers[j]);if(e)return e;}
  }
 }
 return 0;
}
int ssx3_wscript_mission_asset_open(struct ssx3_wscript_mission_asset *a,const struct ssx3_game_world_parent *w,unsigned section)
{return open_asset(a,w,section,0);}
int ssx3_wscript_challenge_asset_open(struct ssx3_wscript_mission_asset *a,const struct ssx3_game_world_parent *w,unsigned section)
{return open_asset(a,w,section,1);}
void ssx3_wscript_mission_asset_close(struct ssx3_wscript_mission_asset *asset)
{
 if(!asset)return;for(size_t i=0;i<asset->constructed;i++){
  struct ssx3_wscript_mission_definition *d=&asset->records[i];
  for(unsigned j=0;j<13;j++)ssx3_wscript_mission_program_release(&d->handlers[j]);
  for(unsigned j=0;j<4;j++)ssx3_wscript_mission_program_release(&d->challenge_handlers[j]);
  for(size_t k=0;k<d->child_count;k++)for(unsigned j=0;j<13;j++)ssx3_wscript_mission_program_release(&d->children[k].handlers[j]);
  free(d->children);
 }
 free(asset->records);memset(asset,0,sizeof *asset);
}
