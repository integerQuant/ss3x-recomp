#include "component_checks.h"
#include "services/process/game_process_context.h"
#include "rendering/effects/game_effect_buckets.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

/* Real base constructors/predicates/destructors, not stand-in callbacks for
 * a concrete gameplay effect. This qualifies the native container boundary. */
int ssx3_test_effect_buckets(struct ssx3_native_game_process_context *process)
{
 struct ssx3_game_effect_buckets *owner=&process->effect_buckets;
 struct ssx3_game_effect_node *a=NULL,*b=NULL,*c=NULL;
 int error=ssx3_game_effect_buckets_open(owner,9);if(error)return error;
 error=ssx3_game_effect_bucket_enable_ordering(owner,1);if(error)goto done;
 if((error=ssx3_game_effect_node_create(owner,1,&a))||
    (error=ssx3_game_effect_node_create(owner,1,&b))||
    (error=ssx3_game_effect_node_create(owner,1,&c)))goto done;
 /* Pending objects remain actual owners until the original merge. */
 error=ssx3_game_effect_buckets_close(owner);
 if(error!=EBUSY||!owner->opened){error=EIO;goto done;}
 error=ssx3_game_effect_bucket_merge(owner,1);if(error)goto done;
 if(ssx3_game_effect_bucket_first(owner,1)!=c||ssx3_game_effect_bucket_last(owner,1)!=a||
    ssx3_game_effect_bucket_next(owner,1,c)!=b||ssx3_game_effect_bucket_next(owner,1,b)!=a||
    ssx3_game_effect_bucket_previous(owner,1,a)!=b){error=EIO;goto done;}
 ssx3_game_effect_node_remove(b);
 {struct ssx3_game_effect_result r=b->ops->destroy(b);
  if(!r.consumed){fprintf(stderr,"effect fixture retained removed base owner\n");_Exit(1);}
  b=NULL;if(r.native_error){error=r.native_error;goto done;}}
 error=ssx3_game_effect_buckets_close(owner);if(error||owner->opened){if(!error)error=EBUSY;goto done;}
 /* Reuse and fatal partial-load unwind consume actual pending allocations. */
 a=c=NULL;error=ssx3_game_effect_buckets_open(owner,9);if(error)goto done;
 error=ssx3_game_effect_bucket_enable_ordering(owner,1);if(error)goto done;
 error=ssx3_game_effect_node_create(owner,1,&a);if(error)goto done;
 error=ssx3_game_effect_buckets_abort(owner);if(!error&&owner->opened)error=EBUSY;
done:
 if(owner->opened){int cleanup=ssx3_game_effect_buckets_abort(owner);
  if(owner->opened){fprintf(stderr,"effect fixture retained bucket backing: %d\n",cleanup);_Exit(1);}
  if(!error)error=cleanup;}
 return error;
}
