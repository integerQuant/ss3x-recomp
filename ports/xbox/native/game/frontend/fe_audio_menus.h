#ifndef SSX3_NATIVE_FE_AUDIO_MENUS_H
#define SSX3_NATIVE_FE_AUDIO_MENUS_H
#include <stdint.h>
struct ssx3_native_gameplay_state;struct ssx3_native_first_state;struct ssx3_ui_context;struct ssx3_fe_audio_menu;
int ssx3_fe_audio_menu_construct(struct ssx3_fe_audio_menu **,struct ssx3_native_first_state *,uint8_t player,uint8_t request,uint8_t purchase,int *);
struct ssx3_ui_context *ssx3_fe_audio_menu_ui(struct ssx3_fe_audio_menu *);
int ssx3_fe_audio_menu_close(struct ssx3_fe_audio_menu **,int *);
int ssx3_gameplay_audio_menu_construct(struct ssx3_native_gameplay_state *,uint8_t,struct ssx3_ui_context **,int *);
int ssx3_gameplay_audio_menu_is_context(struct ssx3_ui_context *);
int ssx3_gameplay_audio_menu_retire(struct ssx3_ui_context *,int *);
struct ssx3_sound_cancel_outcome;
int ssx3_fe_audio_menu_close_continue(struct ssx3_fe_audio_menu **,struct ssx3_sound_cancel_outcome *);
int ssx3_gameplay_audio_menu_retire_continue(struct ssx3_ui_context *,struct ssx3_sound_cancel_outcome *);
#endif
