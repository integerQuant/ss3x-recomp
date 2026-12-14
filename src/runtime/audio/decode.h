#ifndef SSX3_AUDIO_DECODE_H
#define SSX3_AUDIO_DECODE_H
#include <stddef.h>
#include <stdint.h>

/* Dormant decoding of caller-owned copied native buffers, no guest memory,
 * permissions, voice state, resampling, DSP/APU/MMIO/output or completion.
 * Facts derive from pinned prepared xemu APU extraction, not a title witness. */
enum ssx3_decode_status { SSX3_DECODE_OK, SSX3_DECODE_INVALID, SSX3_DECODE_UNSUPPORTED };
enum ssx3_pcm_format { SSX3_PCM_U8, SSX3_PCM_S16LE };
/* Exactly frames*channels packed bytes (U8 width1, S16LE width2), frame-major
 * interleaved mono/stereo. Native float output contains (U8-128)/128 or S16/32768.
 * Other widths/containers are unsupported; no inferred format defaults. */
enum ssx3_decode_status ssx3_decode_pcm(enum ssx3_pcm_format, unsigned channels,
    const uint8_t *input, size_t input_bytes, size_t frames, float *output, size_t output_bytes);
#define SSX3_ADPCM_CHANNEL_BYTES 36u
#define SSX3_ADPCM_BLOCK_FRAMES 65u
/* Exactly one36/72-byte mono/stereo Xbox ADPCM block. Each channel starts with
 * signedLE16 predictor, index0..88, reserved0. Eight4-byte channel chunks follow,
 * low nibble then high; output is65 interleaved signed16 frames including header.
 * This is raw decoder output: prepared voice code consumes64 with a FIXME65.
 * No guessed voice scheduling/continuity or silent65-to64 truncation is applied. */
enum ssx3_decode_status ssx3_decode_xbox_adpcm(unsigned channels,
    const uint8_t *input, size_t input_bytes, int16_t *output, size_t output_bytes);
/* Caller guarantees readable/writable native extents and stable input for the
 * operation. Complete supplied extents must be disjoint, non-wrapping, and output
 * properly aligned. Validate all shapes/headers/capacity before any sample;
 * failures leave output untouched. Output capacity may exceed required bytes;
 * unused output remains untouched. */
#endif
