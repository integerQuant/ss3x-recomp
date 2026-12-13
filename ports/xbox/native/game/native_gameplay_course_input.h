#ifndef SSX3_NATIVE_GAMEPLAY_COURSE_INPUT_H
#define SSX3_NATIVE_GAMEPLAY_COURSE_INPUT_H
#include <stdint.h>
struct ssx3_sound_cancel_outcome;struct ssx3_native_gameplay_state;struct ssx3_native_ui_controller;struct ssx3_course_input_controller;
struct ssx3_native_game_controls;
int ssx3_native_gameplay_course_input_snapshot(struct ssx3_native_gameplay_state *,const struct ssx3_course_input_controller *,const struct ssx3_native_ui_controller *,struct ssx3_native_game_controls *,uint64_t *);
int ssx3_native_gameplay_course_input_literal_begin(struct ssx3_native_gameplay_state *,struct ssx3_course_input_controller *,const struct ssx3_native_ui_controller *,const void *,uint64_t,struct ssx3_native_game_controls *,uint64_t *);
int ssx3_native_gameplay_course_input_literal_read(struct ssx3_course_input_controller *,const void *,uint64_t);
int ssx3_native_gameplay_course_input_literal_release(struct ssx3_course_input_controller *,const void *,uint64_t);
int ssx3_native_gameplay_course_input_literal_cancel(struct ssx3_course_input_controller **,const void *,uint64_t *);
int ssx3_native_gameplay_course_input_literal_transfer(struct ssx3_native_gameplay_state *,struct ssx3_course_input_controller **,const void *,int);
int ssx3_native_gameplay_course_input_legacy_cancel(struct ssx3_native_gameplay_state *,struct ssx3_course_input_controller *);
int ssx3_native_gameplay_course_input_legacy_pending(const struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_open_course_input(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_course_input_ready(const struct ssx3_native_gameplay_state *);
/* Source +70, initialized by EE1A0 and cleared by EDA70. */
int ssx3_native_gameplay_course_input_frame(struct ssx3_native_gameplay_state *,int *blocked);
int ssx3_native_gameplay_course_input_prepare_playback(struct ssx3_native_gameplay_state *,int32_t,int *completed,int *loaded);
int ssx3_native_gameplay_course_input_select_playback(struct ssx3_native_gameplay_state *,int32_t,int *loaded);
int ssx3_native_gameplay_course_input_mode(const struct ssx3_native_gameplay_state *,int32_t *);
int ssx3_native_gameplay_course_input_playback_pending(struct ssx3_native_gameplay_state *,int *pending);
int ssx3_native_gameplay_course_input_playback_ready(struct ssx3_native_gameplay_state *,int32_t,int *ready);
int ssx3_native_gameplay_course_input_request_playback(struct ssx3_native_gameplay_state *,int32_t,int *accepted);
int ssx3_native_gameplay_course_input_publish_playback(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_course_input_reset_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_gameplay_course_input_reset(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_course_input_restart(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_course_input_restart_owned_continue(struct ssx3_native_gameplay_state *,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_gameplay_course_input_abort_owned_continue(struct ssx3_native_gameplay_state *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_gameplay_course_input_start_mode(struct ssx3_native_gameplay_state *,int32_t mode,int *completed);
int ssx3_native_gameplay_course_input_operation_active(const struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_course_input_operation_pending(const struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_course_input_owns_operation(const struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_course_input_is_restart_child(const struct ssx3_native_gameplay_state *,const void *);
int ssx3_native_gameplay_course_input_abort_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_gameplay_course_input_stop_mode(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_course_input_stop_recording(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_course_input_prepare_challenge(struct ssx3_native_gameplay_state *,const char *section);
int ssx3_native_gameplay_course_input_acquire_controller(struct ssx3_native_gameplay_state *,struct ssx3_course_input_controller **,struct ssx3_native_ui_controller **);
int ssx3_native_gameplay_course_input_controller_live(const struct ssx3_course_input_controller *);
int ssx3_native_gameplay_course_input_release_controller(struct ssx3_course_input_controller **);
int ssx3_native_gameplay_close_course_input_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_gameplay_close_course_input(struct ssx3_native_gameplay_state *);
#endif
