#ifndef SSX3_HOST_COUNTER_H
#define SSX3_HOST_COUNTER_H
#include <stddef.h>
#include <stdint.h>
typedef struct ssx3_host_counter ssx3_host_counter;
typedef struct ssx3_host_counter_sample ssx3_host_counter_sample;
typedef enum {SSX3_COUNTER_OK=0,SSX3_COUNTER_ARGUMENT,SSX3_COUNTER_POLICY,
 SSX3_COUNTER_RANGE,SSX3_COUNTER_INVALID_SAMPLE,SSX3_COUNTER_STATE,
 SSX3_COUNTER_BUSY,SSX3_COUNTER_RESOURCES,SSX3_COUNTER_NATIVE_ERROR,
 SSX3_COUNTER_STALE_VIEW} ssx3_counter_code;
typedef enum {SSX3_COUNTER_MONOTONIC_ORIGIN_V1=1} ssx3_counter_policy;
typedef struct {ssx3_counter_code code;int native_error;size_t bytes;unsigned consumed;} ssx3_counter_outcome;
typedef struct {uint32_t version;ssx3_counter_policy policy;uint64_t counter_hz;unsigned max_samples;} ssx3_counter_prepared;
typedef struct {uint64_t provider_generation,counter_hz,origin_ns;
 int clock_id;ssx3_counter_policy policy;int64_t resolution_seconds;
 uint32_t resolution_nanoseconds;} ssx3_counter_source_info;
typedef struct {ssx3_counter_source_info source;uint64_t sample_generation;
 int64_t seconds;uint32_t nanoseconds;uint64_t monotonic_ns,elapsed_ns,counter,elapsed_100ns;} ssx3_counter_value;
typedef struct {ssx3_counter_source_info source;unsigned active_samples,total_samples,max_samples;} ssx3_counter_state;
typedef struct {ssx3_counter_value value;unsigned live,result_consumed,retired,active_views;} ssx3_counter_sample_state;
typedef struct {const ssx3_counter_value *value;const unsigned char *bytes;size_t length;
 uint64_t provider_generation,sample_generation,lease_id;} ssx3_counter_view;
/* Explicit native CLOCK_MONOTONIC origin policy; no Xbox TSC/boot/IRQ/retail
 * equivalence. counter_hz is an explicit normalization unit1..1000000000,
 * never measured hardware frequency or a default. create checks real getres
 * and reads one origin; acquire reads one actual sample. No retry/clamp or
 * injected clock. counter=floor(elapsed_ns*counter_hz/1e9); elapsed_100ns is
 * provider-lifetime elapsed, NOT uptime since Xbox or host boot. Nondecreasing
 * source samples are checked, equal values remain valid. Checked pure helpers
 * do not mint source authority. Outputs unchanged on errors except outcome.
 * Native valid disjoint spans/original owner slots and serialized lifetime;
 * no pointer survives provider destruction. Exact retained view slots prevent
 * sample retirement. value/LE24(counter,hz,elapsed100ns) immutable while live.
 * No getter/callback/allocation is needed to read an already retained value.
 * Consume is owner acknowledgment, not guest/device completion. Positive
 * retirement requires consume and no views; destroy BUSY with live samples.
 * Bounded64 provider tombstones/process,4096 samples/provider,1..1024 live,
 *16 exact views/sample. All operations mutex-serialized outside observers.
 */
ssx3_counter_outcome ssx3_host_counter_ns(int64_t,uint32_t,uint64_t *);
ssx3_counter_outcome ssx3_host_counter_scale(uint64_t nanoseconds,uint64_t hz,uint64_t *);
ssx3_counter_outcome ssx3_host_counter_create(ssx3_host_counter **,const ssx3_counter_prepared *);
ssx3_counter_outcome ssx3_host_counter_get_state(ssx3_host_counter *,ssx3_counter_state *);
ssx3_counter_outcome ssx3_host_counter_sample_acquire(ssx3_host_counter *,ssx3_host_counter_sample **);
ssx3_counter_outcome ssx3_host_counter_sample_get_state(ssx3_host_counter *,const ssx3_host_counter_sample *,ssx3_counter_sample_state *);
ssx3_counter_outcome ssx3_host_counter_sample_copy(ssx3_host_counter *,const ssx3_host_counter_sample *,size_t,void *,size_t);
ssx3_counter_outcome ssx3_host_counter_sample_retain(ssx3_host_counter *,const ssx3_host_counter_sample *,ssx3_counter_view *);
ssx3_counter_outcome ssx3_host_counter_sample_release(ssx3_host_counter *,ssx3_counter_view *);
ssx3_counter_outcome ssx3_host_counter_sample_consume(ssx3_host_counter *,ssx3_host_counter_sample **);
ssx3_counter_outcome ssx3_host_counter_sample_retire(ssx3_host_counter *,ssx3_host_counter_sample **);
ssx3_counter_outcome ssx3_host_counter_destroy(ssx3_host_counter **);
#endif
