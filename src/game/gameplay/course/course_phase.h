#ifndef SSX3_NATIVE_GAMEPLAY_COURSE_PHASE_H
#define SSX3_NATIVE_GAMEPLAY_COURSE_PHASE_H
#include <stdint.h>
struct ssx3_sound_cancel_outcome;
#include "scripts/runtime/script_course.h"
#include "audio/speech/speech.h"
struct ssx3_native_gameplay_state;struct ssx3_native_script_runtime;
/* GameModule embedded D4CC0 object and native resumable entry cursor. */
struct ssx3_gameplay_course_phase {
 int32_t state; /* +10 phase state */
 int32_t state10_mode,state10_argument; /* shared object +04/+08 */
 unsigned state10_select_stage,state10_entry_stage,state10_exit_stage,state10_exit_step;int state10_entry_error;int32_t state10_category,state10_session;
 uint8_t special,transport_loan;uint32_t ticks;uint8_t flag_1c;
 unsigned state10_script_touched,state10_script_phase_owned,state10_script_play_pending;
 unsigned state10_wscript_pending;unsigned state10_speech_pending;struct ssx3_speech_reset_receipt state10_speech;
 unsigned entry_stage,leaving,update_stage,course_reset_kind;int32_t entry_session;int retirement_error,retirement_operation_error;
 int32_t participant_delta,participant_index,assignment_remaining;unsigned append_after_rebuild; /* retained D4E10 assignment loop */
 struct ssx3_script_transition_advance course_caller_advance;
 struct ssx3_script_transition_operation career_queue;
 unsigned career_music_owned,mode_start_owned,rebuild_pending,retire_pending;
 struct ssx3_native_script_runtime *script; /* real selected-phase loan */
};
void ssx3_gameplay_course_phase_construct(struct ssx3_gameplay_course_phase *);
/* Acquire before publishing the selected phase into the scheduler. */
int ssx3_gameplay_course_phase_acquire(struct ssx3_native_gameplay_state *,struct ssx3_gameplay_course_phase *);
int ssx3_gameplay_course_phase_enter(struct ssx3_native_gameplay_state *,struct ssx3_gameplay_course_phase *);
int ssx3_gameplay_course_phase_from_ride(const struct ssx3_native_gameplay_state *);
int ssx3_gameplay_course_phase_shutdown_channels_continue(struct ssx3_native_gameplay_state *,struct ssx3_gameplay_course_phase *,struct ssx3_sound_cancel_outcome *);
int ssx3_gameplay_course_phase_shutdown_channels(struct ssx3_native_gameplay_state *,struct ssx3_gameplay_course_phase *);
int ssx3_gameplay_course_phase_leave_continue(struct ssx3_native_gameplay_state *,struct ssx3_gameplay_course_phase *,struct ssx3_sound_cancel_outcome *);
int ssx3_gameplay_course_phase_leave(struct ssx3_native_gameplay_state *,struct ssx3_gameplay_course_phase *);
/* D4E10 with retained native effects and typed Player reconstruction/load.
 * Unjoined mode/Script branches refuse before their unsupported effects. */
int ssx3_gameplay_course_phase_update(struct ssx3_native_gameplay_state *,struct ssx3_gameplay_course_phase *);
/* D5230. Retains Source-visible writes and a native continuation until all
 * reached real owners have performed their effects. */
int ssx3_gameplay_course_state10_sound_abort_continue(struct ssx3_native_gameplay_state *,struct ssx3_gameplay_course_phase *,struct ssx3_sound_cancel_outcome *);
int ssx3_gameplay_course_state10_enter(struct ssx3_native_gameplay_state *,struct ssx3_gameplay_course_phase *);
int ssx3_gameplay_course_state10_update(struct ssx3_native_gameplay_state *,struct ssx3_gameplay_course_phase *);
int ssx3_gameplay_course_state10_exit(struct ssx3_native_gameplay_state *,struct ssx3_gameplay_course_phase *);
/* D40C0 reflects the real phase state. */
int ssx3_gameplay_course_phase_ready(const struct ssx3_gameplay_course_phase *,int *);
#endif
