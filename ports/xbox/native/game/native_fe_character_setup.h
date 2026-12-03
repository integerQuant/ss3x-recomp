#ifndef SSX3_NATIVE_FE_CHARACTER_SETUP_H
#define SSX3_NATIVE_FE_CHARACTER_SETUP_H
#include <stdint.h>
struct ssx3_fe_character_setup;
struct ssx3_native_first_state;
struct ssx3_ui_context;
int ssx3_fe_character_setup_construct(struct ssx3_fe_character_setup **,struct ssx3_native_first_state *,uint8_t player,int rider_detail,int *);
struct ssx3_ui_context *ssx3_fe_character_setup_context(struct ssx3_fe_character_setup *);
int ssx3_fe_character_setup_close(struct ssx3_fe_character_setup **,int *);
int ssx3_fe_character_setup_update_pose(struct ssx3_fe_character_setup *,int *);
#endif
