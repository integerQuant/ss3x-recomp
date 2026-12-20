#ifndef SSX3_NATIVE_MODE_RANK_AWARD_H
#define SSX3_NATIVE_MODE_RANK_AWARD_H
#include <stdint.h>
struct ssx3_rider_award_services;struct ssx3_game_services_data;struct ssx3_native_replay;
/* Borrow these two words directly from the real kind-13 singleton (+8,+C). */
struct ssx3_mode_award_words;
struct ssx3_frontend_map_catalog;
struct ssx3_character_settings;
void ssx3_mode_restore_peak_unlocks(const struct ssx3_frontend_map_catalog *,struct ssx3_character_settings *);
int ssx3_mode_result_apply_rank_award(struct ssx3_rider_award_services *,struct ssx3_game_services_data *,const struct ssx3_native_replay *,int32_t profile,int32_t character,int32_t course,int32_t event,int32_t medal);
#endif
