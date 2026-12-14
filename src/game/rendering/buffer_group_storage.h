#ifndef SSX3_NATIVE_BUFFER_GROUP_STORAGE_H
#define SSX3_NATIVE_BUFFER_GROUP_STORAGE_H
struct ssx3_renderer;
/* Source allocates the backing before the command pools and initializes its
 * 512 sets of null resource wrappers after those pools are constructed. */
int ssx3_renderer_buffer_group_storage_open(struct ssx3_renderer *);
void ssx3_renderer_buffer_group_storage_initialize(struct ssx3_renderer *);
/* Caller has already retired all queued readers and closed actual groups. */
int ssx3_renderer_buffer_group_storage_close(struct ssx3_renderer *);
#endif
