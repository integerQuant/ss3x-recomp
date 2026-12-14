#ifndef SSX3_NATIVE_UI_TITLE_CONTEXT_H
#define SSX3_NATIVE_UI_TITLE_CONTEXT_H
#include "frontend/ui_engine.h"
#include "frontend/ui_input.h"
struct ssx3_native_game_audio;
struct ssx3_native_first_state;
/* The process owns these genuine shared game values and audio owner. */
struct ssx3_ui_title_context {
 struct ssx3_ui_context base;
 struct ssx3_native_first_state *frontend; /* Real enclosing allocation/service owner. */
 struct ssx3_ui_screen *title;
 struct ssx3_native_game_audio *audio;
 uint32_t *movie_requests;
 int32_t *transition_delay;
 int32_t *selected_cursor;
 struct ssx3_ui_preferences *menu_preferences;
 int32_t preference_index;
 uint32_t inactivity;
 float initial[3];
};
void ssx3_ui_title_context_construct(struct ssx3_ui_title_context *,struct ssx3_ui_engine *,
 struct ssx3_native_game_audio *,uint32_t *movie_requests,int32_t *transition_delay,int32_t *selected_cursor,const float initial[3]);
/* The real title +28 method records the selected menu index. */
void ssx3_ui_title_context_deactivate(struct ssx3_ui_title_context *);
/* 1A81A0 releases the actual context-owned screen list. */
void ssx3_ui_title_context_close_screens(struct ssx3_ui_title_context *);
/* Real game-audio operation called by 9C680; its native owner is not yet
 * reconstructed. Failure must report its actual native error. */
int ssx3_native_game_audio_set_mode(struct ssx3_native_game_audio *,int32_t mode,int *native_error);
#endif
