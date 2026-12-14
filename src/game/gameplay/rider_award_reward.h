#ifndef SSX3_NATIVE_RIDER_AWARD_REWARD_H
#define SSX3_NATIVE_RIDER_AWARD_REWARD_H
#include <stdint.h>
struct ssx3_character_settings;struct ssx3_character_rewards;struct ssx3_rider_award_results;struct ssx3_game_random;
/* 5411E/541C3 free reward loop: real record choice, grant, and result record
 * in order. Caller invokes once per original kind/limit sequence. */
int ssx3_rider_award_reward_items(struct ssx3_character_settings *,const struct ssx3_character_rewards *,struct ssx3_rider_award_results *,struct ssx3_game_random *,unsigned reward_id,unsigned kind,unsigned limit);
/* 52F80: consume actual peak flags and record the corresponding results. */
int ssx3_rider_award_release_peaks(struct ssx3_character_settings *,struct ssx3_rider_award_results *,unsigned reward_id,unsigned character,unsigned level);
#endif
