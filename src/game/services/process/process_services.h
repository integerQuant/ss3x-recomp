#ifndef SSX3_NATIVE_PROCESS_SERVICES_H
#define SSX3_NATIVE_PROCESS_SERVICES_H
#include "services/io/file_channel.h"
#include "services/process/game_scheduler.h"
struct ssx3_native_process_services;
/* These phases execute at the real process actor's corresponding startup
 * calls; the surrounding game owns intervening initializers and callbacks. */
int ssx3_native_process_services_actor_open(struct ssx3_native_process_services **,int *);
int ssx3_native_process_services_clock_open(struct ssx3_native_process_services *,int *);
int ssx3_native_process_services_files_open(struct ssx3_native_process_services *,ssx3_image_fs *,struct ssx3_native_file_result *);
struct ssx3_process_callbacks *ssx3_native_process_services_callbacks(struct ssx3_native_process_services *);
struct ssx3_native_game_scheduler *ssx3_native_process_services_scheduler(struct ssx3_native_process_services *);
struct ssx3_native_timer_service *ssx3_native_process_services_timers(struct ssx3_native_process_services *);
struct ssx3_native_file_channel *ssx3_native_process_services_files(struct ssx3_native_process_services *);
/* Stop real clients and unregister their ordinary and tick callbacks before
 * reverse shutdown. Registered callbacks and active dispatch both retain the
 * process owner; teardown never removes a client's registration itself.
 * Tick callback contexts remain live until clock_close joins the worker: it
 * may already have copied a callback before its registration was removed.
 * Every failed phase keeps still-owned resources reachable for retry. */
int ssx3_native_process_services_files_close(struct ssx3_native_process_services *,struct ssx3_native_file_result *);
int ssx3_native_process_services_clock_close(struct ssx3_native_process_services *,int *,int *retired);
int ssx3_native_process_services_actor_close(struct ssx3_native_process_services **,int *);
#endif
