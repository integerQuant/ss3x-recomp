#include "scene/patches/tile_registry.h"
#include "scene/patches/tile_asset.h"
#include "rendering/frames/source.h"
#include <stdlib.h>
#include <errno.h>
struct ssx3_patch_tile_slot {
 struct ssx3_patch_tile_asset *primary,*secondary;
 size_t primary_readers,secondary_readers;
};
static struct ssx3_patch_tile_slot *backing(struct ssx3_patch_tile_registry *r,uint32_t key)
{
 if(!r||!r->slots)return NULL;
 uint32_t index=(key&255u)*64u+(key>>8);
 return index<4096u?&r->slots[index]:NULL;
}
int ssx3_patch_tile_registry_open(struct ssx3_patch_tile_registry *r)
{
 if(!r||r->slots||r->keys)return 0;
 r->slots=calloc(4096,sizeof *r->slots);return r->slots!=NULL;
}
int ssx3_patch_tile_registry_close(struct ssx3_patch_tile_registry *r)
{
 if(!r||!r->slots)return 0;
 for(size_t i=0;i<4096;i++)if(r->slots[i].primary||r->slots[i].secondary||r->slots[i].primary_readers||r->slots[i].secondary_readers)return 0;
 struct ssx3_patch_tile_key *k=r->keys;
 while(k){struct ssx3_patch_tile_key *next=k->next;free(k);k=next;}
 free(r->slots);r->slots=NULL;r->keys=NULL;r->renderer=NULL;r->source_error=0;return 1;
}
static struct ssx3_patch_tile_key *key_admit_source(struct ssx3_patch_tile_registry *r,uint32_t selector)
{
 if(!r||!r->slots)return NULL;
 struct ssx3_patch_tile_slot *s=backing(r,selector);
 for(struct ssx3_patch_tile_key *k=r->keys;k;k=k->next)if(k->selector==selector)return k;
 struct ssx3_patch_tile_key *k=malloc(sizeof *k);if(!k)return NULL;
 k->selector=selector;k->slot=s;k->next=r->keys;r->keys=k;return k;
}
struct key_call {struct ssx3_patch_tile_registry *registry;uint32_t selector;struct ssx3_patch_tile_key *result;int executed;};
static void key_on_source(void *argument)
{struct key_call *call=argument;call->executed=1;call->result=key_admit_source(call->registry,call->selector);}
struct ssx3_patch_tile_key *ssx3_patch_tile_key_admit(struct ssx3_patch_tile_registry *r,uint32_t selector)
{
 if(!r)return NULL;
 if(!r->renderer||ssx3_renderer_is_source(r->renderer))return key_admit_source(r,selector);
 struct key_call call={.registry=r,.selector=selector};int error=0;
 if(!ssx3_renderer_source_call(r->renderer,key_on_source,&call,&error)){r->source_error=error?error:EIO;return NULL;}
 return call.executed?call.result:NULL;
}
static int publish(struct ssx3_patch_tile_asset **slot,size_t readers,struct ssx3_patch_tile_asset *asset)
{
 if(*slot==asset)return 1;
 if(*slot&&readers)return 0;
 if(*slot&&!(*slot)->native_leases)return 0;
 if(asset&&!ssx3_patch_tile_retain(asset))return 0;
 struct ssx3_patch_tile_asset *old=*slot;*slot=asset;
 if(old)ssx3_patch_tile_release(old);
 return 1;
}
struct tile_publish_call {struct ssx3_patch_tile_registry *registry;struct ssx3_patch_tile_asset *asset;uint32_t selector;int secondary,result,executed;};
static void tile_publish_source(void *argument)
{
 struct tile_publish_call *call=argument;struct ssx3_patch_tile_slot *s=backing(call->registry,call->selector);call->executed=1;
 if(s)call->result=call->secondary?publish(&s->secondary,s->secondary_readers,call->asset):publish(&s->primary,s->primary_readers,call->asset);
}
int ssx3_patch_tile_publish_attempt(struct ssx3_patch_tile_registry *r,uint32_t selector,struct ssx3_patch_tile_asset *asset,int secondary,int *committed)
{
 if(!r||!committed)return 0;*committed=0;struct tile_publish_call call={.registry=r,.selector=selector,.asset=asset,.secondary=secondary};
 int joined=1;if(!r->renderer||ssx3_renderer_is_source(r->renderer))tile_publish_source(&call);
 else {int error=0;joined=ssx3_renderer_source_call(r->renderer,tile_publish_source,&call,&error);
  if(!joined)r->source_error=error?error:EIO;}
 *committed=call.executed&&call.result;return joined&&*committed;
}
int ssx3_patch_tile_publish_primary(struct ssx3_patch_tile_registry *r,uint32_t selector,struct ssx3_patch_tile_asset *asset)
{int committed;return ssx3_patch_tile_publish_attempt(r,selector,asset,0,&committed);}
int ssx3_patch_tile_publish_secondary(struct ssx3_patch_tile_registry *r,uint32_t selector,struct ssx3_patch_tile_asset *asset)
{int committed;return ssx3_patch_tile_publish_attempt(r,selector,asset,1,&committed);}
struct ssx3_patch_tile_asset *ssx3_patch_tile_acquire_primary(const struct ssx3_patch_tile_key *key)
{struct ssx3_patch_tile_asset *a=key&&key->slot?key->slot->primary:NULL;return a&&ssx3_patch_tile_retain(a)?a:NULL;}
struct ssx3_patch_tile_asset *ssx3_patch_tile_acquire_secondary(const struct ssx3_patch_tile_key *key)
{struct ssx3_patch_tile_asset *a=key&&key->slot?key->slot->secondary:NULL;return a&&ssx3_patch_tile_retain(a)?a:NULL;}
int ssx3_patch_tile_hold_reader(const struct ssx3_patch_tile_key *key,int secondary)
{
 if(!key||!key->slot)return 1;
 size_t *count=secondary?&key->slot->secondary_readers:&key->slot->primary_readers;
 if(*count==SIZE_MAX)return 0;++*count;return 1;
}
void ssx3_patch_tile_release_reader(const struct ssx3_patch_tile_key *key,int secondary)
{
 if(!key||!key->slot)return;
 size_t *count=secondary?&key->slot->secondary_readers:&key->slot->primary_readers;
 if(*count)--*count;
}
