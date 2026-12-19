#include "input/input_owner.h"
#include "input/replay_input.h"
#include "platform/common/frame_profile.h"
#include "platform/common/condition.h"
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdlib.h>
#ifdef __linux__
#include <sys/eventfd.h>
#include <unistd.h>
#endif
struct input_request {struct ssx3_native_replay_input *replay;struct ssx3_native_replay_batch *batch;struct input_request *next;uint64_t queued_ns,claimed_ns,completed_ns;int operation,claimed,done;unsigned port;int present;ssx3_host_input_selection selection;uint64_t token;ssx3_host_input_sdl_profile profile;ssx3_host_input_report report;ssx3_host_input_retirement retirement;ssx3_host_input_rumble rumble;ssx3_host_input_code result;};
struct ssx3_native_input_owner {ssx3_host_input *host;pthread_t actor;pthread_mutex_t queue_lock,host_lock;pthread_cond_t changed;struct input_request *head,**tail;ssx3_native_input_wake wake;ssx3_native_input_background_allowed background_allowed;ssx3_native_input_describe describe;ssx3_native_input_resolve_port resolve_port;ssx3_native_input_device_transition transition;void *wake_context;unsigned in_flight;int stopping,capture_fd;};
int ssx3_native_input_owner_open(struct ssx3_native_input_owner **out,ssx3_host_input *host,ssx3_native_input_wake wake,ssx3_native_input_background_allowed background_allowed,ssx3_native_input_describe describe,ssx3_native_input_resolve_port resolve_port,ssx3_native_input_device_transition transition,void *context,int *error)
{
 if(!out||*out||!host||!wake||!background_allowed||!describe||!resolve_port||!transition||!error)return 0;*error=0;struct ssx3_native_input_owner *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}
 o->host=host;o->actor=pthread_self();o->tail=&o->head;o->wake=wake;o->background_allowed=background_allowed;o->describe=describe;o->resolve_port=resolve_port;o->transition=transition;o->wake_context=context;
 int e=pthread_mutex_init(&o->queue_lock,NULL);if(e)goto fail_alloc;e=pthread_mutex_init(&o->host_lock,NULL);if(e)goto fail_queue;
 e=ssx3_host_condition_init(&o->changed);if(e)goto fail_host;
#ifdef __linux__
 o->capture_fd=eventfd(0,EFD_CLOEXEC|EFD_NONBLOCK);
#else
 o->capture_fd=-1;
#endif
 *out=o;return 1;
fail_host:pthread_mutex_destroy(&o->host_lock);
fail_queue:pthread_mutex_destroy(&o->queue_lock);
fail_alloc:free(o);*error=e;return 0;
}
static void perform(struct ssx3_native_input_owner *o,struct input_request *q)
{if(q->operation==6){ssx3_native_replay_input_capture_raw(q->replay,q->batch);q->result=SSX3_HOST_INPUT_OK;return;}
 pthread_mutex_lock(&o->host_lock);
 switch(q->operation){case 1:q->result=ssx3_host_input_open_unarmed_retirement(o->host,&q->selection,&q->token,&q->retirement);if(q->token)o->transition(o->wake_context,&q->selection,q->token,1);if(q->result==SSX3_HOST_INPUT_OK)q->result=o->describe(o->wake_context,&q->selection,&q->profile);break;
 case 2:q->result=ssx3_host_input_poll_retirement(o->host,q->token,&q->report,o->background_allowed(o->wake_context),&q->retirement);if(q->retirement.consumed)o->transition(o->wake_context,NULL,q->token,0);break;
 case 3:q->result=ssx3_host_input_rumble_retirement(o->host,q->token,&q->rumble,o->background_allowed(o->wake_context),&q->retirement);if(q->retirement.consumed)o->transition(o->wake_context,NULL,q->token,0);break;
 case 5:q->result=o->resolve_port(o->wake_context,q->port,&q->selection,&q->present);break;
 default:q->result=ssx3_host_input_close(o->host,q->token);if(q->result==SSX3_HOST_INPUT_OK)o->transition(o->wake_context,NULL,q->token,0);break;}
 pthread_mutex_unlock(&o->host_lock);}
