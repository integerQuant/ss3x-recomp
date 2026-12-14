#ifndef SSX3_NATIVE_LOADING_UI_H
#define SSX3_NATIVE_LOADING_UI_H
#include "frontend/ui/textures.h"
struct ssx3_native_first_state_process;
struct ssx3_renderer;
struct ssx3_command_banks;
struct ssx3_ui_context;
void ssx3_native_loading_draw_screens(struct ssx3_ui_context *,struct ssx3_renderer *,struct ssx3_command_banks *);
/* The load-game/load-FE task owns a distinct 1A8110 engine and its real
 * gl/fl resource pages. The process services are borrowed until close. */
enum ssx3_native_loading_ui_kind { SSX3_NATIVE_LOADING_GAME, SSX3_NATIVE_LOADING_FRONTEND };
struct ssx3_native_loading_ui {
 struct ssx3_ui_engine engine;
 struct ssx3_ui_textures assets;
 struct ssx3_native_first_state_process *process;
 unsigned attempted, close_phase;
 enum ssx3_native_loading_ui_kind kind;
 int load_error,cleanup_error;
};
int ssx3_native_loading_ui_construct(struct ssx3_native_loading_ui *,struct ssx3_native_first_state_process *,int *);
/* The actual execution task performs 1A8010 once. A failed task leaves its
 * real partial file/page ownership in this object for stop/cleanup. */
int ssx3_native_loading_ui_load(struct ssx3_native_loading_ui *,enum ssx3_native_loading_ui_kind,int *);
/* Source stop joins queued draws before this operation. It releases LUI and
 * texture pages, then retires actual contexts; failed operations retain the
 * current owned state for cleanup. */
int ssx3_native_loading_ui_close(struct ssx3_native_loading_ui *,int *);
#endif
