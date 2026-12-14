#ifndef SSX3_NATIVE_RIDER_METRICS_BONUS_H
#define SSX3_NATIVE_RIDER_METRICS_BONUS_H
#include <stdint.h>
struct ssx3_rider_trick_code;
struct ssx3_rider_metrics_assets;
/* 32850: compare the actual two-word trick descriptor against authored
 * combinations, publishing the matching bonus descriptor and score. */
int32_t ssx3_rider_metrics_match_bonus(const struct ssx3_rider_metrics_assets *,struct ssx3_rider_trick_code *);
#endif
