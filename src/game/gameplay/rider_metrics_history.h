#ifndef SSX3_NATIVE_RIDER_METRICS_HISTORY_H
#define SSX3_NATIVE_RIDER_METRICS_HISTORY_H
struct ssx3_rider_metrics;
struct ssx3_rider_trick_code;
/* 32380: count equal retained trick codes and update the actual 10-slot ring. */
int ssx3_rider_metrics_record_trick(struct ssx3_rider_metrics *,
                                   const struct ssx3_rider_trick_code *,int *);
#endif
