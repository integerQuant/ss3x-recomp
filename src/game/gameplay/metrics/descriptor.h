#ifndef SSX3_NATIVE_RIDER_METRICS_DESCRIPTOR_H
#define SSX3_NATIVE_RIDER_METRICS_DESCRIPTOR_H
#include <stdint.h>
struct ssx3_rider_metrics;
struct ssx3_rider_trick_code;
struct ssx3_rider_metrics_assets;
/* 34070: four real caller arguments follow the output descriptor. */
int ssx3_rider_metrics_descriptor(struct ssx3_rider_metrics *,const struct ssx3_rider_metrics_assets *,
                                         struct ssx3_rider_trick_code *,int32_t,int32_t,int32_t,int32_t,int *);
#endif
