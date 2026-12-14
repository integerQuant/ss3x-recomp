#ifndef SSX3_HOST_INPUT_H
#define SSX3_HOST_INPUT_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define SSX3_HOST_INPUT_MAX_AXES 16u
#define SSX3_HOST_INPUT_BUTTON_WORDS 4u
#define SSX3_HOST_INPUT_MAX_MOTORS 4u
#define SSX3_HOST_INPUT_MAX_DEVICES 64u

/* Private native outcomes. No Xbox status, report, port or button mapping. */
typedef enum {
    SSX3_HOST_INPUT_OK = 0, SSX3_HOST_INPUT_INVALID,
    SSX3_HOST_INPUT_UNAVAILABLE, SSX3_HOST_INPUT_DISCONNECTED,
    SSX3_HOST_INPUT_UNFOCUSED, SSX3_HOST_INPUT_NOT_READY,
    SSX3_HOST_INPUT_BUSY, SSX3_HOST_INPUT_BACKEND_ERROR,
    SSX3_HOST_INPUT_STOPPED, SSX3_HOST_INPUT_EXHAUSTED,
    SSX3_HOST_INPUT_NO_MEMORY, SSX3_HOST_INPUT_RETIRING,
    SSX3_HOST_INPUT_OUTPUT_LOST
} ssx3_host_input_code;
typedef enum {
    SSX3_HOST_INPUT_PHYSICAL = 1, SSX3_HOST_INPUT_VIRTUAL = 2
} ssx3_host_input_kind;
typedef enum {
    SSX3_HOST_INPUT_RUNNING = 1, SSX3_HOST_INPUT_STOPPING,
    SSX3_HOST_INPUT_DRAINED, SSX3_HOST_INPUT_CLOSED
} ssx3_host_input_phase;
typedef struct ssx3_host_input ssx3_host_input;
typedef struct {
    ssx3_host_input_kind kind;
    uint64_t id; /* Explicit stable backend identity; zero is invalid. */
} ssx3_host_input_selection;
typedef struct {
    uint32_t axes, buttons, motors; /* Actually available through this backend. */
} ssx3_host_input_capabilities;
typedef struct {
    /* Opaque host control indices/raw signed values, not guest mappings.
       Entries beyond the declared capabilities must be zero. */
    int32_t axes[SSX3_HOST_INPUT_MAX_AXES];
    uint64_t buttons[SSX3_HOST_INPUT_BUTTON_WORDS];
} ssx3_host_input_state;
typedef struct {
    ssx3_host_input_selection identity;
    uint32_t present; /* Exactly 0 or 1; no implicit virtual fallback. */
    ssx3_host_input_capabilities capabilities;
    ssx3_host_input_state state;
} ssx3_host_input_sample;
typedef struct {
    ssx3_host_input_selection identity;
    ssx3_host_input_capabilities capabilities;
    ssx3_host_input_state state;
    uint64_t packet; /* Manager-owned, nonwrapping per-open change/epoch count. */
} ssx3_host_input_report;
typedef struct {
    /* Host amplitudes 0..65535; absent motor entries must be zero. */
    uint16_t motors[SSX3_HOST_INPUT_MAX_MOTORS];
} ssx3_host_input_rumble;
typedef struct {
    unsigned attempted, consumed, cleanup_attempted;
    ssx3_host_input_code cleanup;
} ssx3_host_input_retirement;
typedef struct {
    uint32_t max_devices, initially_focused; /* Capacity 1..64, focus exactly 0/1. */
} ssx3_host_input_config;
typedef struct {
    ssx3_host_input_phase phase;
    uint32_t focused, live_devices, retiring_devices;
    ssx3_host_input_code last_cleanup_error;
} ssx3_host_input_health;
typedef struct {
    /* Required init/shutdown own ONLY this manager's subsystem reference.
       A failed initialize leaves no acquired reference. Failed shutdown retains
       the reference and is retryable; success releases it exactly once. */
    ssx3_host_input_code (*initialize)(void *);
    ssx3_host_input_code (*shutdown)(void *);
    /* Success returns a real owned device for precisely the requested identity.
       Failure leaves *device NULL and rolls back all backend acquisition. */
    ssx3_host_input_code (*open)(void *, const ssx3_host_input_selection *, void **device);
    /* One coherent presence/capability/state sample. No retained output pointer. */
    ssx3_host_input_code (*snapshot)(void *, void *device, ssx3_host_input_sample *);
    /* Optional. Missing callback requires reported motor capability zero.
       UNAVAILABLE/error must be propagated, never invented rumble completion. */
    ssx3_host_input_code (*rumble)(void *, void *device, const ssx3_host_input_rumble *);
    /* Required teardown stages: stop success has stopped all owned motors and
       prevents further backend work until a new sample/rumble call. Drain
       success proves all retained asynchronous device work is quiescent.
       OUTPUT_LOST means the detached output channel is gone, not that a
       motor-stop command succeeded. Only device retirement can consume it;
       a normal reset or focus operation must propagate the outcome.
       Failed stop/drain leaves the device owned and retryable; no successful
       stage is repeated within the same focus/retirement epoch. */
    ssx3_host_input_code (*stop_motors)(void *, void *device);
    ssx3_host_input_code (*drain)(void *, void *device);
    /* Required infallible final release, invoked once ONLY after stop+drain. */
    void (*close)(void *, void *device);
    void *opaque;
} ssx3_host_input_callbacks;

