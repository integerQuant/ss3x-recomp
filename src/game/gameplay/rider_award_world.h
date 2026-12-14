#ifndef SSX3_NATIVE_RIDER_AWARD_WORLD_H
#define SSX3_NATIVE_RIDER_AWARD_WORLD_H
#include <stdint.h>
struct ssx3_character_settings;struct ssx3_frontend_map_catalog;
/* Active-GameModule 53620(kind2): mapped is the actual 4AB70->4AB40/4AB00
 * profile, raw is profile0 for 4AB00(0). Both remain live borrowed owners. */
int ssx3_rider_award_world_score_complete(const struct ssx3_frontend_map_catalog *,const struct ssx3_character_settings *mapped,const struct ssx3_character_settings *raw,int32_t peak,int *complete);
#endif
