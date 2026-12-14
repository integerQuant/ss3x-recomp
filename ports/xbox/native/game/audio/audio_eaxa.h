#ifndef SSX3_NATIVE_AUDIO_EAXA_H
#define SSX3_NATIVE_AUDIO_EAXA_H
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
/* One channel of the game's EA-XA stream. The two histories are actual sample
 * values, not emulated registers. The calling thread uses the fixed native FP
 * policy before invoking this decoder. */
struct ssx3_native_eaxa_history { float latest, previous; };
enum ssx3_native_eaxa_result {
 SSX3_NATIVE_EAXA_OK, SSX3_NATIVE_EAXA_INVALID, SSX3_NATIVE_EAXA_TRUNCATED,
 SSX3_NATIVE_EAXA_EMPTY, SSX3_NATIVE_EAXA_BUSY
};
/* Decode exactly frame_count consecutive 28-sample frames. Admission scans
 * complete frame extents before touching history or output. consumed receives
 * the actual encoded prefix only on success. Input, output, history and
 * consumed storage must be mutually disjoint. */
enum ssx3_native_eaxa_result ssx3_native_eaxa_decode(
 struct ssx3_native_eaxa_history *, const uint8_t *input, size_t input_bytes,
 size_t frame_count, float *output, size_t output_samples, size_t *consumed);
/* A channel borrows one real SCDl channel block until the owning stream
 * retires it. Opening admits its full encoded extent and, when requested,
 * installs the two source histories; pull decodes only the frames demanded and keeps
 * the original 28-sample remainder across calls and successive blocks.
 * Initialize the channel to zero before first use. Calls are actor-serialized. */
struct ssx3_native_eaxa_channel {
 const uint8_t *next; size_t remaining;
 struct ssx3_native_eaxa_history history;
 float pending[28]; unsigned pending_at, pending_count;
};
enum ssx3_native_eaxa_result ssx3_native_eaxa_channel_open(
 struct ssx3_native_eaxa_channel *,const uint8_t *block,size_t block_bytes,size_t samples,
 bool has_history);
enum ssx3_native_eaxa_result ssx3_native_eaxa_channel_pull(
 struct ssx3_native_eaxa_channel *,float *output,size_t requested,size_t capacity,size_t *actual);
/* A packet view borrows the actual immutable STRM segment. Many views can be
 * queued. The stream owner supplies its actual continuation decision; the
 * source sets it after submitting its first nonempty block. The real owner
 * joins all channel consumers and performs
 * the original deferred segment-return callback before releasing the backing. */
struct ssx3_native_eaxa_packet {
 const uint8_t *blocks[6]; size_t block_bytes[6]; uint32_t sample_count;
 unsigned channels;
 bool continuation;
};
enum ssx3_native_eaxa_result ssx3_native_eaxa_pt07_packet_open(
 struct ssx3_native_eaxa_packet *,const uint8_t *chunk,size_t chunk_bytes,bool continuation);
enum ssx3_native_eaxa_result ssx3_native_eaxa_pt07_packet_open_channels(
 struct ssx3_native_eaxa_packet *,const uint8_t *,size_t,bool,unsigned);
enum ssx3_native_eaxa_result ssx3_native_eaxa_packet_open_channels(
 struct ssx3_native_eaxa_packet *,const uint8_t *,size_t,bool,unsigned,bool);
/* EMPTY is the original zero-sample SCDl branch: its caller must return the
 * actual STRM segment immediately instead of placing it in the music ring. */
/* Called at the actual per-channel dequeue, not at packet enqueue. The
 * persistent channel carries decoded-frame remainders between packets. */
enum ssx3_native_eaxa_result ssx3_native_eaxa_packet_begin_channel(
 const struct ssx3_native_eaxa_packet *,unsigned channel,int32_t stream_mode,
 struct ssx3_native_eaxa_channel *);
#endif
