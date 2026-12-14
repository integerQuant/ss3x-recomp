#ifndef SSX3_NATIVE_PLAYER_COURSE_TRIGGER_EVENT_H
#define SSX3_NATIVE_PLAYER_COURSE_TRIGGER_EVENT_H
struct ssx3_course_trigger_event;struct ssx3_player;struct ssx3_native_gameplay_state;
/* 6B700: actual event selection and retained view owner. */
int ssx3_course_trigger_event_dispatch(const struct ssx3_course_trigger_event *,const struct ssx3_player *,struct ssx3_native_gameplay_state *);
#endif
