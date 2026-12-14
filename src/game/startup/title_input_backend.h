#ifndef SSX3_STARTUP_TITLE_INPUT_BACKEND_H
#define SSX3_STARTUP_TITLE_INPUT_BACKEND_H
#include "platform/common/input_sdl.h"
#define SSX3_TITLE_INPUT_BACKEND_V1 1u
#define SSX3_TITLE_INPUT_GAMEPAD_TYPE 0x274494u
#define SSX3_TITLE_INPUT_MU_TYPE 0x2743d8u
#define SSX3_TITLE_INPUT_PORTS 4u
#define SSX3_TITLE_INPUT_REPORT_BYTES 22u
typedef struct ssx3_startup_title_input_backend ssx3_startup_title_input_backend;
typedef enum { SSX3_TITLE_INPUT_OK=0, SSX3_TITLE_INPUT_ARGUMENT,
 SSX3_TITLE_INPUT_STATE, SSX3_TITLE_INPUT_THREAD, SSX3_TITLE_INPUT_NATIVE,
 SSX3_TITLE_INPUT_UNSUPPORTED, SSX3_TITLE_INPUT_LIMIT, SSX3_TITLE_INPUT_BUSY } ssx3_title_input_code;
/* Non-OK is a fail-stop native operation: no guest CPU/status/output may be
 * published. OK can carry an exact source semantic failure in status; open
 * returns handle0 and write_last_error=1 in that case. Backend errors retain
 * native diagnostics/resources and are never guessed into guest error codes. */
typedef struct { ssx3_title_input_code code; ssx3_host_input_code host;
 uint32_t status,last_error,write_last_error; } ssx3_title_input_outcome;
typedef struct { uint32_t version,initially_focused,rumble_duration_ms; }
 ssx3_title_input_config;
typedef struct { uint32_t type,count; } ssx3_title_input_preallocation;
typedef struct { uint32_t mask,previous,changes,discovered,supported;
 uint64_t generation; } ssx3_title_input_catalog;
typedef struct { ssx3_host_input_selection identity; uint64_t token;
 uint32_t handle,present; } ssx3_title_input_port_receipt;
typedef struct { uint32_t initialized,closed,live_handles,connected_mask,
 discovered,supported,feedback_supported; uint64_t generation,enumerations,
 opens,closes,reports; ssx3_host_input_sdl_stats native;
 uint32_t focused;uint64_t focus_epoch;
 ssx3_title_input_port_receipt ports[4]; }
 ssx3_title_input_receipt;
/* Explicit opt-in native LIBRARY replacement. Original driver/DMA/PFN/MMIO/IRQ
 * instructions are not run or qualified. Create is dormant; initialize owns a
 * real SDL controller subsystem through host_input, then enumerates actual
 * devices. A real empty supported roster yields mask0. No keyboard fallback.
 * All calls run serialized on creator SDL thread, including external pumping.
 * Failure keeps *owner and partially acquired resources for explicit destroy.
 * Source2753A7 two records are exactly {274494,4},{2743D8,2}. MU preallocation
 * is recognized as a source request, not supported MU presence/storage.
 */
ssx3_title_input_outcome ssx3_startup_title_input_backend_create(
 ssx3_startup_title_input_backend **,const ssx3_title_input_config *);
ssx3_title_input_outcome ssx3_startup_title_input_backend_initialize(
 ssx3_startup_title_input_backend *,uint32_t,const ssx3_title_input_preallocation *);
/* Real runtime owner: accepted preallocations are capacity requests, not a
 * source-call roster. MU has no native media owner: its catalog is empty and
 * every MU storage/open operation remains unsupported. MAIN must call refresh
 * for each real SDL inventory event; changes are accumulated until consumed.
 * This host API does not implement or claim guest USB/IRP completion. */
typedef struct {uint32_t insertions,removals,changed,current,previous,dirty;} ssx3_title_input_changes;
ssx3_title_input_outcome ssx3_startup_title_input_backend_initialize_runtime(
 ssx3_startup_title_input_backend *,uint32_t,const ssx3_title_input_preallocation *);
/* MAIN: identity is SDL joystick instance ID plus one; unknown IDs are ignored. */
ssx3_title_input_outcome ssx3_startup_title_input_backend_note_removed_runtime(
 ssx3_startup_title_input_backend *,uint64_t);
/* MAIN pump: resubmit last accepted nonzero amplitudes at 250ms intervals. */
ssx3_title_input_outcome ssx3_startup_title_input_backend_pump_runtime(
 ssx3_startup_title_input_backend *);
ssx3_title_input_outcome ssx3_startup_title_input_backend_refresh_runtime(
 ssx3_startup_title_input_backend *);
ssx3_title_input_outcome ssx3_startup_title_input_backend_catalog_runtime(
 ssx3_startup_title_input_backend *,uint32_t,ssx3_title_input_catalog *);
