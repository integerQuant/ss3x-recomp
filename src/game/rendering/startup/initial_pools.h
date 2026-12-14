#ifndef SSX3_NATIVE_RENDERER_INITIAL_POOLS_H
#define SSX3_NATIVE_RENDERER_INITIAL_POOLS_H
struct ssx3_renderer;
struct ssx3_renderer_owner;
/* The caller owns partial pools if an actual allocation fails. */
int ssx3_renderer_initialize_command_pools(struct ssx3_renderer *);
/* Call only after the real renderer actor and queued readers have retired. */
int ssx3_renderer_release_palette_and_command_pools(struct ssx3_renderer_owner *);
#endif
