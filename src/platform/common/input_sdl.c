#include "platform/common/install.h"
#include <errno.h>
#include "platform/common/input_sdl.h"
#include <SDL.h>
#include <limits.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#if !SDL_VERSION_ATLEAST(2, 24, 0)
#error SDL2_2_24_or_newer_required
#endif
_Static_assert(SDL_CONTROLLER_AXIS_MAX <= SSX3_HOST_INPUT_MAX_AXES, "SDL axes exceed manager bounds");
_Static_assert(SDL_CONTROLLER_BUTTON_MAX <= 64u * SSX3_HOST_INPUT_BUTTON_WORDS, "SDL buttons exceed manager bounds");

typedef struct sdl_device {
    struct sdl_device *next;
    SDL_Joystick *joystick;
    SDL_GameController *controller;
    ssx3_host_input_sdl_profile profile;
    unsigned main_active, triggers_active, quiesced, drained, output_lost, output_uncertain;
} sdl_device;
struct ssx3_host_input_sdl {
    ssx3_host_input_sdl_config config;
    ssx3_host_input_sdl_stats stats;
    ssx3_host_input_sdl_error error;
    SDL_threadID thread;
    Uint32 subsystem;
    sdl_device *devices;
};

static int owner(ssx3_host_input_sdl *b) {
    return b && (!b->stats.initialized || b->thread == SDL_ThreadID());
}
static ssx3_host_input_code ready(ssx3_host_input_sdl *b) {
    if (!owner(b)) return SSX3_HOST_INPUT_INVALID;
    return b->stats.initialized ? SSX3_HOST_INPUT_OK : SSX3_HOST_INPUT_NOT_READY;
}
static ssx3_host_input_code error(ssx3_host_input_sdl *b, ssx3_host_input_code code,
                                  int result, const char *message) {
    b->error.code = code;
    b->error.result_available = result != 0;
    b->error.sdl_result = result;
    SDL_strlcpy(b->error.message, message ? message : SDL_GetError(), sizeof(b->error.message));
    return code;
}
static int same_selection(const ssx3_host_input_selection *a,
                          const ssx3_host_input_selection *b) {
    return a->id == b->id && a->kind == b->kind;
}
static sdl_device *find_device(ssx3_host_input_sdl *b, const ssx3_host_input_selection *s) {
    sdl_device *d;
    for (d = b->devices; d; d = d->next)
        if (same_selection(&d->profile.selection, s)) return d;
    return NULL;
}
static int selection_valid(const ssx3_host_input_selection *s) {
    return s && s->id && s->id <= (uint64_t)INT32_MAX + 1
        && (s->kind == SSX3_HOST_INPUT_PHYSICAL || s->kind == SSX3_HOST_INPUT_VIRTUAL);
}
static uint64_t instance_identity(SDL_JoystickID id) {
    return id < 0 ? 0 : (uint64_t)(uint32_t)id + 1;
}
static int index_for(const ssx3_host_input_selection *s) {
    int i, count = SDL_NumJoysticks();
    if (count < 0) return -2;
    for (i = 0; i < count; ++i) {
        SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(i);
        if (id < 0) return -2;
        if (instance_identity(id) == s->id
            && (SDL_JoystickIsVirtual(i) ? SSX3_HOST_INPUT_VIRTUAL : SSX3_HOST_INPUT_PHYSICAL)
                == s->kind) return i;
    }
    return -1;
}
static void update(ssx3_host_input_sdl *b) {
    if (b->config.view == SSX3_HOST_INPUT_SDL_CONTROLLER) SDL_GameControllerUpdate();
    else SDL_JoystickUpdate();
}
static ssx3_host_input_code profile_for(ssx3_host_input_sdl *b, sdl_device *d,
                                       ssx3_host_input_sdl_profile *out) {
    ssx3_host_input_sdl_profile p = {0};
    int axes, buttons, hats, balls, i;
    unsigned n = 0;
    p.selection = d->profile.selection;
    p.view = b->config.view;
    hats = SDL_JoystickNumHats(d->joystick);
    balls = SDL_JoystickNumBalls(d->joystick);
    if (hats < 0 || balls < 0)
        return error(b, SSX3_HOST_INPUT_BACKEND_ERROR, hats < 0 ? hats : balls, NULL);
    p.unrepresented_hats = (uint32_t)hats;
    p.unrepresented_balls = (uint32_t)balls;
    if (d->controller) {
        for (i = 0; i < SDL_CONTROLLER_AXIS_MAX; ++i)
            if (SDL_GameControllerHasAxis(d->controller, (SDL_GameControllerAxis)i))
                p.axis_codes[p.capabilities.axes++] = i;
        for (i = 0; i < SDL_CONTROLLER_BUTTON_MAX; ++i)
            if (SDL_GameControllerHasButton(d->controller, (SDL_GameControllerButton)i))
                p.button_codes[p.capabilities.buttons++] = i;
    } else {
        axes = SDL_JoystickNumAxes(d->joystick);
        buttons = SDL_JoystickNumButtons(d->joystick);
        if (axes < 0 || buttons < 0)
            return error(b, SSX3_HOST_INPUT_BACKEND_ERROR, axes < 0 ? axes : buttons, NULL);
        if (axes > (int)SSX3_HOST_INPUT_MAX_AXES
            || buttons > (int)(64u * SSX3_HOST_INPUT_BUTTON_WORDS))
            return error(b, SSX3_HOST_INPUT_UNAVAILABLE, 0, "SDL controls exceed host input bounds");
        p.capabilities.axes = (uint32_t)axes;
        p.capabilities.buttons = (uint32_t)buttons;
        for (i = 0; i < axes; ++i) p.axis_codes[i] = i;
        for (i = 0; i < buttons; ++i) p.button_codes[i] = i;
    }
    if (SDL_JoystickHasRumble(d->joystick)) {
        p.motor_codes[n++] = SSX3_HOST_INPUT_SDL_LOW_FREQUENCY;
        p.motor_codes[n++] = SSX3_HOST_INPUT_SDL_HIGH_FREQUENCY;
    }
    if (SDL_JoystickHasRumbleTriggers(d->joystick)) {
        p.motor_codes[n++] = SSX3_HOST_INPUT_SDL_LEFT_TRIGGER;
        p.motor_codes[n++] = SSX3_HOST_INPUT_SDL_RIGHT_TRIGGER;
    }
    p.capabilities.motors = n;
    *out = p;
    return SSX3_HOST_INPUT_OK;
}
static int same_profile(const ssx3_host_input_sdl_profile *a,
                        const ssx3_host_input_sdl_profile *b) {
    return a->capabilities.axes == b->capabilities.axes
        && a->capabilities.buttons == b->capabilities.buttons
        && a->capabilities.motors == b->capabilities.motors
        && a->unrepresented_hats == b->unrepresented_hats
        && a->unrepresented_balls == b->unrepresented_balls
        && !memcmp(a->axis_codes, b->axis_codes, sizeof(a->axis_codes))
        && !memcmp(a->button_codes, b->button_codes, sizeof(a->button_codes))
        && !memcmp(a->motor_codes, b->motor_codes, sizeof(a->motor_codes));
}
static ssx3_host_input_code initialize(void *opaque) {
    ssx3_host_input_sdl *b = opaque;
    SDL_version version;
    int result;
    if (!b || b->stats.initialized || b->devices) return SSX3_HOST_INPUT_BUSY;
    SDL_GetVersion(&version);
    if (version.major != 2 || version.minor < 24)
        return error(b, SSX3_HOST_INPUT_UNAVAILABLE, 0, "SDL2 runtime version below 2.24");
    b->subsystem = b->config.view == SSX3_HOST_INPUT_SDL_CONTROLLER
        ? SDL_INIT_GAMECONTROLLER : SDL_INIT_JOYSTICK;
    result = SDL_InitSubSystem(b->subsystem);
    if (result != 0) return error(b, SSX3_HOST_INPUT_BACKEND_ERROR, result, NULL);
    const struct ssx3_host_install *host = ssx3_host_install_current();
    if (host && b->subsystem == SDL_INIT_GAMECONTROLLER) {
        unsigned char *mappings = NULL;
        size_t bytes = 0;
        int e = ssx3_host_user_read(host->root, "gamecontrollerdb.txt", INT_MAX, &mappings, &bytes);
        if (!e && bytes) {
            SDL_RWops *source = SDL_RWFromConstMem(mappings, (int)bytes);
            if (!source || SDL_GameControllerAddMappingsFromRW(source, 1) < 0) e = EIO;
        }
        free(mappings);
        if (e && e != ENOENT) {
            SDL_QuitSubSystem(b->subsystem);
            return error(b, SSX3_HOST_INPUT_BACKEND_ERROR, -1, "Cannot load gamecontrollerdb.txt");
        }
    }
    b->thread = SDL_ThreadID();
    b->stats.initialized = 1;
    ++b->stats.subsystem_acquires;
    return SSX3_HOST_INPUT_OK;
}
static ssx3_host_input_code shutdown_backend(void *opaque) {
    ssx3_host_input_sdl *b = opaque;
    ssx3_host_input_code code = ready(b);
    if (code != SSX3_HOST_INPUT_OK) return code;
    if (b->devices || b->stats.owned_devices) return SSX3_HOST_INPUT_BUSY;
    SDL_QuitSubSystem(b->subsystem);
    b->stats.initialized = 0;
    ++b->stats.subsystem_releases;
    return SSX3_HOST_INPUT_OK;
}
static ssx3_host_input_code open_backend(void *opaque,
    const ssx3_host_input_selection *selection, void **out) {
    ssx3_host_input_sdl *b = opaque;
    sdl_device *d;
    int index;
    ssx3_host_input_code code = ready(b);
    if (code != SSX3_HOST_INPUT_OK) return code;
    if (!out || *out || !selection_valid(selection)) return SSX3_HOST_INPUT_INVALID;
    if (find_device(b, selection)) return SSX3_HOST_INPUT_BUSY;
    d = calloc(1, sizeof(*d));
    if (!d) return SSX3_HOST_INPUT_NO_MEMORY;
    d->profile.selection = *selection;
    SDL_LockJoysticks();
    update(b);
    index = index_for(selection);
    if (index == -2) code = error(b, SSX3_HOST_INPUT_BACKEND_ERROR, 0, NULL);
    else if (index < 0) code = SSX3_HOST_INPUT_UNAVAILABLE;
    else if (b->config.view == SSX3_HOST_INPUT_SDL_CONTROLLER && !SDL_IsGameController(index))
        code = SSX3_HOST_INPUT_UNAVAILABLE;
    else {
        SDL_ClearError();
        if (b->config.view == SSX3_HOST_INPUT_SDL_CONTROLLER) {
            d->controller = SDL_GameControllerOpen(index);
            if (d->controller) d->joystick = SDL_GameControllerGetJoystick(d->controller);
        } else d->joystick = SDL_JoystickOpen(index);
        if (!d->joystick) code = error(b, SSX3_HOST_INPUT_BACKEND_ERROR, 0, NULL);
        else if (!SDL_JoystickGetAttached(d->joystick)
            || instance_identity(SDL_JoystickInstanceID(d->joystick)) != selection->id)
            code = SSX3_HOST_INPUT_DISCONNECTED;
        else code = profile_for(b, d, &d->profile);
    }
    if (code != SSX3_HOST_INPUT_OK) {
        if (d->controller) SDL_GameControllerClose(d->controller);
        else if (d->joystick) SDL_JoystickClose(d->joystick);
        SDL_UnlockJoysticks();
        free(d);
        return code;
    }
    d->next = b->devices;
    b->devices = d;
    ++b->stats.owned_devices;
    ++b->stats.opens;
    SDL_UnlockJoysticks();
    *out = d;
    return SSX3_HOST_INPUT_OK;
}
static ssx3_host_input_code snapshot_backend(void *opaque, void *device,
    ssx3_host_input_sample *out) {
    ssx3_host_input_sdl *b = opaque;
    sdl_device *d = device;
    ssx3_host_input_sample sample = {0};
    ssx3_host_input_sdl_profile current;
    ssx3_host_input_code code = ready(b);
    uint32_t i;
    if (code != SSX3_HOST_INPUT_OK) return code;
    if (!d || !out) return SSX3_HOST_INPUT_INVALID;
    sample.identity = d->profile.selection;
    SDL_LockJoysticks();
    update(b);
    if (!SDL_JoystickGetAttached(d->joystick)) {
        SDL_UnlockJoysticks();
        *out = sample;
        return SSX3_HOST_INPUT_OK; /* Genuine absent sample for manager retirement. */
    }
    SDL_ClearError();
    code = profile_for(b, d, &current);
    if (code == SSX3_HOST_INPUT_OK && !same_profile(&d->profile, &current))
        code = error(b, SSX3_HOST_INPUT_UNAVAILABLE, 0, "SDL control binding changed; reopen explicitly");
    if (code == SSX3_HOST_INPUT_OK) {
        sample.present = 1;
        sample.capabilities = current.capabilities;
        for (i = 0; i < sample.capabilities.axes; ++i)
            sample.state.axes[i] = d->controller
                ? SDL_GameControllerGetAxis(d->controller, (SDL_GameControllerAxis)current.axis_codes[i])
                : SDL_JoystickGetAxis(d->joystick, current.axis_codes[i]);
        for (i = 0; i < sample.capabilities.buttons; ++i) {
            Uint8 pressed = d->controller
                ? SDL_GameControllerGetButton(d->controller, (SDL_GameControllerButton)current.button_codes[i])
                : SDL_JoystickGetButton(d->joystick, current.button_codes[i]);
            if (pressed) sample.state.buttons[i / 64u] |= UINT64_C(1) << (i % 64u);
        }
        if (SDL_GetError()[0]) code = error(b, SSX3_HOST_INPUT_BACKEND_ERROR, 0, NULL);
        else if (!SDL_JoystickGetAttached(d->joystick)) code = SSX3_HOST_INPUT_DISCONNECTED;
    }
    SDL_UnlockJoysticks();
    if (code != SSX3_HOST_INPUT_OK) return code;
    d->quiesced = d->drained = 0;
    *out = sample;
    return SSX3_HOST_INPUT_OK;
}
static int send_pair(sdl_device *d, int triggers, Uint16 first, Uint16 second, Uint32 duration) {
    if (d->controller)
        return triggers ? SDL_GameControllerRumbleTriggers(d->controller, first, second, duration)
                        : SDL_GameControllerRumble(d->controller, first, second, duration);
    return triggers ? SDL_JoystickRumbleTriggers(d->joystick, first, second, duration)
                    : SDL_JoystickRumble(d->joystick, first, second, duration);
}
static ssx3_host_input_code rumble_backend(void *opaque, void *device,
    const ssx3_host_input_rumble *request) {
    ssx3_host_input_sdl *b = opaque;
    sdl_device *d = device;
    ssx3_host_input_code code = ready(b);
    uint32_t i;
    int result;
    if (code != SSX3_HOST_INPUT_OK) return code;
    if (!d || !request) return SSX3_HOST_INPUT_INVALID;
    if (ssx3_host_install_current() && !ssx3_host_install_current()->rumble) return SSX3_HOST_INPUT_OK;
    if (d->output_uncertain) return error(b, SSX3_HOST_INPUT_BACKEND_ERROR, 0, "Controller output state uncertain after failed rumble");
    if (!d->profile.capabilities.motors) return SSX3_HOST_INPUT_UNAVAILABLE;
    SDL_LockJoysticks();
    if (!SDL_JoystickGetAttached(d->joystick)) {
        SDL_UnlockJoysticks();
        return SSX3_HOST_INPUT_DISCONNECTED;
    }
    for (i = 0; i < d->profile.capabilities.motors; i += 2) {
        int triggers = d->profile.motor_codes[i] == SSX3_HOST_INPUT_SDL_LEFT_TRIGGER;
        /* Failed SDK requests can leave device effects uncertain: retain
           ownership until a zero request is accepted, not just on success. */
        if (triggers) d->triggers_active |= request->motors[i] || request->motors[i + 1];
        else d->main_active |= request->motors[i] || request->motors[i + 1];
        d->quiesced = d->drained = 0;
        SDL_ClearError();
        result = send_pair(d, triggers, request->motors[i], request->motors[i + 1],
                           b->config.rumble_duration_ms);
        if (result != 0) {
            d->output_uncertain = 1;
            code = error(b, SSX3_HOST_INPUT_BACKEND_ERROR, result, NULL);
            break; /* Earlier accepted pairs remain owned; stop must clear them. */
        }
        if (triggers) d->triggers_active = request->motors[i] || request->motors[i + 1];
        else d->main_active = request->motors[i] || request->motors[i + 1];
        d->quiesced = d->drained = 0;
    }
    SDL_UnlockJoysticks();
    return code;
}
static ssx3_host_input_code stop_motors(void *opaque, void *device) {
    ssx3_host_input_sdl *b = opaque;
    sdl_device *d = device;
    ssx3_host_input_code code = ready(b);
    int result;
    if (code != SSX3_HOST_INPUT_OK) return code;
    if (!d) return SSX3_HOST_INPUT_INVALID;
    ++b->stats.stop_calls;
    SDL_LockJoysticks();
    if ((d->main_active || d->triggers_active || d->output_uncertain) && !SDL_JoystickGetAttached(d->joystick)) {
        /* The output channel is gone; no stop completion is asserted. */
        d->output_lost = 1;
        (void)error(b, SSX3_HOST_INPUT_DISCONNECTED, 0, "Detached output channel retired without motor stop");
    }
    if (code == SSX3_HOST_INPUT_OK && !d->output_lost && d->main_active) {
        SDL_ClearError();
        result = send_pair(d, 0, 0, 0, 0);
        if (result) code = error(b, SSX3_HOST_INPUT_BACKEND_ERROR, result, NULL);
        else d->main_active = 0;
    }
    if (code == SSX3_HOST_INPUT_OK && !d->output_lost && d->triggers_active) {
        SDL_ClearError();
        result = send_pair(d, 1, 0, 0, 0);
        if (result) code = error(b, SSX3_HOST_INPUT_BACKEND_ERROR, result, NULL);
        else d->triggers_active = 0;
    }
    /* SDL may suppress a zero request after an error while the actual device
       has partially applied the failed command. Retain the device. */
    if (code == SSX3_HOST_INPUT_OK && d->output_uncertain && !d->output_lost)
        code = error(b, SSX3_HOST_INPUT_BACKEND_ERROR, 0, "Controller output state uncertain after failed rumble");
    if (code == SSX3_HOST_INPUT_OK) d->quiesced = 1;
    if (code == SSX3_HOST_INPUT_OK && d->output_lost) code = SSX3_HOST_INPUT_OUTPUT_LOST;
    SDL_UnlockJoysticks();
    return code;
}
static ssx3_host_input_code drain(void *opaque, void *device) {
    ssx3_host_input_sdl *b = opaque;
    sdl_device *d = device;
    ssx3_host_input_code code = ready(b);
    if (code != SSX3_HOST_INPUT_OK) return code;
    if (!d) return SSX3_HOST_INPUT_INVALID;
    ++b->stats.drain_calls;
    SDL_LockJoysticks();
    if (!d->quiesced || (!d->output_lost && (d->main_active || d->triggers_active))) code = SSX3_HOST_INPUT_NOT_READY;
    else d->drained = 1; /* No backend jobs/buffers; actual SDL-lock boundary. */
    SDL_UnlockJoysticks();
    return code;
}
static void close_backend(void *opaque, void *device) {
    ssx3_host_input_sdl *b = opaque;
    sdl_device *d = device, **link;
    if (ready(b) != SSX3_HOST_INPUT_OK || !d || !d->quiesced || !d->drained) abort();
    for (link = &b->devices; *link && *link != d; link = &(*link)->next) {}
    if (!*link) abort();
    SDL_LockJoysticks();
    if (d->controller) SDL_GameControllerClose(d->controller);
    else SDL_JoystickClose(d->joystick);
    *link = d->next;
    --b->stats.owned_devices;
    ++b->stats.closes;
    SDL_UnlockJoysticks();
    free(d);
}

