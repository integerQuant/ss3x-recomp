#ifndef SSX3_NATIVE_FIRST_STATE_LOCALE_PHASE_H
#define SSX3_NATIVE_FIRST_STATE_LOCALE_PHASE_H
#include "frontend/first_state_owner.h"
/* 801D1: after the real renderer texture-mark snapshot and before the renderer
 * clear-color operation, release the source overlay locale group. */
int ssx3_native_first_state_locale_leave_overlay(struct ssx3_native_first_state *,int *native_error);
#endif
