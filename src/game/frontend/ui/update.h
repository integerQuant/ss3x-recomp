#ifndef SSX3_NATIVE_UI_UPDATE_H
#define SSX3_NATIVE_UI_UPDATE_H
#include "frontend/ui/engine.h"
#include "frontend/ui/input.h"
/* 1AAD80 traverses the existing primary context owner. */
int ssx3_native_ui_mark_primary_for_state(struct ssx3_ui_engine *);
enum ssx3_native_ui_update_status {
 SSX3_NATIVE_UI_UPDATE_OK,SSX3_NATIVE_UI_UPDATE_INVALID,
 SSX3_NATIVE_UI_UPDATE_PRIMARY_UNSUPPORTED,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR
};
/* Primary-list subcall 1AAF80, including Source conditional revisit. */
enum ssx3_native_ui_update_status ssx3_native_ui_engine_update_primary(
 struct ssx3_ui_engine *,struct ssx3_native_ui_input *,int *native_error);
/* 1A7630/1AB230: the concrete FE custom-input +B4 is 75D10, a bare
 * return. Primary state processing precedes the secondary input/tick list. */
enum ssx3_native_ui_update_status ssx3_native_ui_engine_update(
 struct ssx3_ui_engine *,struct ssx3_native_ui_input *,int *native_error);
#endif
