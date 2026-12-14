#ifndef SSX3_NATIVE_SCRIPT_COURSE_H
#define SSX3_NATIVE_SCRIPT_COURSE_H
#include "services/io/async_file_load.h"
#include <stddef.h>
#include <stdint.h>
#include "services/process/runtime_cancel.h"
struct ssx3_native_script_runtime;
struct ssx3_script_close_outcome;
struct ssx3_sound_cancel_outcome;
struct ssx3_animation_assets;
struct ssx3_script_sound_resources;
/* F9770/F8020 channel fields reached by FAB60. The queue is represented by
 * native cursors; nonempty channels need the real F9C70 task teardown. */
struct ssx3_script_channel_item { int32_t filter_group,task,control,handle,roles[3]; };
struct ssx3_script_channel {
 struct ssx3_native_script_runtime *owner;
 struct ssx3_script_channel_item queue[5];
 uint32_t queue_read,queue_write;
 uint8_t queue_full,enabled,playing,flag_a,flag_b; /* A9 resume, A8 pause, AA transition. */
 int32_t state,current,field_ac,field_b0,field_b4,field_b8,field_bc,field_c0;
 unsigned activation_stage,activation_next_start,activation_drop_count;
 /* Native partial-operation cursors; these are not Source readiness. */
 unsigned start_stage,start_pending,cancel_stage,advance_stage,pause_stage;
 uint8_t start_fade,start_dispatch,pause_on;
 int32_t advance_count;
 int start_error;
 unsigned cancel_all_active,cancel_all_running,cancel_running,drop_active,drop_running,drop_requested,drop_remaining;
 const void *cancel_all_owner,*cancel_owner;
 int cancel_operation_error,cancel_cleanup_error,cancel_all_operation_error,cancel_all_cleanup_error,drop_operation_error,drop_cleanup_error;
};
struct ssx3_script_filter_record { int32_t script; int16_t mask[21]; };
struct ssx3_script_filter_group { size_t count; struct ssx3_script_filter_record *records; };
struct ssx3_script_course {
 struct ssx3_native_async_file_load *filter_operation;
 struct ssx3_script_filter_group *groups;
 size_t group_count;
 unsigned char *filter_bytes; size_t filter_size;
 char section[16];
 uint16_t archive_finishing;
 char filter_path[96];
 /* Native partial-operation cursor: cancellation, old close, filter start,
  * archive start. Not the Source phase or a completion signal. */
 unsigned entry_stage,channels_constructed,phase_end_pending,phase_end_waiting,phase_end_cleanup_call;int32_t phase_end_index;int phase_end_abort_error,phase_end_operation_error,phase_end_cleanup_error;
 unsigned movie_prepare_active,movie_prepare_channel,movie_retire_stage;int32_t movie_prepare_group;int movie_prepare_error,movie_retire_error,movie_retire_cleanup_error;
 struct ssx3_script_channel channels[4]; /* +540 pair, then +618 pair */
 struct ssx3_animation_assets *animations;
 struct ssx3_script_sound_resources *sounds;
 int32_t *source_key;
 int close_error,close_operation_error,entry_error;
 unsigned filter_close_stage;
 unsigned filter_joined,pump_active,retiring,closing; /* actor operation loans */
 struct ssx3_runtime_cancel frame_cancel,pause_cancel[2];
 int frame_error; /* A failed real frame may be cancelled, never replayed. */
};
/* Bind the original start-services archive publication owners. */
int ssx3_script_course_bind(struct ssx3_native_script_runtime *,struct ssx3_animation_assets *,struct ssx3_script_sound_resources *,int32_t *);
/* Channel suboperation of F9DE0, at CC9F7; the enclosing F9DE0 has more work. */
int ssx3_script_course_construct_channels(struct ssx3_native_script_runtime *);
/* FB530 -> FB0B0 idle-channel cancellation prefix, after phase loans retire. */
int ssx3_script_course_retire_channels(struct ssx3_native_script_runtime *);
int ssx3_script_course_reset_gameplay_channel(struct ssx3_native_script_runtime *,unsigned);
int ssx3_script_course_reset_gameplay_channel_continue(struct ssx3_native_script_runtime *,unsigned,struct ssx3_sound_cancel_outcome *);
int ssx3_script_course_reset_gameplay_channel_owned_continue(struct ssx3_native_script_runtime *,unsigned,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_script_course_reset_gameplay_channel_join_owned_continue(struct ssx3_native_script_runtime *,unsigned,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_script_course_cancel_channel_continue(struct ssx3_native_script_runtime *,unsigned,struct ssx3_sound_cancel_outcome *);
int ssx3_script_course_cancel_channel_owned_continue(struct ssx3_native_script_runtime *,unsigned,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_script_course_cancel_channel_join_owned_continue(struct ssx3_native_script_runtime *,unsigned,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_script_course_cancel_channel(struct ssx3_native_script_runtime *,unsigned);
int ssx3_script_course_enqueue_restart(struct ssx3_native_script_runtime *,int);
int ssx3_script_course_enqueue_transport(struct ssx3_native_script_runtime *,int32_t);
int ssx3_script_course_queued_group(struct ssx3_native_script_runtime *,unsigned,unsigned,int32_t *);
int ssx3_script_course_enqueue_session(struct ssx3_native_script_runtime *,int32_t);
/* FB760(0)/FB440, including real filter selection and context prefetch. */
struct ssx3_script_selection_services;
int ssx3_script_course_activate(struct ssx3_native_script_runtime *,unsigned,const struct ssx3_script_selection_services *);
int ssx3_script_course_activate_live(struct ssx3_native_script_runtime *,unsigned,const struct ssx3_script_selection_services *);
struct ssx3_player_effect_process;
/* FA1A0 with F97E0 state0, preserving real phase and course-auto writes. */
int ssx3_script_course_play_idle(struct ssx3_native_script_runtime *,struct ssx3_player_effect_process *,unsigned);
/* D4CF0 from FAC90(0) through F8B40; caller must have completed EE890.
 * Repeat only after a returned native failure; retained stages prevent replay. */
int ssx3_script_course_entry(struct ssx3_native_script_runtime *,const char *section,struct ssx3_native_file_result *,int *);
/* F8A10 / FA170, using the actual outstanding requests. FA170 may pump and
 * publish completed archives; it does not report channel execution readiness. */
int ssx3_script_course_publish_frame(struct ssx3_native_script_runtime *,struct ssx3_native_file_result *,int *);
int ssx3_script_course_ready(struct ssx3_native_script_runtime *,int *,struct ssx3_native_file_result *,int *);
/* FA2C0: pump real outstanding publications, then query a channel. State 1
 * needs F8390's pending-context owner and is not yet admitted. */
int ssx3_script_course_source_state(struct ssx3_native_script_runtime *,unsigned,int32_t *);
int ssx3_script_course_end_phase(struct ssx3_native_script_runtime *);
int ssx3_script_course_channel_state(struct ssx3_native_script_runtime *,unsigned,int32_t *,struct ssx3_native_file_result *,int *);
/* F8C30, leaves channels intact. May be retried on native failure. */
int ssx3_script_course_close_continue(struct ssx3_native_script_runtime *,struct ssx3_native_file_result *,struct ssx3_script_close_outcome *);
int ssx3_script_course_close(struct ssx3_native_script_runtime *,struct ssx3_native_file_result *,int *);
/* F76D0/F7700 and F8D10 on the actual Script process. The caller is
 * serialized with channel updates; phase and gate are process-owned. */
int ssx3_script_course_set_input_gate(struct ssx3_native_script_runtime *,int32_t);
int ssx3_script_course_input_ready(struct ssx3_native_script_runtime *,int *);
struct ssx3_native_script_task;
int ssx3_script_course_task_selected(struct ssx3_native_script_runtime *,const struct ssx3_native_script_task *);
int ssx3_script_course_task_callback(struct ssx3_native_script_runtime *,struct ssx3_native_script_task *,int);
/* FA1A0 and FC0C0, with actual GameModule, input, view and Sound owners. */
int ssx3_script_course_play(struct ssx3_native_script_runtime *,unsigned,int,int,const struct ssx3_script_selection_services *);
int ssx3_script_course_play_attempt(struct ssx3_native_script_runtime *,unsigned,int,int,const struct ssx3_script_selection_services *,int *);
int ssx3_script_course_frame(struct ssx3_native_script_runtime *,const struct ssx3_script_selection_services *);
/* FC260, retaining the actual selected channel and its nested pause owner. */
int ssx3_script_course_pause(struct ssx3_native_script_runtime *,unsigned,int,int);
/* D44E0 state-zero continuation. This operation is owned by its actual
 * serialized caller, which retains Script, GameModule and services until
 * complete or until retry of a native error. No owner is synthesized.
 * Zero the operation before each distinct D44E0 poll; complete with entered=0
 * is a real waiting gate and must be polled again on the next owner frame. */
struct ssx3_native_gameplay_state;
struct ssx3_script_ass1_producer {unsigned stage,complete,entered,kind_already_accessed;
 struct ssx3_native_gameplay_state *game;struct ssx3_native_script_runtime *script;};
int ssx3_script_course_result_producer(struct ssx3_native_gameplay_state *,
 struct ssx3_native_script_runtime *,struct ssx3_script_ass1_producer *);
/* F7730 and FC290, bounded to FC290's empty-queue arm. */
int ssx3_script_course_transition_busy(struct ssx3_native_script_runtime *,int *);
int ssx3_script_course_transition_advance_empty(struct ssx3_native_script_runtime *);
struct ssx3_script_transition_advance {unsigned stage,remaining;int32_t target,old_state,old_ac;int error;};
int ssx3_script_course_transition_advance(struct ssx3_native_script_runtime *,const struct ssx3_script_selection_services *,struct ssx3_script_transition_advance *);
struct ssx3_script_transition_operation {unsigned stage,aborting,append_stage,renderer_written,pending,cancel_owned;int error,cleanup_error,first,second;int32_t selected;struct ssx3_native_gameplay_state *game;struct ssx3_native_script_runtime *script;};
int ssx3_script_course_transport_queue(struct ssx3_native_gameplay_state *,struct ssx3_native_script_runtime *,struct ssx3_script_transition_operation *,int32_t,int *);
enum ssx3_script_career_queue_kind {SSX3_SCRIPT_CAREER_INTRO,SSX3_SCRIPT_CAREER_MOVIE,SSX3_SCRIPT_CAREER_TRANSPORT};
int ssx3_script_course_career_queue(struct ssx3_native_gameplay_state *,struct ssx3_native_script_runtime *,struct ssx3_script_transition_operation *,int32_t,enum ssx3_script_career_queue_kind,int *);
int ssx3_script_course_transition_begin(struct ssx3_native_gameplay_state *,struct ssx3_native_script_runtime *,struct ssx3_script_transition_operation *,int,int,int *);
int ssx3_script_course_transition_abort_continue(struct ssx3_script_transition_operation *,struct ssx3_sound_cancel_outcome *);
int ssx3_script_course_transition_abort(struct ssx3_script_transition_operation *,int *);
int ssx3_script_course_frame_abort_continue(struct ssx3_native_script_runtime *,struct ssx3_sound_cancel_outcome *);
int ssx3_script_course_end_phase_abort_continue(struct ssx3_native_script_runtime *,struct ssx3_sound_cancel_outcome *);
int ssx3_script_course_pause_abort_continue(struct ssx3_native_script_runtime *,unsigned,struct ssx3_sound_cancel_outcome *);
int ssx3_script_course_wscript_command(struct ssx3_native_gameplay_state *,int32_t,int32_t);
#endif
