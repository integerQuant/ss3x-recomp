#ifndef SSX3_HOST_INPUT_SDL_H
#define SSX3_HOST_INPUT_SDL_H
#include "platform/common/input.h"
#ifdef __cplusplus
extern "C" {
#endif

#define SSX3_HOST_INPUT_SDL_NAME_BYTES 128u
typedef struct ssx3_host_input_sdl ssx3_host_input_sdl;
typedef enum {
    SSX3_HOST_INPUT_SDL_JOYSTICK = 1,
    SSX3_HOST_INPUT_SDL_CONTROLLER = 2
} ssx3_host_input_sdl_view;
typedef enum {
    SSX3_HOST_INPUT_SDL_LOW_FREQUENCY = 1,
    SSX3_HOST_INPUT_SDL_HIGH_FREQUENCY = 2,
    SSX3_HOST_INPUT_SDL_LEFT_TRIGGER = 3,
    SSX3_HOST_INPUT_SDL_RIGHT_TRIGGER = 4
} ssx3_host_input_sdl_motor;
typedef struct {
    ssx3_host_input_sdl_view view;
    uint32_t rumble_duration_ms; /* Required nonzero duration; no title default. */
} ssx3_host_input_sdl_config;
typedef struct {
    ssx3_host_input_selection selection;
    int32_t instance_id;
    uint32_t is_game_controller, name_available, name_truncated;
    char name[SSX3_HOST_INPUT_SDL_NAME_BYTES], guid[33];
} ssx3_host_input_sdl_device_info;
typedef struct {
    ssx3_host_input_selection selection;
    ssx3_host_input_sdl_view view;
    ssx3_host_input_capabilities capabilities;
    /* Raw joystick indices or SDL_GameControllerAxis/Button enum values.
       Dense host positions contain ONLY controls present in SDL's mapping.
       SDL controller mapping presence is not physical-device proof. */
    int32_t axis_codes[SSX3_HOST_INPUT_MAX_AXES];
    int32_t button_codes[64u * SSX3_HOST_INPUT_BUTTON_WORDS];
    uint32_t motor_codes[SSX3_HOST_INPUT_MAX_MOTORS];
    uint32_t unrepresented_hats, unrepresented_balls;
} ssx3_host_input_sdl_profile;
typedef struct {
    uint32_t initialized, owned_devices;
    uint64_t subsystem_acquires, subsystem_releases, opens, closes, stop_calls, drain_calls;
} ssx3_host_input_sdl_stats;
typedef struct {
    ssx3_host_input_code code;
    uint32_t result_available; /* 1 only when an SDL integer result is available. */
    int32_t sdl_result;
    char message[256];
} ssx3_host_input_sdl_error;

/* Actual prepared SDL2 adapter, dormant until main selects it. Requires SDL2
   >=2.24, not SDL3/Steam Input, guest USB/HID or a supported-platform claim.
   Create does not initialize SDL. Export callbacks, then host_input_init owns
   one SDL subsystem reference. All active calls must run on that initializer's
   SDL thread and be serialized with manager calls and backend metadata access.
   Main owns window/focus events and exclusive actuator use for selected devices;
   this module neither consumes SDL events nor changes global SDL hints.
   Native spans must be valid, owned and mutually disjoint. Errors preserve out. */
ssx3_host_input_code ssx3_host_input_sdl_create(ssx3_host_input_sdl **,
    const ssx3_host_input_sdl_config *);
ssx3_host_input_code ssx3_host_input_sdl_callbacks(ssx3_host_input_sdl *,
    ssx3_host_input_callbacks *);
/* IDs are nonzero SDL instance-id+1, stable across device-index shifts for one
   live connection/session. A reconnect needs a new explicit identity/open;
   GUID/name are metadata, not unique or authenticated persistent identities.
   NULL records/capacity0 queries count. Too-small nonzero capacity preserves
   records AND count and returns EXHAUSTED, never a truncated device roster. */
ssx3_host_input_code ssx3_host_input_sdl_list(ssx3_host_input_sdl *,
    ssx3_host_input_sdl_device_info *, uint32_t capacity, uint32_t *count);
/* Frozen exact open binding, not a synthetic Xbox mapping or fresh presence
   sample. Raw hats/balls are reported as unrepresented, not dropped silently.
   Mapping/control-layout changes fail closed until an explicit new open. */
ssx3_host_input_code ssx3_host_input_sdl_describe(ssx3_host_input_sdl *,
    const ssx3_host_input_selection *, ssx3_host_input_sdl_profile *);
ssx3_host_input_code ssx3_host_input_sdl_get_stats(ssx3_host_input_sdl *,
    ssx3_host_input_sdl_stats *);
ssx3_host_input_code ssx3_host_input_sdl_last_error(ssx3_host_input_sdl *,
    ssx3_host_input_sdl_error *);
/* Backend owns no asynchronous jobs or retained caller buffers. Drain proves
   its synchronous callback/SDL-lock boundary after accepted zero-rumble, not
   USB/HID transport or actuator completion. A disconnected device with owned
   outstanding/uncertain rumble fails stop explicitly and retains its resource; no
   fabricated hardware stop or implicit abandonment permits teardown. */
ssx3_host_input_code ssx3_host_input_sdl_destroy(ssx3_host_input_sdl **);
/* Destroy refuses while the manager owns a subsystem/device reference. */
#ifdef __cplusplus
}
#endif
#endif
