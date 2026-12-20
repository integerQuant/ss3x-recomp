#ifndef SSX3_NATIVE_MODE_NOTICE_H
#define SSX3_NATIVE_MODE_NOTICE_H
#include <stdint.h>
struct ssx3_character_settings;struct ssx3_game_random;struct ssx3_ui_engine;
/* A19E0 on the real 51140(0) selected snapshot and optional real UI. */
int ssx3_mode_notice_enqueue(struct ssx3_character_settings *,struct ssx3_game_random *,struct ssx3_ui_engine *,uint32_t id,uint8_t payload);
int ssx3_mode_notice_remove_at(struct ssx3_character_settings *,unsigned index);
int ssx3_mode_notice_remove_group(struct ssx3_character_settings *,unsigned group);
#endif
