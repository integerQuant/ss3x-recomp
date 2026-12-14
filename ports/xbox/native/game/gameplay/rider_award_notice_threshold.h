#ifndef SSX3_NATIVE_RIDER_AWARD_NOTICE_THRESHOLD_H
#define SSX3_NATIVE_RIDER_AWARD_NOTICE_THRESHOLD_H
#include <stdint.h>
struct ssx3_character_settings;struct ssx3_frontend_map_catalog;struct ssx3_game_random;struct ssx3_ui_engine;
/* A1AF0: live Player0-mapped profile and separately resolved player0-current
 * character's saved flags, actual process queue/RNG and optional UI engine. */
int ssx3_rider_award_notice_threshold(int32_t player_identity,uint32_t amount,
 struct ssx3_character_settings *mapped,struct ssx3_character_settings *flag_settings,
 const struct ssx3_frontend_map_catalog *,struct ssx3_character_settings *,struct ssx3_game_random *,struct ssx3_ui_engine *);
/* A27D0/A2790/A26F0 for reward IDs 0..4, preserving source's ID3 flag bug. */
int ssx3_rider_award_completion_notice(unsigned reward_id,int32_t live_phase,struct ssx3_character_settings *,struct ssx3_character_settings *,struct ssx3_game_random *,struct ssx3_ui_engine *);
/* A1BF0: source calls this only for profile zero. */
int ssx3_rider_award_world_notices(int32_t profile,const struct ssx3_frontend_map_catalog *,struct ssx3_character_settings *gate_profile,struct ssx3_character_settings *mapped,struct ssx3_character_settings *raw,struct ssx3_character_settings *flags,struct ssx3_character_settings *,struct ssx3_game_random *,struct ssx3_ui_engine *);
#endif
