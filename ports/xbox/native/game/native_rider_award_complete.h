#ifndef SSX3_NATIVE_RIDER_AWARD_COMPLETE_H
#define SSX3_NATIVE_RIDER_AWARD_COMPLETE_H
#include <stdint.h>
struct ssx3_character_settings;struct ssx3_frontend_map_catalog;
/* Active GameModule 53620/534F0/53970 using actual resolved owners. */
int ssx3_rider_award_completion(const struct ssx3_frontend_map_catalog *,const struct ssx3_character_settings *selected,const struct ssx3_character_settings *mapped,const struct ssx3_character_settings *raw,int32_t profile,unsigned peak,unsigned kind,int *out);
int ssx3_rider_award_perfect_peak(const struct ssx3_frontend_map_catalog *,const struct ssx3_character_settings *selected,const struct ssx3_character_settings *mapped,const struct ssx3_character_settings *raw,unsigned peak,int *out);
int ssx3_rider_award_all_perfect(const struct ssx3_frontend_map_catalog *,const struct ssx3_character_settings *selected,const struct ssx3_character_settings *mapped,const struct ssx3_character_settings *raw,int *out);
#endif
