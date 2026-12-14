#ifndef SSX3_NATIVE_AUDIO_ENGINE_H
#define SSX3_NATIVE_AUDIO_ENGINE_H
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
/* Voice pointers are native objects owned by the engine until release.
 * The game actor serializes its operations and releases every voice before
 * closing the engine; the mixer joins actual reads through its mutex. */
typedef struct ssx3_native_audio_engine ssx3_native_audio_engine;
typedef struct ssx3_native_audio_voice ssx3_native_audio_voice;
/* The caller retains the engine and excludes close while querying. Results
 * are the actual host timing result: 0 success, 1 not ready, 2 unsupported,
 * or a negative native host failure. Frames are at the host's 48 kHz rate. */
int ssx3_native_audio_engine_playback_timing(ssx3_native_audio_engine *,uint64_t *played_frames,uint64_t *queued_frames);
int ssx3_native_audio_engine_stream_positions(ssx3_native_audio_engine *,uint64_t *read_frames,uint64_t *write_frames);
int ssx3_native_audio_engine_accepted_frames(ssx3_native_audio_engine *,uint64_t *accepted_frames);
int ssx3_native_audio_engine_submission_position(ssx3_native_audio_engine *,uint64_t *epoch,uint64_t *accepted_frames);
/* Fresh Pulse server observations in actual stream-frame units. They are
 * not an admitted replacement for the title's voice write cursor. */
int ssx3_native_audio_engine_submission_origin(ssx3_native_audio_engine *,uint64_t *epoch,uint64_t *stream_frame);
int ssx3_native_audio_engine_fresh_read_position(ssx3_native_audio_engine *,uint64_t *epoch,uint64_t *stream_frame);
/* The latest successful host submission containing this ring voice. Both
 * values describe the first frame in that actual accepted block; the host
 * sequence is not a Pulse stream index or a hardware-playback cursor. The
 * caller must retain the voice and exclude concurrent destruction. */
int ssx3_native_audio_voice_accepted_origin(ssx3_native_audio_voice *,uint64_t *epoch,uint64_t *accepted_frame,uint32_t *voice_frame);
/* The voice's native input position, published at play, seek, and after a
 * successful host-accepted consumption transaction. ADPCM is reported at its
 * containing block boundary. This does not establish MCPX cursor equivalence.
 * The caller retains the voice and excludes concurrent destruction. */
int ssx3_native_audio_voice_input_position(ssx3_native_audio_voice *,uint32_t *byte_position);
/* Position of a continuously participating ring at the fresh Pulse server
 * read boundary. This is a real server-consumption observation, not yet an
 * admitted equivalent of the original hardware voice position. The owning
 * actor must exclude seek, rebind, stop and destruction during the query. */
int ssx3_native_audio_voice_server_read_position(ssx3_native_audio_voice *,uint32_t *byte_position);
enum { SSX3_ENGINE_OK=0, SSX3_ENGINE_INVALID=-1, SSX3_ENGINE_UNSUPPORTED=-2,
 SSX3_ENGINE_BUSY=-3, SSX3_ENGINE_BACKING=-4, SSX3_ENGINE_DEVICE=-5,
 SSX3_ENGINE_NOMEM=-6, SSX3_ENGINE_FAULT=-7,
 SSX3_ENGINE_SOURCE_RANGE=-8, /* Source 24F486 range result */
 SSX3_ENGINE_NOT_READY=-9 };
enum ssx3_native_audio_encoding { SSX3_NATIVE_AUDIO_PCM16, SSX3_NATIVE_AUDIO_XBOX_ADPCM };
typedef struct {
 enum ssx3_native_audio_encoding encoding;
 uint16_t channels,bits_per_sample,block_align;
 uint32_t sample_rate;uint16_t samples_per_block;
} ssx3_native_audio_format;
struct ssx3_audio_buffer;
typedef struct { struct ssx3_audio_buffer *buffer; size_t offset, size; } ssx3_native_audio_source;
/* The backing owner retains each bound native source. Its begin/end pair
 * synchronizes actual mixer reads with writes, and release retires the loan. */
