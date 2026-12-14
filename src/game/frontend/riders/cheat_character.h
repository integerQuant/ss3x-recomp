#ifndef SSX3_NATIVE_FE_CHEAT_CHARACTER_H
#define SSX3_NATIVE_FE_CHEAT_CHARACTER_H
#include <stdint.h>
struct ssx3_fe_cheat_character;struct ssx3_native_first_state;struct ssx3_ui_context;
int ssx3_fe_cheat_character_construct(struct ssx3_fe_cheat_character **,struct ssx3_native_first_state *,struct ssx3_ui_context *parent,uint8_t player,int32_t character,int *error);
struct ssx3_ui_context *ssx3_fe_cheat_character_context(struct ssx3_fe_cheat_character *);
int ssx3_fe_cheat_character_result(const struct ssx3_fe_cheat_character *,int *accepted,int32_t *variant);
int ssx3_fe_cheat_character_close(struct ssx3_fe_cheat_character **,int *error);
#endif
