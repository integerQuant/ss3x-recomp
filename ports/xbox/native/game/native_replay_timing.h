#ifndef SSX3_NATIVE_REPLAY_TIMING_H
#define SSX3_NATIVE_REPLAY_TIMING_H
#include "native_replay_input_history.h"
#include <stddef.h>
#include <stdint.h>

struct ssx3_replay_timing_step {
 uint64_t epoch,step,world_step,paused_ns;
 uint32_t legacy_tick,roster;
 struct ssx3_replay_input_record input[6];
};
struct ssx3_player_causal_replay_image;
struct ssx3_causal_replay_readers;
struct ssx3_native_fixed_clock;
enum { SSX3_INPUT_CHECKPOINTS=10 };
struct ssx3_replay_input_checkpoint {
 size_t index,size;
 uint64_t elapsed_ns,input_row;
 uint32_t tick;
 void *bytes,*world;
 size_t world_size;
};
struct ssx3_replay_timing_stream {
 struct ssx3_replay_input_checkpoint checkpoints[SSX3_INPUT_CHECKPOINTS];
 unsigned checkpoint_count;
 struct ssx3_replay_timing_step *steps;
 size_t count,capacity,cursor;
 struct ssx3_replay_timing_step pending;
 unsigned pending_active,written,read_mask;
};
enum ssx3_replay_boundary {
 SSX3_REPLAY_MORE,SSX3_REPLAY_ROW,SSX3_REPLAY_END,SSX3_REPLAY_EPOCH,SSX3_REPLAY_ROSTER,SSX3_REPLAY_GAP
};
int ssx3_replay_timing_boundary(const struct ssx3_replay_timing_stream *,uint32_t,enum ssx3_replay_boundary *);
int ssx3_replay_timing_group(const struct ssx3_replay_timing_stream *,uint64_t,uint32_t,uint64_t,uint64_t,uint64_t);
int ssx3_replay_timing_anchor(const struct ssx3_replay_timing_stream *,size_t,int *);
int ssx3_replay_timing_transition(const struct ssx3_replay_timing_stream *,uint32_t,unsigned *);
int ssx3_replay_timing_row_time(const struct ssx3_native_fixed_clock *,uint64_t,uint64_t *);
struct ssx3_grid_timing_image;
int ssx3_replay_timing_layout(const struct ssx3_replay_timing_stream *,uint32_t);
int ssx3_replay_timing_capture_world(struct ssx3_replay_timing_stream *,uint32_t,uint64_t,uint64_t,
 const struct ssx3_player_causal_replay_image *,const struct ssx3_grid_timing_image *);
int ssx3_replay_timing_restore_world(struct ssx3_replay_timing_stream *,uint32_t,uint64_t,struct ssx3_native_fixed_clock *,
 struct ssx3_player_causal_replay_image *,struct ssx3_causal_replay_readers *,struct ssx3_grid_timing_image *);
int ssx3_replay_timing_restore_position(struct ssx3_replay_timing_stream *,uint32_t,uint64_t,struct ssx3_native_fixed_clock *,
 struct ssx3_player_causal_replay_image *,struct ssx3_causal_replay_readers *,struct ssx3_grid_timing_image *);
int ssx3_replay_timing_capture(struct ssx3_replay_timing_stream *,uint32_t,uint64_t,uint64_t,const struct ssx3_player_causal_replay_image *);
void ssx3_replay_timing_forget(struct ssx3_replay_timing_stream *,uint32_t);
int ssx3_replay_timing_restore(struct ssx3_replay_timing_stream *,uint32_t,uint64_t,struct ssx3_native_fixed_clock *,
 struct ssx3_player_causal_replay_image *,struct ssx3_causal_replay_readers *);
int ssx3_replay_timing_deadline(const struct ssx3_replay_timing_stream *,const struct ssx3_native_fixed_clock *,uint64_t *);
int ssx3_replay_timing_finish(struct ssx3_replay_timing_stream *,struct ssx3_native_fixed_clock *,uint64_t);
int ssx3_replay_timing_cutoff(const struct ssx3_replay_timing_step *,uint64_t *);
int ssx3_replay_timing_begin(struct ssx3_replay_timing_stream *,const struct ssx3_replay_timing_step *);
int ssx3_replay_timing_record_input(struct ssx3_replay_timing_stream *,unsigned,const struct ssx3_replay_input_record *);
int ssx3_replay_timing_commit(struct ssx3_replay_timing_stream *);
void ssx3_replay_timing_cancel(struct ssx3_replay_timing_stream *);
int ssx3_replay_timing_seek(struct ssx3_replay_timing_stream *,uint64_t,uint64_t);
int ssx3_replay_timing_read_input(struct ssx3_replay_timing_stream *,unsigned,unsigned,struct ssx3_replay_input_record *);
void ssx3_replay_timing_rollback(struct ssx3_replay_timing_stream *);
int ssx3_replay_timing_advance(struct ssx3_replay_timing_stream *);
int ssx3_replay_timing_truncate(struct ssx3_replay_timing_stream *,uint64_t,uint64_t);
int ssx3_replay_timing_trim(struct ssx3_replay_timing_stream *,uint64_t,uint64_t);
int ssx3_replay_timing_encode(const struct ssx3_replay_timing_stream *,void **,size_t *);
int ssx3_replay_timing_decode(const void *,size_t,struct ssx3_replay_timing_stream *);
void ssx3_replay_timing_close(struct ssx3_replay_timing_stream *);
#endif