ssx3_host_input_code ssx3_host_input_sdl_create(ssx3_host_input_sdl **out,
    const ssx3_host_input_sdl_config *config) {
    ssx3_host_input_sdl *b;
    if (!out || *out || !config || !config->rumble_duration_ms
        || (config->view != SSX3_HOST_INPUT_SDL_JOYSTICK
            && config->view != SSX3_HOST_INPUT_SDL_CONTROLLER))
        return SSX3_HOST_INPUT_INVALID;
    b = calloc(1, sizeof(*b));
    if (!b) return SSX3_HOST_INPUT_NO_MEMORY;
    b->config = *config;
    *out = b;
    return SSX3_HOST_INPUT_OK;
}
ssx3_host_input_code ssx3_host_input_sdl_callbacks(ssx3_host_input_sdl *b,
    ssx3_host_input_callbacks *out) {
    ssx3_host_input_callbacks callbacks = {
        initialize, shutdown_backend, open_backend, snapshot_backend, rumble_backend,
        stop_motors, drain, close_backend, b
    };
    if (!owner(b) || !out) return SSX3_HOST_INPUT_INVALID;
    *out = callbacks;
    return SSX3_HOST_INPUT_OK;
}
ssx3_host_input_code ssx3_host_input_sdl_list(ssx3_host_input_sdl *b,
    ssx3_host_input_sdl_device_info *records, uint32_t capacity, uint32_t *count) {
    ssx3_host_input_sdl_device_info *values = NULL;
    ssx3_host_input_code code = ready(b);
    int n, i;
    if (code != SSX3_HOST_INPUT_OK) return code;
    if (!count || (!records && capacity)) return SSX3_HOST_INPUT_INVALID;
    SDL_LockJoysticks();
    update(b);
    n = SDL_NumJoysticks();
    if (n < 0) code = error(b, SSX3_HOST_INPUT_BACKEND_ERROR, n, NULL);
    else if (!records && !capacity) *count = (uint32_t)n;
    else if ((uint32_t)n > capacity) code = SSX3_HOST_INPUT_EXHAUSTED;
    else if (n && !(values = calloc((size_t)n, sizeof(*values)))) code = SSX3_HOST_INPUT_NO_MEMORY;
    else {
        for (i = 0; i < n; ++i) {
            const char *name;
            SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(i);
            if (id < 0) { code = error(b, SSX3_HOST_INPUT_BACKEND_ERROR, -1, NULL); break; }
            values[i].instance_id = id;
            values[i].selection.id = instance_identity(id);
            values[i].selection.kind = SDL_JoystickIsVirtual(i)
                ? SSX3_HOST_INPUT_VIRTUAL : SSX3_HOST_INPUT_PHYSICAL;
            values[i].is_game_controller = SDL_IsGameController(i) ? 1u : 0u;
            name = SDL_JoystickNameForIndex(i);
            if (name) {
                values[i].name_available = 1;
                values[i].name_truncated = SDL_strlcpy(values[i].name, name,
                    sizeof(values[i].name)) >= sizeof(values[i].name);
            }
            SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(i), values[i].guid, sizeof(values[i].guid));
        }
        if (code == SSX3_HOST_INPUT_OK) {
            if (n) memcpy(records, values, (size_t)n * sizeof(*values));
            *count = (uint32_t)n;
        }
    }
    SDL_UnlockJoysticks();
    free(values);
    return code;
}
ssx3_host_input_code ssx3_host_input_sdl_describe(ssx3_host_input_sdl *b,
    const ssx3_host_input_selection *selection, ssx3_host_input_sdl_profile *out) {
    sdl_device *d;
    ssx3_host_input_code code = ready(b);
    if (code != SSX3_HOST_INPUT_OK) return code;
    if (!selection_valid(selection) || !out) return SSX3_HOST_INPUT_INVALID;
    d = find_device(b, selection);
    if (!d) return SSX3_HOST_INPUT_UNAVAILABLE;
    SDL_LockJoysticks();
    if (!SDL_JoystickGetAttached(d->joystick)) code = SSX3_HOST_INPUT_DISCONNECTED;
    else *out = d->profile;
    SDL_UnlockJoysticks();
    return code;
}
ssx3_host_input_code ssx3_host_input_sdl_get_stats(ssx3_host_input_sdl *b,
    ssx3_host_input_sdl_stats *out) {
    if (!owner(b) || !out) return SSX3_HOST_INPUT_INVALID;
    *out = b->stats;
    return SSX3_HOST_INPUT_OK;
}
ssx3_host_input_code ssx3_host_input_sdl_last_error(ssx3_host_input_sdl *b,
    ssx3_host_input_sdl_error *out) {
    if (!owner(b) || !out) return SSX3_HOST_INPUT_INVALID;
    *out = b->error;
    return SSX3_HOST_INPUT_OK;
}
ssx3_host_input_code ssx3_host_input_sdl_destroy(ssx3_host_input_sdl **backend) {
    ssx3_host_input_sdl *b;
    if (!backend) return SSX3_HOST_INPUT_INVALID;
    if (!*backend) return SSX3_HOST_INPUT_OK;
    b = *backend;
    if (b->stats.initialized || b->devices) return SSX3_HOST_INPUT_BUSY;
    free(b);
    *backend = NULL;
    return SSX3_HOST_INPUT_OK;
}
