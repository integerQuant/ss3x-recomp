#ifndef SSX3_NATIVE_AUDIO_MIX_H
#define SSX3_NATIVE_AUDIO_MIX_H
#include <stddef.h>
#include <stdint.h>
/* Native five-bus audio processing; each input sample is signed Q1.23.
 * Calls and state are owned/serialized by the audio engine. No input or output
 * buffers are retained after a call; the object owns pending samples/history. */
typedef struct native_audio_mix native_audio_mix;
typedef struct {
 const int32_t *left,*center,*right,*surround_left,*surround_right;
} native_audio_buses;
typedef enum {
 NATIVE_AUDIO_STEREO=0, NATIVE_AUDIO_MONO=1, NATIVE_AUDIO_FILTERED=2
} native_audio_mix_mode;
typedef struct {
 native_audio_mix_mode mode;
 /* For stereo/mono, gain_enabled applies gain_q23 to the original matrix.
  * Filtered mode uses effect_level (original 1..31 clamp). */
 int gain_enabled;int32_t gain_q23;uint32_t effect_level;
} native_audio_mix_settings;
enum { NATIVE_AUDIO_MIX_OK=0, NATIVE_AUDIO_MIX_OUTPUT_FULL=1,
       NATIVE_AUDIO_MIX_INVALID=-1 };
native_audio_mix *native_audio_mix_create(void);
void native_audio_mix_destroy(native_audio_mix *);
/* Discards pending input and clears effect history; call only on a real
 * stream/effect reset, not when a sink merely reports backpressure. */
int native_audio_mix_reset(native_audio_mix *);
/* Check whether the next 32-frame contribution can be accepted without
 * changing any mixer state. */
int native_audio_mix_ready(const native_audio_mix *,const int16_t *stereo,size_t capacity_frames);
/* Exactly 32 input frames are consumed on success. Every eighth call writes
 * exactly 256 interleaved stereo S16 frames; output capacity is in frames.
 * On OUTPUT_FULL nothing is consumed or changed. Settings apply at the block
 * actually rendered, so the current call supplies them for a completed block. */
int native_audio_mix_push(native_audio_mix *,const native_audio_buses *,
 const native_audio_mix_settings *,int16_t *stereo,size_t capacity_frames,
 size_t *consumed_frames,size_t *produced_frames);
/* Source-only direct route: six interleaved S16 lanes, 32 frames. gains are
 * the six actual per-lane linear voice gains including mix headroom. Use only
 * when the caller has established that no other voices, effect sends or
 * retained effect tail contribute to the five input buses. This function
 * does not decide that condition or advance a source cursor. */
int native_audio_mix_source6_push(native_audio_mix *,const int16_t *source,
 const float gains[6],const native_audio_mix_settings *,int16_t *stereo,
 size_t capacity_frames,size_t *consumed_frames,size_t *produced_frames);
/* Direct routed mix: bins are 32 planar native audio buses of 32 frames each,
 * already containing every producer's contribution. The caller must establish
 * that the active effect configuration and history do not alter the selected
 * output buses; this routine does not test or fabricate that condition. */
int native_audio_mix_bus32_push(native_audio_mix *,const float *bins,size_t count,
 const native_audio_mix_settings *,int16_t *stereo,size_t capacity_frames,
 size_t *consumed_frames,size_t *produced_frames);
#endif
