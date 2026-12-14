#ifndef SSX3_NATIVE_MONO_VOICE_H
#define SSX3_NATIVE_MONO_VOICE_H
#include "runtime/audio/pcm_ring.h"
#include <stddef.h>
#include <stdint.h>
/* Live borrowed mono sample backing. Caller owns a retained read loan and
 * serializes geometry, contents, state and ticket lifetime. Xbox ADPCM is
 * the 36-byte/64-frame title format, never the raw decoder's 65-frame API.
 * Changing the backing, seek/play/pause or geometry must change generation. */
enum { SSX3_MONO_PCM16=1,SSX3_MONO_XBOX_ADPCM=2 };
typedef struct {
 void *owner; ssx3_pcm_ring_read read;
 uint64_t bytes;
 uint32_t end_frame,loop_frame;
 int32_t pitch_q12; /* Original quantized pitch; currently only zero. */
 unsigned format,looping;
} ssx3_mono_source;
typedef struct {uint32_t cursor;unsigned active,paused;uint64_t generation;} ssx3_mono_state;
typedef struct {
 const ssx3_mono_source *source;const ssx3_mono_state *state;
 void *owner;ssx3_pcm_ring_read read;uint64_t generation,bytes;
 uint32_t cursor,end_frame,loop_frame;int32_t pitch_q12;
 size_t samples;unsigned format,looping;
} ssx3_mono_ticket;
enum {SSX3_MONO_OK=0,SSX3_MONO_PAUSED=1,SSX3_MONO_ENDED=2,
      SSX3_MONO_INVALID=-1,SSX3_MONO_UNSUPPORTED=-2,SSX3_MONO_SOURCE=-3,SSX3_MONO_DECODE=-4};
typedef struct {int status,source_error;size_t samples,read_bytes;unsigned finished;ssx3_mono_ticket ticket;} ssx3_mono_result;
/* Read reserves signed 16-bit mono samples; it does not publish the cursor.
 * A failing/short read preserves any complete prefix in the result. No host
 * audio, hardware completion or guest notification is fabricated. */
ssx3_mono_result ssx3_mono_read(const ssx3_mono_source *,const ssx3_mono_state *,
                                size_t requested,int16_t *out,size_t out_samples);
ssx3_mono_result ssx3_mono_consume(const ssx3_mono_source *,ssx3_mono_state *,
                                   const ssx3_mono_ticket *,size_t consumed_samples);
#endif