/* Dormant backend-independent host module. No SDL/Steam dependency, guest
   USB/HID polling, platform bringup or input admission. The backend must obey
   the actual ownership/error contract above; callbacks cannot retain manager,
   caller buffers or reenter. One serialized lifecycle owner; a C11 trylock
   returns BUSY on concurrent/reentrant access, rather than inventing a wait.
   All argument/output spans are valid native-owned and mutually disjoint.
   Successful initialize publishes *out; any error preserves it (initially NULL). */
ssx3_host_input_code ssx3_host_input_init(ssx3_host_input **out,
    const ssx3_host_input_config *, const ssx3_host_input_callbacks *);
ssx3_host_input_code ssx3_host_input_open(ssx3_host_input *,
    const ssx3_host_input_selection *, uint64_t *token);
/* Retains a real device without sampling while unfocused; normal focus gates
 * remain in force for reads, polling, capabilities and rumble. */
ssx3_host_input_code ssx3_host_input_open_unarmed(ssx3_host_input *,
    const ssx3_host_input_selection *, uint64_t *token);
ssx3_host_input_code ssx3_host_input_open_unarmed_retirement(ssx3_host_input *,const ssx3_host_input_selection *,uint64_t *,ssx3_host_input_retirement *);
/* Poll snapshots once, validates and publishes atomically. Changes to controls,
   capabilities or a revoked focus/error epoch increment packet; unchanged
   samples retain it. Errors preserve all caller outputs and invalidate cached
   access. A disconnect retires the device; failed cleanup retains private
   ownership and is visible in health, never mistaken for successful release. */
/* A real snapshot without changing focus or actuator quiescence. The caller
 * must own an SDL controller and verify background events are enabled. */
ssx3_host_input_code ssx3_host_input_poll_background_controller(
    ssx3_host_input *,uint64_t,ssx3_host_input_report *);
/* Real SDL controller output; the caller must verify background events.
 * Device retirement still stops and drains the actual backend. */
ssx3_host_input_code ssx3_host_input_rumble_background_controller(
    ssx3_host_input *,uint64_t,const ssx3_host_input_rumble *);
ssx3_host_input_code ssx3_host_input_poll(ssx3_host_input *, uint64_t,
    ssx3_host_input_report *);
ssx3_host_input_code ssx3_host_input_poll_retirement(ssx3_host_input *,uint64_t,ssx3_host_input_report *,int,ssx3_host_input_retirement *);
ssx3_host_input_code ssx3_host_input_read(ssx3_host_input *, uint64_t,
    ssx3_host_input_report *);
ssx3_host_input_code ssx3_host_input_get_state(ssx3_host_input *, uint64_t,
    ssx3_host_input_state *, uint64_t *packet);
ssx3_host_input_code ssx3_host_input_get_capabilities(ssx3_host_input *, uint64_t,
    ssx3_host_input_capabilities *);
/* Synchronous host zero-reset: real stop and drain while focused. This is
 * not a claim about Xbox USB completion or physical actuator state. */
ssx3_host_input_code ssx3_host_input_reset_motors(ssx3_host_input *, uint64_t);
ssx3_host_input_code ssx3_host_input_set_rumble(ssx3_host_input *, uint64_t,
    const ssx3_host_input_rumble *);
ssx3_host_input_code ssx3_host_input_rumble_retirement(ssx3_host_input *,uint64_t,const ssx3_host_input_rumble *,int,ssx3_host_input_retirement *);
/* Focus loss revokes cached input before stopping/draining all opened devices.
   A failed drain cannot be bypassed by focus gain; retry loss first. Focus gain
   starts a new sample epoch and does not fabricate neutral/present input. */
ssx3_host_input_code ssx3_host_input_set_focus(ssx3_host_input *, uint32_t focused);
ssx3_host_input_code ssx3_host_input_close(ssx3_host_input *, uint64_t);
/* Stop revokes admission and retires every resource. Failed cleanup keeps the
   manager STOPPING; successful stages persist across retries. Shutdown runs
   only after all devices close, and releases the owned subsystem once. */
ssx3_host_input_code ssx3_host_input_stop(ssx3_host_input *);
ssx3_host_input_code ssx3_host_input_shutdown(ssx3_host_input *);
ssx3_host_input_code ssx3_host_input_get_health(ssx3_host_input *, ssx3_host_input_health *);
/* Lifecycle owner must quiesce all API callers before destroy. Failure preserves
   *manager and owned resources for retry. NULL *manager is already destroyed. */
ssx3_host_input_code ssx3_host_input_destroy(ssx3_host_input **manager);
#ifdef __cplusplus
}
#endif
#endif
