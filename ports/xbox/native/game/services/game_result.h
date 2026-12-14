#ifndef SSX3_NATIVE_GAME_RESULT_H
#define SSX3_NATIVE_GAME_RESULT_H
#include <stdint.h>

/* Native value aggregate shared by the statistics producer and result UI.
 * Original result offsets are offline evidence only; this layout groups the
 * actual integer accumulators and floating metrics rather than retaining a
 * guest-layout byte buffer. All values are game data, with no object pointers.
 * The five retained lanes are initialized/copied at this construction boundary;
 * broader statistics and UI adoption still requires their other consumers.
 * Preserve these game-value bits without treating them as native addresses. */
struct ssx3_game_result {
 uint32_t rotation_degrees[2],source_fc,source_100,trick_count;
 uint32_t source_108,source_10c,source_110,source_114;
 uint32_t wipeouts,knockdowns,wipeout_secondary,statistic_34;
 uint32_t statistic_24; /* 34BC0 increments actual result+24, distinct from wipeouts. */
 uint32_t chain_trick_total,trick_categories[6]; /*Rider12C and164..178. */
 uint32_t source_130,source_134;
 uint32_t longest_chain_count,longest_chain_score;
 int32_t best_trick_score,best_trick_first,best_trick_second,total_score;
 uint32_t base_score,wipeout_cost,contact_cost;
 float source_138; /*Rider+138/result+44; ECC50 float criterion. */
 float grab_time;
 float source_144,source_148,source_14c,source_150;
 float maximum_speed,maximum_filtered_speed,total_speed,speed_samples;
 uint32_t retained_values[5];
};
struct ssx3_game_result_slot {struct ssx3_game_result value;int32_t ranking;};
struct ssx3_game_result_transfer {
 uint8_t new_highscore[2];
 int32_t leaderboard_rank[2];
 struct ssx3_game_result_slot slots[2];
};
/* 551F0/55A50: both exposed result values are zero, with separate -1 ranking
 * sentinels. This differs from 32180's active statistics reset, which writes
 * best_trick_score=-1 and the actual live total_score. */
void ssx3_game_result_transfer_initialize(struct ssx3_game_result_transfer *);
void ssx3_game_result_initialize(struct ssx3_game_result *,int32_t live_score);
#endif
