#ifndef SSX3_NATIVE_STREAM_TYPES_H
#define SSX3_NATIVE_STREAM_TYPES_H
#include <stddef.h>
/* A real admitted CPU stream backing, retained by its native resource owner. */
struct ssx3_native_stream { unsigned char *bytes; size_t size; };
#endif
