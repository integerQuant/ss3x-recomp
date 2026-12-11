#ifndef SSX3_NATIVE_AUTOLOAD_CONTEXT_H
#define SSX3_NATIVE_AUTOLOAD_CONTEXT_H
#include <stdint.h>
struct ssx3_native_save_retirement;
struct ssx3_native_save_result;
struct ssx3_autoload_context;
struct ssx3_save_context_base;
struct ssx3_native_first_state;
struct ssx3_native_first_state_process;
struct ssx3_ui_context;
struct ssx3_ui_context_ops;
/* Concrete operations are not published by construction. */
const struct ssx3_ui_context_ops *ssx3_autoload_context_operations(void);
struct ssx3_native_ui_input;
struct ssx3_native_save_manager;
struct ssx3_native_save_result;
struct ssx3_autoload_dashboard_request {
 uint32_t kind,reason;
 struct ssx3_ui_context *source;
 /* The value is available only after the real popup layout publishes it. */
 uint8_t source_value_available;
 uint32_t source_value;
};
const struct ssx3_autoload_dashboard_request *ssx3_autoload_context_dashboard_request(const struct ssx3_autoload_context *);
/* Construct the actual 8D460 context without publishing it into the engine.
 * On success the owner retains it through screen and manager teardown. */
int ssx3_autoload_context_construct(struct ssx3_autoload_context **,
 struct ssx3_native_first_state *,int *native_error);
int ssx3_autoload_context_admit_manager(struct ssx3_autoload_context *,int *native_error);
int ssx3_autoload_process_close(struct ssx3_native_first_state_process *,int *native_error);
/* 8C940 screen operation. A partial screen remains owned by the context on
 * failure; complete context publication is a separate later operation. */
int ssx3_autoload_context_open_screen(struct ssx3_autoload_context *,int *native_error);
/* The one-time 78390 branch after its base update; caller continues the same update. */
int ssx3_autoload_context_begin_updates(struct ssx3_save_context_base *,int *native_error);
int ssx3_autoload_context_update_status(struct ssx3_autoload_context *,int *native_error);
int ssx3_autoload_context_refresh_device(struct ssx3_save_context_base *,int *native_error);
int ssx3_autoload_context_update(struct ssx3_autoload_context *,struct ssx3_native_ui_input *,int *native_error);
int ssx3_autoload_context_parent_notify(struct ssx3_autoload_context *,struct ssx3_ui_context *,uint32_t event,int *native_error);
struct ssx3_ui_context *ssx3_autoload_context_ui(struct ssx3_autoload_context *);
/* Joins require the manager to have already relinquished this context. */
int ssx3_autoload_context_close(struct ssx3_autoload_context **,int *native_error);
int ssx3_autoload_context_close_screens(struct ssx3_save_context_base *,int *native_error);
int ssx3_autoload_context_cancel(struct ssx3_save_context_base *,int *native_error);
int ssx3_autoload_context_attach_manager(struct ssx3_save_context_base *,struct ssx3_native_save_manager *,int *native_error);
int ssx3_autoload_context_detach_manager(struct ssx3_save_context_base *,struct ssx3_native_save_manager *,int *native_error);
int ssx3_autoload_context_begin_read(struct ssx3_save_context_base *,unsigned kind,const uint16_t *name,unsigned profile,int *native_error);
int ssx3_autoload_context_prepare_replay(struct ssx3_save_context_base *,unsigned);
int ssx3_autoload_context_begin_write(struct ssx3_save_context_base *,unsigned kind,const uint16_t *name,unsigned profile,int *native_error);
int ssx3_autoload_context_poll_io(struct ssx3_save_context_base *,int *done,struct ssx3_native_save_result *,int *native_error);
int ssx3_autoload_context_retire_io(struct ssx3_save_context_base *,struct ssx3_native_save_result *,int *accepted,int *native_error);
int ssx3_autoload_context_cancel_io(struct ssx3_save_context_base *,int *accepted,int *native_error);
int ssx3_autoload_context_abandon_io(struct ssx3_save_context_base *,struct ssx3_native_save_result *,int *native_error);
int ssx3_autoload_context_poll_write_stage(struct ssx3_save_context_base *,int *ready,int *terminal,struct ssx3_native_save_result *,int *native_error);
int ssx3_autoload_context_finish_write(struct ssx3_save_context_base *,int *native_error);
/* Concrete 8D460 callbacks. The manager owns its event transitions; these
 * operations act on the actual retained context, screens and process. */
