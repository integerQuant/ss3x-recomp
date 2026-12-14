#ifndef SSX3_NATIVE_RIDER_METRICS_ASSETS_H
#define SSX3_NATIVE_RIDER_METRICS_ASSETS_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_rider_trick_code;
struct ssx3_rider_bonus_row {uint32_t kind;int32_t score;uint8_t fields[7];};
/* Authenticated authored values and strings have ordinary native backing.
 * No serialized addresses survive in this owner or its consumers. */
struct ssx3_rider_metrics_assets {
 const char *parts[17][128];
 uint8_t descriptor_table[319],descriptor_table_alternate[319];
 struct ssx3_rider_bonus_row bonuses[24];
};
const struct ssx3_rider_metrics_assets *ssx3_rider_metrics_authored_assets(void);
void ssx3_rider_metrics_assets_initialize(struct ssx3_rider_metrics_assets *);
int ssx3_rider_metrics_format_trick(const struct ssx3_rider_metrics_assets *,
 const struct ssx3_rider_trick_code *,char *,size_t);
#endif
