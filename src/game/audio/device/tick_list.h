#ifndef SSX3_NATIVE_AUDIO_TICK_LIST_H
#define SSX3_NATIVE_AUDIO_TICK_LIST_H
#include <stdint.h>
struct ssx3_audio_channel_actor;
/* Typed live 18E080 listener object. The listener owner retains the node and
 * callback context until any active dispatch that can read it has returned. */
struct ssx3_audio_tick_listener {
 struct ssx3_audio_tick_listener *next;
 void (*invoke)(void *context);
 void *context;
};
struct ssx3_audio_tick_list {
 struct ssx3_audio_channel_actor *actor;
 struct ssx3_audio_tick_listener *first;
 int32_t previous_tick;
 unsigned dispatch_depth;
};
void ssx3_audio_tick_list_initialize(struct ssx3_audio_tick_list *,struct ssx3_audio_channel_actor *);
/* The process actor lock is already held, matching 1921D0's lock scope. */
int ssx3_audio_tick_list_dispatch(struct ssx3_audio_tick_list *,int32_t current_tick);
#endif
