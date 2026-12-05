#ifndef SSX3_NATIVE_SOUND_INHERITED_H
#define SSX3_NATIVE_SOUND_INHERITED_H
#include "native_sound_context.h"
#include "native_sound_clock.h"
#include "native_sound_loader.h"
#include "native_script_sound_effects.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_sound_streams;struct ssx3_sound_stream;struct ssx3_native_sound_context;
struct ssx3_sound_cancel_outcome;
struct ssx3_world_crowd_config;struct ssx3_world_crowd_cue;
struct ssx3_sound_midi_recipe {struct ssx3_world_crowd_config *source;const struct ssx3_world_crowd_cue *cue;int16_t bank,drum_bank;};
/* The real mode-two producer binds its retained native owner and ordinary C
 * methods. All three sound operations run with the shared audio actor held;
 * retain/release run on Source at actual monitor ownership transfers. */
struct ssx3_sound_group_monitor_ops {
 int (*live_locked)(void *,int32_t,int *);
 int (*set_volume_locked)(void *,int32_t,int32_t,int32_t *);
 int (*ramp_volume_locked)(void *,int32_t,int32_t,int32_t,int32_t *);
 int (*stop_locked)(void *,int32_t,int32_t *);
 int (*set_pan_locked)(void *,int32_t,int32_t,int32_t,int32_t *);
 int (*set_factor_locked)(void *,int32_t,int32_t,int32_t *);
 int (*pause_locked)(void *,int32_t,int,int32_t *);
 int (*retain)(void *);void (*release)(void *);
};
struct ssx3_sound_group_monitor_binding {const struct ssx3_sound_group_monitor_ops *ops;void *receiver;struct ssx3_sound_midi_recipe recipe;};
struct ssx3_sound_monitor_outcome {int matched,changed,backend_completed,pending_io,pending_audio;int32_t game_result;int native_error,consumed_error;};
/* FEDA0 owns these 64 bank-monitor instances. Only the fields initialized by
 * FE870 are admitted until their live playback methods are reconstructed. */
struct ssx3_sound_bank_monitor {
 int32_t mode,notification_state;
 uint8_t enabled;
 float sentinel_threshold;
 float previous_distance;
 uint32_t center_scale;
 int32_t handle,floor_value,last_volume,bank_slot,instrument;
 int retirement_error,reset_error;
 int32_t pending_volume;
 uint8_t pending_volume_valid;
 int32_t pending_pan,pending_secondary,pending_factor;
 uint8_t pan_pending,factor_pending;
 uint8_t close_on_end,external_volume,two_player_pan;
 int32_t volume,viewport,vanish,radius,map_to_max_volume,two_player_side;
 float *volume_control;
 struct ssx3_sound_context_attachment *attachment;
 struct ssx3_sound_subject subject;
 struct ssx3_sound_context_attachment attachment_storage;
 struct ssx3_sound_attachment_owner *attachment_owner;
 struct ssx3_sound_group_monitor_binding group;
 struct ssx3_sound_midi_recipe midi_recipe;
 uint8_t fade_forces_close,fade_pending,reset_pending,fade_close,retire_pending_audio,retire_pending_io;
 int32_t fade_ticks,fade_target,fade_requested_target;
 uint32_t fade_seconds_bits;
 struct ssx3_sound_delay delay;
 struct ssx3_sound_monitor_callback frame_control;
 struct ssx3_sound_stream *stream;
 char sample_name[64];int32_t sample_offset;
};
struct ssx3_sound_inherited;
struct ssx3_sound_callback_reset {
 struct ssx3_sound_inherited *owner;
 ssx3_sound_monitor_method invoke;
 unsigned cursor,active,running;
 int first_error,matched,changed;
};
struct ssx3_sound_bank_stop {
 struct ssx3_sound_inherited *owner;
 int32_t bank;
 unsigned cursor,active,running;
 int first_error;
};
struct ssx3_sound_inherited_publication {
 struct ssx3_sound_loader *loader;
 struct ssx3_sound_clock_publication clock;
 struct ssx3_sound_inherited *effects_owner;
};
struct ssx3_sound_inherited {
 struct ssx3_native_sound_context *owner;
 unsigned close_active,close_running,close_stage,close_monitor,monitor_scan_borrowers;size_t close_effect;int close_error,close_operation_error;
 struct ssx3_sound_loader loader;
 struct ssx3_sound_context context;
 struct ssx3_sound_clock clock;
 struct ssx3_sound_bank_monitor *monitors;
 struct ssx3_script_sound_effects effects;
 struct ssx3_sound_inherited_publication *publication;
 unsigned loader_published,context_started,clock_published,effects_published;
 uint32_t monitor_depth;
 unsigned pause_scan,pause_step,pause_direction,pause_active,pause_pending,monitors_paused,pause_cancel_step,pause_cancel_cell_step,pause_cancel_running,pause_cancel_pending;int pause_error,pause_cancel_error,pause_cancel_operation_error;
 uint8_t monitor_flags[2];
 uint8_t monitor_update_active,monitor_update_executing,monitor_callback_done;
 uint8_t monitor_update_aborted;
 struct ssx3_sound_monitor_callback monitor_callback;
 unsigned monitor_update_cursor;
 float monitor_elapsed;
 uint8_t spatial_phase;uint16_t spatial_pan,spatial_tilt;
 float spatial_distance;int32_t spatial_factor,spatial_volume;
 struct ssx3_audio_event_retained spatial_partial;
 int spatial_error;uint8_t spatial_context_active;
 struct ssx3_sound_bank_monitor *spatial_monitor;
};
/* FDAE0/FEDA0 construction. High-level 10B940 must perform its remaining
 * real derived constructors before publishing itself. Partial ownership is
 * retained on errors. The enclosing high-level allocation is source-zeroed. */
