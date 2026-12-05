#ifndef SSX3_NATIVE_SOUND_GAMEPLAY_FRAME_H
#define SSX3_NATIVE_SOUND_GAMEPLAY_FRAME_H
#include "native_sound_cancel_outcome.h"
struct ssx3_native_sound_context;
struct ssx3_sound_monitor_outcome;
int ssx3_sound_contact_monitor_start(struct ssx3_native_sound_context *,int *);
int ssx3_sound_contact_monitor_stop(struct ssx3_native_sound_context *,int *);
int ssx3_sound_contact_monitor_abort_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_contact_monitor_abort(struct ssx3_native_sound_context *,int *);
/* 10D590 Source gameplay frame, with the real manager, Replay and contact
 * Physics state; effectful subpaths remain admitted only when backed. */
int ssx3_native_sound_gameplay_frame(struct ssx3_native_sound_context *);
/* Ordered 10BEB0 gameplay prefix; unsupported suffix refuses explicitly. */
int ssx3_native_sound_gameplay_ordered_prefix(struct ssx3_native_sound_context *);
/* 10CC90: store the real Sound +5E10 timer, consumed by 10D590. */
int ssx3_native_sound_gameplay_set_countdown(struct ssx3_native_sound_context *,int);
/* 10FAF0 and native partial-launch cleanup, used by real retirement. */
int ssx3_sound_surface_stop(struct ssx3_native_sound_context *,float);
int ssx3_sound_surface_stop_continue(struct ssx3_native_sound_context *,float,struct ssx3_sound_monitor_outcome *);
int ssx3_sound_surface_abort(struct ssx3_native_sound_context *,int *);
int ssx3_sound_low_pause(struct ssx3_native_sound_context *,int,int *);
int ssx3_sound_low_pause_abort_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_low_pause_abort(struct ssx3_native_sound_context *,int *);
int ssx3_sound_gameplay_pause_abort_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_gameplay_pause(struct ssx3_native_sound_context *,int,int *);
int ssx3_sound_low_pause_owned_continue(struct ssx3_native_sound_context *,const void *,int,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_low_pause_owned_abort_continue(struct ssx3_native_sound_context *,const void *,struct ssx3_sound_cancel_outcome *);
#endif
