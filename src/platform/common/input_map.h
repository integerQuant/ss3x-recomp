#ifndef SSX3_HOST_INPUT_MAP_H
#define SSX3_HOST_INPUT_MAP_H
#include "platform/common/input_sdl.h"
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
#define SSX3_HOST_INPUT_MAP_VERSION 1u
#define SSX3_HOST_INPUT_MAP_ONE 65536
#define SSX3_HOST_INPUT_MAP_MAX_ACTIONS 64u
#define SSX3_HOST_INPUT_MAP_MAX_BINDINGS 256u
#define SSX3_HOST_INPUT_MAP_SDL_JOYSTICK UINT64_C(1)
#define SSX3_HOST_INPUT_MAP_SDL_CONTROLLER UINT64_C(2)

typedef struct ssx3_host_input_map ssx3_host_input_map;
typedef enum {
    SSX3_MAP_OK = 0, SSX3_MAP_ARGUMENT, SSX3_MAP_VERSION, SSX3_MAP_PROFILE,
    SSX3_MAP_UNKNOWN_ACTION, SSX3_MAP_UNKNOWN_CONTROL, SSX3_MAP_CONFLICT,
    SSX3_MAP_SESSION, SSX3_MAP_STALE, SSX3_MAP_UNFOCUSED, SSX3_MAP_UNBOUND,
    SSX3_MAP_UNCHANGED, SSX3_MAP_EXHAUSTED, SSX3_MAP_NO_MEMORY, SSX3_MAP_CAPACITY
} ssx3_host_input_map_code;
typedef enum { SSX3_MAP_DIGITAL = 1, SSX3_MAP_SIGNED, SSX3_MAP_UNIPOLAR } ssx3_map_action_kind;
typedef enum { SSX3_MAP_SUM_CLAMP = 1, SSX3_MAP_MAX_MAGNITUDE } ssx3_map_combine;
typedef enum { SSX3_MAP_BUTTON = 1, SSX3_MAP_AXIS, SSX3_MAP_TRIGGER } ssx3_map_binding_kind;
typedef enum { SSX3_MAP_ACTIVE = 1, SSX3_MAP_SUSPENDED, SSX3_MAP_DETACHED } ssx3_map_phase;
typedef enum {
    SSX3_MAP_NO_CLEAR = 0, SSX3_MAP_FOCUS_LOST, SSX3_MAP_MISSING,
    SSX3_MAP_DISCONNECTED, SSX3_MAP_STOPPED, SSX3_MAP_REMAPPED, SSX3_MAP_REBOUND
} ssx3_map_clear_reason;

typedef struct {
    uint32_t version, reserved;
    /* Explicit native control-code namespace. SDL1/2 below are helper-produced.
       Other nonzero namespaces require a trusted native profile publisher,
       not guessed device controls. No keyboard source is implemented here. */
    uint64_t format;
    ssx3_host_input_selection identity;
    ssx3_host_input_capabilities capabilities;
    int32_t axis_codes[SSX3_HOST_INPUT_MAX_AXES];
    int32_t button_codes[64u * SSX3_HOST_INPUT_BUTTON_WORDS];
} ssx3_host_input_map_profile;
typedef struct {
    uint32_t id; /* Explicit native logical ID; no game action defaults/names. */
    ssx3_map_action_kind kind;
    ssx3_map_combine combine;
    uint32_t press_q16, release_q16; /* Digital: 0<=release<press<=ONE; analog:0. */
} ssx3_map_action;
typedef struct {
    uint32_t action_id;
    ssx3_map_binding_kind kind;
    int32_t control_code; /* Actual profile code, not guessed dense position. */
    uint32_t invert;
    int32_t polarity; /* Explicit +1/-1; negative button/trigger needs signed action. */
    int32_t minimum, center, maximum;
    uint32_t deadzone_q16, gain_q16;
    /* Axis:min<center<max. Trigger:min<max,center0. Gain1..16*ONE,
       deadzone0..ONE-1. Button calibration fields must all be0.
       Invert negates centered axes or complements triggers; button invert0. */
} ssx3_map_binding;
typedef struct {
    uint32_t version, reserved, action_count, binding_count, allow_shared_controls;
    uint64_t format;
    const ssx3_map_action *actions;
    const ssx3_map_binding *bindings;
} ssx3_host_input_map_config;
typedef struct {
    ssx3_host_input_map_code code;
    uint32_t context, index, other_index, action_id; /* Context1=action,2=binding,3=profile. */
} ssx3_map_diagnostic;
typedef struct {
    uint32_t id, active, pressed, released;
    int32_t value_q16; /* Signed[-ONE,ONE], unipolar[0,ONE], digital0/ONE. */
} ssx3_map_value;
typedef struct {
    uint64_t session, config_generation, sequence, source_packet;
    ssx3_host_input_selection identity;
    ssx3_map_phase phase;
    ssx3_map_clear_reason clear_reason;
    uint32_t action_count;
    ssx3_map_value values[SSX3_HOST_INPUT_MAP_MAX_ACTIONS];
} ssx3_host_input_map_frame;