typedef struct {
 void *owner;
 int (*retain)(void *owner,ssx3_native_audio_source source,void **backing);
 int (*begin)(void *owner,void **operation);
 int (*read)(void *owner,void *operation,void *backing,uint64_t offset,void *,size_t,size_t *actual);
 void (*end)(void *owner,void *operation);
 int (*release)(void *owner,void *backing);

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
 * and render lock. The callback must not call host/device
 * lifecycle methods, or reenter the engine. Its real result is returned. */
typedef int (*ssx3_native_audio_mutation)(void *owner);
int ssx3_native_audio_engine_mutate(ssx3_native_audio_engine *,ssx3_native_audio_mutation,void *owner);
typedef struct {
 uint32_t byte_cursor;unsigned active;int fault,native_error;bool looping;uint32_t loop_start,loop_bytes,byte_length;int32_t requested_pitch_q12;ssx3_native_audio_source source;
} ssx3_native_audio_voice_status;
/* Host device/mixer are owned by the engine; it is opened before voices
 * and closed only after Source actors and in-flight device callbacks retire.
 * If cleanup fails during creation, *out retains the partial owner so close
 * can retry. Engine creation does not imply playback success. */
int ssx3_native_audio_engine_create(ssx3_native_audio_engine **,
                                    const ssx3_native_audio_backing *);
int ssx3_native_audio_voice_create(ssx3_native_audio_engine *,
                                   const ssx3_native_audio_format *, ssx3_native_audio_voice **);
int ssx3_native_audio_voice_bind(ssx3_native_audio_voice *,ssx3_native_audio_source);
int ssx3_native_audio_voice_loop(ssx3_native_audio_voice *,
                                 uint32_t start_bytes,uint32_t length_bytes);
int ssx3_native_audio_voice_seek(ssx3_native_audio_voice *,uint32_t byte_cursor);
typedef struct { bool looping, restart; } ssx3_native_audio_play_options;
int ssx3_native_audio_voice_play(ssx3_native_audio_voice *,
                                 ssx3_native_audio_play_options);
int ssx3_native_audio_voice_stop(ssx3_native_audio_voice *);
int ssx3_native_audio_voice_status_get(ssx3_native_audio_voice *,
                                       ssx3_native_audio_voice_status *);
/* The adapter computes the original combined/clamped pitch before calling.
 * Mono variable-rate playback uses unity-transparent linear interpolation;
 * the MCPX hardware interpolation kernel has not been authenticated. */
int ssx3_native_audio_voice_pitch(ssx3_native_audio_voice *,int32_t pitch_q12);
/* Mix-bin entries are the original SDK's {bin, signed attenuation} pairs.
 * Input units are passed unchanged from the real Source method. Unsupported
 * controls must not return success without affecting actual rendering. */
typedef struct {uint32_t bin;int32_t attenuation;} ssx3_native_audio_mixbin;
int ssx3_native_audio_voice_volume(ssx3_native_audio_voice *,int32_t value,int32_t headroom);
int ssx3_native_audio_voice_routes(ssx3_native_audio_voice *,
                                   const ssx3_native_audio_mixbin *routes,size_t count);
/* NULL reapplies the current actual filter settings; it does not disable them. */
/* 250904 changes bin attenuations independently of 25275A routing. */
int ssx3_native_audio_voice_mixbin_volumes(ssx3_native_audio_voice *,
                                           const ssx3_native_audio_mixbin *values,size_t count);
int ssx3_native_audio_voice_filter(ssx3_native_audio_voice *,const uint32_t params[6]);
/* Release requires actual outstanding reads to retire. It does not retire the
 * voice caller or fire its completion callbacks. */
int ssx3_native_audio_voice_release(ssx3_native_audio_voice **);
int ssx3_native_audio_engine_close(ssx3_native_audio_engine **);
#endif
