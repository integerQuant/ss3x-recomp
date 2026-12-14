#include "rendering/commands/deferred_owner.h"

/* The game-state actor serializes queue changes and invokes advance at its
 * real 000D3840 draw point, not as a synthetic GPU/frame completion. */
int ssx3_deferred_enqueue(struct ssx3_deferred_owner *owner,struct ssx3_deferred_node *node)
{
 if(!owner || !node || !node->destroy || node->queued || owner->draining || owner->current>=4)return 0;
 node->next=owner->bucket[owner->current];node->queued=1;
 owner->bucket[owner->current]=node;
 return 1;
}
int ssx3_deferred_advance(struct ssx3_deferred_owner *owner)
{
 if(!owner || owner->current>=4)return 0;
 if(!owner->draining){owner->current=(owner->current+1u)%4u;owner->draining=1;}
 unsigned bucket=owner->current;
 /* Actual destructors admitted here must not reenter this queue. A failed
  * native cleanup retains the real current node for retry. */
 while(owner->bucket[bucket]) {
  struct ssx3_deferred_node *node=owner->bucket[bucket],*next=node->next;
  if(!node->destroy(node))return 0;
  owner->bucket[bucket]=next;
 }
 owner->draining=0;
 return 1;
}
int ssx3_deferred_close(struct ssx3_deferred_owner *owner)
{
 if(!owner)return 0;
 if(owner->draining && !ssx3_deferred_advance(owner))return 0;
 for(unsigned i=0;i<4;i++)if(!ssx3_deferred_advance(owner))return 0;
 return 1;
}
