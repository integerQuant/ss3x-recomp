#include "native_grid_collision_cache.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
int ssx3_grid_collision_cache_open(struct ssx3_grid_collision_cache *c)
{
 if(!c||c->ready)return EINVAL;
 for(unsigned i=0;i<10;i++){if(c->small[i].bytes)return EBUSY;c->small[i].key=UINT32_MAX;
  c->small[i].bytes=malloc(4681);if(!c->small[i].bytes)return ENOMEM;}
 for(unsigned i=0;i<2;i++){if(c->large[i].bytes)return EBUSY;c->large[i].key=UINT32_MAX;
  c->large[i].bytes=malloc(37449);if(!c->large[i].bytes)return ENOMEM;}
 c->small_next=c->large_next=0;c->ready=1;return 0;
}
int ssx3_grid_collision_cache_close(struct ssx3_grid_collision_cache *c)
{
 if(!c)return EINVAL;if(c->actor_owners||c->world_borrowers)return EBUSY;
 for(unsigned i=0;i<10;i++)if(c->small[i].borrowers)return EBUSY;for(unsigned i=0;i<2;i++)if(c->large[i].borrowers)return EBUSY;
 for(unsigned i=0;i<10;i++)free(c->small[i].bytes);
 for(unsigned i=0;i<2;i++)free(c->large[i].bytes);
 memset(c,0,sizeof *c);return 0;
}
/* 1FCB80: negative control copies -control bytes; positive repeats the next
 * byte control+1 times; zero terminates. Bounds belong to this admission. */
static int decode(unsigned char *out,size_t capacity,const unsigned char *src,size_t bytes,size_t required)
{
 size_t pos=0,used=0;
 while(pos<bytes){int v=(int8_t)src[pos++];if(!v)return used>=required?0:EINVAL;
  size_t n=v<0?(size_t)(-v):(size_t)v+1;
  if(n>capacity-used)return EOVERFLOW;
  if(v<0){if(n>bytes-pos)return EINVAL;memcpy(out+used,src+pos,n);pos+=n;}
  else {if(pos>=bytes)return EINVAL;memset(out+used,src[pos++],n);}
  used+=n;
 }
 return EINVAL;
}
static int matches(const struct ssx3_grid_collision_cache_slot *slot,uint32_t key,const unsigned char *data,size_t bytes,size_t required)
{return slot->key==key&&slot->source==data&&slot->source_bytes==bytes&&slot->required==required;}
static int resolve(struct ssx3_grid_collision_cache *c,uint32_t key,unsigned depth,unsigned *hint,const unsigned char *data,size_t bytes,size_t required,const unsigned char **out,struct ssx3_grid_collision_cache_lease *lease)
{
 if(!c||!c->ready||!hint||!data||!out||key==UINT32_MAX||(lease&&lease->slot))return EINVAL;
 struct ssx3_grid_collision_cache_slot *slots=depth<5?c->small:c->large;
 unsigned count=depth<5?10:2,*next=depth<5?&c->small_next:&c->large_next;
 size_t capacity=depth<5?4681:37449;
 if(required>capacity||*hint>=count)return EOVERFLOW;unsigned index=*hint;
 if(!matches(&slots[index],key,data,bytes,required)){
  for(index=0;index<count;index++)if(matches(&slots[index],key,data,bytes,required))break;
  if(index==count){index=*next;unsigned tried=0;while(slots[index].borrowers&&tried<count){index=(index+1)%count;tried++;}if(tried==count)return EBUSY;
   slots[index].key=UINT32_MAX;slots[index].source=NULL;
   int error=decode(slots[index].bytes,capacity,data,bytes,required);if(error)return error;
   slots[index].key=key;slots[index].source=data;slots[index].source_bytes=bytes;slots[index].required=required;*next=(index+1)%count;}
 }
 if(lease){if(slots[index].borrowers==UINT_MAX)return EOVERFLOW;++slots[index].borrowers;lease->slot=&slots[index];}
 *hint=index;*out=slots[index].bytes;return 0;
}
int ssx3_grid_collision_cache_resolve(struct ssx3_grid_collision_cache *c,uint32_t key,unsigned depth,unsigned *hint,const unsigned char *data,size_t bytes,size_t required,const unsigned char **out)
{return resolve(c,key,depth,hint,data,bytes,required,out,NULL);}
int ssx3_grid_collision_cache_acquire(struct ssx3_grid_collision_cache *c,uint32_t key,unsigned depth,unsigned *hint,const unsigned char *data,size_t bytes,size_t required,const unsigned char **out,struct ssx3_grid_collision_cache_lease *lease)
{if(!lease)return EINVAL;return resolve(c,key,depth,hint,data,bytes,required,out,lease);}
void ssx3_grid_collision_cache_release(struct ssx3_grid_collision_cache_lease *lease)
{if(lease&&lease->slot){if(lease->slot->borrowers)--lease->slot->borrowers;lease->slot=NULL;}}
void ssx3_grid_collision_cache_forget(struct ssx3_grid_collision_cache *c,const unsigned char *data)
{
 if(!c||!data)return;for(unsigned i=0;i<10;i++)if(c->small[i].source==data){c->small[i].key=UINT32_MAX;c->small[i].source=NULL;}
 for(unsigned i=0;i<2;i++)if(c->large[i].source==data){c->large[i].key=UINT32_MAX;c->large[i].source=NULL;}
}
