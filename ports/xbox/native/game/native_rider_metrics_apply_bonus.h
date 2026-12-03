#ifndef SSX3_NATIVE_RIDER_METRICS_APPLY_BONUS_H
#define SSX3_NATIVE_RIDER_METRICS_APPLY_BONUS_H
#include <stdint.h>
struct ssx3_rider_metrics;struct ssx3_rider_metrics_assets;struct ssx3_rider_trick_code;
struct ssx3_native_sound_context;
/* 34EC0–34F0F including the real 114200 typed Sound operation. */
int ssx3_rider_metrics_apply_bonus(struct ssx3_rider_metrics *,
 const struct ssx3_rider_metrics_assets *,struct ssx3_native_sound_context *,
 struct ssx3_rider_trick_code *,int32_t *);
#endif
