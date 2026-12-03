#ifndef SSX3_NATIVE_UI_CONTROLLER_OVERLAY_H
#define SSX3_NATIVE_UI_CONTROLLER_OVERLAY_H
#include <stdint.h>
struct ssx3_native_first_state;
struct ssx3_native_game_process_context;
struct ssx3_ui_engine;
struct ssx3_renderer;
struct ssx3_command_banks;
int ssx3_native_ui_controller_overlay_draw_engine(struct ssx3_native_game_process_context *,
 struct ssx3_ui_engine *,struct ssx3_renderer *,struct ssx3_command_banks *,uint32_t,int *native_error);
/* C7470: actual localized frontend warning, shared font and renderer owners. */
int ssx3_native_ui_controller_overlay_draw(struct ssx3_native_first_state *,
 struct ssx3_renderer *,struct ssx3_command_banks *,uint32_t,int *native_error);
#endif
