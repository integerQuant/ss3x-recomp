#ifndef SSX3_NATIVE_AUDIO_MICROTALK_H
#define SSX3_NATIVE_AUDIO_MICROTALK_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Codec4's actual MT decoder, not codec10/XA. The contiguous numeric cells
 * preserve the original pitch predictor's legal reads into preceding gain,
 * reflection and synthesis cells; do not clamp them to a different sample. */
struct ssx3_native_microtalk_channel {
 float cells[64+12+12+324+432];
 const uint8_t *next,*end,*terminal_lookahead;
 uint32_t bits;
 unsigned bit_count,threshold,reduced,frame_at,frame_count;
 size_t remaining;
 bool pcm,pcm_next;
 int failure;
};
/*19B3C0/19E300: a real SCDl channel span, including its leading byte.
 * New tracks parse MT settings; continuation retains the actual histories. */
int ssx3_native_microtalk_channel_open(struct ssx3_native_microtalk_channel *,
 const uint8_t *,size_t,size_t samples,bool continuation,uint8_t mode);
/*19B720 nonlooped static bank sample: no outer packet prefix byte. */
int ssx3_native_microtalk_sample_open(struct ssx3_native_microtalk_channel *,const uint8_t *,size_t,size_t,uint8_t version);
int ssx3_native_microtalk_channel_pull(struct ssx3_native_microtalk_channel *,
 float *,size_t requested,size_t *actual);
#endif
