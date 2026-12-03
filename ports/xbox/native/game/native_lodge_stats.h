#ifndef SSX3_NATIVE_LODGE_STATS_H
#define SSX3_NATIVE_LODGE_STATS_H
#include <stdint.h>
struct ssx3_character_settings;
struct ssx3_frontend_map_catalog;
/* B4160 builds these counters once when 35car_stat opens. */
struct ssx3_lodge_stats {int32_t page,high_offset,race_offset,freestyle_offset,race_count,race_gold,freestyle_count,freestyle_gold;uint32_t race_gold_mask,freestyle_gold_mask;};
void ssx3_lodge_stats_prepare(struct ssx3_lodge_stats *,const struct ssx3_character_settings *mapped,struct ssx3_character_settings *raw);
int ssx3_lodge_stats_target(const struct ssx3_frontend_map_catalog *,int32_t course,int32_t type,int32_t *out);
#endif
