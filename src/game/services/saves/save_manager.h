#ifndef SSX3_NATIVE_SAVE_MANAGER_H
#define SSX3_NATIVE_SAVE_MANAGER_H
#include "services/saves/save_device.h"
#include "services/saves/save_creation.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_first_state_process;
struct ssx3_save_context_base;
enum ssx3_save_manager_kind {SSX3_SAVE_MANAGER_REPLAY=0,SSX3_SAVE_MANAGER_PROFILE=1,SSX3_SAVE_MANAGER_SETTINGS=2};
enum {SSX3_SAVE_ROWS=6,SSX3_MANUAL_SLOTS=32,SSX3_AUTOSAVE_SLOT=SSX3_MANUAL_SLOTS,SSX3_PROFILE_SLOTS=SSX3_MANUAL_SLOTS+1};
extern const uint16_t ssx3_autosave_name[];
struct ssx3_save_manager_entry {
 uint16_t name[128];char directory[256];
 struct ssx3_native_save_entry_files files;
 unsigned present,valid,no_capacity;
};
/* Source supplies a zeroed or closed object. It owns this object; its process, device and concrete UI context are
 * borrowed until close. Callback-side recursive event dispatch is allowed. */
struct ssx3_native_save_manager {
 struct ssx3_native_first_state_process *process;
 struct ssx3_native_save_device *device;
 struct ssx3_save_context_base *context;
 struct ssx3_save_manager_entry entries[SSX3_PROFILE_SLOTS];
 unsigned manual_slots;
 uint16_t name[260];
 /*MCManager+61C: the real keyboard name, separate from generated paths. */
 uint16_t input_name[260];
 uint16_t read_name[128];
 uint16_t creation_name[260];
 size_t entry_count,payload_size,total_size,submitted_bytes;
 unsigned event,kind,selected,profile,dispatch_depth,callbacks_installed;
 unsigned operation_active,dialog_operation,third_operation;
 unsigned selected_device,applied_device,previous_device,device_error_flags;
 unsigned device_status[9];
 unsigned mode,status_byte;
 unsigned selected_can_load,selected_can_write,selected_occupied,show_selection;
 unsigned device_active,write_finished,transaction_active;
 unsigned started,navigation_busy,start_phase;
 int32_t selected_entry;
 uint32_t device_filter_mask;
 unsigned io_owned,io_write,io_cancelled,write_final_done;
 struct ssx3_native_save_result io_result;
 struct ssx3_native_save_creation creation;
 struct ssx3_native_save_result creation_result;
 unsigned creation_active,conversion_active;
 unsigned deletion_pending,deletion_slot;
 unsigned cancel_requested;
 int deletion_error;
 int32_t timer;
 int32_t sweep_timer,sweep_slot;
 unsigned sweep_ready;
 uint64_t free_blocks[9],write_shortfall;
 int capacity_error[9]; /* Actual native capacity failure retained with status 3. */
 unsigned capacity_known[9];
 unsigned device_page_ready[9];
 float fade,fade_step,progress;
 int native_error;
 struct ssx3_native_save_retirement retirement;unsigned retiring;
};
unsigned ssx3_save_manager_limit(const struct ssx3_native_save_manager *);
const uint16_t *ssx3_save_profile_label(const uint16_t *);
int ssx3_native_save_manager_construct(struct ssx3_native_save_manager *,
 struct ssx3_native_first_state_process *,struct ssx3_native_save_device *,struct ssx3_save_context_base *);
int ssx3_native_save_manager_install_context_callbacks(struct ssx3_native_save_manager *);
int ssx3_native_save_manager_rebind(struct ssx3_native_save_manager *,struct ssx3_save_context_base *);
int ssx3_native_save_manager_detach(struct ssx3_native_save_manager *);
int ssx3_native_save_manager_retire_context(struct ssx3_native_save_manager *);
int ssx3_native_save_manager_set_kind(struct ssx3_native_save_manager *,enum ssx3_save_manager_kind);
int ssx3_native_save_manager_set_save_kind(struct ssx3_native_save_manager *,enum ssx3_save_manager_kind,int32_t slot);
int ssx3_native_save_manager_set_total_size(struct ssx3_native_save_manager *,uint32_t bytes);
int ssx3_native_save_manager_set_input_name(struct ssx3_native_save_manager *,const char *);
int ssx3_native_save_manager_refresh_write_name(struct ssx3_native_save_manager *);
int ssx3_native_save_manager_format_creation_name(struct ssx3_native_save_manager *,uint16_t *out,size_t capacity);
int ssx3_native_save_manager_submit_payload(struct ssx3_native_save_manager *,void *payload,size_t bytes);
int ssx3_native_save_manager_set_mode(struct ssx3_native_save_manager *,unsigned mode);
int ssx3_native_save_manager_select_device(struct ssx3_native_save_manager *,unsigned slot);
int ssx3_native_save_manager_apply_device(struct ssx3_native_save_manager *);
int ssx3_native_save_manager_start(struct ssx3_native_save_manager *);
int ssx3_native_save_manager_reset(struct ssx3_native_save_manager *);
int ssx3_native_save_manager_refresh_capacity(struct ssx3_native_save_manager *,unsigned slot);
int ssx3_native_save_manager_free_blocks(const struct ssx3_native_save_manager *,unsigned slot,uint64_t *blocks);
int ssx3_native_save_manager_has_device_error(const struct ssx3_native_save_manager *);
int ssx3_native_save_manager_refresh_status(struct ssx3_native_save_manager *);
/* Returns -1 when no inspected entry is eligible. */
int ssx3_native_save_manager_latest_entry(const struct ssx3_native_save_manager *);
int ssx3_native_save_manager_scan_filter(struct ssx3_native_save_manager *,const uint16_t *filter);
int ssx3_native_save_manager_dispatch(struct ssx3_native_save_manager *,unsigned event);
int ssx3_native_save_manager_update(struct ssx3_native_save_manager *);
int ssx3_native_save_manager_read(struct ssx3_native_save_manager *,unsigned slot,unsigned profile);
int ssx3_native_save_manager_write(struct ssx3_native_save_manager *,unsigned slot,unsigned profile);
int ssx3_native_save_manager_cancel(struct ssx3_native_save_manager *);
int ssx3_native_save_manager_close(struct ssx3_native_save_manager *);
int ssx3_native_save_manager_cancel_continue(struct ssx3_native_save_manager *,struct ssx3_native_save_retirement *);
int ssx3_native_save_manager_retire_context_continue(struct ssx3_native_save_manager *,struct ssx3_native_save_retirement *);
int ssx3_native_save_manager_close_continue(struct ssx3_native_save_manager *,struct ssx3_native_save_retirement *);
int ssx3_native_save_manager_retire_replay_write_continue(struct ssx3_native_save_manager *,struct ssx3_native_save_retirement *);
#endif
