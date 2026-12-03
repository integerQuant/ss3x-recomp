#ifndef SSX3_NATIVE_AUDIO_BUFFERS_H
#define SSX3_NATIVE_AUDIO_BUFFERS_H
#include "native_audio_engine.h"
#include <stddef.h>
struct ssx3_audio_buffers;
struct ssx3_audio_buffer;
/* A buffer belongs to its process audio owner. The audio engine retains it
 * while a voice is bound; close returns BUSY until that real loan is gone.
 * The game actor serializes buffer creation, bind admission, unbind and close;
 * writes and mixer reads synchronize through the shared backing mutex.
 * A bound source is a genuine admitted buffer slice, retained through reads. */
int ssx3_audio_buffers_open(struct ssx3_audio_buffers **);
int ssx3_audio_buffers_close(struct ssx3_audio_buffers **);
int ssx3_audio_buffer_create(struct ssx3_audio_buffers *, size_t, struct ssx3_audio_buffer **);
int ssx3_audio_buffer_write(struct ssx3_audio_buffer *, size_t, const void *, size_t);
int ssx3_audio_buffer_close(struct ssx3_audio_buffer **);
ssx3_native_audio_backing ssx3_audio_buffers_backing(struct ssx3_audio_buffers *);
#endif
