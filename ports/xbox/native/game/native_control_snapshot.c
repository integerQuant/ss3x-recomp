#include "native_control_snapshot.h"
#include "native_input_consumer.h"
#include <errno.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
struct control_origin {_Atomic size_t references;};
struct ssx3_native_control_snapshot {_Atomic size_t references;struct control_origin *origin;uint64_t sequence;struct ssx3_native_game_controls channels[4];};
struct ssx3_native_control_snapshot_owner {struct control_origin *origin;struct ssx3_native_control_snapshot *current;uint64_t sequence;};
static int retain(_Atomic size_t *references)
{
 size_t n=atomic_load_explicit(references,memory_order_relaxed);
 while(n&&n<SIZE_MAX)if(atomic_compare_exchange_weak_explicit(references,&n,n+1,memory_order_relaxed,memory_order_relaxed))return 1;
 return 0;
}
static void release_origin(struct control_origin *origin)
{if(origin&&atomic_fetch_sub_explicit(&origin->references,1,memory_order_acq_rel)==1)free(origin);}
int ssx3_native_control_snapshot_owner_open(struct ssx3_native_control_snapshot_owner **out)
{
 if(!out||*out)return EINVAL;struct ssx3_native_control_snapshot_owner *owner=calloc(1,sizeof *owner);if(!owner)return ENOMEM;
 owner->origin=malloc(sizeof *owner->origin);if(!owner->origin){free(owner);return ENOMEM;}
 atomic_init(&owner->origin->references,1);*out=owner;return 0;
}
void ssx3_native_control_snapshot_release(struct ssx3_native_control_snapshot **slot)
{
 if(!slot||!*slot)return;struct ssx3_native_control_snapshot *p=*slot;*slot=NULL;
 if(atomic_fetch_sub_explicit(&p->references,1,memory_order_acq_rel)==1){release_origin(p->origin);free(p);}
}
int ssx3_native_control_snapshot_retain(struct ssx3_native_control_snapshot *snapshot)
{return !snapshot?EINVAL:retain(&snapshot->references)?0:EOVERFLOW;}
int ssx3_native_control_snapshot_owner_publish(struct ssx3_native_control_snapshot_owner *owner,const struct ssx3_native_game_controls *const channels[4])
{
 if(!owner||!owner->origin||!channels)return EINVAL;if(owner->sequence==UINT64_MAX)return EOVERFLOW;
 for(unsigned i=0;i<4;i++)if(!channels[i]||channels[i]->count<0||channels[i]->count>24)return EINVAL;
 struct ssx3_native_control_snapshot *next=calloc(1,sizeof *next);if(!next)return ENOMEM;
 if(!retain(&owner->origin->references)){free(next);return EOVERFLOW;}
 atomic_init(&next->references,1);next->origin=owner->origin;next->sequence=owner->sequence+1;
 for(unsigned i=0;i<4;i++){
  int32_t count=channels[i]->count;next->channels[i].count=count;
  if(count)memcpy(next->channels[i].controls,channels[i]->controls,(size_t)count*sizeof next->channels[i].controls[0]);
 }
 struct ssx3_native_control_snapshot *old=owner->current;owner->current=next;owner->sequence=next->sequence;
 ssx3_native_control_snapshot_release(&old);return 0;
}
int ssx3_native_control_snapshot_owner_borrow(struct ssx3_native_control_snapshot_owner *owner,struct ssx3_native_control_snapshot **out)
{
 if(!owner||!out||*out)return EINVAL;if(!owner->current)return EAGAIN;
 if(!retain(&owner->current->references))return EOVERFLOW;*out=owner->current;return 0;
}
int ssx3_native_control_snapshot_owner_view(const struct ssx3_native_control_snapshot_owner *owner,const struct ssx3_native_control_snapshot *snapshot,unsigned port,const struct ssx3_native_game_controls **out)
{
 if(!owner||!snapshot||!out||*out||port>=4)return EINVAL;if(snapshot->origin!=owner->origin)return EXDEV;
 *out=&snapshot->channels[port];return 0;
}
int ssx3_native_control_snapshot_owner_close(struct ssx3_native_control_snapshot_owner **slot)
{
 if(!slot||!*slot)return EINVAL;struct ssx3_native_control_snapshot_owner *owner=*slot;
 ssx3_native_control_snapshot_release(&owner->current);release_origin(owner->origin);free(owner);*slot=NULL;return 0;
}
uint64_t ssx3_native_control_snapshot_sequence(const struct ssx3_native_control_snapshot *p){return p?p->sequence:0;}
const struct ssx3_native_game_controls *ssx3_native_control_snapshot_channel(const struct ssx3_native_control_snapshot *p,unsigned port)
{return p&&port<4?&p->channels[port]:NULL;}
