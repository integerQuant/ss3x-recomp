#ifndef SSX3_NATIVE_MAIN_INPUT_SESSION_H
#define SSX3_NATIVE_MAIN_INPUT_SESSION_H
#include "input/sdl_input_bridge.h"
#include <SDL.h>
struct ssx3_native_main_input_session;
struct ssx3_host_menu_input;
/* MAIN owns host, backend, window and graphics; they outlive this session.
 * The process owns four returned controller objects and stops/joins every
 * sampler before rebinding or closing them. */
int ssx3_native_main_input_open(struct ssx3_native_main_input_session **,ssx3_host_input *,ssx3_host_input_sdl *,SDL_Window *,struct ssx3_host_menu_input *,struct ssx3_native_input_signal,uint32_t refresh_ms,uint32_t duration_ms,struct ssx3_native_controller_result *);
int ssx3_native_main_input_set_geometry(struct ssx3_native_main_input_session *,uint32_t,uint32_t,unsigned);
struct ssx3_native_controller *ssx3_native_main_input_controller(struct ssx3_native_main_input_session *,unsigned);
ssx3_host_input_code ssx3_native_main_input_roster(struct ssx3_native_main_input_session *,ssx3_host_input_sdl_device_info *,uint32_t,uint32_t *,int *);
/* Explicit real SDL identity and process-owned user mapping; no device is
 * selected from a GUID or guessed roster position. Sampling must be stopped. */
int ssx3_native_main_input_bind(struct ssx3_native_main_input_session *,unsigned,const ssx3_host_input_selection *,const ssx3_host_input_map_config *,const struct ssx3_native_control_binding *,size_t,int,int,struct ssx3_native_controller_result *);
int ssx3_native_main_input_unbind(struct ssx3_native_main_input_session *,unsigned,struct ssx3_native_controller_result *);
/* MAIN dispatches queued requests and real rumble refresh before servicing
 * window events. Never wait for a source actor from this dispatch. */
int ssx3_native_main_input_port_snapshot(struct ssx3_native_main_input_session *,unsigned,ssx3_host_input_selection *,uint64_t *);
uint64_t ssx3_native_main_input_poll_deadline(const struct ssx3_native_main_input_session *);
int ssx3_native_main_input_capture_fd(struct ssx3_native_main_input_session *);
int ssx3_native_main_input_service_pending(struct ssx3_native_main_input_session *);
int ssx3_native_main_input_service_until(struct ssx3_native_main_input_session *,uint64_t);
int ssx3_native_main_input_dispatch(struct ssx3_native_main_input_session *,struct ssx3_native_controller_result *);
/* MAIN transfers the actual replacement SDL window after the window owner
 * has committed a resize/recreation. Device sessions remain owned. */
int ssx3_native_main_input_set_window(struct ssx3_native_main_input_session *,SDL_Window *);
int ssx3_native_main_input_close(struct ssx3_native_main_input_session **,struct ssx3_native_controller_result *);
#endif
