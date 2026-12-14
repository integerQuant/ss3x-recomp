#ifndef SSX3_NATIVE_REPLAY_TIMED_STATE_H
#define SSX3_NATIVE_REPLAY_TIMED_STATE_H
#include "replay/replay_frames.h"
#include "replay/replay_timing.h"
#include "replay/player_causal_replay.h"
#include "grid/actors/actor_timing.h"
#include "services/process/fixed_clock.h"
#include "input/input_delivery.h"
struct ssx3_native_gameplay_state;
enum {SSX3_REPLAY_TIMED_FRAME_CAPACITY=256*1024};
struct ssx3_replay_timed_state {
 struct ssx3_replay_frame frame,loan;
 struct ssx3_native_fixed_clock clock;
 struct ssx3_player_causal_replay_image image;
 struct ssx3_causal_replay_readers readers;
 struct ssx3_grid_timing_image grid;
 struct ssx3_replay_timing_step step;
 size_t cursor,ai_size,impact_size;
 const void *ai,*impacts;
 uint64_t elapsed_ns,input_row;
 struct ssx3_native_input_backlog backlog[6];
 struct ssx3_player_impact_replay_transaction *transaction;
 struct ssx3_player_domain_timing *domain;
 struct ssx3_native_decoded_loan decoded[6];
 struct ssx3_replay_literal_loan literal;
 uint64_t recorded_cutoff,generation,epoch;
 enum ssx3_replay_boundary boundary;
 uint64_t suspended_at;
 unsigned rebuilt,advanced,suffix_pending,retire,resume,transition,stop_requested;
};
int ssx3_native_replay_record_suffix(struct ssx3_native_gameplay_state *,uint64_t,uint64_t,
 const struct ssx3_player_causal_replay_image *,const struct ssx3_grid_timing_image *);
int ssx3_replay_timed_state_write(struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *,const struct ssx3_replay_timing_step *);
int ssx3_replay_timed_state_validate(const struct ssx3_replay_frame *,const struct ssx3_replay_timing_stream *,unsigned);
int ssx3_replay_timed_state_open(struct ssx3_replay_timed_state **,struct ssx3_replay_frame *,
 const struct ssx3_replay_timing_stream *,uint64_t,struct ssx3_grid_collision_cache *);
int ssx3_replay_timed_state_preflight(struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *);
int ssx3_replay_timed_state_check_players(struct ssx3_native_gameplay_state *,struct ssx3_replay_timed_state *);
int ssx3_replay_timed_state_rebuilt(struct ssx3_native_gameplay_state *,struct ssx3_replay_frame *);
int ssx3_replay_timed_attach(struct ssx3_native_gameplay_state *,uint64_t,uint64_t);
int ssx3_replay_timed_stop(struct ssx3_native_gameplay_state *,enum ssx3_replay_boundary);
int ssx3_replay_timed_request_stop(struct ssx3_native_gameplay_state *,struct ssx3_replay_timed_state **);
void ssx3_replay_timed_cancel_stop(struct ssx3_native_gameplay_state *,struct ssx3_replay_timed_state **);
int ssx3_replay_timed_frame(struct ssx3_native_gameplay_state *);
int ssx3_replay_timed_suffix(struct ssx3_native_gameplay_state *);
int ssx3_replay_timed_inputs_begin(struct ssx3_native_gameplay_state *,uint32_t,uint64_t);
int ssx3_replay_timed_inputs_end(struct ssx3_native_gameplay_state *,int);
int ssx3_replay_timed_state_close(struct ssx3_replay_timed_state **);
#endif
