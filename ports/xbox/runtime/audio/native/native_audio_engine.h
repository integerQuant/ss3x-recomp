#ifndef SSX3_NATIVE_AUDIO_ENGINE_H
#define SSX3_NATIVE_AUDIO_ENGINE_H
#include <stddef.h>
#include <stdint.h>
/* Internal native peer of a real Source/SDK buffer, keyed by the actual
 * guest object. This interface never creates a guest object, publishes an
 * HRESULT, or invokes guest completion callbacks. Guest adapters own those
 * original operations and must release guest RAM tickets before entry. */
typedef struct ssx3_native_audio_engine ssx3_native_audio_engine;
enum { SSX3_ENGINE_OK=0, SSX3_ENGINE_INVALID=-1, SSX3_ENGINE_UNSUPPORTED=-2,
 SSX3_ENGINE_BUSY=-3, SSX3_ENGINE_BACKING=-4, SSX3_ENGINE_DEVICE=-5,
 SSX3_ENGINE_NOMEM=-6, SSX3_ENGINE_FAULT=-7,
 SSX3_ENGINE_SOURCE_RANGE=-8, /* Source 24F486: HRESULT 0x88780032 */
 SSX3_ENGINE_SHADOW_RETRY=-9 /* internal: no backing was retained */ };
typedef struct {
 uint16_t tag,channels,bits_per_sample,block_align;
 uint32_t sample_rate;uint16_t samples_per_block;
} ssx3_native_audio_format;
/* Actual guest-backed bytes remain owned by Source. retain obtains a real
 * backing lifetime; begin/end bracket one actual RAM-domain transaction across all voices,
 * including wrapped segments. Each read revalidates its retained backing. A failing retain or begin returns any still-owned token
 * through its output so the callback thread can leave it. end is a paired,
 * infallible same-thread RAM-gate leave; release consumes its token on success.
 * read reports the actual byte prefix, even on failure. */
typedef struct {
 void *owner;
 int (*retain)(void *owner,uint32_t guest_address,size_t bytes,void **backing);
 int (*begin)(void *owner,void **operation);
 int (*read)(void *owner,void *operation,void *backing,uint64_t offset,void *,size_t,size_t *actual);
 void (*end)(void *owner,void *operation);
 int (*release)(void *owner,void *backing);
 /* Optional real coherence preparation, entered without the engine mutex.
  * Return zero only after the actual backing can be retried. */
 int (*prepare_read)(void *owner,uint32_t guest_address,size_t bytes);
} ssx3_native_audio_backing;
/* Real live device headroom and effect graph supplied by the audio owner.
 * The graph callback must process
 * all eight consecutive 32-frame chunks and return 256 stereo frames. An
 * unknown configuration must fail before processing, never select defaults. */
typedef struct { uint8_t bin[3][8]; float gain[3][8]; } ssx3_native_voice_mix;
typedef struct {
 void *owner;
 /* Return the current actual per-bin device headroom under the engine lock. */
 int (*device_headroom)(void *owner,uint8_t out[32]);
 int (*graph_block)(void *owner,const float *chunks,size_t float_count,int16_t *stereo,size_t frames);
} ssx3_native_audio_graph;
int ssx3_native_audio_engine_set_graph(ssx3_native_audio_engine *,const ssx3_native_audio_graph *);
/* Synchronously apply already-prepared native device state under the voice
 * and render lock. The callback must not enter guest RAM, call host/device
 * lifecycle methods, or reenter the engine. Its real result is returned. */
typedef int (*ssx3_native_audio_mutation)(void *owner);
int ssx3_native_audio_engine_mutate(ssx3_native_audio_engine *,ssx3_native_audio_mutation,void *owner);
typedef struct {
 uint32_t byte_cursor;unsigned active;int fault,native_error;uint32_t source_status,loop_start,loop_bytes,guest_address,byte_length;int32_t requested_pitch_q12;
} ssx3_native_audio_voice_status;
/* Host device/mixer are owned by the engine; it is opened before guest voices
 * and closed only after Source actors and in-flight device callbacks retire.
 * If cleanup fails during creation, *out retains the partial owner so close
 * can retry. Engine creation does not imply any guest playback success. */
int ssx3_native_audio_engine_create(ssx3_native_audio_engine **,
                                    const ssx3_native_audio_backing *);
int ssx3_native_audio_voice_create(ssx3_native_audio_engine *,uint32_t object,
                                   const ssx3_native_audio_format *);
int ssx3_native_audio_voice_bind(ssx3_native_audio_engine *,uint32_t object,
                                 uint32_t guest_address,size_t bytes);
int ssx3_native_audio_voice_loop(ssx3_native_audio_engine *,uint32_t object,
                                 uint32_t start_bytes,uint32_t length_bytes);
int ssx3_native_audio_voice_seek(ssx3_native_audio_engine *,uint32_t object,uint32_t byte_cursor);
int ssx3_native_audio_voice_play(ssx3_native_audio_engine *,uint32_t object,unsigned flags);
int ssx3_native_audio_voice_stop(ssx3_native_audio_engine *,uint32_t object);
int ssx3_native_audio_voice_status_get(ssx3_native_audio_engine *,uint32_t object,
                                       ssx3_native_audio_voice_status *);
/* The adapter computes the original combined/clamped pitch before calling.
 * Mono variable-rate playback uses unity-transparent linear interpolation;
 * the MCPX hardware interpolation kernel has not been authenticated. */
int ssx3_native_audio_voice_pitch(ssx3_native_audio_engine *,uint32_t object,int32_t pitch_q12);
/* Mix-bin entries are the original SDK's {bin, signed attenuation} pairs.
 * Input units are passed unchanged from the real Source method. Unsupported
 * controls must not return success without affecting actual rendering. */
typedef struct {uint32_t bin;int32_t attenuation;} ssx3_native_audio_mixbin;
int ssx3_native_audio_voice_volume(ssx3_native_audio_engine *,uint32_t object,int32_t value,int32_t headroom);
int ssx3_native_audio_voice_routes(ssx3_native_audio_engine *,uint32_t object,
                                   const ssx3_native_audio_mixbin *routes,size_t count);
/* NULL reapplies the current actual filter settings; it does not disable them. */
/* 250904 changes bin attenuations independently of 25275A routing. */
int ssx3_native_audio_voice_mixbin_volumes(ssx3_native_audio_engine *,uint32_t object,
                                           const ssx3_native_audio_mixbin *values,size_t count);
int ssx3_native_audio_voice_filter(ssx3_native_audio_engine *,uint32_t object,const uint32_t params[6]);
/* Release requires actual outstanding reads to retire. It does not retire the
 * original guest object or fire guest stream callbacks. */
int ssx3_native_audio_voice_release(ssx3_native_audio_engine *,uint32_t object);
int ssx3_native_audio_engine_close(ssx3_native_audio_engine **);
#endif
