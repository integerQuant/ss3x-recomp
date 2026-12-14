#ifndef SSX3_NATIVE_UI_LOCALE_H
#define SSX3_NATIVE_UI_LOCALE_H
#include "frontend/ui_file.h"
#include <stdint.h>
struct ssx3_ui_locale_entry {uint32_t key;const uint16_t *text;};
struct ssx3_ui_locale_slot {
 struct ssx3_ui_file file;
 struct ssx3_ui_locale_entry *entries;
 uint16_t *wide_backing;
 size_t count,loan_count;
 uint32_t sentinel_key;
 unsigned char language;
 int loading,ready,native_error;
};
/* Process owner constructed at E1E70/761E0. UIEngine borrows it; file and
 * decoded string owners remain live until the source slot unload. */
struct ssx3_ui_locale {
 struct ssx3_ui_locale_slot *slots[16];
 unsigned char disabled,language,phase,mode_flags;
 uint16_t fallback[2];size_t fallback_loans;
};
struct ssx3_ui_locale_loan {struct ssx3_ui_locale *locale;struct ssx3_ui_locale_slot *slot;const uint16_t *text;};
/* A loan pins the actual resolved slot, or the mutable process fallback. */
int ssx3_ui_locale_lookup_loan(struct ssx3_ui_locale *,uint32_t,struct ssx3_ui_locale_loan *,int *);
void ssx3_ui_locale_release_loan(struct ssx3_ui_locale_loan *);
void ssx3_ui_locale_construct(struct ssx3_ui_locale *);
/* 76250 changes the live language, closes old slots, then reloads the
 * common, current front-end and overlay groups in original source order. */
int ssx3_ui_locale_set_language(struct ssx3_ui_locale *,uint8_t,struct ssx3_native_file_channel *,const int32_t *live_priority,int *native_error);
/* E1E70 uses the real configuration language, then 75F40 loads common. */
int ssx3_ui_locale_process_start(struct ssx3_ui_locale *,uint8_t,struct ssx3_native_file_channel *,const int32_t *live_priority,int *native_error);
/* 76220/762E0 releases all sixteen actual file/string owners. */
int ssx3_ui_locale_close(struct ssx3_ui_locale *,struct ssx3_native_file_channel *,int *native_error);
/* A reentrant call to an already-published loading slot follows 75EA0 and
 * returns without waiting; the actual owner remains marked loading. */
int ssx3_ui_locale_load_slot(struct ssx3_ui_locale *,unsigned,struct ssx3_native_file_channel *,const int32_t *live_priority,int *native_error);
int ssx3_ui_locale_unload_slot(struct ssx3_ui_locale *,unsigned,struct ssx3_native_file_channel *,int *native_error);
int ssx3_ui_locale_enter_gameplay(struct ssx3_ui_locale *,struct ssx3_native_file_channel *,const int32_t *,int *native_error);
int ssx3_ui_locale_enter_frontend(struct ssx3_ui_locale *,struct ssx3_native_file_channel *,const int32_t *live_priority,int *native_error);
int ssx3_ui_locale_leave_frontend(struct ssx3_ui_locale *,struct ssx3_native_file_channel *,int *native_error);
/* 76150/1251F0: returned pointer is borrowed until its slot is unloaded or
 * the next missing lookup overwrites the process fallback. */
int ssx3_ui_locale_lookup(struct ssx3_ui_locale *,uint32_t key,const uint16_t **out,int *native_error);
#endif
