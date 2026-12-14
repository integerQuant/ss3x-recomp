/* READ-ONLY PROPOSAL. Implementation belongs to existing startup owner. */
#ifndef SSX3_STARTUP_LOADING_GRAPHICS_H
#define SSX3_STARTUP_LOADING_GRAPHICS_H
#include "startup/graphics.h"
#include "rendering/buffers/loading_ui_protocol.h"
typedef struct ssx3_startup_loading_graphics ssx3_startup_loading_graphics;
typedef struct ssx3_startup_loading_producer ssx3_startup_loading_producer;
struct ssx3_loading_source_binding {
 const void *owner,*original_slot;uint64_t generation;
 ssx3_loading_material_loan *materials[2]; /* Exact G4 original owner slots. */
 /* SOURCE-only PURE source authority. Called only on actual SOURCE actor
  * before queue publication, never MAIN. No getters/SDK/locks/recursive validators.
  * Proves exact G1 actual call/source buffers/shaders/state/default writer
  * exclusion, current actor and frame order. Native child independently
  * validates retained core/service/factory/resource generations. */
 int (*current)(void *,const struct ssx3_loading_source_binding *,const SourceOpcodeFrameRequest *);
 int (*quiet)(void *,const struct ssx3_loading_source_binding *);
 void *opaque;
};
/* MAIN: phase8 closed startup producer, completed current reset, current
 * window/core, no pending startup ACK/work; acquire current root/resource
 * holds and two G4 material native holds. Does not reset source phase8,
 * replay startup8, allocate a new device/window or execute source instructions.
 * ERROR may return a cleanup-only original owner. */
ssx3_native_graphics_outcome ssx3_startup_loading_graphics_create(
 ssx3_startup_loading_graphics **,ssx3_startup_native_graphics *,
 const struct ssx3_loading_source_binding *);
/* SOURCE once, same retained endpoint across frame epochs. Actual X03 birth
 * #2 fits existing lifetime producer_slots2; never reopen per frame. */
ssx3_native_graphics_outcome ssx3_startup_loading_graphics_producer_open(
 ssx3_startup_loading_graphics *,ssx3_startup_loading_producer **);
/* Authenticates actual SOURCE actor/call, copies complete request, then
 * release-seals one stable registered child slot and submits
 * schema1/op7: correlation=token; parent/resource exact current generations;
 * arguments={1,tokenLo,tokenHi,opcode,color_index,0...0}. No pointers/FDs/raw
 * Vk handles encoded. One opcode per actual original native CALL. DRAW is
 * ONE actual22BFF0(6,start,4), never a future second source CALL. */
ssx3_native_graphics_outcome ssx3_startup_loading_graphics_submit(
 ssx3_startup_loading_producer *,const SourceOpcodeFrameRequest *,
 struct ssx3_loading_native_receipt *);
/* SAME token/job; FULL before submit may retry submission, but actual queued
 * work, GPU pending or WSI BUSY only resumes existing work. No duplicate draw,
 * clear, present, result publication or source completion. */
ssx3_native_graphics_outcome ssx3_startup_loading_graphics_resume(
 ssx3_startup_loading_producer *,struct ssx3_loading_native_receipt *);
/* MAIN pump uses SAME existing native_gpu_window service/window exactly once.
 * Routes only this child's exact op7 present ticket to real READBACK source
 * and same-window present/retry/ACK. Existing phase8 startup receipt stays
 * historical. Existing startup core pump dispatches to this child while live;
 * callers never separately pump both paths in the same iteration. */
ssx3_native_graphics_outcome ssx3_startup_loading_graphics_pump(
 ssx3_startup_loading_graphics *,ssx3_native_graphics_progress *);
/* MAIN explicit failed-candidate settlement/discard. No fake successful ACK;
 * terminal window disposal uses existing exact receipt abandonment rules.
 * Actual draw/clear pending remains uncertain after disposal-only settlement.
 * SOURCE resume drains normal result/release/ACKABLE/ACK; MAIN RETIRE later
 * consumes request slot. No frame epoch advances on failure. Operation complete1 requires actual
 * MAIN RETIRE after source result release/ACK; it is not inferred from ACK. */
ssx3_native_graphics_outcome ssx3_startup_loading_graphics_discard(
 ssx3_startup_loading_graphics *,uint64_t token);
/* Begin next epoch only after genuine prior source1C5AE0 RET/outside-close,
 * descriptor recycle/exclusion, no outstanding job/result/native/ACK/RETIRE; current
 * content epochs persist. This is native registration, not source WAKE/RETURN.
 * Main policy admits only the frozen manager batch; API shape grants no later
 * manager execution. Counter overflow refuses before mutation. */
ssx3_native_graphics_outcome ssx3_startup_loading_graphics_next_epoch(
 ssx3_startup_loading_producer *,uint64_t expected_previous_epoch,uint64_t *);
struct ssx3_loading_graphics_state {
 uint64_t child_generation,frame_epoch,pending_token,next_token;
 uint32_t producer_live,current_color,pending,closing,cleanup_only;
 struct ssx3_loading_content content;
 ssx3_native_graphics_outcome first_cause,current_cleanup;
};
/* CPU-only snapshot on MAIN or actual child producer thread; serialized
 * outside strict hooks. No SDK/query/cache reset. Never call inside PURE
 * source/current/registry authentication. Source uses exact cached epochs,
 * not guessed counters, to prepare the next actual opcode. */
ssx3_native_graphics_outcome ssx3_startup_loading_graphics_get_state(
 ssx3_startup_loading_graphics *,struct ssx3_loading_graphics_state *);
ssx3_native_graphics_outcome ssx3_startup_loading_graphics_producer_close(
 ssx3_startup_loading_producer **);
/* MAIN only after joined source/current() users and actual result/ACK/RETIRE,
 * native disposal + scratch/images/pipeline/VBO cleanup; THEN release both G4
 * holds and current resource/root holds. Positive outcomes alone clear slots.
 * Child close does not destroy current factory attachments/core/window. */
ssx3_native_graphics_outcome ssx3_startup_loading_graphics_destroy(
 ssx3_startup_loading_graphics **);
#endif
