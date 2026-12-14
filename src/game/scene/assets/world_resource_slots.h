#ifndef SSX3_NATIVE_WORLD_RESOURCE_SLOTS_H
#define SSX3_NATIVE_WORLD_RESOURCE_SLOTS_H
#include <stddef.h>
#include <stdint.h>
#define SSX3_WORLD_RESOURCE_TYPES 28
/* Real game slot counts and native resource pointers, owned by one loaded
 * world collection. A resource is the genuine native object made by its
 * type-specific loader; this table never performs or fabricates its effects. */
struct ssx3_world_resource_slot { void *object; uint8_t references; unsigned empty:1,unpublished:1; };
struct ssx3_world_resource_collection {
 struct ssx3_world_resource_slot *slots[SSX3_WORLD_RESOURCE_TYPES];
 size_t count[SSX3_WORLD_RESOURCE_TYPES];
};
struct ssx3_world_resource_use { uint8_t kind,collection;uint16_t index; };
struct ssx3_world_resource_uses {
 struct ssx3_world_resource_use *entries;size_t count,capacity,remaining,pending;unsigned retiring:1;
};
struct ssx3_world_resource_pending {
 struct ssx3_world_resource_collection *collection;
 struct ssx3_world_resource_uses *uses;
 uint32_t selector;uint8_t kind;unsigned active:1,recorded:1;
};
enum ssx3_world_claim_result { SSX3_WORLD_CLAIM_INVALID, SSX3_WORLD_CLAIM_EXISTING,
 SSX3_WORLD_CLAIM_NEW };
/* Counts are the 28 signed shorts admitted from the real XDB descriptor.
 * All owners must be zero-initialized. */
int ssx3_world_collection_open(struct ssx3_world_resource_collection *,const int16_t counts[SSX3_WORLD_RESOURCE_TYPES]);
int ssx3_world_collection_close(struct ssx3_world_resource_collection *);
int ssx3_world_uses_open(struct ssx3_world_resource_uses *,size_t capacity);
int ssx3_world_uses_close(struct ssx3_world_resource_uses *);
/* Resource uses retire in reverse publication order. Consume the last record
 * only after the actor has taken ownership of any real removal cleanup.
 * The source-visible count stays unchanged until the whole owner closes. */
int ssx3_world_uses_begin_retire(struct ssx3_world_resource_uses *);
const struct ssx3_world_resource_use *ssx3_world_uses_last(const struct ssx3_world_resource_uses *);
int ssx3_world_uses_consume_last(struct ssx3_world_resource_uses *);
/* 1A4EC0. The actor resolves selector's low byte to its actual live collection
 * (0xff is shared) before calling; no caller-synthesized collection is valid.
 * Existing claims record the use now. A new claim remains pending while the
 * actor allocates/loads the actual object. */
enum ssx3_world_claim_result ssx3_world_resource_claim(struct ssx3_world_resource_collection *,
 struct ssx3_world_resource_uses *,struct ssx3_world_resource_pending *,uint8_t kind,uint32_t selector);
/* 1A4890 records the use before invoking the real type-specific dispatcher.
 * Finish stores the dispatcher result only after the actual effect returns. */
int ssx3_world_resource_begin_publish(struct ssx3_world_resource_pending *);
int ssx3_world_resource_finish_publish(struct ssx3_world_resource_pending *,void *object,int empty);
void ssx3_world_resource_abort(struct ssx3_world_resource_pending *);
/* Source final zero-byte header: the collection retains its unpublished ref. */
int ssx3_world_resource_detach_unpublished(struct ssx3_world_resource_pending *);
/* Native failed-operation cleanup: only the still-last recorded claim may be
 * withdrawn, after its actual partial resource has been disposed. */
int ssx3_world_resource_abandon_recorded(struct ssx3_world_resource_pending *);
/* 1A4950: decrement a real recorded use; on the last reference return the
 * actual native object and empty marker for the caller's real removal path. */
int ssx3_world_resource_release(struct ssx3_world_resource_collection *,
 uint8_t kind,uint32_t index,void **removed,int *empty);
#endif
