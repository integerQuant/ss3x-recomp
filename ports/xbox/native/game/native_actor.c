#define _POSIX_C_SOURCE 200809L
#include "native_actor.h"
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <time.h>
#include <sched.h>
#include <stdio.h>
#include <limits.h>
struct apc {struct apc *next;ssx3_native_apc_fn routine;void *context;};
struct actor_call {struct actor_call *next;void (*operation)(void *);void *context;const void *scope;int completed;unsigned transfer;};
static _Thread_local struct ssx3_native_actor *current_actor;
struct ssx3_native_actor {
 pthread_t thread;pthread_mutex_t mutex;pthread_cond_t changed;
 struct apc *head,**tail;int alert,waiting,delivering,cond_destroyed;
 struct actor_call *calls,**call_tail;unsigned call_waiters,call_depth;
 struct ssx3_native_actor *next_current;
 struct ssx3_native_actor_operation *operation,*scope_operation;
 const void *scope_owner;
 unsigned transfers,transfer_depth;
};
int ssx3_native_actor_open(struct ssx3_native_actor **out,int *error)
{
 if(!out||*out||!error)return 0;*error=0;
 struct ssx3_native_actor *a=calloc(1,sizeof *a);if(!a){*error=ENOMEM;return 0;}
 a->thread=pthread_self();a->tail=&a->head;a->call_tail=&a->calls;
 int e=pthread_mutex_init(&a->mutex,NULL);if(e){free(a);*error=e;return 0;}
 pthread_condattr_t attr;e=pthread_condattr_init(&attr);if(e)goto fail_mutex;
 e=pthread_condattr_setclock(&attr,CLOCK_MONOTONIC);if(!e)e=pthread_cond_init(&a->changed,&attr);
 pthread_condattr_destroy(&attr);if(e)goto fail_mutex;
 a->next_current=current_actor;current_actor=a;*out=a;return 1;
fail_mutex:pthread_mutex_destroy(&a->mutex);free(a);*error=e;return 0;
}
int ssx3_native_actor_is_current(const struct ssx3_native_actor *a)
{ return a && pthread_equal(a->thread,pthread_self()); }
struct ssx3_native_actor *ssx3_native_actor_current(void)
{return current_actor;}
int ssx3_native_actor_call_active(const struct ssx3_native_actor *a)
{return ssx3_native_actor_is_current(a)&&a->call_depth!=0;}
static void call_sync_check(int error)
{if(error){fprintf(stderr,"native actor call synchronization failed: %d\n",error);abort();}}
int ssx3_native_actor_operation_begin(struct ssx3_native_actor *a,struct ssx3_native_actor_operation *o,const void *scope)
{
 if(!a||!o||o->actor)return EINVAL;
 if(!ssx3_native_actor_is_current(a))return EPERM;
 o->actor=a;o->previous=a->operation;o->scope=scope;a->operation=o;return 0;
}
int ssx3_native_actor_operation_current(const struct ssx3_native_actor *a,const struct ssx3_native_actor_operation *o)
{return o&&ssx3_native_actor_is_current(a)&&a->operation==o;}
int ssx3_native_actor_operation_end(struct ssx3_native_actor_operation *o)
{
 if(!o||!o->actor)return EINVAL;struct ssx3_native_actor *a=o->actor;
 if(!ssx3_native_actor_is_current(a))return EPERM;
 if(a->operation!=o)return EBUSY;
 if(a->scope_operation==o)a->scope_operation=NULL;
 a->operation=o->previous;*o=(struct ssx3_native_actor_operation){0};return 0;
}
int ssx3_native_actor_scope_current(const struct ssx3_native_actor *a,const void *scope)
{
 if(!scope||!ssx3_native_actor_is_current(a)||a->scope_owner!=scope)return 0;
 for(const struct ssx3_native_actor_operation *o=a->operation;o;o=o->previous)
  if(o==a->scope_operation||o->scope==scope)return 1;
 return 0;
}
int ssx3_native_actor_scope_suspended(const struct ssx3_native_actor *a)
{return ssx3_native_actor_is_current(a)&&a->scope_owner&&!ssx3_native_actor_scope_current(a,a->scope_owner);}
int ssx3_native_actor_transfer_begin(struct ssx3_native_actor *a,struct ssx3_native_actor_transfer *o)
{
 if(!a||!o||o->actor)return EINVAL;int e=pthread_mutex_lock(&a->mutex);if(e)return e;
 if(a->cond_destroyed)e=ECANCELED;
 else if(a->scope_owner&&!ssx3_native_actor_scope_current(a,a->scope_owner))e=EAGAIN;
 else if(a->transfers==UINT_MAX)e=EOVERFLOW;
 else {++a->transfers;o->actor=a;}
 call_sync_check(pthread_mutex_unlock(&a->mutex));return e;
}
int ssx3_native_actor_transfer_end(struct ssx3_native_actor_transfer *o)
{
 if(!o||!o->actor)return EINVAL;struct ssx3_native_actor *a=o->actor;int e=pthread_mutex_lock(&a->mutex);if(e)return e;
 if(!a->transfers)e=EINVAL;else {--a->transfers;o->actor=NULL;}
 call_sync_check(pthread_cond_broadcast(&a->changed));call_sync_check(pthread_mutex_unlock(&a->mutex));return e;
}
int ssx3_native_actor_scope_begin_operation(struct ssx3_native_actor *a,const void *scope,struct ssx3_native_actor_operation *operation)
{
 if(!scope||!a||!operation)return EINVAL;if(!ssx3_native_actor_is_current(a))return EPERM;
 struct ssx3_native_actor_operation *o=a->operation;while(o&&o!=operation)o=o->previous;if(!o)return EPERM;
 int e=pthread_mutex_lock(&a->mutex);if(e)return e;
 if(a->scope_owner||a->transfers)e=EBUSY;else {a->scope_owner=scope;a->scope_operation=operation;}
 call_sync_check(pthread_mutex_unlock(&a->mutex));return e;
}
int ssx3_native_actor_scope_begin(struct ssx3_native_actor *a,const void *scope)
{
 if(!a)return EINVAL;if(!ssx3_native_actor_is_current(a))return EPERM;
 return a->operation?ssx3_native_actor_scope_begin_operation(a,scope,a->operation):EPERM;
}
int ssx3_native_actor_scope_end(struct ssx3_native_actor *a,const void *scope)
{
 if(!scope||!a)return EINVAL;if(!ssx3_native_actor_is_current(a))return EPERM;
 if(!ssx3_native_actor_scope_current(a,scope))return EBUSY;
 int e=pthread_mutex_lock(&a->mutex);if(e)return e;
 if(a->transfers){call_sync_check(pthread_mutex_unlock(&a->mutex));return EBUSY;}
 a->scope_owner=NULL;a->scope_operation=NULL;
 call_sync_check(pthread_cond_broadcast(&a->changed));call_sync_check(pthread_mutex_unlock(&a->mutex));return 0;
}
static struct actor_call **eligible_call(struct ssx3_native_actor *a)
{
 if(!a->scope_owner){
  if(!a->call_depth)return a->calls?&a->calls:NULL;
  if(a->transfer_depth)return NULL;
  for(struct actor_call **link=&a->calls;*link;link=&(*link)->next)if((*link)->transfer)return link;
  return NULL;
 }
 if(ssx3_native_actor_scope_current(a,a->scope_owner))return NULL;
 for(struct actor_call **link=&a->calls;*link;link=&(*link)->next)
  if((*link)->scope==a->scope_owner)return link;
 return NULL;
}
static int submit_call(struct ssx3_native_actor *a,const void *scope,unsigned transfer,void (*operation)(void *),void *context,int *error)
{
 if(!error)return 0;*error=0;if(!a||!operation){*error=EINVAL;return 0;}
 if(ssx3_native_actor_is_current(a)){
  if(a->call_depth==UINT_MAX){*error=EOVERFLOW;return 0;}
  if(a->scope_owner&&scope!=a->scope_owner&&!ssx3_native_actor_scope_current(a,a->scope_owner)){*error=EBUSY;return 0;}
  struct ssx3_native_actor_operation running={0};*error=ssx3_native_actor_operation_begin(a,&running,scope);if(*error)return 0;
  ++a->call_depth;a->transfer_depth+=transfer;operation(context);a->transfer_depth-=transfer;--a->call_depth;call_sync_check(ssx3_native_actor_operation_end(&running));return 1;
 }
 struct actor_call call={.operation=operation,.context=context,.scope=scope,.transfer=transfer};
 int e=pthread_mutex_lock(&a->mutex);if(e){*error=e;return 0;}
 if(a->cond_destroyed){call_sync_check(pthread_mutex_unlock(&a->mutex));*error=ECANCELED;return 0;}
 ++a->call_waiters;*a->call_tail=&call;a->call_tail=&call.next;
 call_sync_check(pthread_cond_broadcast(&a->changed));
 while(!call.completed)call_sync_check(pthread_cond_wait(&a->changed,&a->mutex));
 --a->call_waiters;call_sync_check(pthread_mutex_unlock(&a->mutex));return 1;
}
int ssx3_native_actor_transfer_call(struct ssx3_native_actor_transfer *o,void (*operation)(void *),void *context,int *error)
{
 if(!error)return 0;*error=0;if(!o||!o->actor){*error=EINVAL;return 0;}
 return submit_call(o->actor,NULL,1,operation,context,error);
}
int ssx3_native_actor_call_scoped(struct ssx3_native_actor *a,const void *scope,void (*operation)(void *),void *context,int *error)
{return submit_call(a,scope,0,operation,context,error);}
int ssx3_native_actor_call(struct ssx3_native_actor *a,void (*operation)(void *),void *context,int *error)
{return ssx3_native_actor_call_scoped(a,NULL,operation,context,error);}
int ssx3_native_actor_service_calls(struct ssx3_native_actor *a,int *error)
{
 if(!error)return 0;*error=0;if(!ssx3_native_actor_is_current(a)){*error=EPERM;return 0;}
 int e=pthread_mutex_lock(&a->mutex);if(e){*error=e;return 0;}
 struct actor_call **link;
 while((link=eligible_call(a))){
  if(a->call_depth==UINT_MAX){call_sync_check(pthread_mutex_unlock(&a->mutex));*error=EOVERFLOW;return 0;}
  struct actor_call *call=*link;*link=call->next;if(!*link)a->call_tail=link;
  struct ssx3_native_actor_operation running={0};
  call_sync_check(ssx3_native_actor_operation_begin(a,&running,call->scope));
  ++a->call_depth;a->transfer_depth+=call->transfer;call_sync_check(pthread_mutex_unlock(&a->mutex));call->operation(call->context);
  call_sync_check(pthread_mutex_lock(&a->mutex));a->transfer_depth-=call->transfer;--a->call_depth;
  call_sync_check(ssx3_native_actor_operation_end(&running));call->completed=1;
  call_sync_check(pthread_cond_broadcast(&a->changed));
 }
 call_sync_check(pthread_mutex_unlock(&a->mutex));return 1;
}
int ssx3_native_actor_service_current(int *error)
{
 if(!error)return 0;*error=0;
 for(struct ssx3_native_actor *a=current_actor;a;a=a->next_current)
  if(!ssx3_native_actor_service_calls(a,error))return 0;
 return 1;
}
int ssx3_native_actor_queue_apc(struct ssx3_native_actor *a,ssx3_native_apc_fn fn,void *context,int *error)
{
 if(!a||!fn||!error)return 0;*error=0;struct apc *p=malloc(sizeof *p);if(!p){*error=ENOMEM;return 0;}
 *p=(struct apc){NULL,fn,context};int e=pthread_mutex_lock(&a->mutex);if(e){free(p);*error=e;return 0;}
 *a->tail=p;a->tail=&p->next;pthread_cond_signal(&a->changed);pthread_mutex_unlock(&a->mutex);return 1;
}
int ssx3_native_actor_alert(struct ssx3_native_actor *a,int *error)
{
 if(!a||!error)return 0;*error=pthread_mutex_lock(&a->mutex);if(*error)return 0;
 a->alert=1;pthread_cond_signal(&a->changed);pthread_mutex_unlock(&a->mutex);return 1;
}
/* Alertable zero interval: deliver a queued APC before yielding. Alerts
 * restart the zero wait, as in the existing alertable delay. */
