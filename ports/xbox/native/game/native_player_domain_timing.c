#include "native_player_domain_timing.h"
#include "native_player_manager.h"
#include "native_player_manager_frame.h"
#include "native_player_owner.h"
#include "native_player_causal_input.h"
#include "native_player_lifecycle.h"
#include "native_gameplay_owner.h"
#include "native_game_process_context.h"
#include "native_process_callbacks.h"
#include "native_actor.h"
#include <errno.h>
#include <string.h>
static int source(const struct ssx3_player_manager *m)
{
 if(!m||!m->constructed||!m->gameplay||!m->gameplay->process||!m->gameplay->process->callbacks||!m->gameplay->process->callbacks->actor)return EINVAL;
 return ssx3_native_actor_is_current(m->gameplay->process->callbacks->actor)?0:EPERM;
}
static int frame(const struct ssx3_player_manager *m,const void *owner)
{
 int e=source(m);if(e)return e;
 if(!owner||!m->frame.active||!m->frame.domain||m->frame.domain_owner!=owner||m->frame.stage!=3||m->frame.paused||m->frame.pose_boundary||m->frame.count>6)return EBUSY;
 if(!m->frame_executing||!m->frame_operation||!ssx3_native_actor_operation_current(m->gameplay->process->callbacks->actor,m->frame_operation))return EBUSY;
 if(m->domain_timing.closing)return ECANCELED;
 if(m->domain_timing.owner&&(m->domain_timing.owner!=owner||m->domain_timing.generation!=m->physics_generation||m->domain_timing.epoch!=m->physics_epoch))return ESTALE;
 for(unsigned i=0;i<m->frame.count;i++)if(!ssx3_player_manager_frame_owns(m,i,m->frame.roster[i]))return EBUSY;
 return 0;
}
static int release_inputs(struct ssx3_player_manager *m)
{return m->domain_timing.inputs?ssx3_player_causal_inputs_release(m->domain_timing.inputs):0;}
static int prepare_inputs(struct ssx3_player_manager *m,uint64_t cutoff)
{return ssx3_player_causal_inputs_prepare(m,&m->domain_timing.inputs,cutoff);}
int ssx3_player_domain_timing_prepare(struct ssx3_player_manager *m,const void *owner,uint64_t *cutoff,int *ready)
{
 if(!cutoff||!ready)return EINVAL;*ready=0;*cutoff=0;
 int e=frame(m,owner);if(e)return e;
 struct ssx3_player_domain_timing *o=&m->domain_timing;
 if(o->error)return o->error;
 if(m->state3_pose_frame.stage||m->state3_pose_frame.executing)return EBUSY;
 if(o->prepared){e=ssx3_player_domain_timing_validate(m,o->cutoff_ns,o->sequence);if(e)return e;*cutoff=o->cutoff_ns;*ready=1;return 0;}
 if(!o->owner){o->owner=owner;o->generation=m->physics_generation;o->epoch=m->physics_epoch;}
 uint64_t now;e=ssx3_native_fixed_clock_now(&now);if(e)return o->error=e;
 if(!o->clock.active){
  e=prepare_inputs(m,now);if(e){if(!o->inputs&&e!=EAGAIN&&e!=EBUSY)o->error=e;return e;}
  e=ssx3_player_causal_inputs_baseline(m,o->inputs);if(e)return e;
  e=ssx3_native_fixed_clock_start(&o->clock,now,90,1);if(e)return o->error=e;
 }
 e=ssx3_native_fixed_clock_now(&now);if(e)return o->error=e;
 uint64_t pending;e=ssx3_native_fixed_clock_observe(&o->clock,now,&pending);if(e)return o->error=e;
 if(!pending)return EAGAIN;
 uint64_t deadline;e=ssx3_native_fixed_clock_deadline(&o->clock,&deadline);if(e)return o->error=e;
 if(m->physics_steps==UINT64_MAX||o->clock.completed==UINT64_MAX||o->clock.cancelled>=UINT64_MAX-o->clock.completed)return o->error=EOVERFLOW;
 e=prepare_inputs(m,deadline);if(e){if(!o->inputs&&e!=EAGAIN&&e!=EBUSY)o->error=e;return e;}
 o->cutoff_ns=deadline;o->sequence=o->clock.completed+o->clock.cancelled+1;o->expected_step=m->physics_steps+1;o->prepared=1;
 *cutoff=deadline;*ready=1;return 0;
}
int ssx3_player_domain_timing_validate(const struct ssx3_player_manager *m,uint64_t cutoff,uint64_t sequence)
{
 int e=source(m);if(e)return e;const struct ssx3_player_domain_timing *o=&m->domain_timing;
 if(!o->owner||o->closing||!o->prepared||!o->clock.active||!m->frame.active||!m->frame.domain||m->frame.domain_owner!=o->owner||
    o->generation!=m->physics_generation||o->epoch!=m->physics_epoch||!cutoff||cutoff!=o->cutoff_ns||!sequence||sequence!=o->sequence||
    !o->expected_step||(m->physics_steps!=o->expected_step-1&&m->physics_steps!=o->expected_step))return EBUSY;
 uint64_t deadline,pending;e=ssx3_native_fixed_clock_deadline(&o->clock,&deadline);if(e)return e;
 e=ssx3_native_fixed_clock_pending(&o->clock,&pending);if(e)return e;
 if(!pending||deadline!=cutoff||o->clock.completed==UINT64_MAX||o->clock.cancelled>=UINT64_MAX-o->clock.completed||sequence!=o->clock.completed+o->clock.cancelled+1)return EBUSY;
 return o->error;
}
int ssx3_player_domain_timing_complete(struct ssx3_player_manager *m)
{
 int e=source(m);if(e)return e;
 struct ssx3_player_domain_timing *o=&m->domain_timing;
 e=ssx3_player_domain_timing_validate(m,o->cutoff_ns,o->sequence);if(e)return e;
 const struct ssx3_player_step *step=&m->state3_pose_frame;
 if(!step->executing||step->stage!=7||step->index!=step->count||step->time.rate!=90||step->stamp.step!=o->expected_step||
    m->physics_steps!=o->expected_step||step->cutoff_ns!=o->cutoff_ns||step->deadline_sequence!=o->sequence)return EBUSY;
 e=release_inputs(m);if(e)return e;
 e=ssx3_native_fixed_clock_complete(&o->clock,1);if(e)return o->error=e;
 o->prepared=0;o->cutoff_ns=o->sequence=o->expected_step=0;return 0;
}
int ssx3_player_domain_timing_abort(struct ssx3_player_manager *m,const void *owner,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m)return EINVAL;
 struct ssx3_player_domain_timing *o=&m->domain_timing;
 if(!o->owner){out->completed=1;return 0;}
 int e=source(m);if(e)return e;if(owner!=o->owner)return EBUSY;
 if(m->state3_pose_frame.stage||m->state3_pose_frame.executing||m->contact_dispatching)return EBUSY;
 o->closing=1;if(o->error&&!o->retirement.operation_error)o->retirement.operation_error=o->error;
 struct ssx3_sound_cancel_outcome child={0};e=ssx3_player_causal_inputs_close(&o->inputs,&child);
 if(child.operation_error&&!o->retirement.operation_error)o->retirement.operation_error=child.operation_error;
 if(child.cleanup_error&&!o->retirement.cleanup_error)o->retirement.cleanup_error=child.cleanup_error;
 *out=o->retirement;if(!child.completed){out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}
 if(e&&!child.operation_error&&!child.cleanup_error&&!o->retirement.cleanup_error)o->retirement.cleanup_error=e;
 *out=o->retirement;out->completed=1;memset(o,0,sizeof *o);return out->cleanup_error;
}
