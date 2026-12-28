#ifndef SSX3_NATIVE_PROCESS_INPUT_H
#define SSX3_NATIVE_PROCESS_INPUT_H
#include "startup/graphics.h"
#include "input/input_consumer.h"
#include "input/poll.h"
#include "input/decoded_input.h"
#include "input/control_snapshot.h"
#include "services/process/execution_manager.h"
struct ssx3_native_process_input;
struct ssx3_host_menu_input;
struct ssx3_host_menu_input *ssx3_native_process_input_menu_input(struct ssx3_native_process_input *);
struct ssx3_native_process_input_outcome {int success,native_error,cleanup_error;ssx3_host_input_code host;struct ssx3_native_gpu_window_outcome window;};
struct ssx3_native_input_lifecycle_outcome {unsigned completed;int error;};
int ssx3_native_process_input_source_controls_prepare_continue(struct ssx3_native_process_input *,struct ssx3_native_input_lifecycle_outcome *);
int ssx3_native_process_input_source_controls_init_continue(struct ssx3_native_process_input *,struct ssx3_native_input_lifecycle_outcome *);
int ssx3_native_process_input_worker_controls_init_continue(struct ssx3_native_process_input *,struct ssx3_native_execution_task *,struct ssx3_native_input_lifecycle_outcome *);
int ssx3_native_process_input_source_controls_close_continue(struct ssx3_native_process_input *,struct ssx3_native_input_lifecycle_outcome *);
int ssx3_native_process_input_source_publish_continue(struct ssx3_native_process_input *,struct ssx3_native_input_lifecycle_outcome *);
int ssx3_native_process_input_source_retire_continue(struct ssx3_native_process_input *,struct ssx3_native_input_lifecycle_outcome *);
/* Source constructs the engine before the game's replay exists; its timer
 * can then run the original null-replay path during E1BA0 initialization. */
int ssx3_native_process_input_source_create(struct ssx3_native_process_input **,ssx3_startup_native_graphics *,int *native_error);
int ssx3_native_process_input_source_controls_prepare(struct ssx3_native_process_input *,int *native_error);
int ssx3_native_process_input_source_controls_init(struct ssx3_native_process_input *,int *native_error);
int ssx3_native_process_input_worker_controls_init(struct ssx3_native_process_input *,struct ssx3_native_execution_task *,int *native_error);
int ssx3_native_process_input_source_controls_close(struct ssx3_native_process_input *,int *native_error);
int ssx3_native_process_input_source_publish(struct ssx3_native_process_input *,int *native_error);
/* The source actor requests lifecycle work through the existing MAIN service.
 * On error *owner can retain a partially constructed real owner for cleanup. */
ssx3_native_graphics_outcome ssx3_native_process_input_source_open(ssx3_startup_native_graphics *,struct ssx3_native_process_input **,uint32_t,uint32_t,uint32_t,struct ssx3_native_process_input_outcome *);
ssx3_native_graphics_outcome ssx3_native_process_input_source_close(ssx3_startup_native_graphics *,struct ssx3_native_process_input **,struct ssx3_native_process_input_outcome *);
/* Actual MAIN creates the single SDL backend and manager for the process;
 * physical devices remain unopened until original first sample. Keep this
 * owner live on any partial failure. No legacy input owner may coexist. */
int ssx3_native_process_input_open(struct ssx3_native_process_input **,ssx3_startup_native_graphics *,uint32_t initially_focused,uint32_t refresh_ms,uint32_t duration_ms,struct ssx3_native_process_input_outcome *);
/* Called on the original source actor before E1BA0 publishes replay. MAIN
 * continues pumping throughout worker start/stop and all input waits. */
int ssx3_native_process_input_source_start(struct ssx3_native_process_input *,struct ssx3_native_timer_service *,int32_t frequency,int *native_error);
/* E1FB0 first retires replay from the still-live timer owner. This waits for
 * a capture already holding the real replay owner, while MAIN keeps pumping. */
int ssx3_native_process_input_source_retire(struct ssx3_native_process_input *,int *native_error);
/* MAIN releases controller/session resources after replay retirement; the
 * process input/engine remains live until the real timer is stopped. */
int ssx3_native_process_input_detach(struct ssx3_native_process_input *,struct ssx3_native_process_input_outcome *);
ssx3_native_graphics_outcome ssx3_native_process_input_source_detach(ssx3_startup_native_graphics *,struct ssx3_native_process_input **,struct ssx3_native_process_input_outcome *);
struct ssx3_native_execution_retirement;
int ssx3_native_process_input_source_stop_continue(struct ssx3_native_process_input *,int *native_error,struct ssx3_native_execution_retirement *);
int ssx3_native_process_input_source_stop(struct ssx3_native_process_input *,int *native_error);
/* Called at the real E1950 game-engine update point; channel output belongs
 * to this owner and remains live until the source actor has joined. */
