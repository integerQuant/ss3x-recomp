#ifndef SSX3_NATIVE_AUTOLOAD_RESTORE_H
#define SSX3_NATIVE_AUTOLOAD_RESTORE_H
#include <stddef.h>
#include "services/saves/save_device.h"
struct ssx3_native_first_state_process;
enum ssx3_autoload_record_kind { SSX3_AUTOLOAD_PROFILE=0,SSX3_AUTOLOAD_SETTINGS=2 };
enum ssx3_autoload_restore_result { SSX3_AUTOLOAD_RESTORE_APPLIED,
 SSX3_AUTOLOAD_RESTORE_SIGNATURE_DECLINED,SSX3_AUTOLOAD_RESTORE_CRC_DECLINED,
 SSX3_AUTOLOAD_RESTORE_NATIVE_ERROR };
/* Source owns this operation and the real retired device result and payload
 * until the settings effects or error have been consumed. */
struct ssx3_autoload_restore {
 struct ssx3_native_first_state_process *process;
 const unsigned char *payload;size_t bytes;
 enum ssx3_autoload_record_kind kind;unsigned profile,phase;
 enum ssx3_autoload_restore_result result;
};
int ssx3_autoload_restore_begin(struct ssx3_autoload_restore *,
 struct ssx3_native_first_state_process *,enum ssx3_autoload_record_kind,unsigned profile,
 const void *payload,size_t bytes,const struct ssx3_native_save_result *,int *native_error);
/* 78DA0 and the settings record's E1E70/E1F10. On failure, committed stages
 * stay pinned and may be retried with the same operation and payload. */
int ssx3_autoload_restore_run(struct ssx3_autoload_restore *,int *native_error);
/* Release only the borrows of a completed operation; the manager owns the
 * actual payload and device result. */
int ssx3_autoload_restore_release(struct ssx3_autoload_restore *);
#endif
