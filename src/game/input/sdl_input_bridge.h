#ifndef SSX3_NATIVE_SDL_INPUT_BRIDGE_H
#define SSX3_NATIVE_SDL_INPUT_BRIDGE_H
#include "input/input_owner.h"
#include "input/controller.h"
#include "platform/common/input_sdl.h"
#include <stdint.h>
struct ssx3_native_sdl_input_bridge;
struct ssx3_native_input_signal {void (*notify)(void *);void *context;};
/* MAIN/SDL initializer thread owns creation, pump and destruction. Its normal
 * event loop calls pump after waking and periodically for rumble refresh. */
int ssx3_native_sdl_input_bridge_open(struct ssx3_native_sdl_input_bridge **,ssx3_host_input *,ssx3_host_input_sdl *,struct ssx3_native_input_signal,int *native_error);
struct ssx3_native_input_owner *ssx3_native_sdl_input_bridge_owner(struct ssx3_native_sdl_input_bridge *);
ssx3_host_input_code ssx3_native_sdl_input_bridge_list(struct ssx3_native_sdl_input_bridge *,ssx3_host_input_sdl_device_info *,uint32_t,uint32_t *,int *native_error);
ssx3_host_input_code ssx3_native_sdl_input_bridge_profile(struct ssx3_native_sdl_input_bridge *,const ssx3_host_input_selection *,ssx3_host_input_sdl_profile *,int *native_error);
int ssx3_native_sdl_input_bridge_port_snapshot(const struct ssx3_native_sdl_input_bridge *,unsigned,ssx3_host_input_selection *,uint64_t *);
uint32_t ssx3_native_sdl_input_bridge_event_type(const struct ssx3_native_sdl_input_bridge *);
int ssx3_native_sdl_input_bridge_pump(struct ssx3_native_sdl_input_bridge *,struct ssx3_native_controller *const *,size_t,struct ssx3_native_controller_result *);
int ssx3_native_sdl_input_bridge_close(struct ssx3_native_sdl_input_bridge **,int *native_error);
#endif