struct ssx3_native_execution_manager *ssx3_native_process_input_execution(struct ssx3_native_process_input *);
/* Source-owned gameplay loans exclude control/session retirement. */
int ssx3_native_process_input_acquire_player(struct ssx3_native_process_input *);
int ssx3_native_process_input_release_player(struct ssx3_native_process_input *);
uint32_t ssx3_native_process_input_latest(struct ssx3_native_process_input *);
int ssx3_native_process_input_consume(struct ssx3_native_process_input *);
int ssx3_native_process_input_consume_checked(struct ssx3_native_process_input *,int *);
int ssx3_native_process_input_next_row_end(struct ssx3_native_process_input *,uint64_t *);
int ssx3_native_process_input_consume_before(struct ssx3_native_process_input *,uint64_t,int *);
int ssx3_native_process_input_snapshot_borrow(struct ssx3_native_process_input *,struct ssx3_native_control_snapshot **);
int ssx3_native_process_input_snapshot_view(struct ssx3_native_process_input *,const struct ssx3_native_control_snapshot *,unsigned,const struct ssx3_native_game_controls **);
int ssx3_native_process_input_seed_end(struct ssx3_native_process_input *,uint64_t *,uint64_t *);
int ssx3_native_process_input_consumed_end(struct ssx3_native_process_input *,uint64_t *,uint64_t *);
int ssx3_native_process_input_consumed_timing(struct ssx3_native_process_input *,uint64_t *,uint64_t *,uint64_t *);
int ssx3_native_process_input_consume_status(const struct ssx3_native_process_input *);
struct ssx3_native_process_input_replay_capture {struct ssx3_native_process_input *source;struct ssx3_native_decoded_input *reader;struct ssx3_native_decoded_replay_image *image;};
int ssx3_native_process_input_decoded_replay_capture_batch(const struct ssx3_native_process_input_replay_capture *,size_t,uint64_t,uint64_t);
int ssx3_native_process_input_decoded_sync(struct ssx3_native_process_input *,struct ssx3_native_decoded_input *,uint64_t);
int ssx3_native_process_input_decoded_open_seeded(struct ssx3_native_process_input *,uint64_t,uint64_t,struct ssx3_native_decoded_input **);
int ssx3_native_process_input_decoded_open(struct ssx3_native_process_input *,struct ssx3_native_decoded_input **);
int ssx3_native_process_input_capture_barrier(struct ssx3_native_process_input *,uint64_t);
int ssx3_native_process_input_pad(struct ssx3_native_process_input *,unsigned,uint64_t,const struct ssx3_native_pad_cursor *,
 struct ssx3_native_pad_cursor *,struct ssx3_native_game_controls *,struct ssx3_native_pad_window *);
int ssx3_native_process_input_decoded_view(struct ssx3_native_process_input *,const struct ssx3_native_decoded_input *,const struct ssx3_native_decoded_loan *,const struct ssx3_native_decoded_snapshot **);
int ssx3_native_process_input_reader_open(struct ssx3_native_process_input *,struct ssx3_native_input_reader *,struct ssx3_native_input_timeline **);
/* Borrow at the real action-owner transfer; session teardown follows all
 * Source/worker readers. The device handle itself is atomically published. */
struct ssx3_native_controller *ssx3_native_process_input_motor_controller(struct ssx3_native_process_input *,const struct ssx3_native_controller *,int *native_error);
int ssx3_native_process_input_reset_motors(struct ssx3_native_process_input *,unsigned *cursor);
int ssx3_native_process_input_set_motors(struct ssx3_native_process_input *,unsigned,float,float,int *native_error);
const struct ssx3_native_controller *ssx3_native_process_input_controller(const struct ssx3_native_process_input *,unsigned);
const struct ssx3_native_game_controls *ssx3_native_process_input_controls(const struct ssx3_native_process_input *,unsigned);
struct ssx3_native_gpu_window_outcome ssx3_native_process_input_roster(struct ssx3_native_process_input *,ssx3_host_input_sdl_device_info *,uint32_t,uint32_t *);
struct ssx3_native_gpu_window_outcome ssx3_native_process_input_bind(struct ssx3_native_process_input *,unsigned,const ssx3_host_input_selection *,const ssx3_host_input_map_config *,const struct ssx3_native_control_binding *,size_t,int,int);
struct ssx3_native_gpu_window_outcome ssx3_native_process_input_unbind(struct ssx3_native_process_input *,unsigned);
/* MAIN calls close only after source_stop and all game consumers actually join. */
int ssx3_native_process_input_close(struct ssx3_native_process_input **,struct ssx3_native_process_input_outcome *);
#endif
