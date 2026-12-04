#ifndef SSX3_NATIVE_SOUND_GAMEPLAY_BEGIN_TAIL_H
#define SSX3_NATIVE_SOUND_GAMEPLAY_BEGIN_TAIL_H
#include "native_sound_cancel_outcome.h"
struct ssx3_sound_bank_monitor;
#include "native_sound_context.h"
struct ssx3_native_sound_context;struct ssx3_native_gameplay_state;
struct ssx3_player;
/* Retire a pending native replacement before its Player or Sound owner.
 * A NULL Player selects any pending callback. Completed cleanup may still
 * return the original native failure. */
int ssx3_sound_gameplay_abort_monitor_continue(struct ssx3_native_sound_context *,struct ssx3_player *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_gameplay_abort_monitor(struct ssx3_native_sound_context *,struct ssx3_player *,int *completed);
/* 10F7F0 is the real RET8 monitor identity. */
struct ssx3_sound_monitor_callback_result ssx3_sound_gameplay_monitor_ret(void *,struct ssx3_sound_bank_monitor *,float);
/* 1151A0 normal mode3 listener, reused by 1158C0 and FF1C0. */
struct ssx3_sound_monitor_callback_result ssx3_sound_gameplay_ground_monitor(void *,struct ssx3_sound_bank_monitor *,float);
struct ssx3_sound_monitor_callback_result ssx3_sound_gameplay_surface_monitor(void *,struct ssx3_sound_bank_monitor *,float);
struct ssx3_sound_monitor_callback_result ssx3_sound_gameplay_edge_monitor(void *,struct ssx3_sound_bank_monitor *,float);
struct ssx3_sound_monitor_callback_result ssx3_sound_gameplay_mode_monitor(void *,struct ssx3_sound_bank_monitor *,float);
struct ssx3_sound_monitor_callback_result ssx3_sound_gameplay_loop_51(void *,struct ssx3_sound_bank_monitor *,float);
struct ssx3_sound_monitor_callback_result ssx3_sound_gameplay_loop_52(void *,struct ssx3_sound_bank_monitor *,float);
/* 116060: Source reset shared by startup and 10C2F0 retirement. A live
 * operation owns a Sound loan; EBUSY with a live cursor is retryable. */
int ssx3_sound_gameplay_reset_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_gameplay_reset(struct ssx3_native_sound_context *,int *completed);
int ssx3_sound_gameplay_reset_abort(struct ssx3_native_sound_context *,int *consumed);
/* 10C2C9: real retained 10CEE0 / 10A6D0 / 119400 continuation. */
int ssx3_sound_gameplay_begin_tail(struct ssx3_native_sound_context *,struct ssx3_native_gameplay_state *,int *completed);
int ssx3_sound_gameplay_begin_tail_abort(struct ssx3_native_sound_context *);
int ssx3_sound_gameplay_begin_tail_abort_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_gameplay_reset_abort_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
#endif
