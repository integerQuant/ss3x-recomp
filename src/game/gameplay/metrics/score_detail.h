#ifndef SSX3_NATIVE_RIDER_METRICS_SCORE_DETAIL_H
#define SSX3_NATIVE_RIDER_METRICS_SCORE_DETAIL_H
#include <stdint.h>
struct ssx3_rider_metrics;
int32_t ssx3_rider_metrics_multiplied_score(const struct ssx3_rider_metrics *);
int32_t ssx3_rider_metrics_score_category(int32_t score);
#endif
