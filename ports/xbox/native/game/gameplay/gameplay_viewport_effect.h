#ifndef SSX3_GAMEPLAY_VIEWPORT_EFFECT_H
#define SSX3_GAMEPLAY_VIEWPORT_EFFECT_H
struct ssx3_native_gameplay_state;
struct ssx3_renderer;
#include <stdint.h>
/* CCFF2 / 140550. The real renderer must have initialized its limit state. */
int ssx3_native_gameplay_open_viewport_effect(struct ssx3_native_gameplay_state *,struct ssx3_renderer *);
/* Read Source +0C for C49B0; 0=inactive, 1=target, 2=to saved, 3=to target. */
int ssx3_native_gameplay_viewport_state(const struct ssx3_native_gameplay_state *,int32_t *);
/* 1404E0 / 1404B0 / 140640, respectively. */
int ssx3_native_gameplay_viewport_capture(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_viewport_reset(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_viewport_enable(struct ssx3_native_gameplay_state *);
/* 1403E0 / 1405B0: transition to saved / target state over duration. */
int ssx3_native_gameplay_viewport_fade_out(struct ssx3_native_gameplay_state *,float);
int ssx3_native_gameplay_viewport_fade_in(struct ssx3_native_gameplay_state *,float);
/* 140470; nonzero pauses, zero unpauses. 140670 is the actual bucket3 frame. */
int ssx3_native_gameplay_viewport_pause(struct ssx3_native_gameplay_state *,int);
int ssx3_native_gameplay_viewport_frame(struct ssx3_native_gameplay_state *);
/* Registered UI children retain +64 through asynchronous retirement. */
int ssx3_native_gameplay_viewport_retain_child(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_viewport_release_child(struct ssx3_native_gameplay_state *);
/* 140590; Source separately resets at CC6C0 before bucket destruction. */
int ssx3_native_gameplay_close_viewport_effect(struct ssx3_native_gameplay_state *);
#endif
