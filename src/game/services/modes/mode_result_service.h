#ifndef SSX3_NATIVE_MODE_RESULT_SERVICE_H
#define SSX3_NATIVE_MODE_RESULT_SERVICE_H
#include <stdint.h>
#include "services/game/game_score_defaults.h"
struct ssx3_character_process;struct ssx3_game_services_data;struct ssx3_game_services_owner;
struct ssx3_game_mode_selection;struct ssx3_frontend_map_catalog;struct ssx3_frontend_rules;struct ssx3_game_result;struct ssx3_ui_locale;
/* 55AC0 runs on the existing Source service actor against its real saved-score
 * table, character/result owners and live rules. */
int ssx3_mode_result_submit(struct ssx3_game_services_owner *,struct ssx3_game_services_data *,
 struct ssx3_character_process *,struct ssx3_game_score_entry scores[26][5],
 const struct ssx3_game_mode_selection *,const struct ssx3_frontend_map_catalog *,const struct ssx3_frontend_rules *,struct ssx3_ui_locale *,
 unsigned player,const struct ssx3_game_result *,uint32_t score);
struct ssx3_rider_award_services;struct ssx3_native_replay;struct ssx3_mode_award_words;
int ssx3_mode_result_publish_rank(struct ssx3_rider_award_services *,struct ssx3_game_services_data *,const struct ssx3_game_mode_selection *,const struct ssx3_native_replay *,unsigned player,int32_t rank,int32_t score);
#endif
