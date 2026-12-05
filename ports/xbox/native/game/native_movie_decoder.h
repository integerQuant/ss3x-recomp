#ifndef SSX3_NATIVE_MOVIE_DECODER_H
#define SSX3_NATIVE_MOVIE_DECODER_H
#include "native_movie_frames.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_mad_decoder;
struct ssx3_native_strm_segment;
struct ssx3_native_strm;
struct ssx3_native_strm_retirement;
/* One real MAD decoder and its admitted output. Stream and file owners stay
 * live until a pending segment is returned and its pin is released. */
struct ssx3_native_movie_decoder {
 struct ssx3_mad_decoder *codec;
 struct ssx3_native_strm_segment *pending;
 uint8_t *planes;size_t bytes;
 uint32_t width,height,frame_counter;
 float frame_rate;
 unsigned first_frame,has_reference;
 /* One admitted210D70 call can wait on genuine stream I/O. Retain its
  * actual argument and stream identity; later host clocks cannot replace it. */
 struct {
  struct ssx3_native_strm *stream;
  unsigned route,phase,selection;
  int32_t target;
  uint32_t skip_remaining;
 } advance;
 int fault, retirement_error, codec_error;
 int packet_retire_operation_error,packet_retire_error;unsigned packet_retire_active;
 unsigned ready,pinned,returned,decoded;
};
/* Fresh owner is zero-initialized; close retires it back to that state. */
int ssx3_native_movie_decoder_open(struct ssx3_native_movie_decoder *,uint32_t width,uint32_t height);
/* Packet primitive: decode the actual handed-out MAD packet, then return it through
 * 173180/173E90 before publishing the decoded image to its presenter. Native
 * failures can retain a partial packet operation; no frame is published then. */
int ssx3_native_movie_decoder_submit(struct ssx3_native_movie_decoder *,struct ssx3_native_strm_segment *);
/* Continue the same admitted packet after a native failure, preserving a
 * committed pin/decode/return. It never takes or decodes a second packet. */
int ssx3_native_movie_decoder_resume(struct ssx3_native_movie_decoder *);
/* 210D70 target selection: preserve signed wrapped distance, discard the
 * current packet and seek to a later real keyframe for distance>2, and skip
 * only disposable MADe frames otherwise.
 * Success reports an actual decoded frame or real end-of-stream. EAGAIN
 * retains this call's target while its real producer is still pending.
 * The real caller resumes this operation before advancing its game control;
 * a newer clock sample does not replace an in-progress original argument.
 * The caller releases each ready frame before admitting another call. */
int ssx3_native_movie_decoder_advance(struct ssx3_native_movie_decoder *,
 struct ssx3_native_strm *,unsigned route,int32_t target,int *frame_ready);
/* Source stop may abandon a suspended call only after any handed-out packet
 * has actually returned. This does not stop the stream or release a frame. */
int ssx3_native_movie_decoder_cancel_advance(struct ssx3_native_movie_decoder *);
/* Sequential210D70 caller. Consume routed video records, returning non-MAD records to their
 * actual stream. EAGAIN means the real producer has not delivered a record;
 * ENODATA means the stream really finished. The stream outlives this call and
 * every retained segment. */
int ssx3_native_movie_decoder_pull(struct ssx3_native_movie_decoder *,struct ssx3_native_strm *,unsigned route);
/* Explicit stop/error cleanup for a still-retained encoded packet. This is
 * separate from decoded-frame release at173140 -> MAD virtual+14/2108A0. */
int ssx3_native_movie_decoder_retire_packet_continue(struct ssx3_native_movie_decoder *,struct ssx3_native_strm_retirement *);
int ssx3_native_movie_decoder_retire_packet(struct ssx3_native_movie_decoder *);
/* Release a returned packet after a terminal return/refill failure, once the
 * synchronous decoder has stopped reading it. completed reports whether the
 * pin was actually consumed even if unlock reports a later error. The caller
 * retains the original retirement error and then joins the stream reset. */
int ssx3_native_movie_decoder_release_failed_packet(struct ssx3_native_movie_decoder *,int *completed);
int ssx3_native_movie_decoder_frame(struct ssx3_native_movie_decoder *,struct ssx3_native_movie_input *);
/* 2108A0: release the caller's decoded image. Codec prediction/reference
 * ownership stays inside the real native codec; no STRM packet is returned. */
int ssx3_native_movie_decoder_release_frame(struct ssx3_native_movie_decoder *);
int ssx3_native_movie_decoder_close(struct ssx3_native_movie_decoder *);
#endif