int ssx3_native_actor_delay_zero(struct ssx3_native_actor *a,int *error)
{
 if(a&&error&&!ssx3_native_actor_service_calls(a,error))return 0;
 if(!error)return 0;*error=0;if(!a||!ssx3_native_actor_is_current(a)){*error=EINVAL;return 0;}
 int e=pthread_mutex_lock(&a->mutex);if(e){*error=e;return 0;}
 ++a->waiting;
 if(a->alert)a->alert=0;
 if(a->head){
  struct apc *p=a->head;a->head=p->next;if(!a->head)a->tail=&a->head;
  ++a->delivering;pthread_mutex_unlock(&a->mutex);p->routine(p->context);free(p);
  e=pthread_mutex_lock(&a->mutex);if(e){*error=e;return 0;}--a->delivering;
  --a->waiting;pthread_mutex_unlock(&a->mutex);return 1;
 }
 --a->waiting;pthread_mutex_unlock(&a->mutex);
 if(sched_yield()){*error=errno;return 0;}return 1;
}
int ssx3_native_actor_delay_ms(struct ssx3_native_actor *a,unsigned milliseconds,int *error)
{
 if(!milliseconds)return ssx3_native_actor_delay_zero(a,error);
 if(a&&error&&!ssx3_native_actor_service_calls(a,error))return 0;
 if(!error)return 0;*error=0;if(!a||!ssx3_native_actor_is_current(a)){*error=EINVAL;return 0;}
 int e=pthread_mutex_lock(&a->mutex);if(e){*error=e;return 0;}++a->waiting;
 for (;;) {
  if(a->alert){a->alert=0;continue;}
  if(eligible_call(a))break;
  if(a->head) {
   struct apc *p=a->head;a->head=p->next;if(!a->head)a->tail=&a->head;
   ++a->delivering;pthread_mutex_unlock(&a->mutex);p->routine(p->context);free(p);
   pthread_mutex_lock(&a->mutex);--a->delivering;e=0;break;
  }
  struct timespec deadline;if(clock_gettime(CLOCK_MONOTONIC,&deadline)){e=errno;break;}
  deadline.tv_sec+=milliseconds/1000;deadline.tv_nsec+=(long)(milliseconds%1000)*1000000;
  if(deadline.tv_nsec>=1000000000){++deadline.tv_sec;deadline.tv_nsec-=1000000000;}
  do e=pthread_cond_timedwait(&a->changed,&a->mutex,&deadline);while(!e && !a->alert && !a->head && !eligible_call(a));
  if(e==ETIMEDOUT){e=0;break;}if(e)break;
 }
 --a->waiting;pthread_mutex_unlock(&a->mutex);*error=e;return e?0:ssx3_native_actor_service_calls(a,error);
}
int ssx3_native_actor_delay_one_ms(struct ssx3_native_actor *a,int *error)
{return ssx3_native_actor_delay_ms(a,1,error);}
int ssx3_native_actor_close_continue(struct ssx3_native_actor **owner,int *error,struct ssx3_native_actor_close_outcome *out)
{
 if(!owner||!*owner||!error||!out)return 0;*out=(struct ssx3_native_actor_close_outcome){0};struct ssx3_native_actor *a=*owner;*error=0;
 if(!ssx3_native_actor_is_current(a)){*error=EPERM;return 0;}
 int e;if(a->cond_destroyed)goto destroy_mutex;
 e=pthread_mutex_lock(&a->mutex);if(e){*error=out->cleanup_error=e;return 0;}
 if(a->waiting||a->delivering||a->call_waiters||a->call_depth||a->calls||a->scope_owner||a->operation||a->transfers){pthread_mutex_unlock(&a->mutex);*error=EBUSY;out->admission_blocked=1;return 0;}
 struct apc *pending=a->head;a->head=NULL;a->tail=&a->head;
 pthread_mutex_unlock(&a->mutex);while(pending){struct apc *next=pending->next;free(pending);pending=next;}e=pthread_cond_destroy(&a->changed);if(e){*error=out->cleanup_error=e;return 0;}
 a->cond_destroyed=1;
destroy_mutex: e=pthread_mutex_destroy(&a->mutex);if(e){*error=out->cleanup_error=e;return 0;}struct ssx3_native_actor **link=&current_actor;while(*link&&*link!=a)link=&(*link)->next_current;
 if(*link)*link=a->next_current;free(a);*owner=NULL;out->completed=1;return 1;
}
int ssx3_native_actor_close(struct ssx3_native_actor **owner,int *error)
{struct ssx3_native_actor_close_outcome out={0};return ssx3_native_actor_close_continue(owner,error,&out);}
