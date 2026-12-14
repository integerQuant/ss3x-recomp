#ifndef SSX3_NATIVE_RIDER_METRICS_HUD_NUMBER_H
#define SSX3_NATIVE_RIDER_METRICS_HUD_NUMBER_H
#include <stdint.h>
struct ssx3_rider_metrics;
/* 32E10 / 32D40 / 32020. A missing HUD is the original -1 result;
 * an unsafe slot is a separate native error. */
int ssx3_rider_metrics_hud_number(struct ssx3_rider_metrics *, int32_t kind,
                                 int32_t value, float duration,
                                 int32_t subject, int32_t *slot);
/*32DC0/31FF0 and full33F50 timed Wrong Way effect. */
int ssx3_rider_metrics_hud_text(struct ssx3_rider_metrics *,int32_t,const char *,float,int32_t,int32_t *);
int ssx3_rider_metrics_wrong_way(struct ssx3_rider_metrics *);
struct ssx3_rider_hud_effect;
int ssx3_rider_hud_effect_progress(struct ssx3_rider_hud_effect *,int32_t,int32_t,float,int32_t);
#endif
