#include "native_input_delivery.h"
#include "native_control_snapshot.h"
#include "native_input_consumer.h"
#include <stdatomic.h>
#include <string.h>
#include <errno.h>
static atomic_uint_fast64_t next_generation=1;
int ssx3_native_input_delivery_init(struct ssx3_native_input_delivery *o)
{
 if(!o)return EINVAL;if(o->active||o->token||(o->generation&&!o->retiring))return EBUSY;
 for(unsigned i=0;i<4;i++)if(o->seen[i])return EBUSY;
 uint_fast64_t generation=atomic_load(&next_generation);
 for(;;){if(generation==UINT64_MAX)return EOVERFLOW;if(atomic_compare_exchange_weak(&next_generation,&generation,generation+1))break;}
 *o=(struct ssx3_native_input_delivery){.generation=generation};return 0;
}
int ssx3_native_input_delivery_begin(struct ssx3_native_input_delivery *o,struct ssx3_native_control_snapshot *snapshot,unsigned port,
 struct ssx3_native_game_controls *out,struct ssx3_native_input_delivery_loan *loan)
{
 if(!o||!snapshot||!out||!loan||port>=4||loan->snapshot||loan->token||loan->generation)return EINVAL;
 if(!o->generation)return EINVAL;if(o->retiring)return ECANCELED;if(o->token||o->active)return EBUSY;
 const struct ssx3_native_game_controls *source=ssx3_native_control_snapshot_channel(snapshot,port);
 if(!source||source->count<0||source->count>24)return EINVAL;if(o->next_token==UINT64_MAX)return EOVERFLOW;
 int e=ssx3_native_control_snapshot_retain(snapshot);if(e)return e;
 unsigned held=o->seen[port]==snapshot;
 struct ssx3_native_game_controls view={.count=source->count};
 if(source->count)memcpy(view.controls,source->controls,(size_t)source->count*sizeof *view.controls);
 if(held)for(int32_t i=0;i<view.count;i++)view.controls[i].pressed=view.controls[i].released=view.controls[i].repeat=0;
 o->active=snapshot;o->port=port;o->token=++o->next_token;
 *loan=(struct ssx3_native_input_delivery_loan){snapshot,o->generation,o->token,port,held};*out=view;return 0;
}
int ssx3_native_input_delivery_finish(struct ssx3_native_input_delivery *o,struct ssx3_native_input_delivery_loan *loan,unsigned selected)
{
 if(!o||!loan||selected>1||!o->token||loan->generation!=o->generation||loan->token!=o->token||
    loan->snapshot!=o->active||loan->port!=o->port||loan->port>=4)return EINVAL;
 if(selected){ssx3_native_control_snapshot_release(&o->seen[loan->port]);o->seen[loan->port]=loan->snapshot;}
 else ssx3_native_control_snapshot_release(&loan->snapshot);
 o->active=NULL;o->token=0;o->port=0;*loan=(struct ssx3_native_input_delivery_loan){0};return 0;
}
int ssx3_native_input_delivery_retire(struct ssx3_native_input_delivery *o)
{
 if(!o)return EINVAL;o->retiring=1;if(o->token||o->active)return EBUSY;
 for(unsigned i=0;i<4;i++)ssx3_native_control_snapshot_release(&o->seen[i]);return 0;
}
