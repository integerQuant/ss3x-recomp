#ifndef SSX3_NATIVE_SAVE_CONTEXT_BASE_H
#define SSX3_NATIVE_SAVE_CONTEXT_BASE_H
#include <stddef.h>
#include <stdint.h>
#include "frontend/ui/first_state_context.h"
#include "services/saves/autoload_popup.h"
#include "services/saves/autoload_restore.h"
#include "services/saves/autoload_state_stream.h"
#include "services/saves/save_device.h"
struct ssx3_native_first_state;
struct ssx3_native_first_state_process;
struct ssx3_native_gameplay_state;
struct ssx3_native_save_manager;
struct ssx3_native_ui_input;
struct ssx3_save_context_base;
/* The real derived object supplies the callbacks installed by its original
 * constructor; a callback receives its own embedded base. */
struct ssx3_save_context_derived_ops {
 int (*scan_complete)(struct ssx3_save_context_base *,int *);
 int (*restart_scan)(struct ssx3_save_context_base *,int *);
 int (*reset_scan)(struct ssx3_save_context_base *,int *);
 int (*check_capacity)(struct ssx3_save_context_base *,int *);
 int (*capacity_dialog)(struct ssx3_save_context_base *,int *);
 int (*close_dialog)(struct ssx3_save_context_base *,int *);
 int (*read_complete)(struct ssx3_save_context_base *,int *);
 /* Actual context virtuals used by the inherited 79980 callbacks. */
 int (*status_64)(struct ssx3_save_context_base *,int *);
 int (*return_80)(struct ssx3_save_context_base *,int *);
 int (*visual_90)(struct ssx3_save_context_base *,uint8_t,int *);
 int (*visual_94)(struct ssx3_save_context_base *,uint8_t,int *);
 int (*visual_98)(struct ssx3_save_context_base *,uint8_t,uint8_t,int *);
 int (*context_ac)(struct ssx3_save_context_base *,int *);
};
/* Native 79980 owner, embedded first in its actual derived allocation. */
struct ssx3_save_context_base {
 struct ssx3_fe_ui_context fe;
 struct ssx3_ui_context_owner allocation_owner;
 struct ssx3_native_first_state *frontend;
 struct ssx3_native_first_state_process *process;
 struct ssx3_native_gameplay_state *game;
 unsigned game_viewport_resume,game_hud_inhibited,game_pda_close;
 struct ssx3_native_save_manager *manager;
 const struct ssx3_save_context_derived_ops *derived_ops;
 struct ssx3_ui_screen *screen;
 struct ssx3_autoload_popup *popup;
 uint32_t screen_phase,screen_error,dialog_phase,selected_index;
 unsigned profile_page,profile_loading;
 uint32_t status_page,status_effect_phase,record_kind;
 uint32_t first_update_phase,admission_phase,close_phase;
 uint32_t popup_code,notify_phase,notify_event;
 int notify_error;
 uint8_t popup_refresh,nested_input_active;
 uint16_t profile_name[260],modal_message[2][800];
 unsigned modal_phase,modal_buffer,modal_pending_buffer,modal_new,modal_choice_count;
 struct ssx3_autoload_popup_layout modal_layout;
 unsigned dialog_callback_phase,dialog_callback_kind,common_callback_phase;
 uint8_t flag_46c,flag_46d,flag_46e,flag_491,flag_492,flag_493,flag_494,flag_495,flag_496,flag_497,flag_498,flag_499,flag_49b,flag_49c,flag_4ac,flag_4ad;
 int32_t dialog_result;
 uint16_t device_name[128];
 uint8_t closing,preserve_replay,replay_session,save_mode;
 struct ssx3_autoload_state_stream stream;
 struct ssx3_autoload_restore restore;
 struct ssx3_native_save_result io_result;
 uint8_t *record;size_t record_size;
 void *prepared_write;size_t prepared_write_size;
 unsigned prepared_write_kind,prepared_write_profile;
 unsigned char signature[20];
 unsigned ui_update_stage;
 unsigned io_active,io_retired,io_kind,io_profile,io_write,io_cancelled,restore_started;
 int replay_retire_error;
 struct ssx3_native_save_retirement io_retirement,close_retirement,capture_retirement;unsigned io_cancel_stage;
};
int ssx3_save_context_base_construct(struct ssx3_save_context_base *,struct ssx3_native_first_state *,
 unsigned kind,unsigned save_mode,const struct ssx3_save_context_derived_ops *,int *native_error);
