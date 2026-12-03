#ifndef SSX3_NATIVE_RIDER_AWARD_RESULTS_H
#define SSX3_NATIVE_RIDER_AWARD_RESULTS_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_character_rewards;
/* Real process 334ED8 reward result, retained across operations. 5A2D0 points its tables into fixed embedded backing; 59AE0 clears it. */
struct ssx3_rider_award_results {
 uint32_t progress_total;
 uint16_t final_value;
 uint8_t counts[32][10],item[32],final_active[32];
 uint8_t category_bits[8][15];
};
int ssx3_rider_award_results_create(struct ssx3_rider_award_results *,const struct ssx3_character_rewards *);
void ssx3_rider_award_results_reset(struct ssx3_rider_award_results *);
void ssx3_rider_award_results_close(struct ssx3_rider_award_results *);
/* 59BC0: source reward ID and item must already be admitted by their owners. */
int ssx3_rider_award_results_record(struct ssx3_rider_award_results *,unsigned reward_id,unsigned kind,int32_t item);
#endif
