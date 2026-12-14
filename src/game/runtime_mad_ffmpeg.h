#ifndef SSX3_RUNTIME_MAD_FFMPEG_H
#define SSX3_RUNTIME_MAD_FFMPEG_H
#include <stddef.h>
#include <stdint.h>
typedef struct ssx3_mad_decoder ssx3_mad_decoder;
/* Caller owns decoder lifetime and serializes operations. Open requires an
 * empty output slot and publishes it only on complete creation; failures
 * return the actual negative FFmpeg error (including allocation and missing
 * decoder errors) after retiring all partial resources. Decode writes its
 * private output only after an actual frame is produced. Reset/decode also
 * return negative FFmpeg errors; a terminal decode failure is retained and
 * returned by later operations. Reset failure preserves the existing codec. */
int ssx3_mad_open(ssx3_mad_decoder **);
int ssx3_mad_decode(ssx3_mad_decoder *,const uint8_t *,size_t,uint32_t,uint32_t,uint8_t *,size_t);
int ssx3_mad_reset(ssx3_mad_decoder *);
void ssx3_mad_destroy(ssx3_mad_decoder *);
#endif
