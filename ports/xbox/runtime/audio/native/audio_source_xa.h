#ifndef SSX3_NATIVE_AUDIO_SOURCE_XA_H
#define SSX3_NATIVE_AUDIO_SOURCE_XA_H
#include <stdint.h>
typedef union { uint32_t u[4]; float f[4]; } ssx3_native_source_xa_xmm;
/* Borrowed validated host buffers. This decoder has no Xbox addresses,
 * allocation, mapping, locks or runtime callbacks inside its sample loop. */
typedef struct {
 int32_t remaining;
 const uint8_t *input;
 unsigned char *output;
 ssx3_native_source_xa_xmm x2,x3,x4;
 uint32_t mx;
 uint8_t last_header,last_nibble;
} ssx3_native_source_xa_context;
int ssx3_native_source_xa_decode(ssx3_native_source_xa_context *,unsigned,const unsigned char *);
#endif