ssx3_title_input_outcome ssx3_startup_title_input_backend_changes_runtime(
 ssx3_startup_title_input_backend *,uint32_t,ssx3_title_input_changes *);
/* Submit actual host motor amplitudes; OK proves SDL accepted the command,
 * not guest IRP/event completion or physical actuator completion. */
ssx3_title_input_outcome ssx3_startup_title_input_backend_rumble_runtime(
 ssx3_startup_title_input_backend *,uint32_t,uint16_t,uint16_t);

/* Real inventory refresh. Stable instance IDs keep assigned port while live;
 * new supported SDL controllers fill unused ports, at most4. Removed identity
 * cannot steal its still-open logical handle. More devices stay outside title
 * capacity. Catalog returns current mask and native previous/changes; main
 * publishes original2753AC [type+4]=0,[type+8]=mask after output preflight.
 * MU/unknown catalog is UNSUPPORTED, never a fabricated no-device result. */
ssx3_title_input_outcome ssx3_startup_title_input_backend_catalog(
 ssx3_startup_title_input_backend *,uint32_t,ssx3_title_input_catalog *);
/* Original27B511 four args; selected source uses ports0..3, slot0 and pollingNULL only; other port/slot/polling profiles remain UNSUPPORTED.
 * Whole-family logical handles are opaque NONPOINTER tokens, never exposed to
 * original USB consumers. Tokens are never reused within this owner lifetime.
 * Main must veto original library dereferences/unknown entry points explicitly.
 */
ssx3_title_input_outcome ssx3_startup_title_input_backend_open(
 ssx3_startup_title_input_backend *,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t *);
ssx3_title_input_outcome ssx3_startup_title_input_backend_close(
 ssx3_startup_title_input_backend *,uint32_t);
/* Source27B74B output is22 defined bytes (packet4+gamepad18), never the24B
 * native padded object. Actual SDL mapped axes/buttons, explicit native
 * mapping and packet policy are in the contract. Runtime mode also returns
 * the last saved report on status 0x48f (disconnected), as original does.
 * Main preflights 22 bytes and publishes on status 0 or 0x48f. */
ssx3_title_input_outcome ssx3_startup_title_input_backend_report(
 ssx3_startup_title_input_backend *,uint32_t,unsigned char[SSX3_TITLE_INPUT_REPORT_BYTES]);
/* General feedback, including nonzero motors and asynchronous events, remains
 * unsupported. No actuator command, event signal,
 * status write or original asynchronous USB completion is fabricated. */
/* Exact zero/eventless startup feedback: actual focused host stop and drain;
 * no original USB or actuator completion is asserted. */
ssx3_title_input_outcome ssx3_startup_title_input_backend_zero_feedback(
 ssx3_startup_title_input_backend *,uint32_t);
ssx3_title_input_outcome ssx3_startup_title_input_backend_feedback(
 ssx3_startup_title_input_backend *,uint32_t,uint16_t,uint16_t);
ssx3_title_input_outcome ssx3_startup_title_input_backend_focus(
 ssx3_startup_title_input_backend *,uint32_t);
ssx3_title_input_outcome ssx3_startup_title_input_backend_get_receipt(
 ssx3_startup_title_input_backend *,ssx3_title_input_receipt *);
ssx3_title_input_outcome ssx3_startup_title_input_backend_last_error(
 ssx3_startup_title_input_backend *,ssx3_host_input_sdl_error *);
/* Real stop/drain/close/shutdown, preserves owner on partial native failure.
 * Caller first quiesces every bridge/API borrower; success consumes *owner. */
ssx3_title_input_outcome ssx3_startup_title_input_backend_destroy(
 ssx3_startup_title_input_backend **);
/* Exclusive original dispatcher-slot claim. Creator SDL thread only; claim
 * requires initialized backend. While held, direct mutable operations fail
 * STATE unless inside the exact original claim gateway. No source-thread
 * calls, copied claim slots, nested entry or backend destruction. Diagnostic
 * getters remain creator-only. Dispatcher owns serialization and source ACK.
 * These APIs grant native backend use only, never guest memory/ABI authority. */
ssx3_title_input_outcome ssx3_startup_title_input_backend_transport_claim(
 ssx3_startup_title_input_backend *,const void *original_slot);
ssx3_title_input_outcome ssx3_startup_title_input_backend_transport_enter(
 ssx3_startup_title_input_backend *,const void *original_slot);
ssx3_title_input_outcome ssx3_startup_title_input_backend_transport_leave(
 ssx3_startup_title_input_backend *,const void *original_slot);
ssx3_title_input_outcome ssx3_startup_title_input_backend_transport_release(
 ssx3_startup_title_input_backend *,const void *original_slot);
#endif