int ssx3_sound_inherited_construct(struct ssx3_sound_inherited *,struct ssx3_sound_inherited_publication *,struct ssx3_script_sound_registry *,struct ssx3_audio_voice_pool *,struct ssx3_audio_bank_notifications *,size_t effect_count);
int ssx3_sound_inherited_close(struct ssx3_sound_inherited *);
int ssx3_sound_inherited_close_continue(struct ssx3_sound_inherited *,struct ssx3_sound_cancel_outcome *);
/* FF260/FF2D0/FE3F0: physical cell lookup precedes the native target
 * operation. Outcome preserves real committed flag/backend mutation on error. */
int ssx3_sound_inherited_fade_monitor(struct ssx3_sound_inherited *,int32_t mode,int32_t handle,
 float seconds,int32_t target,int close_on_end,struct ssx3_sound_monitor_outcome *);
/* FF2D0: zero seconds resets the cell after FE390's 25-tick lower fade;
 * every other duration (including unordered) invokes FE3F0(-1,true). */
int ssx3_sound_inherited_stop_monitor(struct ssx3_sound_inherited *,int32_t mode,int32_t handle,
 float seconds,struct ssx3_sound_monitor_outcome *);
/*FF1C0 matches the converted member method, across its real native receivers.
 * backend_completed means the whole scan consumed its matched monitors even
 * if a subsequent native unlock reported an error. */
int ssx3_sound_inherited_reset_callback_continue(struct ssx3_sound_inherited *,
 ssx3_sound_monitor_method,struct ssx3_sound_callback_reset *,struct ssx3_sound_monitor_outcome *);
int ssx3_sound_inherited_handoff_callback_error(struct ssx3_sound_inherited *,struct ssx3_sound_callback_reset *,int *);
int ssx3_sound_inherited_handoff_stop_error(struct ssx3_sound_inherited *,int32_t,int32_t,int *);
/*FE0A0/FE130 operate on a monitor borrowed from this actual Source owner. */
int ssx3_sound_monitor_set_pan(struct ssx3_sound_inherited *,struct ssx3_sound_bank_monitor *,int32_t,int32_t);
int ssx3_sound_monitor_set_factor(struct ssx3_sound_inherited *,struct ssx3_sound_bank_monitor *,int32_t);
/*FF260 returns a synchronous Source borrow. A genuine miss is success/NULL;
 * native retirement/ownership errors are returned separately. */
int ssx3_sound_inherited_find_monitor(struct ssx3_sound_inherited *,int32_t mode,int32_t handle,
 struct ssx3_sound_bank_monitor **);
/*FE8B0 uses this exact Source-borrowed cell, including negative handles. */
int ssx3_sound_monitor_reset(struct ssx3_sound_inherited *,struct ssx3_sound_bank_monitor *,struct ssx3_sound_monitor_outcome *);
int ssx3_sound_inherited_stop_player_subject(struct ssx3_sound_inherited *,struct ssx3_player *,unsigned *cursor,int *pending_error);
int ssx3_sound_monitor_open_group(struct ssx3_sound_inherited *,int32_t,
 const struct ssx3_sound_group_monitor_binding *,int32_t volume,struct ssx3_sound_bank_monitor **);
int ssx3_sound_monitor_open_stream(struct ssx3_sound_inherited *,struct ssx3_sound_streams *,size_t,int32_t,const char *,int32_t,struct ssx3_sound_bank_monitor **);
/* FEF30 receives FF870/1024E0's saved pre-scaling volume explicitly. */
int ssx3_sound_monitor_open_effect_context(struct ssx3_sound_inherited *,struct ssx3_sound_context *,int32_t,int32_t,int32_t,int32_t,struct ssx3_sound_bank_monitor **);
int ssx3_sound_monitor_open_effect(struct ssx3_sound_inherited *,int32_t,int32_t,int32_t,int32_t volume,struct ssx3_sound_bank_monitor **);
int ssx3_sound_monitor_update_range(struct ssx3_sound_inherited *,struct ssx3_sound_bank_monitor *,float distance,int *in_range);
int ssx3_sound_inherited_update_monitors(struct ssx3_sound_inherited *,float);
/* FF320: source-order scan of every live monitor using this bank. */
int ssx3_sound_inherited_stop_bank_continue(struct ssx3_sound_inherited *,int32_t,struct ssx3_sound_bank_stop *,int *);
int ssx3_sound_inherited_fade_bank(struct ssx3_sound_inherited *,int32_t,float,unsigned *);
int ssx3_sound_inherited_stop_effect_monitor(struct ssx3_sound_inherited *,int32_t);
int ssx3_sound_inherited_pause_scan_continue(struct ssx3_sound_inherited *,int,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_inherited_pause_scan(struct ssx3_sound_inherited *,int,int *);
int ssx3_sound_inherited_pause_cancel(struct ssx3_sound_inherited *,int *);
int ssx3_sound_inherited_pause_cancel_continue(struct ssx3_sound_inherited *,struct ssx3_sound_cancel_outcome *);
#endif
