#include "native_audio_buffers.h"
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct ssx3_audio_buffers { pthread_mutex_t lock; size_t count; };
struct ssx3_audio_buffer {
 struct ssx3_audio_buffers *owner;
 unsigned char *data;
 size_t size, loans;
};
int ssx3_audio_buffers_open(struct ssx3_audio_buffers **out)
{
 if (!out || *out) return SSX3_ENGINE_INVALID;
 struct ssx3_audio_buffers *o = calloc(1, sizeof *o);
 if (!o) return SSX3_ENGINE_NOMEM;
 if (pthread_mutex_init(&o->lock, NULL)) { free(o); return SSX3_ENGINE_DEVICE; }
 *out = o; return SSX3_ENGINE_OK;
}
int ssx3_audio_buffers_close(struct ssx3_audio_buffers **owner)
{
 if (!owner || !*owner) return SSX3_ENGINE_INVALID;
 struct ssx3_audio_buffers *o = *owner;
 if (pthread_mutex_lock(&o->lock)) return SSX3_ENGINE_DEVICE;
 if (o->count) { pthread_mutex_unlock(&o->lock); return SSX3_ENGINE_BUSY; }
 (void)pthread_mutex_unlock(&o->lock);
 if (pthread_mutex_destroy(&o->lock)) return SSX3_ENGINE_DEVICE;
 free(o); *owner = NULL; return SSX3_ENGINE_OK;
}
int ssx3_audio_buffer_create(struct ssx3_audio_buffers *o, size_t size, struct ssx3_audio_buffer **out)
{
 if (!o || !out || *out || !size) return SSX3_ENGINE_INVALID;
 struct ssx3_audio_buffer *b = calloc(1, sizeof *b);
 if (!b) return SSX3_ENGINE_NOMEM;
 b->data = malloc(size);
 if (!b->data) { free(b); return SSX3_ENGINE_NOMEM; }
 b->owner = o; b->size = size;
 if (pthread_mutex_lock(&o->lock)) { free(b->data); free(b); return SSX3_ENGINE_DEVICE; }
 ++o->count;
 (void)pthread_mutex_unlock(&o->lock);
 *out = b; return SSX3_ENGINE_OK;
}
int ssx3_audio_buffer_write(struct ssx3_audio_buffer *b, size_t off, const void *data, size_t size)
{
 if (!b || (!data && size) || off > b->size || size > b->size - off) return SSX3_ENGINE_INVALID;
 if (pthread_mutex_lock(&b->owner->lock)) return SSX3_ENGINE_DEVICE;
 if (size) memmove(b->data + off, data, size);
 (void)pthread_mutex_unlock(&b->owner->lock);
 return SSX3_ENGINE_OK;
}
int ssx3_audio_buffer_close(struct ssx3_audio_buffer **buffer)
{
 if (!buffer || !*buffer) return SSX3_ENGINE_INVALID;
 struct ssx3_audio_buffer *b = *buffer;
 struct ssx3_audio_buffers *o = b->owner;
 if (pthread_mutex_lock(&o->lock)) return SSX3_ENGINE_DEVICE;
 if (b->loans) { pthread_mutex_unlock(&o->lock); return SSX3_ENGINE_BUSY; }
 --o->count;
 (void)pthread_mutex_unlock(&o->lock);
 free(b->data); free(b); *buffer = NULL; return SSX3_ENGINE_OK;
}
struct audio_loan { struct ssx3_audio_buffer *buffer; size_t offset, size; };
static int retain(void *owner, ssx3_native_audio_source source, void **out)
{
 struct ssx3_audio_buffers *o = owner;
 struct ssx3_audio_buffer *b = source.buffer;
 if (!o || !b || !out || b->owner != o || source.offset > b->size ||
     source.size > b->size - source.offset) return SSX3_ENGINE_INVALID;
 struct audio_loan *loan = malloc(sizeof *loan);
 if (!loan) return SSX3_ENGINE_NOMEM;
 if (pthread_mutex_lock(&o->lock)) { free(loan); return SSX3_ENGINE_DEVICE; }
 if (b->loans == SIZE_MAX) { pthread_mutex_unlock(&o->lock); free(loan); return SSX3_ENGINE_BUSY; }
 ++b->loans; *loan = (struct audio_loan){b, source.offset, source.size}; *out = loan;
 (void)pthread_mutex_unlock(&o->lock);
 return SSX3_ENGINE_OK;
}
static int begin(void *owner, void **operation)
{
 struct ssx3_audio_buffers *o = owner;
 if (!o || !operation || pthread_mutex_lock(&o->lock)) return SSX3_ENGINE_DEVICE;
 *operation = o; return SSX3_ENGINE_OK;
}
static int read_buffer(void *owner, void *operation, void *loan, uint64_t offset,
 void *out, size_t size, size_t *actual)
{
 struct audio_loan *view = loan;
 if (!owner || operation != owner || !view || !out || !actual || view->buffer->owner != owner) return SSX3_ENGINE_INVALID;
 *actual = 0;
 if (offset > view->size || size > view->size - (size_t)offset) return SSX3_ENGINE_BACKING;
 memcpy(out, view->buffer->data + view->offset + (size_t)offset, size); *actual = size; return SSX3_ENGINE_OK;
}
static void end(void *owner, void *operation)
{
 struct ssx3_audio_buffers *o = owner;
 if (o && operation == o) (void)pthread_mutex_unlock(&o->lock);
}
static int release(void *owner, void *value)
{
 struct ssx3_audio_buffers *o = owner;
 struct audio_loan *loan = value;
 if (!o || !loan || loan->buffer->owner != o) return SSX3_ENGINE_INVALID;
 if (pthread_mutex_lock(&o->lock)) return SSX3_ENGINE_DEVICE;
 if (!loan->buffer->loans) { pthread_mutex_unlock(&o->lock); return SSX3_ENGINE_INVALID; }
 --loan->buffer->loans;
 (void)pthread_mutex_unlock(&o->lock);
 free(loan); return SSX3_ENGINE_OK;
}
ssx3_native_audio_backing ssx3_audio_buffers_backing(struct ssx3_audio_buffers *o)
{
 return (ssx3_native_audio_backing){o, retain, begin, read_buffer, end, release};
}