/* Native authored semantics only. No Xbox reports, HID/button/menu mappings,
   repeat/timing/default controls, physical calibration or gameplay acceptance.
   All calls externally serialized; pointers/spans native owned and disjoint.
   Diagnostic is deliberately published on validation failure; frames and
   existing config/session state remain unchanged on every failed mutation. */
ssx3_host_input_map_code ssx3_host_input_map_profile_from_sdl(
    const ssx3_host_input_sdl_profile *, ssx3_host_input_map_profile *);
ssx3_host_input_map_code ssx3_host_input_map_validate(const ssx3_host_input_map_config *,
    const ssx3_host_input_map_profile *, ssx3_map_diagnostic *);
ssx3_host_input_map_code ssx3_host_input_map_init(ssx3_host_input_map **,
    const ssx3_host_input_map_config *, const ssx3_host_input_map_profile *, uint64_t session);
/* Copies the complete config/profile; mutating caller arrays cannot remap it.
   Actions with no bindings are explicitly disabled, not given default controls. */
ssx3_host_input_map_code ssx3_host_input_map_update(ssx3_host_input_map *, uint64_t session,
    const ssx3_host_input_report *, ssx3_host_input_map_frame *);
/* Deep copy CURRENT configuration, including prior replacements. No source
   poll or frame mutation. Valid/disjoint caller config/array spans required;
   ARGUMENT/CAPACITY preserves all outputs. No borrowed internal pointers. */
ssx3_host_input_map_code ssx3_host_input_map_export(const ssx3_host_input_map *,
    ssx3_host_input_map_config *,ssx3_map_action *,size_t action_capacity,
    ssx3_map_binding *,size_t binding_capacity);
ssx3_host_input_map_code ssx3_host_input_map_read(const ssx3_host_input_map *,
    ssx3_host_input_map_frame *);
/* Same packet+same report is UNCHANGED, preserving out. Same packet+different
   controls is STALE. Edge consumers compare sequence; reading a frame does not
   fabricate repeat/delivery. Config replacement can explicitly reevaluate the
   same retained source report under a new config generation. */
ssx3_host_input_map_code ssx3_host_input_map_clear(ssx3_host_input_map *, uint64_t session,
    ssx3_map_clear_reason, ssx3_host_input_map_frame *);
ssx3_host_input_map_code ssx3_host_input_map_resume(ssx3_host_input_map *, uint64_t session,
    ssx3_host_input_map_frame *);
/* Focus/missing suspension resumes only with a newer source packet. Disconnect/
   stop detach; bind requires a strictly larger nonreused caller session ID. */
ssx3_host_input_map_code ssx3_host_input_map_bind(ssx3_host_input_map *,
    const ssx3_host_input_map_profile *, uint64_t session, ssx3_host_input_map_frame *);
/* Atomic replacement retains logical action ID/kind roster/order, validates
   complete profile/control closure, rejects conflicts and clears old values.
   Changing the action roster or source namespace requires a new mapper. */
ssx3_host_input_map_code ssx3_host_input_map_replace(ssx3_host_input_map *,
    const ssx3_host_input_map_config *, ssx3_host_input_map_frame *, ssx3_map_diagnostic *);
ssx3_host_input_map_code ssx3_host_input_map_host_failure(ssx3_host_input_map *,
    uint64_t session, ssx3_host_input_code, ssx3_host_input_map_frame *);
ssx3_host_input_map_code ssx3_host_input_map_destroy(ssx3_host_input_map **);
#ifdef __cplusplus
}
#endif
#endif
