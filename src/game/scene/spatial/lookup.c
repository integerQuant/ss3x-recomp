#include "scene/spatial/lookup.h"
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#define LOOKUP_COUNT 400u
/* Native pointers own the source's free/bucket links; keys and signed values
 * remain game arithmetic, not address identities. The owner actor serializes
 * lookup, insertion, removal, and process teardown. */
struct lookup_entry {uint32_t key;uint16_t masks[2];int16_t values[2];struct lookup_entry *previous,*next;};
struct ssx3_native_scene_lookup {struct lookup_entry entries[LOOKUP_COUNT],*buckets[LOOKUP_COUNT],*free;};
enum ssx3_native_scene_lookup_status ssx3_native_scene_lookup_create(struct ssx3_native_scene_lookup **out)
{
 if(!out||*out)return SSX3_SCENE_LOOKUP_INVALID;struct ssx3_native_scene_lookup *m=calloc(1,sizeof *m);if(!m)return SSX3_SCENE_LOOKUP_NOMEM;
 for(unsigned i=0;i<LOOKUP_COUNT;i++){struct lookup_entry *e=&m->entries[i];e->key=UINT32_MAX;e->values[0]=e->values[1]=-1;e->previous=i?&m->entries[i-1]:NULL;e->next=i+1<LOOKUP_COUNT?&m->entries[i+1]:NULL;}
 m->free=&m->entries[0];*out=m;return SSX3_SCENE_LOOKUP_OK;
}
void ssx3_native_scene_lookup_destroy(struct ssx3_native_scene_lookup **owner)
{if(owner&&*owner){free(*owner);*owner=NULL;}}
enum ssx3_native_scene_lookup_status ssx3_native_scene_lookup_key_admit(struct ssx3_native_scene_lookup_key *out,uint32_t category,uint32_t identifier)
{if(!out)return SSX3_SCENE_LOOKUP_INVALID;uint32_t key=(category<<16)|identifier;if(key&0x80000000u)return SSX3_SCENE_LOOKUP_INVALID;*out=(struct ssx3_native_scene_lookup_key){key,1u<<(category&31u),key%LOOKUP_COUNT};return SSX3_SCENE_LOOKUP_OK;}
static struct lookup_entry *find(struct ssx3_native_scene_lookup *m,unsigned bucket,uint32_t key,struct lookup_entry **last)
{struct lookup_entry *e=m->buckets[bucket];*last=NULL;while(e){if(e->key==key)return e;*last=e;e=e->next;}return NULL;}
static void remove_entry(struct ssx3_native_scene_lookup *m,unsigned bucket,struct lookup_entry *e)
{
 if(e->previous)e->previous->next=e->next;else m->buckets[bucket]=e->next;
 if(e->next)e->next->previous=e->previous;
 e->key=UINT32_MAX;e->values[0]=e->values[1]=-1;e->previous=NULL;e->next=m->free;m->free=e;
}
static uint32_t sign_extend_mask(uint16_t mask){return mask&0x8000u?0xffff0000u|mask:mask;}
static int32_t get(struct ssx3_native_scene_lookup *m,const struct ssx3_native_scene_lookup_key *key,unsigned slot)
{struct lookup_entry *last,*e=find(m,key->bucket,key->packed,&last);return e&&((sign_extend_mask(e->masks[slot])&key->bit)!=0)?e->values[slot]:-1;}
int32_t ssx3_native_scene_lookup_asset(struct ssx3_native_scene_lookup *m,const struct ssx3_native_scene_lookup_key *key){return get(m,key,0);}
int32_t ssx3_native_scene_lookup_secondary(struct ssx3_native_scene_lookup *m,const struct ssx3_native_scene_lookup_key *key){return get(m,key,1);}
static enum ssx3_native_scene_lookup_status set(struct ssx3_native_scene_lookup *m,const struct ssx3_native_scene_lookup_key *key,int32_t value,unsigned slot)
{
 struct lookup_entry *last,*e=find(m,key->bucket,key->packed,&last);
 if(!e&&value!=-1){if(!m->free)return SSX3_SCENE_LOOKUP_FULL;e=m->free;m->free=e->next;if(m->free)m->free->previous=NULL;
  e->previous=last;e->next=NULL;if(last)last->next=e;else m->buckets[key->bucket]=e;e->key=key->packed;}
 if(!e)return SSX3_SCENE_LOOKUP_OK;
 if(value>=0){e->masks[slot]|=(uint16_t)key->bit;uint16_t low=(uint16_t)value;memcpy(&e->values[slot],&low,sizeof low);}
 else if((sign_extend_mask(e->masks[slot])&key->bit)!=0){e->masks[slot]=(uint16_t)(sign_extend_mask(e->masks[slot])&~key->bit);
  if(!e->masks[slot]&&e->values[1-slot]<0)remove_entry(m,key->bucket,e);}
 return SSX3_SCENE_LOOKUP_OK;
}
enum ssx3_native_scene_lookup_status ssx3_native_scene_lookup_set_asset(struct ssx3_native_scene_lookup *m,const struct ssx3_native_scene_lookup_key *key,int32_t value){return set(m,key,value,0);}
enum ssx3_native_scene_lookup_status ssx3_native_scene_lookup_set_secondary(struct ssx3_native_scene_lookup *m,const struct ssx3_native_scene_lookup_key *key,int32_t value){return set(m,key,value,1);}
