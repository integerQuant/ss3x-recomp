#define _POSIX_C_SOURCE 200809L
#include "platform/common/counter.h"
#include "platform/common/time.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define NS_PER_SECOND UINT64_C(1000000000)
#define MAX_PROVIDERS 64u
#define MAX_SAMPLES 4096u
#define MAX_VIEWS 16u
struct reader {ssx3_counter_view *slot;ssx3_counter_view exact;};
struct ssx3_host_counter_sample {
    struct ssx3_host_counter_sample *next;
    ssx3_host_counter_sample **owner;
    ssx3_counter_sample_state state;
    unsigned char bytes[24];
    struct reader readers[MAX_VIEWS];
};
struct ssx3_host_counter {
    struct ssx3_host_counter *next;
    ssx3_host_counter **owner;
    ssx3_counter_state state;
    ssx3_host_counter_sample *samples;
    uint64_t last_ns,next_lease;
    unsigned live;
};
static pthread_mutex_t mutex=PTHREAD_MUTEX_INITIALIZER;
static ssx3_host_counter *registry;
static uint64_t next_generation=1;
static unsigned providers;
static ssx3_counter_outcome outcome(ssx3_counter_code code){
    ssx3_counter_outcome r={.code=code};return r;
}
static ssx3_counter_outcome native_error(int error){
    ssx3_counter_outcome r=outcome(SSX3_COUNTER_NATIVE_ERROR);r.native_error=error;return r;
}
#define LOCK() do {int lock_error=pthread_mutex_lock(&mutex);if(lock_error)return native_error(lock_error);}while(0)
static ssx3_counter_outcome unlock(ssx3_counter_outcome r){pthread_mutex_unlock(&mutex);return r;}
static uint64_t generation(void){return next_generation==UINT64_MAX?0:next_generation++;}
static ssx3_host_counter *provider(ssx3_host_counter *p){
    for(ssx3_host_counter *s=registry;s;s=s->next)
        if(s==p)return s->live&&s->owner&&*s->owner==s?s:NULL;
    return NULL;
}
static ssx3_host_counter_sample *record(ssx3_host_counter *s,const ssx3_host_counter_sample *p){
    for(ssx3_host_counter_sample *q=s->samples;q;q=q->next)if(q==p)return q;
    return NULL;
}
static ssx3_host_counter_sample *live_sample(ssx3_host_counter *s,const ssx3_host_counter_sample *p){
    ssx3_host_counter_sample *q=record(s,p);
    return q&&q->state.live&&q->owner&&*q->owner==q&&
        q->state.value.source.provider_generation==s->state.source.provider_generation?q:NULL;
}
static void put64(unsigned char *p,uint64_t value){for(unsigned i=0;i<8;i++)p[i]=(unsigned char)(value>>(i*8));}
ssx3_counter_outcome ssx3_host_counter_ns(int64_t seconds,uint32_t nanos,uint64_t *out){
    if(!out)return outcome(SSX3_COUNTER_ARGUMENT);
    if(seconds<0||nanos>=NS_PER_SECOND||(uint64_t)seconds>(UINT64_MAX-nanos)/NS_PER_SECOND)
        return outcome(SSX3_COUNTER_RANGE);
    *out=(uint64_t)seconds*NS_PER_SECOND+nanos;return outcome(SSX3_COUNTER_OK);
}
ssx3_counter_outcome ssx3_host_counter_scale(uint64_t ns,uint64_t hz,uint64_t *out){
    if(!out)return outcome(SSX3_COUNTER_ARGUMENT);
    if(!hz||hz>NS_PER_SECOND)return outcome(SSX3_COUNTER_POLICY);
    /* remainder<1e9 and hz<=1e9 keep the product below1e18; split
     * whole seconds before multiplication, never float or unsigned wrap. */
    uint64_t seconds=ns/NS_PER_SECOND,remainder=ns%NS_PER_SECOND;
    uint64_t fraction=(remainder*hz)/NS_PER_SECOND;
    if(seconds>(UINT64_MAX-fraction)/hz)return outcome(SSX3_COUNTER_RANGE);
    *out=seconds*hz+fraction;return outcome(SSX3_COUNTER_OK);
}
static ssx3_counter_outcome actual_ns(struct timespec *sample,uint64_t *value){
    int error=ssx3_host_monotonic(sample);if(error)return native_error(error);
    if(sample->tv_nsec<0||sample->tv_nsec>=1000000000L)return outcome(SSX3_COUNTER_RANGE);
    return ssx3_host_counter_ns((int64_t)sample->tv_sec,(uint32_t)sample->tv_nsec,value);
}
ssx3_counter_outcome ssx3_host_counter_create(ssx3_host_counter **owner,const ssx3_counter_prepared *p){
    if(!owner||*owner||!p||p->version!=1||!p->max_samples||p->max_samples>1024)
        return outcome(SSX3_COUNTER_ARGUMENT);
    if(p->policy!=SSX3_COUNTER_MONOTONIC_ORIGIN_V1||!p->counter_hz||p->counter_hz>NS_PER_SECOND)
        return outcome(SSX3_COUNTER_POLICY);
    LOCK();ssx3_counter_outcome r=outcome(SSX3_COUNTER_RESOURCES);
    if(providers>=MAX_PROVIDERS)return unlock(r);
    /* Supported POSIX profile uses signed time_t fitting int64_t; refuse a
     * different representation before interpreting any returned clock value. */
    if((time_t)-1>(time_t)0||sizeof(time_t)>sizeof(int64_t))return unlock(outcome(SSX3_COUNTER_POLICY));
    struct timespec resolution,origin;uint64_t origin_ns;
    int error=ssx3_host_resolution(&resolution);if(error)return unlock(native_error(error));
    if(resolution.tv_sec<0||resolution.tv_nsec<0||resolution.tv_nsec>=1000000000L||
        (!resolution.tv_sec&&!resolution.tv_nsec))return unlock(outcome(SSX3_COUNTER_RANGE));
    r=actual_ns(&origin,&origin_ns);if(r.code)return unlock(r);
    ssx3_host_counter *s=calloc(1,sizeof *s);if(!s)return unlock(outcome(SSX3_COUNTER_RESOURCES));
    s->state.source.provider_generation=generation();
    if(!s->state.source.provider_generation){free(s);return unlock(outcome(SSX3_COUNTER_RESOURCES));}
    s->state.source.counter_hz=p->counter_hz;s->state.source.origin_ns=origin_ns;
    s->state.source.clock_id=(int)CLOCK_MONOTONIC;s->state.source.policy=p->policy;
    s->state.source.resolution_seconds=(int64_t)resolution.tv_sec;
    s->state.source.resolution_nanoseconds=(uint32_t)resolution.tv_nsec;
    s->state.max_samples=p->max_samples;s->last_ns=origin_ns;s->next_lease=1;
    s->owner=owner;s->live=1;s->next=registry;registry=s;providers++;*owner=s;
    return unlock(outcome(SSX3_COUNTER_OK));
}
ssx3_counter_outcome ssx3_host_counter_get_state(ssx3_host_counter *p,ssx3_counter_state *out){
    if(!out)return outcome(SSX3_COUNTER_ARGUMENT);
    LOCK();ssx3_host_counter *s=provider(p);ssx3_counter_outcome r=outcome(SSX3_COUNTER_ARGUMENT);
    if(s){*out=s->state;r=outcome(SSX3_COUNTER_OK);}return unlock(r);
}
ssx3_counter_outcome ssx3_host_counter_sample_acquire(ssx3_host_counter *p,ssx3_host_counter_sample **owner){
    if(!owner||*owner)return outcome(SSX3_COUNTER_ARGUMENT);
    LOCK();ssx3_host_counter *s=provider(p);if(!s)return unlock(outcome(SSX3_COUNTER_ARGUMENT));
    if(s->state.active_samples>=s->state.max_samples)return unlock(outcome(SSX3_COUNTER_BUSY));
    if(s->state.total_samples>=MAX_SAMPLES)return unlock(outcome(SSX3_COUNTER_RESOURCES));
    struct timespec now;uint64_t ns,counter;
    ssx3_counter_outcome r=actual_ns(&now,&ns);if(r.code)return unlock(r);
    if(ns<s->last_ns||ns<s->state.source.origin_ns)return unlock(outcome(SSX3_COUNTER_RANGE));
    uint64_t elapsed=ns-s->state.source.origin_ns;
    r=ssx3_host_counter_scale(elapsed,s->state.source.counter_hz,&counter);if(r.code)return unlock(r);
    ssx3_host_counter_sample *q=calloc(1,sizeof *q);if(!q)return unlock(outcome(SSX3_COUNTER_RESOURCES));
    q->state.value.sample_generation=generation();
    if(!q->state.value.sample_generation){free(q);return unlock(outcome(SSX3_COUNTER_RESOURCES));}
    q->state.value.source=s->state.source;q->state.value.seconds=(int64_t)now.tv_sec;
    q->state.value.nanoseconds=(uint32_t)now.tv_nsec;q->state.value.monotonic_ns=ns;
    q->state.value.elapsed_ns=elapsed;q->state.value.counter=counter;q->state.value.elapsed_100ns=elapsed/100;
    put64(q->bytes,counter);put64(q->bytes+8,s->state.source.counter_hz);put64(q->bytes+16,elapsed/100);
    q->state.live=1;q->owner=owner;q->next=s->samples;s->samples=q;
    s->last_ns=ns;s->state.active_samples++;s->state.total_samples++;*owner=q;
    r=outcome(SSX3_COUNTER_OK);r.bytes=24;return unlock(r);
}
ssx3_counter_outcome ssx3_host_counter_sample_get_state(ssx3_host_counter *p,
    const ssx3_host_counter_sample *sample,ssx3_counter_sample_state *out){
    if(!out)return outcome(SSX3_COUNTER_ARGUMENT);
    LOCK();ssx3_host_counter *s=provider(p);ssx3_counter_outcome r=outcome(SSX3_COUNTER_INVALID_SAMPLE);
    if(s){ssx3_host_counter_sample *q=record(s,sample);
        if(q&&(live_sample(s,q)||q->state.retired)){*out=q->state;r=outcome(SSX3_COUNTER_OK);}}
    return unlock(r);
}
ssx3_counter_outcome ssx3_host_counter_sample_copy(ssx3_host_counter *p,
    const ssx3_host_counter_sample *sample,size_t offset,void *out,size_t length){
    if((length&&!out)||(length&&(uintptr_t)out>UINTPTR_MAX-length))return outcome(SSX3_COUNTER_ARGUMENT);
    LOCK();ssx3_host_counter *s=provider(p);ssx3_host_counter_sample *q=s?live_sample(s,sample):NULL;
    ssx3_counter_outcome r=outcome(SSX3_COUNTER_INVALID_SAMPLE);
    if(q){if(offset>24||length>24-offset)r=outcome(SSX3_COUNTER_RANGE);
        else{if(length)memcpy(out,q->bytes+offset,length);r=outcome(SSX3_COUNTER_OK);r.bytes=length;}}
    return unlock(r);
}
ssx3_counter_outcome ssx3_host_counter_sample_retain(ssx3_host_counter *p,
    const ssx3_host_counter_sample *sample,ssx3_counter_view *out){
    if(!out)return outcome(SSX3_COUNTER_ARGUMENT);
    LOCK();ssx3_host_counter *s=provider(p);ssx3_host_counter_sample *q=s?live_sample(s,sample):NULL;
    if(!q)return unlock(outcome(SSX3_COUNTER_INVALID_SAMPLE));
    for(ssx3_host_counter_sample *existing=s->samples;existing;existing=existing->next)
        for(unsigned j=0;j<MAX_VIEWS;j++)if(existing->readers[j].slot==out)
            return unlock(outcome(SSX3_COUNTER_STATE));
    ssx3_counter_view zero;memset(&zero,0,sizeof zero);
    if(memcmp(out,&zero,sizeof zero))return unlock(outcome(SSX3_COUNTER_ARGUMENT));
    unsigned i=0;while(i<MAX_VIEWS&&q->readers[i].slot)i++;
    if(i==MAX_VIEWS||s->next_lease==UINT64_MAX)return unlock(outcome(SSX3_COUNTER_RESOURCES));
    struct reader *v=&q->readers[i];memset(&v->exact,0,sizeof v->exact);
    v->exact.value=&q->state.value;v->exact.bytes=q->bytes;v->exact.length=24;
    v->exact.provider_generation=s->state.source.provider_generation;
    v->exact.sample_generation=q->state.value.sample_generation;v->exact.lease_id=s->next_lease++;
    v->slot=out;memcpy(out,&v->exact,sizeof *out);q->state.active_views++;return unlock(outcome(SSX3_COUNTER_OK));
}
ssx3_counter_outcome ssx3_host_counter_sample_release(ssx3_host_counter *p,ssx3_counter_view *view){
    if(!view)return outcome(SSX3_COUNTER_ARGUMENT);
    LOCK();ssx3_host_counter *s=provider(p);
    if(s)for(ssx3_host_counter_sample *q=s->samples;q;q=q->next)for(unsigned i=0;i<MAX_VIEWS;i++){
        struct reader *r=&q->readers[i];
        if(r->slot==view&&!memcmp(view,&r->exact,sizeof *view)){
            memset(view,0,sizeof *view);memset(r,0,sizeof *r);q->state.active_views--;
            return unlock(outcome(SSX3_COUNTER_OK));
        }
    }
    return unlock(outcome(SSX3_COUNTER_STALE_VIEW));
}
ssx3_counter_outcome ssx3_host_counter_sample_consume(ssx3_host_counter *p,ssx3_host_counter_sample **owner){
    if(!owner)return outcome(SSX3_COUNTER_ARGUMENT);
    LOCK();ssx3_host_counter *s=provider(p);ssx3_host_counter_sample *q=s?live_sample(s,*owner):NULL;
    if(!q||q->owner!=owner)return unlock(outcome(SSX3_COUNTER_INVALID_SAMPLE));
    if(q->state.result_consumed)return unlock(outcome(SSX3_COUNTER_STATE));
    q->state.result_consumed=1;ssx3_counter_outcome r=outcome(SSX3_COUNTER_OK);r.consumed=1;return unlock(r);
}
ssx3_counter_outcome ssx3_host_counter_sample_retire(ssx3_host_counter *p,ssx3_host_counter_sample **owner){
    if(!owner)return outcome(SSX3_COUNTER_ARGUMENT);
    LOCK();ssx3_host_counter *s=provider(p);ssx3_host_counter_sample *q=s?live_sample(s,*owner):NULL;
    if(!q||q->owner!=owner)return unlock(outcome(SSX3_COUNTER_INVALID_SAMPLE));
    if(!q->state.result_consumed)return unlock(outcome(SSX3_COUNTER_STATE));
    if(q->state.active_views)return unlock(outcome(SSX3_COUNTER_BUSY));
    memset(q->bytes,0,sizeof q->bytes);q->state.live=0;q->state.retired=1;s->state.active_samples--;*owner=NULL;
    ssx3_counter_outcome r=outcome(SSX3_COUNTER_OK);r.consumed=1;return unlock(r);
}
ssx3_counter_outcome ssx3_host_counter_destroy(ssx3_host_counter **owner){
    if(!owner)return outcome(SSX3_COUNTER_ARGUMENT);
    LOCK();ssx3_host_counter *s=provider(*owner);
    if(!s||s->owner!=owner)return unlock(outcome(SSX3_COUNTER_ARGUMENT));
    if(s->state.active_samples)return unlock(outcome(SSX3_COUNTER_BUSY));
    ssx3_host_counter_sample *q=s->samples;
    while(q){ssx3_host_counter_sample *next=q->next;free(q);q=next;}
    s->samples=NULL;s->live=0;s->owner=NULL;*owner=NULL;
    ssx3_counter_outcome r=outcome(SSX3_COUNTER_OK);r.consumed=1;return unlock(r);
}
