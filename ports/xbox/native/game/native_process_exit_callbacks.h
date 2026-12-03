#ifndef SSX3_NATIVE_PROCESS_EXIT_CALLBACKS_H
#define SSX3_NATIVE_PROCESS_EXIT_CALLBACKS_H
/* Process-owned 17C470 table. Registration and dispatch are serialized by
 * the actual Source process actor; callback owners live until dispatch. */
typedef int (*ssx3_process_exit_callback)(void *);
struct ssx3_process_exit_slot { ssx3_process_exit_callback callback; void *context; };
struct ssx3_process_exit_callbacks { struct ssx3_process_exit_slot slots[64]; };
/* A duplicate callback is retained in its existing slot. A full table is the
 * source's silent decline; `installed` distinguishes it for native lifetime. */
int ssx3_process_exit_register(struct ssx3_process_exit_callbacks *,ssx3_process_exit_callback,void *,int *installed);
/* 17C430 calls and clears each live slot in reverse order. A native failure
 * retains its slot and the earlier slots for real cleanup/retry. */
int ssx3_process_exit_dispatch(struct ssx3_process_exit_callbacks *);
#endif
