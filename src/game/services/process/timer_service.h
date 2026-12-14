#ifndef SSX3_NATIVE_TIMER_SERVICE_H
#define SSX3_NATIVE_TIMER_SERVICE_H
#include <stdint.h>
struct ssx3_native_timer_service;
typedef void (*ssx3_native_timer_callback)(void *);
typedef void (*ssx3_native_timer_failure)(void *,int);
struct ssx3_native_timer_handle {uint16_t slot,generation;};
int ssx3_native_timer_service_open(struct ssx3_native_timer_service **,int *error);
/* One-shot; callback context remains live through timer cancellation and any
 * already-running callback. The service owns 63 slots shared by all clients. */
int ssx3_native_timer_arm_one_shot(struct ssx3_native_timer_service *,uint32_t delay_ms,ssx3_native_timer_callback,ssx3_native_timer_failure,void *,struct ssx3_native_timer_handle *,int *error);
int ssx3_native_timer_cancel(struct ssx3_native_timer_service *,struct ssx3_native_timer_handle,int *error);
int ssx3_native_timer_service_status(struct ssx3_native_timer_service *);
int ssx3_native_timer_service_wait_context(struct ssx3_native_timer_service *,void *context,int *error);
int ssx3_native_timer_service_close(struct ssx3_native_timer_service **,int *error);
#endif