int ssx3_native_input_owner_idle(struct ssx3_native_input_owner *o)
{if(!o||!pthread_equal(o->actor,pthread_self()))return 0;pthread_mutex_lock(&o->queue_lock);int idle=!o->in_flight&&!o->head;pthread_mutex_unlock(&o->queue_lock);return idle;}
int ssx3_native_input_owner_capture_fd(struct ssx3_native_input_owner *o)
{return o&&pthread_equal(o->actor,pthread_self())?o->capture_fd:-1;}
int ssx3_native_input_owner_wait_capture(struct ssx3_native_input_owner *o,uint64_t until,int *ready)
{
 if(!o||!ready)return EINVAL;
 if(!pthread_equal(o->actor,pthread_self()))return EPERM;
 struct timespec deadline={(time_t)(until/1000000000u),(long)(until%1000000000u)};
 *ready=0;
 int e=pthread_mutex_lock(&o->queue_lock);if(e)return e;
 while(until&&!o->head&&!o->stopping){
  e=ssx3_host_condition_wait_until(&o->changed,&o->queue_lock,&deadline);
  if(e)break;
 }
 if(!e&&o->head&&o->head->operation==6)*ready=1;
 int unlock=pthread_mutex_unlock(&o->queue_lock);
 return e&&e!=ETIMEDOUT?e:unlock;
}
int ssx3_native_input_owner_dispatch(struct ssx3_native_input_owner *o,int *error)
{
 if(!o||!error)return 0;*error=0;if(!pthread_equal(o->actor,pthread_self())){*error=EPERM;return 0;}
 pthread_mutex_lock(&o->queue_lock);while(o->head){struct input_request *q=o->head;o->head=q->next;if(!o->head)o->tail=&o->head;q->claimed=1;
  if(q->queued_ns)q->claimed_ns=ssx3_frame_profile_clock(CLOCK_MONOTONIC);
  pthread_mutex_unlock(&o->queue_lock);perform(o,q);
  if(q->queued_ns)q->completed_ns=ssx3_frame_profile_clock(CLOCK_MONOTONIC);
  pthread_mutex_lock(&o->queue_lock);q->done=1;pthread_cond_broadcast(&o->changed);}
 pthread_mutex_unlock(&o->queue_lock);return 1;
}
static ssx3_host_input_code request(struct ssx3_native_input_owner *o,struct input_request *q,int *error)
{
 if(!o||!error)return SSX3_HOST_INPUT_INVALID;*error=0;
 pthread_mutex_lock(&o->queue_lock);if(o->stopping){pthread_mutex_unlock(&o->queue_lock);*error=ECANCELED;return SSX3_HOST_INPUT_STOPPED;}
 ++o->in_flight;
 if(pthread_equal(o->actor,pthread_self())){pthread_mutex_unlock(&o->queue_lock);perform(o,q);pthread_mutex_lock(&o->queue_lock);--o->in_flight;pthread_mutex_unlock(&o->queue_lock);return q->result;}
 if(ssx3_frame_profile_enabled())q->queued_ns=ssx3_frame_profile_clock(CLOCK_MONOTONIC);
 *o->tail=q;o->tail=&q->next;
 if(q->operation==6){
#ifdef __linux__
  if(o->capture_fd>=0)while(eventfd_write(o->capture_fd,1)<0&&errno==EINTR){}
#endif
  pthread_cond_broadcast(&o->changed);
 }
 pthread_mutex_unlock(&o->queue_lock);
 int wake_error=0;int woke=o->wake(o->wake_context,&wake_error);if(!woke&&!wake_error)wake_error=EIO;
 uint64_t notified=q->queued_ns?ssx3_frame_profile_clock(CLOCK_MONOTONIC):0;
 pthread_mutex_lock(&o->queue_lock);
 if(!woke&&!q->claimed){struct input_request **at=&o->head;while(*at!=q)at=&(*at)->next;*at=q->next;if(!*at)o->tail=at;--o->in_flight;pthread_mutex_unlock(&o->queue_lock);*error=wake_error;return SSX3_HOST_INPUT_BACKEND_ERROR;}
 int wait_error=0;
 while(!q->done){int e=pthread_cond_wait(&o->changed,&o->queue_lock);if(e){if(!wait_error)wait_error=e;
  /* The submitted stack request remains live until MAIN really finishes it. */
  pthread_mutex_unlock(&o->queue_lock);sched_yield();pthread_mutex_lock(&o->queue_lock);}}
 --o->in_flight;pthread_mutex_unlock(&o->queue_lock);*error=wake_error?wake_error:wait_error;
 if(q->queued_ns)ssx3_frame_profile_log("NATIVE_INPUT_REQUEST operation=%d start_ns=%llu notified_ns=%llu claimed_ns=%llu completed_ns=%llu monotonic_ns=%llu result=%d error=%d\n",
  q->operation,(unsigned long long)q->queued_ns,(unsigned long long)notified,(unsigned long long)q->claimed_ns,
  (unsigned long long)q->completed_ns,(unsigned long long)ssx3_frame_profile_clock(CLOCK_MONOTONIC),(int)q->result,*error);
 return q->result;
}
ssx3_host_input_code ssx3_native_input_owner_device_open(struct ssx3_native_input_owner *o,const ssx3_host_input_selection *selection,uint64_t *token,ssx3_host_input_sdl_profile *profile,ssx3_host_input_retirement *retirement,int *error)
{if(retirement)*retirement=(ssx3_host_input_retirement){0};if(!selection||!token||!profile||!retirement)return SSX3_HOST_INPUT_INVALID;struct input_request q={.operation=1,.selection=*selection};ssx3_host_input_code r=request(o,&q,error);*token=q.token;*retirement=q.retirement;if(r==SSX3_HOST_INPUT_OK)*profile=q.profile;return r;}
ssx3_host_input_code ssx3_native_input_owner_device_close(struct ssx3_native_input_owner *o,uint64_t token,int *error)
{struct input_request q={.token=token};return request(o,&q,error);}
ssx3_host_input_code ssx3_native_input_owner_resolve_port(struct ssx3_native_input_owner *o,unsigned port,ssx3_host_input_selection *selection,int *present,int *error)
{if(port>=4||!selection||!present)return SSX3_HOST_INPUT_INVALID;struct input_request q={.operation=5,.port=port};ssx3_host_input_code r=request(o,&q,error);if(r==SSX3_HOST_INPUT_OK){*selection=q.selection;*present=q.present;}return r;}
ssx3_host_input_code ssx3_native_input_owner_poll(struct ssx3_native_input_owner *o,uint64_t token,ssx3_host_input_report *report,ssx3_host_input_retirement *retirement,int *error)
{if(retirement)*retirement=(ssx3_host_input_retirement){0};if(!report||!retirement)return SSX3_HOST_INPUT_INVALID;struct input_request q={.operation=2,.token=token};ssx3_host_input_code r=request(o,&q,error);*retirement=q.retirement;if(r==SSX3_HOST_INPUT_OK)*report=q.report;return r;}
ssx3_host_input_code ssx3_native_input_owner_rumble(struct ssx3_native_input_owner *o,uint64_t token,const ssx3_host_input_rumble *rumble,ssx3_host_input_retirement *retirement,int *error)
{if(retirement)*retirement=(ssx3_host_input_retirement){0};if(!rumble||!retirement)return SSX3_HOST_INPUT_INVALID;struct input_request q={.operation=3,.token=token,.rumble=*rumble};ssx3_host_input_code r=request(o,&q,error);*retirement=q.retirement;return r;}
int ssx3_native_input_owner_capture(struct ssx3_native_input_owner *o,struct ssx3_native_replay_input *replay,struct ssx3_native_replay_batch *batch,int *error)
{if(!o||!replay||!batch||!error)return 0;struct input_request q={.operation=6,.replay=replay,.batch=batch};
 return request(o,&q,error)==SSX3_HOST_INPUT_OK;}
int ssx3_native_input_owner_close(struct ssx3_native_input_owner **owner,int *error)
{
 if(!owner||!*owner||!error)return 0;struct ssx3_native_input_owner *o=*owner;*error=0;if(!pthread_equal(o->actor,pthread_self())){*error=EPERM;return 0;}
 pthread_mutex_lock(&o->queue_lock);if(o->in_flight||o->head){pthread_mutex_unlock(&o->queue_lock);*error=EBUSY;return 0;}o->stopping=1;pthread_mutex_unlock(&o->queue_lock);
#ifdef __linux__
 if(o->capture_fd>=0)close(o->capture_fd);
#endif
 pthread_cond_destroy(&o->changed);pthread_mutex_destroy(&o->host_lock);pthread_mutex_destroy(&o->queue_lock);free(o);*owner=NULL;return 1;
}
