#ifndef SSX3_NATIVE_GAME_SCHEDULER_H
#define SSX3_NATIVE_GAME_SCHEDULER_H
#include "services/process/process_callbacks.h"
#include "services/process/timer_service.h"
struct ssx3_native_game_scheduler;
struct ssx3_native_fixed_clock;
int ssx3_native_game_scheduler_open(struct ssx3_native_game_scheduler **,struct ssx3_process_callbacks *,struct ssx3_native_timer_service *,int *native_error);
struct ssx3_process_callbacks *ssx3_native_game_scheduler_callbacks(struct ssx3_native_game_scheduler *);
int ssx3_native_game_scheduler_error(const struct ssx3_native_game_scheduler *);
uint32_t ssx3_native_game_scheduler_elapsed_ticks(const struct ssx3_native_game_scheduler *);
uint32_t ssx3_native_game_scheduler_frequency(const struct ssx3_native_game_scheduler *);
int ssx3_native_game_scheduler_clock_snapshot(struct ssx3_native_game_scheduler *,struct ssx3_native_fixed_clock *);
int ssx3_native_game_scheduler_set_tick_callback(struct ssx3_native_game_scheduler *,unsigned,ssx3_native_tick_callback,void *);
int ssx3_native_game_scheduler_tick_callbacks_empty(struct ssx3_native_game_scheduler *);
/* Retire all callback registrations and channels before stopping the owner. */
int ssx3_native_game_scheduler_close(struct ssx3_native_game_scheduler **,int *native_error);
#endif
