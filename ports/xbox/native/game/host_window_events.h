#ifndef SSX3_HOST_WINDOW_EVENTS_H
#define SSX3_HOST_WINDOW_EVENTS_H
#include "host_frame_present.h"
typedef struct ssx3_host_window_events ssx3_host_window_events;
enum ssx3_window_events_code {SSX3_WINDOW_EVENTS_OK=0,SSX3_WINDOW_EVENTS_ARGUMENT,
 SSX3_WINDOW_EVENTS_LIMIT,SSX3_WINDOW_EVENTS_RESOURCES,SSX3_WINDOW_EVENTS_THREAD,
 SSX3_WINDOW_EVENTS_BUSY,SSX3_WINDOW_EVENTS_SOURCE,SSX3_WINDOW_EVENTS_STATE,
 SSX3_WINDOW_EVENTS_SESSION,SSX3_WINDOW_EVENTS_CLOSED};
enum ssx3_window_event_kind {SSX3_WINDOW_EVENT_RESIZE=1,SSX3_WINDOW_EVENT_MINIMIZE,
 SSX3_WINDOW_EVENT_RESTORE,SSX3_WINDOW_EVENT_CLOSE};
enum ssx3_window_events_code ssx3_host_window_events_cooperative_close(ssx3_host_window_events *);
struct ssx3_window_events_options {unsigned version,flags,capacity;};
struct ssx3_window_event_fact {uint64_t sequence,binding_generation,session_generation;
 uint32_t window_id,timestamp;enum ssx3_window_event_kind kind;int32_t data1,data2;};
struct ssx3_window_event_receipt {struct ssx3_window_event_fact fact;
 uint32_t resulting_window_id,cancelled_old_window_events;unsigned no_operation,close_requested;};
struct ssx3_window_events_state {uint64_t owner_generation,binding_generation,session_generation;
 uint64_t captured,applied,cancelled;uint32_t window_id,pending,backpressure,close_requested;
 enum ssx3_frame_present_code session_error;};
/* Native queued-event policy, never physical resize/minimize/focus evidence.
 * Exact ORIGINAL stable frame-present owner** remains live until unbind/rebind/
 * bridge destroy; native valid/disjoint spans and caller serialized SDK queue,
 * window ownership, calls and final lifetime. Main/creator pthread only.
 * Bind actual session generation/windowID and SDL_GetWindowFromID object via
 * per-window SDK userdata ownership; one bridge per presentation window. The
 * separate keyboard-delivery window remains foreign. No competing consumer of
 * this presentation window's selected resize/minimize/restore/close facts.
 *
 * collect performs actual SDL_PumpEvents then ONE immediate SDL_FilterEvents;
 * callback only copies<=capacity1..32 selected scalar facts, no SDK/session
 * calls, getters or allocations. Every keyboard/controller/focus/QUIT and all
 * foreign-window events remain intact/in order. Excess selected facts stay in
 * SDK queue (backpressure). No global hints/filter install or event-state edits.
 * Cannot collect over pending facts. step applies ONE captured head outside
 * filter: resize actual session, minimize pause, restore resume, close pause+
 * close_requested only (never destroy/present ACK). Cooperative close admission
 * leaves presentation ownership untouched while applying the actual close fact.
 * BUSY/error keeps head and
 * exact order for explicit retry; discard explicitly cancels captured facts.
 *
 * Session resize replaces its actual SDL window. After positive verified new
 * ID, rebind actual SDK window locally, and CANCEL remaining captured old-ID
 * facts with count in receipt; never relabel/replay them to the new window.
 * SDL queued old-ID facts are left foreign. Duplicate same-size resize is a
 * checked no-op, avoiding an SDK SIZE_CHANGED feedback loop. External source
 * replacement/withdrawal denies action; explicit rebind requires empty queue.
 * Receipts are copied diagnostics of actual actions/cancellations, not leases
 * or physical/source authority. Close sticky until explicit rebind. Pending
 * facts BUSY before destroy; discard first. Own SDL window data cleared only
 * for exact registered object, no SDL_Quit/window destroy or source ownership
 * transfer. P1 C/H unchanged; no general input/presentation/title permission.
 */
enum ssx3_window_events_code ssx3_host_window_events_create(ssx3_host_window_events **,
 ssx3_host_frame_present **original_session_owner,const struct ssx3_window_events_options *);
enum ssx3_window_events_code ssx3_host_window_events_collect(ssx3_host_window_events *);
/* Copy the oldest captured fact without consuming/applying it or consulting
 * the SDK/session. Creator-thread only, disjoint output; STATE if empty.
 * May inspect a stale source binding. The copied fact conveys no authority. */
enum ssx3_window_events_code ssx3_host_window_events_peek(ssx3_host_window_events *,struct ssx3_window_event_fact *);
enum ssx3_window_events_code ssx3_host_window_events_step(ssx3_host_window_events *,struct ssx3_window_event_receipt *);
enum ssx3_window_events_code ssx3_host_window_events_discard(ssx3_host_window_events *);
enum ssx3_window_events_code ssx3_host_window_events_rebind(ssx3_host_window_events *,ssx3_host_frame_present **original_session_owner);
enum ssx3_window_events_code ssx3_host_window_events_get_state(ssx3_host_window_events *,struct ssx3_window_events_state *);
enum ssx3_window_events_code ssx3_host_window_events_destroy(ssx3_host_window_events **);
#endif
