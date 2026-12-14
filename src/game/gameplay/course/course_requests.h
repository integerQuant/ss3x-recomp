#ifndef SSX3_NATIVE_COURSE_REQUESTS_H
#define SSX3_NATIVE_COURSE_REQUESTS_H
#include <stdint.h>
#include "audio/process/sound_cancel_outcome.h"
struct ssx3_native_gameplay_state;
struct ssx3_player_effect_course;
/* The DF9C0 course actor owns these descriptors and its 50-node DFE60 queue.
 * Both loans must outlive this object. No caller may edit descriptors or queue. */
struct ssx3_course_requests {
 struct ssx3_native_gameplay_state *game;
 struct ssx3_player_effect_course *course;
 uint8_t state[50],next[50],queued[50];
 uint8_t head,tail,count;
 uint8_t scan,previous,unloading,waiting_load,waiting_start,waiting_active,active_pass;
 uint8_t release_pending,completion_stage,completion_active;
 uint8_t budget_pending,producer_pending,producer_index;
 uint8_t select_phase,select_index,select_activate,select_course;
 uint8_t transition_phase,transition_caller_active,transition_notify; /* +1C4/+1C5 and native continuation */
 int32_t select_transition,transition_state,transition_argument;
 uint8_t sky_allowed,sky_pending,sky_call_state,active_mode,ready_for_frame;
 uint8_t sky_self_requeue,sky_successor;
 uint32_t sky_self_aliases,sky_previous_aliases;
 uint32_t stream_status;
 int32_t requested_sky; /* +1a8 */
 struct ssx3_sound_cancel_outcome retirement;
};
/* DF9C0, after real descriptor-name binding. Requires zeroed owner. */
int ssx3_course_requests_open(struct ssx3_course_requests *,struct ssx3_native_gameplay_state *,struct ssx3_player_effect_course *);
/* E01A0/E02C0, including DF620/DF650 transition production. */
int ssx3_course_requests_select(struct ssx3_course_requests *,unsigned course,int activate,int transition);
/* CC56B and DFB10, on the actual course selection and queue. */
int ssx3_course_requests_allow_sky(struct ssx3_course_requests *);
int ssx3_course_requests_ready(const struct ssx3_course_requests *,unsigned course,int *ready);
/* E03E0: actual queue, World section effects, CAA10/CAA30, sky and
 * stream pacing. Native errors retain the original continuation. */
int ssx3_course_requests_tick(struct ssx3_course_requests *);
int ssx3_course_requests_cancel_completed_pass(struct ssx3_course_requests *);
/* DF610 is a no-op: discard ordinary queued work; refuse native partial effects. */
int ssx3_course_requests_close(struct ssx3_course_requests *);
/* CC370 owns a fresh initial request and has joined its Source task. Queue
 * cursor work and synchronous activation can be abandoned only in that
 * specific construction lifetime; real release/transition continuations may
 * not be discarded. World still retires all loaded and in-flight resources. */
int ssx3_course_requests_cancel_initial(struct ssx3_course_requests *);
struct ssx3_sound_cancel_outcome;
int ssx3_course_requests_cancel_selection_continue(struct ssx3_course_requests *,unsigned,int,int,struct ssx3_sound_cancel_outcome *);
int ssx3_course_requests_cancel_pass_continue(struct ssx3_course_requests *,struct ssx3_sound_cancel_outcome *);
#endif
