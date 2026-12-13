#ifndef SSX3_NATIVE_REPLAY_INPUT_H
#define SSX3_NATIVE_REPLAY_INPUT_H
#include "native_controller.h"
#include "native_input_timeline.h"
struct ssx3_native_replay_cell {_Atomic(uint32_t) count;struct ssx3_native_input_controls controls;};
struct ssx3_native_replay_input {
 struct ssx3_native_replay_cell (*rows)[4];
 struct ssx3_native_controller *controllers[4];struct ssx3_native_input_owner *input_owner;
 int32_t source_count;_Atomic(uint32_t) read_row,write_row;
 struct ssx3_native_input_calibration *calibration;
 struct ssx3_native_input_timeline *timeline;
 _Atomic(uint64_t) row_sequence[30],row_begin_ns[30],row_end_ns[30],row_deadline_ns[30],published_sequence,read_sequence;
 _Atomic(unsigned) row_timed[30];
};
int ssx3_native_replay_input_init(struct ssx3_native_replay_input *,struct ssx3_native_replay_cell (*)[4],struct ssx3_native_controller *const *,size_t,struct ssx3_native_input_calibration [24]);
int ssx3_native_replay_input_init_checked(struct ssx3_native_replay_input *,struct ssx3_native_replay_cell (*)[4],struct ssx3_native_controller *const *,size_t,struct ssx3_native_input_calibration [24]);
int ssx3_native_replay_input_close(struct ssx3_native_replay_input *);
struct ssx3_native_replay_batch {struct ssx3_native_controller_state state[4];struct ssx3_native_controller_result result[4];uint64_t observation_begin_ns,observation_end_ns,deadline_ns;unsigned completed;int okay,observation_error;};
/* MAIN performs device operations in port order, stopping at the original
 * hard failure. The timer performs FP conversion in that same order and
 * publishes the row only after all admitted samples have completed. Until
 * that release, consumers cannot advance into the pending row. */
void ssx3_native_replay_input_capture_raw(struct ssx3_native_replay_input *,struct ssx3_native_replay_batch *);
int ssx3_native_replay_input_capture_finish(struct ssx3_native_replay_input *,const struct ssx3_native_replay_batch *,struct ssx3_native_controller_result *);
int ssx3_native_replay_input_capture(struct ssx3_native_replay_input *,struct ssx3_native_controller_result *);
int ssx3_native_replay_input_next_row_end(const struct ssx3_native_replay_input *,uint64_t *);
int ssx3_native_replay_input_advance(struct ssx3_native_replay_input *);
uint32_t ssx3_native_replay_input_select_latest(struct ssx3_native_replay_input *);
/* Channel must be admitted by the owning input graph. Values are meaningful
 * only when the separately returned source count indicates actual samples. */
const struct ssx3_native_replay_cell *ssx3_native_replay_input_current(const struct ssx3_native_replay_input *,unsigned channel);
#endif
