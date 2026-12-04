#ifndef SSX3_NATIVE_GAMEPLAY_STATE_TRANSITION_H
#define SSX3_NATIVE_GAMEPLAY_STATE_TRANSITION_H
#include <stdint.h>
struct ssx3_native_gameplay_state;
struct ssx3_sound_cancel_outcome;
/* CB080/CAC90: bounded state-4 request. Other state callbacks and the
 * enclosing state update remain guarded until their real owners are joined. */
int ssx3_gameplay_state_request_four(struct ssx3_native_gameplay_state *,int32_t argument);
/* Native fatal unwind of a retained State3-to-State4 layout continuation. */
int ssx3_gameplay_state_abort_four_from_three(struct ssx3_native_gameplay_state *);
/* CB080 with a zero dispatch byte: publish the actual pending request only. */
int ssx3_gameplay_state_request_deferred(struct ssx3_native_gameplay_state *,int32_t state,int32_t argument);
/* DFD50: actual state-11 entry, kind0 snapshot transfer and phase10 request.
 * Native errors retain each completed effect; pending phases are never completed
 * by a Course request or by the readiness query. */
int ssx3_native_gameplay_course_transition_entry(struct ssx3_native_gameplay_state *,int32_t course);
int ssx3_gameplay_state_abort_course_transport(struct ssx3_native_gameplay_state *,int *completed);
/* DF690/C9E30 reads the actual pending/selected phase owner. */
int ssx3_native_gameplay_course_transition_ready(struct ssx3_native_gameplay_state *,int *ready);
/* E0140's CB080(10,0,0), after the Course-owned palette selection. */
int ssx3_native_gameplay_course_transition_finish(struct ssx3_native_gameplay_state *,int notify);
/* CAC90 phase10 selection/entry suboperation. The preceding state update and
 * D4E10 phase update remain separate, unaccepted frame operations. */
int ssx3_gameplay_state_request_course_phase(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_enter_course_phase(struct ssx3_native_gameplay_state *);
/* C9DE0 selects D4090 retirement of the actual retained phase child. */
int ssx3_gameplay_state_cancel_course_phase(struct ssx3_native_gameplay_state *);
/* Bounded CAC90 states11,10,1 through real phase/streaming/entry callbacks.
 * Unsupported phases, active Script domains and state2 selection refuse. */
int ssx3_gameplay_state_step_course_transition(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_scheduler_frame(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_one_abort(struct ssx3_native_gameplay_state *,int *);
int ssx3_gameplay_state_entry_abort(struct ssx3_native_gameplay_state *,int *);
int ssx3_gameplay_input_gate_ready(struct ssx3_native_gameplay_state *,int *);
int ssx3_gameplay_input_gate_consume(struct ssx3_native_gameplay_state *,int *);
/* CAC90 pending10 selection; the D4CC0 Script phase loan transfers to the
 * same selected state object and is retained through partial D5230 entry. */
int ssx3_gameplay_state_enter_ten(struct ssx3_native_gameplay_state *);
/* D53F0 and D5440 component calls; pending main-state admission is separate. */
int ssx3_gameplay_state_update_ten(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_exit_ten(struct ssx3_native_gameplay_state *);
/* CAC90 state10 to state1, with D47E0 argument zero. */
int ssx3_gameplay_state_request_thirteen_immediate(struct ssx3_native_gameplay_state *,int *);
int ssx3_gameplay_state_restart_request_owned_continue(struct ssx3_native_gameplay_state *,const void *,unsigned,int32_t,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_gameplay_state_restart_request_abort_owned_continue(struct ssx3_native_gameplay_state *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_gameplay_state_abort_pause_transition(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_abort_thirteen(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_exit_fifteen(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_enter_fourteen(struct ssx3_native_gameplay_state *,int32_t,int *);
int ssx3_gameplay_state_update_fourteen(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_exit_fourteen(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_abort_fourteen(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_course_restart(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_course_restart_owned_continue(struct ssx3_native_gameplay_state *,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_gameplay_course_restart_ack_owned(struct ssx3_native_gameplay_state *,const void *);
int ssx3_gameplay_course_restart_abort_owned_continue(struct ssx3_native_gameplay_state *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_gameplay_course_restart_abort(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_request_one_immediate(struct ssx3_native_gameplay_state *,int32_t,int *completed);
int ssx3_gameplay_course_restart_finish_sound(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_course_restart_finish_sound_owned_continue(struct ssx3_native_gameplay_state *,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_gameplay_state_enter_one(struct ssx3_native_gameplay_state *);
/* Actual state1 exit / state2 entry, current-state update, and Source exit. */
int ssx3_gameplay_state_enter_two(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_update_two(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_signal_current_ready(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_exit_two(struct ssx3_native_gameplay_state *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_state_exit_two_owned_continue(struct ssx3_native_gameplay_state *,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_gameplay_state_exit_two_owned_abort_continue(struct ssx3_native_gameplay_state *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_gameplay_state_retire_two(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_abort_two(struct ssx3_native_gameplay_state *);
/* CAC90 selects pending3 after D42E0; D65B0 retains a resumable entry. */
int ssx3_gameplay_state_enter_three(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_abort_three(struct ssx3_native_gameplay_state *);
/* D4B50 component; never advances Manager or the enclosing frame. */
int ssx3_gameplay_state_update_three(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_abort_three_update(struct ssx3_native_gameplay_state *);
/* D62A0, bounded to the idle Script/session1 domain. */
int ssx3_gameplay_state_update_one(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_abort_six(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_exit_one_for_target(struct ssx3_native_gameplay_state *g,int target);
int ssx3_gameplay_state_enter_fifteen(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_update_fifteen(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_abort_fifteen(struct ssx3_native_gameplay_state *,int *);
int ssx3_gameplay_state_enter_sixteen(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_exit_sixteen(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_state_abort_sixteen(struct ssx3_native_gameplay_state *,int *);
int ssx3_gameplay_state_sixteen_pending(const struct ssx3_native_gameplay_state *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_state_abort_three_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_state_abort_three_update_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_state_abort_fifteen_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_course_restart_abort_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_state_abort_fourteen_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_state_abort_thirteen_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_state_one_abort_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_state_entry_abort_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_state_abort_sixteen_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_state_abort_two_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_state_retire_two_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_state_abort_pause_transition_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_state_cancel_course_phase_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_state_abort_four_from_three_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_state_abort_six_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_state_abort_course_transport_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
#endif
