#ifndef SSX3_NATIVE_GAMEPLAY_CANCEL_H
#define SSX3_NATIVE_GAMEPLAY_CANCEL_H
#include "services/process/runtime_cancel.h"
struct ssx3_gameplay_cancellations {
 struct ssx3_runtime_cancel simulation,two,three,three_update,five,restart,thirteen,
  fourteen,fifteen,sixteen,one,entry,pause_transition,transport,phase;
};
struct ssx3_native_gameplay_state;
int ssx3_gameplay_cancellation_busy(const struct ssx3_native_gameplay_state *);
#endif
