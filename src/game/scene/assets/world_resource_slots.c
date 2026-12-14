#include "scene/assets/world_resource_slots.h"
#include <stdlib.h>
#include <string.h>
int ssx3_world_collection_open(struct ssx3_world_resource_collection *c,const int16_t counts[SSX3_WORLD_RESOURCE_TYPES])
{
 if(!c||!counts)return 0;
 for(unsigned i=0;i<SSX3_WORLD_RESOURCE_TYPES;i++)if(c->slots[i]||c->count[i]||counts[i]<0)return 0;
 for(unsigned i=0;i<SSX3_WORLD_RESOURCE_TYPES;i++){
  size_t n=(size_t)counts[i];
  if(n && !(c->slots[i]=calloc(n,sizeof *c->slots[i]))) {
   for(unsigned j=0;j<i;j++){free(c->slots[j]);c->slots[j]=NULL;c->count[j]=0;}
   return 0;
  }
  c->count[i]=n;
 }
 return 1;
}
int ssx3_world_collection_close(struct ssx3_world_resource_collection *c)
{
 if(!c)return 0;
 for(unsigned k=0;k<SSX3_WORLD_RESOURCE_TYPES;k++)for(size_t i=0;i<c->count[k];i++)
  if(c->slots[k][i].references!=(uint8_t)c->slots[k][i].unpublished||c->slots[k][i].object||c->slots[k][i].empty)return 0;
 for(unsigned k=0;k<SSX3_WORLD_RESOURCE_TYPES;k++){free(c->slots[k]);c->slots[k]=NULL;c->count[k]=0;}
 return 1;
}
int ssx3_world_uses_open(struct ssx3_world_resource_uses *u,size_t capacity)
{
 if(!u||u->entries||u->count||u->capacity||u->pending||u->retiring||capacity>SIZE_MAX/sizeof *u->entries)return 0;
 u->entries=capacity?malloc(capacity*sizeof *u->entries):NULL;
 if(capacity&&!u->entries)return 0;
 u->capacity=capacity;return 1;
}
int ssx3_world_uses_close(struct ssx3_world_resource_uses *u)
{if(!u||u->pending||(u->count&&(!u->retiring||u->remaining)))return 0;free(u->entries);memset(u,0,sizeof *u);return 1;}
int ssx3_world_uses_begin_retire(struct ssx3_world_resource_uses *u)
{if(!u||u->retiring||u->pending)return 0;u->retiring=1;u->remaining=u->count;return 1;}
const struct ssx3_world_resource_use *ssx3_world_uses_last(const struct ssx3_world_resource_uses *u)
{return u&&u->retiring&&u->remaining?&u->entries[u->remaining-1]:NULL;}
int ssx3_world_uses_consume_last(struct ssx3_world_resource_uses *u)
{if(!u||!u->retiring||!u->remaining)return 0;--u->remaining;return 1;}
static struct ssx3_world_resource_slot *slot(struct ssx3_world_resource_collection *c,uint8_t kind,uint32_t index)
{return c&&kind<SSX3_WORLD_RESOURCE_TYPES&&index<c->count[kind]?&c->slots[kind][index]:NULL;}
static void record(struct ssx3_world_resource_uses *u,uint8_t kind,uint32_t selector)
{struct ssx3_world_resource_use *r=&u->entries[u->count++];r->kind=kind;r->collection=(uint8_t)selector;r->index=(uint16_t)(selector>>8);}
enum ssx3_world_claim_result ssx3_world_resource_claim(struct ssx3_world_resource_collection *c,
 struct ssx3_world_resource_uses *u,struct ssx3_world_resource_pending *p,uint8_t kind,uint32_t selector)
{
 struct ssx3_world_resource_slot *s=slot(c,kind,selector>>8);
 if(!s||!u||!p||p->active||u->retiring||u->count>=u->capacity)return SSX3_WORLD_CLAIM_INVALID;
 uint8_t old=s->references;s->references=(uint8_t)(old+1u);
 if(old){record(u,kind,selector);return SSX3_WORLD_CLAIM_EXISTING;}
 p->collection=c;p->uses=u;p->selector=selector;p->kind=kind;p->active=1;++u->pending;
 return SSX3_WORLD_CLAIM_NEW;
}
int ssx3_world_resource_begin_publish(struct ssx3_world_resource_pending *p)
{
 if(!p||!p->active||p->recorded||p->uses->retiring||p->uses->count>=p->uses->capacity)return 0;
 record(p->uses,p->kind,p->selector);p->recorded=1;return 1;
}
int ssx3_world_resource_finish_publish(struct ssx3_world_resource_pending *p,void *object,int empty)
{
 if(!p||!p->active||!p->recorded||(!object&&!empty)||(object&&empty))return 0;
 struct ssx3_world_resource_slot *s=slot(p->collection,p->kind,p->selector>>8);
 if(!s)return 0;
 s->object=object;s->empty=empty!=0;--p->uses->pending;memset(p,0,sizeof *p);return 1;
}
int ssx3_world_resource_detach_unpublished(struct ssx3_world_resource_pending *p)
{
 if(!p||!p->active||p->recorded||!p->uses||!p->uses->pending)return 0;
 struct ssx3_world_resource_slot *s=slot(p->collection,p->kind,p->selector>>8);
 if(!s||s->references!=1||s->object||s->empty||s->unpublished)return 0;
 s->unpublished=1;--p->uses->pending;memset(p,0,sizeof *p);return 1;
}
void ssx3_world_resource_abort(struct ssx3_world_resource_pending *p)
{
 if(!p||!p->active||p->recorded)return;
 struct ssx3_world_resource_slot *s=slot(p->collection,p->kind,p->selector>>8);
 if(s){s->references=(uint8_t)(s->references-1u);if(!s->references){s->object=NULL;s->empty=0;}}
 --p->uses->pending;memset(p,0,sizeof *p);
}
int ssx3_world_resource_release(struct ssx3_world_resource_collection *c,
 uint8_t kind,uint32_t index,void **removed,int *empty)
{
 struct ssx3_world_resource_slot *s=slot(c,kind,index);
 if(!s||!removed||!empty)return 0;
 s->references=(uint8_t)(s->references-1u);*removed=NULL;*empty=0;
 if(!s->references){*removed=s->object;*empty=s->empty;s->object=NULL;s->empty=0;}
 return 1;
}

int ssx3_world_resource_abandon_recorded(struct ssx3_world_resource_pending *p)
{
 if(!p||!p->active||!p->recorded||!p->uses||!p->uses->count||p->uses->retiring)return 0;
 struct ssx3_world_resource_use *last=&p->uses->entries[p->uses->count-1];
 if(last->kind!=p->kind||last->collection!=(uint8_t)p->selector||
    last->index!=(uint16_t)(p->selector>>8))return 0;
 struct ssx3_world_resource_slot *s=slot(p->collection,p->kind,p->selector>>8);
 if(!s||!s->references||s->object||s->empty)return 0;
 --s->references;--p->uses->count;--p->uses->pending;memset(p,0,sizeof *p);return 1;
}
