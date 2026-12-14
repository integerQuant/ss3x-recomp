#include "replay/replay_original_wscript.h"
#include "scripts/wscript_process.h"
#include "scripts/wscript_missions.h"
#include "scripts/wscript_program.h"
#include "replay/replay_frames.h"
#include "gameplay/world/game_world_parent.h"
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
struct conversion {struct ssx3_wscript_process *script;struct ssx3_replay_frame *from,*to;struct ssx3_wscript_mission_node **available;size_t available_count;};
static uint32_t word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int read_word(struct conversion *c,uint32_t *word)
{unsigned char p[4];int e=ssx3_replay_frame_read(c->from,p,4);if(!e)*word=(uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;return e;}
static int write_word(struct conversion *c,uint32_t word)
{unsigned char p[4]={(unsigned char)word,(unsigned char)(word>>8),(unsigned char)(word>>16),(unsigned char)(word>>24)};return ssx3_replay_frame_write(c->to,p,4);}
static int copy(struct conversion *c,uint32_t bytes)
{unsigned char p[256];while(bytes){unsigned n=bytes>sizeof p?sizeof p:bytes;int e=ssx3_replay_frame_read(c->from,p,n);if(e)return e;e=ssx3_replay_frame_write(c->to,p,n);if(e)return e;bytes-=n;}return 0;}
static struct ssx3_grid_metadata *metadata(struct conversion *c,unsigned section)
{struct ssx3_grid_metadata_parent *p=&c->script->map_process->parent->metadata;return p->slots&&section<p->count&&p->slots[section].state==3?p->slots[section].value:NULL;}
static void *grow(void *storage,size_t *capacity,size_t used,size_t item,int *error)
{
 *error=0;if(used<*capacity)return storage;size_t n=*capacity?*capacity*2:16;
 if(n<*capacity||n>SIZE_MAX/item){*error=EOVERFLOW;return storage;}
 void *p=realloc(storage,n*item);if(!p){*error=ENOMEM;return storage;}*capacity=n;return p;
}
static int available(struct conversion *c)
{
 struct ssx3_wscript_mission_node *heads[3]={c->script->mission_pending,c->script->mission_active,c->script->mission_standby};size_t capacity=0;
 for(unsigned i=0;i<3;i++){size_t start=c->available_count;
  for(struct ssx3_wscript_mission_node *n=heads[i];n;n=n->next){int e;c->available=grow(c->available,&capacity,c->available_count,sizeof *c->available,&e);if(e)return e;c->available[c->available_count++]=n;}
  if(i<2)for(size_t a=start,b=c->available_count;a<b&&a<--b;a++){struct ssx3_wscript_mission_node *n=c->available[a];c->available[a]=c->available[b];c->available[b]=n;}
 }return 0;
}
static struct ssx3_wscript_mission_node *node(struct conversion *c,uint32_t id)
{
 for(size_t i=0;i<c->available_count;i++){struct ssx3_wscript_mission_node *n=c->available[i];if(n&&(uint32_t)n->definition.source_kind==id){c->available[i]=NULL;return n;}}return NULL;
}
static int mission_contract(struct conversion *c,uint32_t id,uint32_t children)
{
 struct ssx3_wscript_mission_node *heads[3]={c->script->mission_standby,c->script->mission_active,c->script->mission_pending};
 for(unsigned i=0;i<3;i++)for(struct ssx3_wscript_mission_node *n=heads[i];n;n=n->next)if((uint32_t)n->definition.source_kind==id)
  if(n->definition.child_count!=children||(children&&!n->definition.children))return ENOTSUP;
 return 0;
}
static int mission_program(struct conversion *c,const struct ssx3_wscript_mission_node *mission,struct ssx3_grid_metadata *selected,uint32_t offset)
{
 struct ssx3_wscript_mission_node *heads[3]={c->script->mission_standby,c->script->mission_active,c->script->mission_pending};
 for(unsigned i=0;i<3;i++)for(struct ssx3_wscript_mission_node *n=heads[i];n;n=n->next)if(n->definition.source_kind==mission->definition.source_kind){
  struct ssx3_grid_metadata *m=metadata(c,(unsigned)n->section);
  if(!m||!m->bytes||offset>m->size||m->size-offset<16||m->bytes+offset!=selected->bytes+offset)return ENOTSUP;
 }return 0;
}
static int map_header(struct conversion *c,uint32_t *values)
{
 uint32_t discard,count,remaining;int e=read_word(c,&discard);if(!e)e=read_word(c,&discard);if(!e)e=read_word(c,&count);if(e)return e;
 e=ssx3_replay_frame_remaining(c->from,&remaining);if(e)return e;if(count>remaining/16)return EILSEQ;
 e=write_word(c,0);if(!e)e=write_word(c,0);if(!e)e=write_word(c,count);if(!e)*values=count*2;return e;
}
static int map(struct conversion *c,struct ssx3_grid_metadata *m,const struct ssx3_wscript_mission_node *mission)
{
 uint32_t *levels=NULL;size_t count=0,capacity=0;int e;levels=grow(levels,&capacity,count,sizeof *levels,&e);if(e)return e;
 e=map_header(c,&levels[count++]);if(e)goto end;
 while(count){if(!levels[count-1]){count--;continue;}levels[count-1]--;uint32_t type,x;e=read_word(c,&type);if(e)break;if(type>5){e=EILSEQ;break;}e=write_word(c,type);if(e)break;
  if(type==4){levels=grow(levels,&capacity,count,sizeof *levels,&e);if(e)break;e=map_header(c,&levels[count++]);if(e)break;continue;}
  e=read_word(c,&x);if(e)break;
  if(type==5){if(!m||!m->bytes||x>m->size||m->size-x<16){e=ENODATA;break;}
   if(mission){e=mission_program(c,mission,m,x);if(e)break;}
   struct ssx3_wscript_mission_program_ref ref={m,m->bytes+x,m->size-x};const struct ssx3_wscript_program *program=NULL;e=ssx3_wscript_program_catalog_get(&c->script->programs,&ref,&program);if(e)break;if(!program){e=ENODATA;break;}
   e=ssx3_replay_frame_program_id(c->to,program,&x);if(e)break;e=write_word(c,x);if(!e)e=copy(c,4);
  }else e=write_word(c,x);if(e)break;
 }
end:free(levels);return e;
}
static int list(struct conversion *c)
{
 uint32_t count;int e=read_word(c,&count);if(e)return e;uint32_t remaining;e=ssx3_replay_frame_remaining(c->from,&remaining);if(e)return e;if(count>remaining/24)return EILSEQ;e=write_word(c,count);if(e)return e;
 for(uint32_t i=0;i<count;i++){uint32_t id,w[4],present;e=read_word(c,&id);if(e)return e;struct ssx3_wscript_mission_node *n=node(c,id);if(!n)return ENOENT;e=write_word(c,id);if(e)return e;
  for(unsigned j=0;j<4;j++){e=read_word(c,w+j);if(e)return e;}if(w[1]!=n->definition.child_count||(w[1]&&!n->definition.children))return EILSEQ;e=mission_contract(c,id,w[1]);if(e)return e;w[3]=0;for(unsigned j=0;j<4;j++){e=write_word(c,w[j]);if(e)return e;}
  e=read_word(c,&present);if(e)return e;if(present>1)return EILSEQ;e=write_word(c,present);if(e)return e;if(present){e=map(c,metadata(c,(unsigned)n->section),n);if(e)return e;}
  if(w[1]>UINT32_MAX/4)return EOVERFLOW;e=copy(c,w[1]*4);if(e)return e;
 }return 0;
}
static int convert(struct conversion *c)
{
 unsigned char prefix[0x28c+0x10c];int e=ssx3_replay_frame_read(c->from,prefix,sizeof prefix);if(e)return e;
 if(word(prefix+0x40)>32||word(prefix+0x1c4)>=16||word(prefix+0x1c8)>=16||word(prefix+0x294)>64)return EILSEQ;
 for(unsigned i=0;i<5;i++)memset(prefix+5+12*i,0,3);
 e=ssx3_replay_frame_write(c->to,prefix,sizeof prefix);if(!e)e=list(c);if(!e)e=list(c);if(e)return e;
 uint32_t count;e=read_word(c,&count);if(e)return e;if(count>50)return EILSEQ;e=write_word(c,count);if(e)return e;uint64_t seen=0;
 for(uint32_t i=0;i<count;i++){uint32_t section;e=read_word(c,&section);if(e)return e;if(section>=50||(seen&(UINT64_C(1)<<section)))return EILSEQ;
  struct ssx3_world_section_map_owner *owner=c->script->map_process->sections.slots[section];if(!owner||!owner->map)return ENOENT;
  seen|=UINT64_C(1)<<section;e=write_word(c,section);if(!e)e=map(c,metadata(c,section),NULL);if(e)return e;}return 0;
}
int ssx3_replay_original_wscript(struct ssx3_wscript_process *p,struct ssx3_replay_frame *from,struct ssx3_replay_frame *to)
{
 if(!p||!p->frame_constructed||!p->map_process||!p->map_process->parent||!from||!to||from==to||from->encoding!=SSX3_REPLAY_FRAME_ORIGINAL||to->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 struct conversion c={.script=p,.from=from,.to=to};int e=available(&c);if(!e)e=convert(&c);free(c.available);return e;
}
