#ifndef SSX3_NATIVE_MUSIC_RATE_H
#define SSX3_NATIVE_MUSIC_RATE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_music_stream;
/* One 19A030 stage per actual software voice channel. The audio actor owns
 * the stream and serializes stage pulls with stream and event retirement. */
struct ssx3_native_music_rate {
 struct ssx3_native_music_stream *stream;
 unsigned channel;
 uint32_t step,phase;
 float history[4];
 bool initialized;
 /* The real mixer owns this scratch loan until a failed pull is retried or
  * the stopped voice explicitly abandons its pending block. */
 float *pending_scratch;
 size_t pending_count,pending_needed,pending_filled,pending_decoded;
};
int ssx3_native_music_rate_init(struct ssx3_native_music_rate *,struct ssx3_native_music_stream *,unsigned,uint16_t,uint16_t,uint16_t);
/* 192CD0 -> 1966C0/199E10: update the live stage without replacing its
 * phase or sample history. A partially pulled block retains its lease. */
int ssx3_native_music_rate_set(struct ssx3_native_music_rate *,uint16_t,uint16_t,uint16_t);
/* scratch holds at least (count*step+phase modulo 2^32)/65536 + 4
 * floats, and count+4 for unity. Output and scratch are distinct. */
int ssx3_native_music_rate_pull(struct ssx3_native_music_rate *,size_t,float *,float *,size_t,size_t *);
void ssx3_native_music_rate_abandon_stopped(struct ssx3_native_music_rate *);
#endif
