#ifndef SSX3_NATIVE_AUDIO_PT07_H
#define SSX3_NATIVE_AUDIO_PT07_H
#include <stddef.h>
#include <stdint.h>
/* Actual 194667 sample fields. Channel pointers borrow the admitted bank;
 * the bank owner remains live through every native voice. Instrument and
 * envelope fields require their separate real consumer before playback. */
struct ssx3_audio_sample_description {
 uint16_t sample_rate,flags;
 uint8_t channels,codec,version;
 uint32_t frames;
 int32_t loop_start,loop_end;
 const unsigned char *channel[6];
 uint32_t loop_byte_offset[6];
};
/* The original packed representation is consumed only here. Returns zero
 * for malformed input or platform/flags whose pointer semantics are unjoined. */
int ssx3_audio_pt07_decode(struct ssx3_audio_sample_description *,
 const unsigned char *bank,size_t bytes,const unsigned char *header);
#endif
