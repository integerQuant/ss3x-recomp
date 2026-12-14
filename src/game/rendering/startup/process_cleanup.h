#ifndef SSX3_NATIVE_RENDERER_PROCESS_CLEANUP_H
#define SSX3_NATIVE_RENDERER_PROCESS_CLEANUP_H
struct ssx3_renderer_owner;
/* The Source lifecycle has joined command-bank readers before this operation.
 * A failed native release retains its owner for a real retry. */
int ssx3_renderer_process_cleanup(struct ssx3_renderer_owner **);
#endif
