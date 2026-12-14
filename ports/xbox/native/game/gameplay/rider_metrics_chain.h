#ifndef SSX3_NATIVE_RIDER_METRICS_CHAIN_H
#define SSX3_NATIVE_RIDER_METRICS_CHAIN_H
#include <stdint.h>
struct ssx3_rider_metrics;
/* 32BF0: add a positive chain contribution and update live HUD record 3. */
int ssx3_rider_metrics_add_chain(struct ssx3_rider_metrics *,int32_t contribution);
struct ssx3_rider_finish_services;
int ssx3_rider_metrics_finalize_chain(struct ssx3_rider_metrics *,const struct ssx3_rider_finish_services *);
#endif
