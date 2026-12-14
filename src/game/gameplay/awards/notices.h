#ifndef SSX3_NATIVE_RIDER_AWARD_NOTICES_H
#define SSX3_NATIVE_RIDER_AWARD_NOTICES_H
#include <stdint.h>
struct ssx3_game_random;struct ssx3_ui_engine;struct ssx3_ui_context;struct ssx3_character_settings;
/* A19E0 uses A0320 -> kind1/51140(0), the real selected CharacterSettings
 * challenges/result_enabled/challenge_flags. HUD is optional only when actual
 * GameModule UI or its hud context is absent. */
int ssx3_rider_notice_hud_event(struct ssx3_ui_context *,uint32_t event,uint32_t argument);
int ssx3_rider_award_notice_enqueue(struct ssx3_character_settings *,struct ssx3_game_random *,struct ssx3_ui_engine *,uint32_t id);
#endif
