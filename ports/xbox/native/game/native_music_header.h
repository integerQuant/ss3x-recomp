#ifndef SSX3_NATIVE_MUSIC_HEADER_H
#define SSX3_NATIVE_MUSIC_HEADER_H
#include <stddef.h>
#include <stdint.h>

/* Decoded PT stream setup. Channel controls are the signed source deltas;
 * the live sound owner applies its real channel-map table afterwards. */
struct ssx3_native_music_header {
 uint32_t sample_count;
 int32_t channel_delta[6];
 uint16_t sample_rate,flags;
 uint8_t channels,codec,mode,platform,auxiliary_0a,auxiliary_13,packet_big_endian;
};
enum ssx3_native_music_header_result {
 SSX3_MUSIC_HEADER_OK,SSX3_MUSIC_HEADER_INVALID,SSX3_MUSIC_HEADER_TRUNCATED,
 SSX3_MUSIC_HEADER_UNSUPPORTED
};
/* One genuine SCHl/PT header, including its eight-byte chunk header.
 * Output is unchanged on failure. The segment is not retained. */
enum ssx3_native_music_header_result ssx3_native_music_header_decode(
 struct ssx3_native_music_header *,const uint8_t *,size_t);
#endif
