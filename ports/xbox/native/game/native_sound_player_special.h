#ifndef SSX3_NATIVE_SOUND_PLAYER_SPECIAL_H
#define SSX3_NATIVE_SOUND_PLAYER_SPECIAL_H
#include "native_sound_cancel_outcome.h"
#include <stdint.h>
#include "native_audio_event.h"
struct ssx3_native_sound_context;
struct ssx3_player;struct ssx3_wscript_process;
int ssx3_sound_player_countdown_cue(struct ssx3_native_sound_context *);
struct ssx3_sound_context;
int ssx3_sound_effect_schedule_delays(struct ssx3_native_sound_context *,struct ssx3_sound_context *,int32_t,int32_t,int32_t,int32_t);
struct ssx3_sound_bank_monitor;
/* The one Sound-owned +55B8/+55BC pair. Zero-filled at actual Sound
 * allocation; the partial receipt owns a real monitor across native errors. */
struct ssx3_sound_player_special {
 int32_t handle,count;unsigned pending_stop,pending_end;
 struct ssx3_audio_event_retained launch_retained;
 struct ssx3_sound_bank_monitor *launch_monitor;
 int32_t launch_handle,launch_frame;
 struct ssx3_sound_cancel_outcome launch_cancel,reset_cancel;unsigned reset_active;
 int launch_error,retirement_error;unsigned launch_active,launch_frame_active,launch_started;
 int test_post_voice_error;
};
int ssx3_sound_player_special_begin(struct ssx3_native_sound_context *,struct ssx3_sound_player_special *,const struct ssx3_player *,int secondary);
int ssx3_sound_player_special_end(struct ssx3_native_sound_context *,struct ssx3_sound_player_special *,const struct ssx3_player *);
/*113770: real empty-reserve press, not a shared-loop reference increment. */
int ssx3_sound_player_special_empty(struct ssx3_native_sound_context *,struct ssx3_sound_player_special *,const struct ssx3_player *);
/*113D70: Sound-owned pitch reset only; no Replay gate or voice launch. */
int ssx3_sound_player_metric_gain(struct ssx3_native_sound_context *,const struct ssx3_player *);
/* 10A79A/11516C/116164: the real outer Sound reset/teardown calls this
 * after its earlier source-ordered operations, not at an arbitrary frame. */
