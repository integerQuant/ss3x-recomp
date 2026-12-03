#ifndef SSX3_NATIVE_PCM_RING_H
#define SSX3_NATIVE_PCM_RING_H
#include <stddef.h>
#include <stdint.h>

/* Borrowed, live interleaved six-channel signed PCM16LE. No DSP banks, host
 * output API, guest callbacks or ownership transfer. The owner serializes
 * source mutation, reading, cursor publication and destruction externally.
 * Descriptor, state and destination extents must be disjoint; the callback
 * must not alias destination with its retained source backing. */
typedef int (*ssx3_pcm_ring_read)(void *owner,uint64_t byte_offset,
                                  void *destination,size_t bytes,size_t *actual);
typedef struct {
 void *owner;
 ssx3_pcm_ring_read read;
 uint32_t capacity_frames, end_frame, loop_frame;
 unsigned looping;
} ssx3_pcm_ring_source;
typedef struct {
 uint32_t cursor;                 /* Next source sample-frame. */
 unsigned active,paused;
 uint64_t generation;             /* Nonzero; owner changes on reset/rebind. */
} ssx3_pcm_ring_state;
enum { SSX3_PCM_RING_OK=0, SSX3_PCM_RING_PAUSED=1, SSX3_PCM_RING_ENDED=2,
       SSX3_PCM_RING_INVALID=-1, SSX3_PCM_RING_SOURCE_ERROR=-2 };
typedef struct {
 const ssx3_pcm_ring_source *source;
 const ssx3_pcm_ring_state *state;
 void *owner; ssx3_pcm_ring_read read;
 uint64_t generation;
 uint32_t cursor,capacity_frames,end_frame,loop_frame;
 size_t frames;
 unsigned looping;
} ssx3_pcm_ring_ticket;
typedef struct {
 int status,source_error;
 size_t frames,read_bytes;        /* Complete output frames and actual bytes. */
 unsigned finished;              /* Set only when terminal output is consumed. */
 ssx3_pcm_ring_ticket ticket;
} ssx3_pcm_ring_result;

/* Invoke only for a real output consumer request, not when audio is merely
 * queued. A callback reports its actual byte prefix even on failure; it must
 * never write past that prefix. Incomplete sample-frame suffix is not counted
 * or advanced and is outside the valid `frames*12` output prefix. A source
 * error can follow a successfully completed prefix: result retains that
 * prefix; the source cursor is unchanged until `consume` acknowledges actual
 * output. Read callbacks cannot reenter this state or mutate its geometry.
 * Descriptor and state must remain live and serialized through consume. Owner
 * must advance generation when externally changing position, playback state,
 * backing identity or geometry, and must not reuse a generation on reset. */
ssx3_pcm_ring_result ssx3_pcm_ring_read_frames(const ssx3_pcm_ring_source *,
 const ssx3_pcm_ring_state *,size_t requested_frames,void *pcm,size_t pcm_bytes);
/* Commit only the prefix actually consumed by the output service. The ticket
 * is one-use, including partial commits; unread remainder must be read again. */
ssx3_pcm_ring_result ssx3_pcm_ring_consume(const ssx3_pcm_ring_source *,
 ssx3_pcm_ring_state *,const ssx3_pcm_ring_ticket *,size_t consumed_frames);
#endif
