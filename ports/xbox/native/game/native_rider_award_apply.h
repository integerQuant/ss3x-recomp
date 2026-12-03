#ifndef SSX3_NATIVE_RIDER_AWARD_APPLY_H
#define SSX3_NATIVE_RIDER_AWARD_APPLY_H
#include <stdint.h>
struct ssx3_character_settings;struct ssx3_character_process;struct ssx3_frontend_map_catalog;struct ssx3_rider_award_results;struct ssx3_game_random;struct ssx3_ui_engine;
struct ssx3_game_services_owner;
struct ssx3_rider_award_services {
 struct ssx3_game_services_owner *services;
 struct ssx3_character_process *characters;
 const struct ssx3_frontend_map_catalog *catalog;
 struct ssx3_rider_award_results *results;
 struct ssx3_game_random *random;
 struct ssx3_character_settings *notices;
 struct ssx3_ui_engine *ui;
 struct ssx3_character_settings *mapped_by_profile[3],*raw_zero,*flag_settings,*notice_profile;
 const int32_t *live_phase; /* actual GameModule +28 target */
 uint32_t *next_threshold; /* actual process 339334 */
};
/* 53D30: real profile and character identities from 4AB40/4AB00. */
int ssx3_rider_award_apply(struct ssx3_rider_award_services *,int32_t profile,int32_t character,uint32_t amount);
/* 53CE0: actual reward grant; must execute 54040 and its recursive tail. */
int ssx3_rider_award_grant_peak(struct ssx3_rider_award_services *,int32_t profile,int32_t character,unsigned peak,unsigned kind);
#endif