int ssx3_sound_player_special_reset(struct ssx3_native_sound_context *,struct ssx3_sound_player_special *);
int ssx3_sound_player_special_reset_continue(struct ssx3_native_sound_context *,struct ssx3_sound_player_special *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_player_special_reset_attempt(struct ssx3_native_sound_context *,struct ssx3_sound_player_special *,int *completed);
int ssx3_player_script_clear_sound_state(struct ssx3_native_sound_context *,struct ssx3_sound_player_special *,struct ssx3_player *);
int ssx3_sound_player_recovery_cue(struct ssx3_native_sound_context *);
/* 113B15: Source rank-1 bank cue and its retained 111A30 record. */
int ssx3_sound_player_rank_cue(struct ssx3_native_sound_context *);
int ssx3_sound_player_rank_cue_abort(struct ssx3_native_sound_context *,int *completed);
/*114E90:844/846 gate, bank0/97, setting9, no Replay suppression. */
int ssx3_sound_player_wall_cue(struct ssx3_native_sound_context *,const struct ssx3_player *);
/*113A10: Replay gate, Player flags, bank0/108, setting9. */
int ssx3_sound_player_landing_input_cue(struct ssx3_native_sound_context *,const struct ssx3_player *);
/*114FA0/1150A0: bailout input's real per-Human pitch state and cues. */
int ssx3_sound_player_bailout_rate(struct ssx3_native_sound_context *,const struct ssx3_player *,float);
int ssx3_sound_player_bailout_rate_full(struct ssx3_native_sound_context *,const struct ssx3_player *);
/*113C40: real Player-view-gated bank-0 air-trick cue. */
int ssx3_sound_player_air_trick_cue(struct ssx3_native_sound_context *,const struct ssx3_player *);
/* 1148F9: real FF810 callback, 450 ms and bank-0 instrument 78.
 * consumed remains true when Source's schedule committed before an error. */
int ssx3_sound_race_clock_cue(struct ssx3_native_sound_context *,int *consumed);
/* 113590: schedules the same FF810 callback with an authenticated payload. */
int ssx3_sound_player_peer_deferred(struct ssx3_native_sound_context *,const struct ssx3_player *);
int ssx3_sound_player_metric_chain(struct ssx3_native_sound_context *,const struct ssx3_player *,int32_t);
int ssx3_sound_player_metric_special_begin(struct ssx3_native_sound_context *,const struct ssx3_player *);
int ssx3_sound_player_metric_special_end(struct ssx3_native_sound_context *,const struct ssx3_player *);
int ssx3_sound_player_metric_unlocked(struct ssx3_native_sound_context *,struct ssx3_player *);
int ssx3_sound_delayed_cue_abort_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_delayed_cue_abort(struct ssx3_native_sound_context *,int *);
int ssx3_sound_player_meter_schedule(struct ssx3_native_sound_context *,unsigned,int *);
struct ssx3_sound_clock_entry;
struct ssx3_sound_clock_callback_result ssx3_sound_player_pitched_cue(void *,struct ssx3_sound_clock_entry *);
struct ssx3_sound_clock_callback_result ssx3_sound_player_delayed_cue(void *,struct ssx3_sound_clock_entry *);
/* 113940, with actual Replay and GameModule state owners. */
int ssx3_sound_player_metric_state_cue(struct ssx3_native_sound_context *,const struct ssx3_player *);
/* 1145B0(3), the State3 entry cue and optional current-sequence fade.
 * consumed is set once its real bank-0 cue has succeeded (also for the
 * Source Replay-suppressed return); on error the caller must not repeat a
 * consumed call. A failed partial cue is retained for cancel below. */
int ssx3_sound_state3_begin_cue(struct ssx3_native_sound_context *,int *consumed);
int ssx3_sound_state3_begin_cue_cancel(struct ssx3_native_sound_context *,int *completed);
/* 10FDD0 and the 1146A0 setting9 cue; same retained FF870 owner. */
int ssx3_sound_startgate_cue(struct ssx3_native_sound_context *,int instrument,int *consumed);
/* 1145B0 countdown parameter; consumed marks an accepted cue. */
int ssx3_sound_countdown_cue(struct ssx3_native_sound_context *,int32_t seconds,int *consumed);
int ssx3_sound_countdown_cue_owned_continue(struct ssx3_native_sound_context *,int32_t,const void *,int *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_challenge_prompt(struct ssx3_native_sound_context *,struct ssx3_wscript_process *);
int ssx3_sound_challenge_prompt_abort_continue(struct ssx3_native_sound_context *,struct ssx3_wscript_process *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_challenge_prompt_abort(struct ssx3_native_sound_context *,struct ssx3_wscript_process *,int *);
/* 114BA0 / 114D60: actual challenge loop, sequence, cue and speech. */
int ssx3_sound_challenge_begin(struct ssx3_native_sound_context *,struct ssx3_wscript_process *,int32_t identifier);
int ssx3_sound_challenge_complete(struct ssx3_native_sound_context *,struct ssx3_wscript_process *);
int ssx3_sound_challenge_abort(struct ssx3_native_sound_context *,struct ssx3_wscript_process *,int *completed);
struct ssx3_grid_object;
int ssx3_sound_challenge_object_cue(struct ssx3_native_sound_context *,struct ssx3_wscript_process *,struct ssx3_grid_object *,int32_t);
int ssx3_sound_challenge_object_cue_abort(struct ssx3_native_sound_context *,struct ssx3_wscript_process *,int *);
int ssx3_sound_player_rank_cue_abort_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_state3_begin_cue_cancel_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_challenge_abort_continue(struct ssx3_native_sound_context *,struct ssx3_wscript_process *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_challenge_object_cue_abort_continue(struct ssx3_native_sound_context *,struct ssx3_wscript_process *,struct ssx3_sound_cancel_outcome *);
#endif
