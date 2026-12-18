#ifndef SSX3_RENDER_GEOMETRY_CACHE_H
#define SSX3_RENDER_GEOMETRY_CACHE_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#define SSX3_GEOMETRY_PAGE_BYTES (256u*1024u)
#define SSX3_GEOMETRY_PAGES 16u
#define SSX3_GEOMETRY_BYTES (SSX3_GEOMETRY_PAGES*SSX3_GEOMETRY_PAGE_BYTES)
#define SSX3_GEOMETRY_SETS 4096u

struct ssx3_geometry_page {
 uint64_t generation,last_use;
 uint32_t used;
};
struct ssx3_geometry_entry {
 uint64_t key,generation;
 uint32_t offset,bytes,alignment;
};
struct ssx3_geometry_set {
 uint64_t candidate;
 struct ssx3_geometry_entry entries[2];
 unsigned victim;
};
struct ssx3_geometry_cache {
 struct ssx3_geometry_set sets[SSX3_GEOMETRY_SETS];
 struct ssx3_geometry_page pages[SSX3_GEOMETRY_PAGES];
 uint64_t epoch,evictions;
 unsigned current;
 struct ssx3_geometry_entry prepared;
 _Alignas(16) unsigned char data[SSX3_GEOMETRY_BYTES];
};

static inline void ssx3_geometry_retire(struct ssx3_geometry_cache *g)
{
 if(g&&++g->epoch==0){
  memset(g->sets,0,sizeof g->sets);
  memset(g->pages,0,sizeof g->pages);
 }
}
static inline uint64_t ssx3_geometry_key(const unsigned char *data,size_t bytes,size_t alignment)
{
 uint64_t a,b,c;
 memcpy(&a,data,8);memcpy(&b,data+bytes/2,8);memcpy(&c,data+bytes-8,8);
 uint64_t key=(a^bytes)*UINT64_C(0x9e3779b185ebca87);
 key=(key^b^alignment)*UINT64_C(0xc2b2ae3d27d4eb4f);
 key=(key^c)*UINT64_C(0x165667b19e3779f9);
 return (key^(key>>32))|1u;
}
static inline struct ssx3_geometry_entry *ssx3_geometry_store(struct ssx3_geometry_cache *g,
 const void *data,size_t compare,size_t bytes,size_t alignment,int *hit)
{
 *hit=0;
 if(!g||compare<16||compare>bytes||bytes<64||bytes>SSX3_GEOMETRY_PAGE_BYTES||!alignment||alignment>SSX3_GEOMETRY_PAGE_BYTES)return NULL;
 uint64_t key=ssx3_geometry_key(data,compare,alignment);
 if(compare<bytes){
  uint64_t secondary;
  memcpy(&secondary,(const unsigned char *)data+8,8);
  key^=secondary*UINT64_C(0xd6e8feb86659fd93);
  key=(key^(key>>32))|1u;
 }
 struct ssx3_geometry_set *set=&g->sets[(key>>1)%SSX3_GEOMETRY_SETS];
 unsigned victim=set->victim;
 for(unsigned i=0;i<2;i++){
  struct ssx3_geometry_entry *entry=&set->entries[i];
  struct ssx3_geometry_page *page=&g->pages[entry->offset/SSX3_GEOMETRY_PAGE_BYTES];
  if(!entry->key||entry->generation!=page->generation){victim=i;continue;}
  if(entry->key!=key||entry->bytes!=bytes||entry->alignment!=alignment)continue;
  if(!memcmp(g->data+entry->offset,data,compare)){
   page->last_use=g->epoch;set->victim=1-i;*hit=1;return entry;
  }
  if(compare==bytes)return NULL;
 }
 if(compare==bytes&&set->candidate!=key){set->candidate=key;return NULL;}
 set->candidate=0;
 unsigned index=g->current;
 struct ssx3_geometry_page *page=&g->pages[index];
 size_t pos=index*SSX3_GEOMETRY_PAGE_BYTES+page->used;
 pos+=(alignment-pos%alignment)%alignment;
 if(pos+bytes>(index+1)*SSX3_GEOMETRY_PAGE_BYTES){
  unsigned oldest=SSX3_GEOMETRY_PAGES;
  for(unsigned i=0;i<SSX3_GEOMETRY_PAGES;i++){
   const struct ssx3_geometry_page *p=&g->pages[i];
   size_t base=i*SSX3_GEOMETRY_PAGE_BYTES;
   if((p->used&&p->last_use==g->epoch)||p->generation==UINT64_MAX||
      (alignment-base%alignment)%alignment+bytes>SSX3_GEOMETRY_PAGE_BYTES)continue;
   if(!p->used){oldest=i;break;}
   if(oldest==SSX3_GEOMETRY_PAGES||p->last_use<g->pages[oldest].last_use)oldest=i;
  }
  if(oldest==SSX3_GEOMETRY_PAGES)return NULL;
  index=g->current=oldest;page=&g->pages[index];
  if(page->used)g->evictions++;
  page->generation++;
  pos=index*SSX3_GEOMETRY_PAGE_BYTES;
  pos+=(alignment-pos%alignment)%alignment;
 }
 page->used=(uint32_t)(pos+bytes-index*SSX3_GEOMETRY_PAGE_BYTES);
 page->last_use=g->epoch;
 struct ssx3_geometry_entry *entry=&set->entries[victim];
 *entry=(struct ssx3_geometry_entry){key,page->generation,(uint32_t)pos,(uint32_t)bytes,(uint32_t)alignment};
 set->victim=1-victim;
 memcpy(g->data+pos,data,compare);
 return entry;
}
static inline struct ssx3_geometry_entry *ssx3_geometry_lookup(struct ssx3_geometry_cache *g,
 const void *data,size_t bytes,size_t alignment,int *hit)
{
 return ssx3_geometry_store(g,data,bytes,bytes,alignment,hit);
}
static inline int ssx3_geometry_admit_patch(struct ssx3_geometry_cache *g,const void *vertices,size_t bytes)
{
 if(!g||!g->prepared.key)return 0;
 const struct ssx3_geometry_entry *e=&g->prepared;
 struct ssx3_geometry_page *page=&g->pages[e->offset/SSX3_GEOMETRY_PAGE_BYTES];
 if(e->generation!=page->generation||bytes!=e->bytes||vertices!=g->data+e->offset)return 0;
 page->last_use=g->epoch;
 g->prepared.key=0;
 return 1;
}
#endif
