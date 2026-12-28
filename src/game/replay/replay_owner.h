#ifndef SSX3_NATIVE_REPLAY_OWNER_H
#define SSX3_NATIVE_REPLAY_OWNER_H
#include "audio/process/sound_cancel_outcome.h"
#include "replay/replay_input_history.h"
#include "replay/replay_timing.h"
#include "replay/replay_frames.h"
#include "services/modes/game_result.h"
#include <stddef.h>
#include <stdint.h>

/* EF210's real Replay owner. Human input channels belong here, not to a
 * frontend actor or an unrelated process-wide stand-in. Frame/control codecs
 * are separate consumers; constructing Replay does not execute their modes. */
struct ssx3_replay_file_capture;struct ssx3_replay_file_image;struct ssx3_native_replay_seek;struct ssx3_native_replay_saved_restore;struct ssx3_native_replay_timeline;struct ssx3_native_gameplay_state;
typedef void (*ssx3_replay_timeline_observer)(void *,struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *,unsigned);
struct ssx3_replay_statistic {int32_t index;struct ssx3_game_result value;struct ssx3_replay_frame *frame;};
struct ssx3_native_replay {
 int32_t state; /* EE370; actual EF210 construction selects15. */
 int32_t recording_previous_state,recording_mode; /* +04/+10, EE890 */
 int32_t recording_load_error;unsigned recording_load_attempted,recording_initialized;
 uint32_t reset_1c,reset_24,reset_3a8,reset_3c4,reset_3c8;
 struct ssx3_replay_frame *saved_frame;
 struct ssx3_replay_timed_return *timed_return;
 struct ssx3_replay_file_capture *file_capture;struct ssx3_replay_file_image *file_image;int file_publish_error;unsigned file_publish_wait;
 struct ssx3_native_replay_saved_restore *saved_restore;struct ssx3_native_replay_seek *seek;
 uint32_t reset_480,reset_608,reset_610,reset_614,reset_618;
 struct ssx3_replay_timed_state *timed_position;
 struct ssx3_replay_frame *timed_request;
 struct ssx3_replay_frame *selected_frame;struct ssx3_native_replay_timeline *timeline;
 ssx3_replay_timeline_observer timeline_observer;void *timeline_observer_context;
 uint32_t reset_61c_660[18]; /* EE890 skips index14 / +654 */
 uint8_t reset_20,reset_60f,frame_flag_600,control_exit_pending;
 struct ssx3_replay_frames frames;
 struct ssx3_replay_frame *recording_pending,*recording_recycle_cursor;
 int recording_frame_error;int32_t recording_keyframe_interval;
 struct ssx3_replay_input_history input;
 struct ssx3_replay_timing_stream physical_inputs;
 const struct ssx3_player_domain_timing *physical_writer;
 uint64_t physical_generation,resume_epoch;
 uint32_t resume_tick;
 uint8_t input_gate_601,input_gate_602,input_capacity_stop; /* Actual F0060 recording gates. */
 int32_t input_stop_delay; /* EFF60/ EFEF0 write180 at capacity stop. */
 /*EF210's two actual ED140 snapshots, with native frame loans. */
 struct ssx3_replay_statistic statistics[2];
 struct ssx3_replay_event_stage *events;
 uint8_t statistics_gate_60c,statistics_gate_60d,statistics_request_60e;
 int32_t statistics_limit; /* Source+0C, actual producer remains separate. */
 int32_t highlight_score,highlight_cost; /*Source470/478 baseline. */
 struct ssx3_replay_frame *highlight_active; /*Source3D0. */
 uint32_t checkpoint_mask[2]; /* EEF60, participants from EEF00. */
 unsigned player_borrowers;
 unsigned constructed;
};
struct ssx3_player_manager;
struct ssx3_native_gameplay_state;
struct ssx3_native_replay_stop_outcome {unsigned consumed,pending,retained;};
int ssx3_native_replay_stop_continue(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,const void *,struct ssx3_native_replay_stop_outcome *);
int ssx3_native_replay_stop_abort_continue(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_replay_stop(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,int *);
/* CCD60 -> EF2A0: allocate the real ten recording frames, then EE890. */
int ssx3_native_replay_initialize_recording(struct ssx3_native_replay *,int32_t human_count);
/* EE890 / EEA70 bounded to empty frame users and actual live input channels. */
int ssx3_native_replay_reset_challenge_recording(struct ssx3_native_gameplay_state *);
int ssx3_native_replay_reset_course_recording(struct ssx3_native_gameplay_state *);
int ssx3_native_replay_reset_recording(struct ssx3_native_replay *,int32_t human_count);
int ssx3_native_replay_human_channel(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,unsigned,struct ssx3_replay_input_channel **);
int ssx3_native_replay_record_entry(struct ssx3_native_replay *,int32_t,int);
int ssx3_native_replay_start_recording(struct ssx3_native_replay *);
/*EE9B1..EE9E6 statistics substep, distinct from the full recording reset.
 * Active frame loans must first be released by the real retirement owner. */
int ssx3_native_replay_reset_statistics(struct ssx3_native_replay *);
/*EF890 ->EEF00/EEFE0/ED140: capture once per Human into the actual last
 * recorded frame. No frame creation, timeline advance, or state entry. */
int ssx3_native_replay_checkpoint(struct ssx3_native_replay *,const struct ssx3_player_manager *,int32_t selection,int32_t checkpoint);
int ssx3_native_replay_record_statistics(struct ssx3_native_replay *,const struct ssx3_player_manager *,
 int32_t selection,const struct ssx3_game_result *);
/*EF8F0/EF940: real result weighting, highlight retention and snapshot
 * release. No frame/state codec, timeline advance or state entry. */
int ssx3_native_replay_finish_statistics(struct ssx3_native_replay *,const struct ssx3_player_manager *,
 int32_t selection,const struct ssx3_game_result *,uint8_t successful,const float *grab_seconds);
/*EF990/EF170/EEED0: cancel one actual Human snapshot and highlight. */
int ssx3_native_replay_cancel_statistics(struct ssx3_native_replay *,const struct ssx3_player_manager *,int32_t selection);
/*ED180/EF190: remove only each snapshot's original frame bit and loan. */
void ssx3_native_replay_release_statistics(struct ssx3_native_replay *);
int ssx3_native_replay_finish_admit(const struct ssx3_native_gameplay_state *);
int ssx3_native_replay_record_advance(struct ssx3_native_gameplay_state *);
int ssx3_native_replay_record_stop(struct ssx3_native_gameplay_state *);
int ssx3_native_replay_record_finish(struct ssx3_native_gameplay_state *);
int ssx3_native_replay_record_begin(struct ssx3_native_replay *,uint64_t);
int ssx3_native_replay_frame_admit90(const struct ssx3_native_replay *);
int ssx3_native_replay_frame(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *);
int ssx3_native_replay_frame_abort(struct ssx3_native_replay *);
int ssx3_native_replay_construct(struct ssx3_native_replay *);
/* F0060 input-only state switch; does not enter, advance or complete Replay.
 * Keeps its original boolean distinct from native operation failures. */
int ssx3_native_replay_input(struct ssx3_native_replay *,struct ssx3_replay_input_channel *,
 struct ssx3_replay_input_record *,int *result);
struct ssx3_native_replay_input_outcome {int result;unsigned source_selected;};
int ssx3_native_replay_input_typed(struct ssx3_native_replay *,struct ssx3_replay_input_channel *,struct ssx3_replay_input_record *,struct ssx3_native_replay_input_outcome *);
int ssx3_native_replay_input_admit90(const struct ssx3_native_replay *,const struct ssx3_replay_input_channel *);
/* Replay must outlive each real Human, including an unpublished failed one. */
int ssx3_native_replay_acquire_player(struct ssx3_native_replay *);
int ssx3_native_replay_release_player(struct ssx3_native_replay *);
int ssx3_native_replay_close(struct ssx3_native_replay *);
int ssx3_native_replay_frame_abort_continue(struct ssx3_native_replay *,struct ssx3_sound_cancel_outcome *);
#endif
