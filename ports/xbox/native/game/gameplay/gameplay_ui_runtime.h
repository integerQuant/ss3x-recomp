#ifndef SSX3_NATIVE_GAMEPLAY_UI_RUNTIME_H
#define SSX3_NATIVE_GAMEPLAY_UI_RUNTIME_H
struct ssx3_native_gameplay_state;
struct ssx3_gameplay_hud_ui;
/* D4B50: 1AAE60("hud"), then event6(0) only if found. On callback
 * failure consumed records that the actual callback has already run. */
int ssx3_gameplay_ui_startgate_event(struct ssx3_native_gameplay_state *,int *consumed);
/* Bounded primary-list component; caller owns real GamePlay HUD +48. */
int ssx3_gameplay_ui_update_primary(struct ssx3_gameplay_hud_ui *);
int ssx3_gameplay_message_center_sound(struct ssx3_native_gameplay_state *,int *completed);
int ssx3_gameplay_message_center_sound_abort(struct ssx3_native_gameplay_state *,int *completed);
int ssx3_gameplay_frame_ui(struct ssx3_native_gameplay_state *,int *continue_frame);
int ssx3_gameplay_frame_ui_abort(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_map_contexts_active(const struct ssx3_native_gameplay_state *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_message_center_sound_abort_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
int ssx3_gameplay_frame_ui_abort_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
#endif
