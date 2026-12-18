#ifndef SSX3_NATIVE_INPUT_OWNER_H
#define SSX3_NATIVE_INPUT_OWNER_H
#include "platform/common/input_sdl.h"
struct ssx3_native_input_owner;
struct ssx3_native_replay_input;
struct ssx3_native_replay_batch;
/* Called on the actual SDL initializer thread. wake posts a real native event
 * to that thread; it must not reenter this owner. The thread drains requests
 * from its ordinary event loop with dispatch. */
typedef int (*ssx3_native_input_wake)(void *,int *native_error);
typedef int (*ssx3_native_input_background_allowed)(void *);
typedef ssx3_host_input_code (*ssx3_native_input_describe)(void *,const ssx3_host_input_selection *,ssx3_host_input_sdl_profile *);
typedef void (*ssx3_native_input_device_transition)(void *,const ssx3_host_input_selection *,uint64_t,int);
typedef ssx3_host_input_code (*ssx3_native_input_resolve_port)(void *,unsigned,ssx3_host_input_selection *,int *);
int ssx3_native_input_owner_open(struct ssx3_native_input_owner **,ssx3_host_input *,ssx3_native_input_wake,ssx3_native_input_background_allowed,ssx3_native_input_describe,ssx3_native_input_resolve_port,ssx3_native_input_device_transition,void *,int *native_error);
int ssx3_native_input_owner_capture_fd(struct ssx3_native_input_owner *);
int ssx3_native_input_owner_wait_capture(struct ssx3_native_input_owner *,uint64_t,int *);
int ssx3_native_input_owner_dispatch(struct ssx3_native_input_owner *,int *native_error);
/* MAIN may inspect after source actors are joined; it cannot itself wait for
 * an input request whose real completion requires MAIN dispatch. */
int ssx3_native_input_owner_idle(struct ssx3_native_input_owner *);
/* A nonzero token transfers ownership even when live profile discovery fails;
 * the caller must close it. Profile is written only on successful discovery. */
ssx3_host_input_code ssx3_native_input_owner_device_open(struct ssx3_native_input_owner *,const ssx3_host_input_selection *,uint64_t *,ssx3_host_input_sdl_profile *,ssx3_host_input_retirement *,int *native_error);
ssx3_host_input_code ssx3_native_input_owner_device_close(struct ssx3_native_input_owner *,uint64_t,int *native_error);
ssx3_host_input_code ssx3_native_input_owner_resolve_port(struct ssx3_native_input_owner *,unsigned,ssx3_host_input_selection *,int *,int *native_error);
ssx3_host_input_code ssx3_native_input_owner_poll(struct ssx3_native_input_owner *,uint64_t,ssx3_host_input_report *,ssx3_host_input_retirement *,int *native_error);
ssx3_host_input_code ssx3_native_input_owner_rumble(struct ssx3_native_input_owner *,uint64_t,const ssx3_host_input_rumble *,ssx3_host_input_retirement *,int *native_error);
/* Read the real devices together on the SDL owner. The caller retains the
 * replay and its lock until this synchronous request completes, then performs
 * FP conversion and publication. A claimed capture stays live through wake
 * errors, so its completed samples still have to be consumed. */
int ssx3_native_input_owner_capture(struct ssx3_native_input_owner *,struct ssx3_native_replay_input *,struct ssx3_native_replay_batch *,int *native_error);
/* Caller first joins submitters, controllers and wake delivery. */
int ssx3_native_input_owner_close(struct ssx3_native_input_owner **,int *native_error);
#endif
