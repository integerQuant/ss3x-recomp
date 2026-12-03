#ifndef SSX3_NATIVE_LOADING_GAME_CONTEXT_H
#define SSX3_NATIVE_LOADING_GAME_CONTEXT_H
#include <stdint.h>
struct ssx3_native_loading_ui;struct ssx3_ui_context;struct ssx3_character_process;struct ssx3_game_services_data;
/* D9950's 292BD0 context, currently admitted for session1. The selector is
 * owned by the enclosing loading state and remains live through retirement. */
int ssx3_native_loading_game_context_construct(struct ssx3_native_loading_ui *,const int32_t *,struct ssx3_character_process *,struct ssx3_game_services_data *,struct ssx3_ui_context **,int *);
#endif