int ssx3_autoload_context_scan_complete(struct ssx3_autoload_context *,int *native_error);
int ssx3_autoload_context_restart_scan(struct ssx3_autoload_context *,int *native_error);
int ssx3_autoload_context_reset_scan(struct ssx3_autoload_context *,int *native_error);
int ssx3_autoload_context_check_capacity(struct ssx3_autoload_context *,int *native_error);
int ssx3_autoload_context_delete_failed(struct ssx3_save_context_base *,int *native_error);
int ssx3_autoload_context_delete_complete(struct ssx3_save_context_base *,int *native_error);
int ssx3_autoload_context_invalid_device(struct ssx3_save_context_base *,int *native_error);
int ssx3_autoload_context_confirm_delete(struct ssx3_save_context_base *,int *native_error);
int ssx3_autoload_context_corrupt_save(struct ssx3_save_context_base *,int *native_error);
int ssx3_autoload_context_confirm_overwrite(struct ssx3_save_context_base *,int *native_error);
int ssx3_autoload_context_too_big(struct ssx3_save_context_base *,int *native_error);
int ssx3_autoload_context_device_removed(struct ssx3_save_context_base *,int *native_error);
int ssx3_autoload_context_corrupt(struct ssx3_save_context_base *,int *native_error);
int ssx3_autoload_context_already_exists(struct ssx3_save_context_base *,int *native_error);
int ssx3_autoload_context_capacity_dialog(struct ssx3_autoload_context *,int *native_error);
int ssx3_autoload_context_close_dialog(struct ssx3_autoload_context *,int *native_error);
int ssx3_autoload_context_load_failed(struct ssx3_save_context_base *,int *native_error);
int ssx3_autoload_context_write_failed(struct ssx3_save_context_base *,int *native_error);
int ssx3_autoload_context_write_complete(struct ssx3_save_context_base *,int *native_error);
int ssx3_autoload_context_read_complete(struct ssx3_autoload_context *,int *native_error);
int ssx3_autoload_context_start_record(struct ssx3_autoload_context *,unsigned kind,int *native_error);
/* Base-context flags read by the original manager; the two take operations
 * clear their respective one-shot flags exactly when read. */
unsigned ssx3_autoload_context_flag_491(const struct ssx3_save_context_base *);
unsigned ssx3_autoload_context_flag_497(const struct ssx3_save_context_base *);
unsigned ssx3_autoload_context_flag_492(const struct ssx3_save_context_base *);
unsigned ssx3_autoload_context_take_493(struct ssx3_save_context_base *);
unsigned ssx3_autoload_context_flag_496(const struct ssx3_save_context_base *);
unsigned ssx3_autoload_context_flag_46c(const struct ssx3_save_context_base *);
unsigned ssx3_autoload_context_flag_494(const struct ssx3_save_context_base *);
unsigned ssx3_autoload_context_take_495(struct ssx3_save_context_base *);
unsigned ssx3_autoload_context_take_498(struct ssx3_save_context_base *);
unsigned ssx3_autoload_context_take_499(struct ssx3_save_context_base *);
int ssx3_autoload_context_ready(struct ssx3_autoload_context *,int *ready,int *native_error);
int ssx3_autoload_context_replay_capture_retire(struct ssx3_save_context_base *,int *,int *);
int ssx3_autoload_context_replay_capture_pending(const struct ssx3_save_context_base *);
int ssx3_autoload_context_cancel_io_continue(struct ssx3_save_context_base *,int *,struct ssx3_native_save_retirement *);
int ssx3_autoload_context_abandon_io_continue(struct ssx3_save_context_base *,struct ssx3_native_save_result *,struct ssx3_native_save_retirement *);
int ssx3_autoload_context_close_screens_continue(struct ssx3_save_context_base *,struct ssx3_native_save_retirement *);
int ssx3_autoload_process_close_continue(struct ssx3_native_first_state_process *,struct ssx3_native_save_retirement *);
int ssx3_autoload_context_replay_capture_retire_continue(struct ssx3_save_context_base *,struct ssx3_native_save_retirement *);
#endif
