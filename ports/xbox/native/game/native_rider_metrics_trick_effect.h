#ifndef SSX3_NATIVE_RIDER_METRICS_TRICK_EFFECT_H
#define SSX3_NATIVE_RIDER_METRICS_TRICK_EFFECT_H
#include <stdint.h>
struct ssx3_rider_metrics;struct ssx3_rider_metrics_assets;
struct ssx3_rider_trick_code;struct ssx3_wscript_process;
/* 33BF0: format/publish the actual trick HUD and queue its script event. */
int ssx3_rider_metrics_show_trick(struct ssx3_rider_metrics *,
 const struct ssx3_rider_metrics_assets *,struct ssx3_wscript_process *,
 const struct ssx3_rider_trick_code *,uint8_t repeated);
#endif
