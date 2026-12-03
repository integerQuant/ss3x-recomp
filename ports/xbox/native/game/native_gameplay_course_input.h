#ifndef SSX3_NATIVE_GAMEPLAY_COURSE_INPUT_H
#define SSX3_NATIVE_GAMEPLAY_COURSE_INPUT_H
#include <stdint.h>
struct ssx3_native_gameplay_state;struct ssx3_native_ui_controller;struct ssx3_course_input_controller;
int ssx3_native_gameplay_open_course_input(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_course_input_ready(const struct ssx3_native_gameplay_state *);
/* Source +70, initialized by EE1A0 and cleared by EDA70. */
int ssx3_native_gameplay_course_input_mode(const struct ssx3_native_gameplay_state *,int32_t *);
int ssx3_native_gameplay_course_input_playback_pending(struct ssx3_native_gameplay_state *,int *pending);
int ssx3_native_gameplay_course_input_playback_ready(struct ssx3_native_gameplay_state *,int32_t,int *ready);
int ssx3_native_gameplay_course_input_request_playback(struct ssx3_native_gameplay_state *,int32_t,int *accepted);
int ssx3_native_gameplay_course_input_publish_playback(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_course_input_reset(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_course_input_restart(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_course_input_stop_mode(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_course_input_stop_recording(struct ssx3_native_gameplay_state *);
/* ED960: actual challenge playback backing; execution/recording remains separate. */
int ssx3_native_gameplay_course_input_prepare_challenge(struct ssx3_native_gameplay_state *,const char *section);
int ssx3_native_gameplay_course_input_acquire_controller(struct ssx3_native_gameplay_state *,struct ssx3_course_input_controller **,struct ssx3_native_ui_controller **);
int ssx3_native_gameplay_course_input_controller_live(const struct ssx3_course_input_controller *);
int ssx3_native_gameplay_course_input_release_controller(struct ssx3_course_input_controller **);
int ssx3_native_gameplay_close_course_input(struct ssx3_native_gameplay_state *);
#endif
