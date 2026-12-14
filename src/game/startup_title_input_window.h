#ifndef SSX3_STARTUP_TITLE_INPUT_WINDOW_H
#define SSX3_STARTUP_TITLE_INPUT_WINDOW_H
#include "startup_title_input_dispatch.h"
#define SSX3_TITLE_INPUT_WINDOW_V1 1u
typedef struct ssx3_startup_title_input_window ssx3_startup_title_input_window;
typedef enum {SSX3_INPUT_WINDOW_OK=0,SSX3_INPUT_WINDOW_ARGUMENT,
 SSX3_INPUT_WINDOW_THREAD,SSX3_INPUT_WINDOW_STATE,SSX3_INPUT_WINDOW_BUSY,
 SSX3_INPUT_WINDOW_SOURCE,SSX3_INPUT_WINDOW_NATIVE,SSX3_INPUT_WINDOW_LIMIT,
 SSX3_INPUT_WINDOW_DISPATCH} ssx3_input_window_code;
typedef struct {ssx3_input_window_code code;int native_error;uint32_t lower_code,consumed;
 ssx3_input_dispatch_outcome dispatch;} ssx3_input_window_outcome;
/* Parent-issued original native shown-window loan. No caller SDL pointer/ID
 * adoption. Actual host_native_window owner/session/event objects and their
 * exact original owner slots/generations authenticate this particular window.
 * Retain blocks replacement/destruction until positive release, or MAIN must
 * hold an equivalent explicit owner lifetime. SOURCE cannot acquire/get it. */
typedef struct {const void *owner,*original_owner_slot,*session_owner,
 *original_session_slot,*event_owner,*original_event_slot;
 void *sdl_window;uint64_t generation,session_generation,binding_generation;
 uint32_t window_id;} ssx3_input_window_parent_value;
typedef struct {const ssx3_input_window_parent_value *value;
 uint64_t generation,lease;} ssx3_input_window_parent_view;
typedef struct {
 ssx3_input_window_outcome (*retain)(void *,ssx3_input_window_parent_view *);
 /* PURE cached original-slot/generation/lifetime check, no SDK/getter/mutex.
  * Current parent/window stays retained and immutable through sample/dispatch. */
 int (*validate)(void *,const ssx3_input_window_parent_view *);
 ssx3_input_window_outcome (*release)(void *,ssx3_input_window_parent_view *);
 void *opaque;
} ssx3_input_window_parent_callbacks;
typedef struct {uint64_t generation,samples,epoch,parent_generation,
 session_generation,binding_generation;uint32_t window_id,keyboard_window_id,
 observed_flags,focused,attached,retained,closing;char driver[16];}
 ssx3_input_window_info;
/* Actual process MAIN and creator only. Acquires the exact parent loan, checks
 * SDL_GetWindowFromID/ID against its actual issued SDL pointer, x11/wayland
 * driver and SHOWN|RESIZABLE window, then marks one private per-window userdata
 * key. No SDL init/window create/environment/hints/global filters or event drain.
 * Partial owner remains cleanup-only; destroy releases actual loan positively. */
ssx3_input_window_outcome ssx3_startup_title_input_window_create(
 ssx3_startup_title_input_window **,const ssx3_input_window_parent_callbacks *);
/* Runs real PumpEvents/GetWindowFlags/GetKeyboardFocus on creator MAIN UNDER
 * dispatch serialization lock, via focus_refresh. Source publication cannot
 * race sampling/accepted loss. Flags and actual keyboard-focus pointer must
 * agree; positive focus additionally requires shown/nonhidden/nonminimized.
 * Consumes NO SDL events: foreign/own focus, keyboard/controller/QUIT order
 * remains with existing native queue owner. Receipt epoch is an actual SDK
 * snapshot sequence, not a claimed physical focus event/time/press.
 * Changed focus revokes all older reports; regain requires a new actual poll. */
ssx3_input_window_outcome ssx3_startup_title_input_window_sample(
 ssx3_startup_title_input_window *,ssx3_startup_title_input_dispatch *);
/* PURE exact registered own focus slot and cached original parent validation,
 * no SDK/getter/lock. Compose this from dispatch callbacks.validate_focus. */
int ssx3_startup_title_input_window_validate_focus(const ssx3_startup_title_input_window *,
 const ssx3_input_dispatch_focus *);
/* Explicit MAIN native focus withdrawal under dispatch lock, then forgets
 * dispatch pointer. Does not report a fake OS focus event or close the window.
 * Detach before dispatcher quiesce/destroy and before this window bridge dies. */
ssx3_input_window_outcome ssx3_startup_title_input_window_detach(
 ssx3_startup_title_input_window *);
ssx3_input_window_outcome ssx3_startup_title_input_window_get_info(
 ssx3_startup_title_input_window *,ssx3_input_window_info *);
ssx3_input_window_outcome ssx3_startup_title_input_window_destroy(
 ssx3_startup_title_input_window **);
#endif