int ssx3_save_context_base_construct_gameplay(struct ssx3_save_context_base *,struct ssx3_native_gameplay_state *,
 unsigned,unsigned,const struct ssx3_save_context_derived_ops *,int *);
int ssx3_save_context_ensure_manager(struct ssx3_save_context_base *,int *native_error);
int ssx3_save_context_base_resume_update(struct ssx3_save_context_base *,int *native_error);
int ssx3_save_context_base_update(struct ssx3_save_context_base *,struct ssx3_native_ui_input *,int *native_error);
int ssx3_save_context_is_ready(struct ssx3_save_context_base *,int *ready,int *native_error);
int ssx3_save_context_show_page(struct ssx3_save_context_base *,unsigned page,int *native_error);
int ssx3_save_context_sync_selection(struct ssx3_save_context_base *,int *native_error);
unsigned ssx3_profile_page_count(const struct ssx3_save_context_base *);
unsigned ssx3_profile_slot(const struct ssx3_save_context_base *,unsigned row);
int ssx3_profile_page_input(struct ssx3_save_context_base *,struct ssx3_native_ui_input *,int *,int *);
int ssx3_profile_number(struct ssx3_save_context_base *,unsigned row,unsigned slot,int *);
int ssx3_save_context_entry_display(struct ssx3_save_context_base *,unsigned index,uint16_t *,size_t,int *native_error);
int ssx3_save_context_device_message(struct ssx3_save_context_base *,unsigned slot,uint16_t *,size_t,int *native_error);
int ssx3_save_context_unmounted_page(struct ssx3_save_context_base *,int *native_error);
int ssx3_save_context_device_display(struct ssx3_save_context_base *,unsigned slot,uint16_t *,size_t,int *native_error);
int ssx3_save_context_create_edit_popup(struct ssx3_save_context_base *,int *native_error);
int ssx3_save_context_progress_popup(struct ssx3_save_context_base *,int *native_error);
int ssx3_save_context_base_close_screens(struct ssx3_save_context_base *,int *native_error);
int ssx3_save_context_parent_notify(struct ssx3_save_context_base *,struct ssx3_ui_context *,uint32_t,int *);
int ssx3_save_context_ui_transition(struct ssx3_ui_context *,int,int *,int *);
int ssx3_save_context_ui_apply(struct ssx3_ui_context *,int,int *);
int ssx3_save_context_ui_poll(struct ssx3_ui_context *,int *,int *);
void ssx3_save_context_ui_deactivate(struct ssx3_ui_context *,int);
int ssx3_save_context_ui_close(struct ssx3_ui_context *,int *);
int ssx3_save_context_ui_input(struct ssx3_native_ui_input *,struct ssx3_ui_context *);
int ssx3_save_context_ui_command(struct ssx3_ui_context *,struct ssx3_ui_screen *,uint32_t);
void ssx3_save_context_ui_draw(struct ssx3_ui_context *,struct ssx3_renderer *,struct ssx3_command_banks *);
int ssx3_save_context_common_scan_complete(struct ssx3_save_context_base *,int *);
int ssx3_save_context_common_restart_scan(struct ssx3_save_context_base *,int *);
int ssx3_save_context_common_reset_scan(struct ssx3_save_context_base *,int *);
int ssx3_save_context_common_check_capacity(struct ssx3_save_context_base *,int *);
int ssx3_save_context_common_capacity_dialog(struct ssx3_save_context_base *,int *);
int ssx3_save_context_common_close_dialog(struct ssx3_save_context_base *,int *);
int ssx3_save_context_common_read_complete(struct ssx3_save_context_base *,int *);
int ssx3_save_context_base_close_screens_continue(struct ssx3_save_context_base *,struct ssx3_native_save_retirement *);
#endif
