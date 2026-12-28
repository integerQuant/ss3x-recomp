#ifndef SSX3_NATIVE_GAMEPLAY_SCHEDULE_H
#define SSX3_NATIVE_GAMEPLAY_SCHEDULE_H
#include "audio/process/sound_cancel_outcome.h"
#include <stdint.h>
#include "gameplay/views/snapshot.h"
#include "services/process/fixed_clock.h"
#include "services/process/draw_budget.h"
struct ssx3_native_gameplay_state;
enum ssx3_gameplay_finish {SSX3_FINISH_NONE,SSX3_FINISH_ROW,SSX3_FINISH_EMPTY};
struct ssx3_gameplay_schedule {
 unsigned active,starting,stage,legacy,aborting,retire_stage,boundary_known,running,input_failure,row_active,suspended;
 uint32_t physics_hz,frame_limit;
 unsigned uncapped;
 unsigned presentation_active;
 struct ssx3_native_fixed_clock presentation_clock;
 struct ssx3_native_present_window present_window;
 struct ssx3_native_draw_budget draw_budget;
 uint64_t presentation_generation,presentation_epoch;
 uint32_t boundary_tick;uint64_t boundary_input_end,boundary_input_row,boundary_generation,boundary_epoch;
 uint64_t cutoff_ns,sequence,world_before,committed;
 uint64_t input_end,input_row,presented_step;
 struct ssx3_game_view_history cameras;
 struct ssx3_player_effect_history *effects;
 const struct ssx3_replay_frame *checkpoint_writer;
 unsigned camera_mask,aligned,suffix_complete,checkpoint_due;
 uint32_t checkpoint_tick;
 enum ssx3_gameplay_finish finishing;
 struct ssx3_native_replay *recording_entry;
 uint32_t entry_tick;
 int32_t entry_phase,entry_countdown;
 unsigned recording_row;
 uint64_t recording_steps,held_end,held_row;
 struct ssx3_player_causal_replay_image *held_inputs;
 uint64_t live_step,live_camera_ns;
 int presentation_error;
 unsigned releasing,release_stage;
 int error;
 struct ssx3_sound_cancel_outcome retirement;
};
void ssx3_gameplay_camera_history_clear(struct ssx3_gameplay_schedule *,const char *);
void ssx3_gameplay_presentation_reset(struct ssx3_gameplay_schedule *);
void ssx3_gameplay_presentation_update(struct ssx3_native_gameplay_state *,uint64_t,uint64_t,uint64_t);
int ssx3_gameplay_schedule_direct_start(const struct ssx3_native_gameplay_state *);
int ssx3_gameplay_schedule_start90(struct ssx3_native_gameplay_state *,int *);
int ssx3_gameplay_schedule_deadline(struct ssx3_native_gameplay_state *,uint64_t *,int *);
int ssx3_gameplay_schedule_step(struct ssx3_native_gameplay_state *,int *);
int ssx3_gameplay_schedule_legacy(struct ssx3_native_gameplay_state *,int *);
int ssx3_gameplay_schedule_input_begin(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_schedule_input_end(struct ssx3_native_gameplay_state *,int);
int ssx3_gameplay_schedule_race_admit(const struct ssx3_native_gameplay_state *);
int ssx3_gameplay_schedule_before_state(struct ssx3_native_gameplay_state *,int *);
int ssx3_gameplay_schedule_release(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
int ssx3_gameplay_schedule_abort_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
#endif
