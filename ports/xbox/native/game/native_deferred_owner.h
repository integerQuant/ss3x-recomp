#ifndef SSX3_NATIVE_DEFERRED_OWNER_H
#define SSX3_NATIVE_DEFERRED_OWNER_H
#include <stddef.h>
/* Actual process-owned 1B2E00/1B2E20 lifetime queues. Nodes are embedded in
 * their real resource owners; destruction uses their native operations. */
struct ssx3_deferred_node {
 struct ssx3_deferred_node *next;
 int (*destroy)(struct ssx3_deferred_node *);
 unsigned queued;
};
struct ssx3_deferred_owner {
 struct ssx3_deferred_node *bucket[4];
 unsigned current;
 unsigned draining;
};
int ssx3_deferred_enqueue(struct ssx3_deferred_owner *,struct ssx3_deferred_node *);
int ssx3_deferred_advance(struct ssx3_deferred_owner *);
int ssx3_deferred_close(struct ssx3_deferred_owner *);
#endif
