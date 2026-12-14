#ifndef SSX3_NATIVE_PROCESS_UI_H
#define SSX3_NATIVE_PROCESS_UI_H
#include "frontend/first_state_owner.h"
/* Actual E2311–E23AA font phase. The process retains a partially loaded
 * owner on failure; teardown uses the same real owner. */
int ssx3_native_process_fonts_start(struct ssx3_native_first_state_process *,int *native_error);
/* E1E70 receives the actual configured game language after E1F10. */
int ssx3_native_process_locale_prepare(struct ssx3_native_first_state_process *,int *native_error);
int ssx3_native_process_locale_start(struct ssx3_native_first_state_process *,uint8_t language,int *native_error);
/* Separate source destruction points: fonts at E1FD8; locale at 762E0.
 * The actor must retire all real UI users before invoking these phases. */
int ssx3_native_process_fonts_close(struct ssx3_native_first_state_process *,int *native_error);
int ssx3_native_process_locale_close(struct ssx3_native_first_state_process *,int *native_error);
#endif
