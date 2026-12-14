#ifndef SSX3_NATIVE_ALT_FRONTEND_STATE_H
#define SSX3_NATIVE_ALT_FRONTEND_STATE_H
#include <stdint.h>
struct ssx3_native_game_state;
struct ssx3_native_startup_state_context;
struct ssx3_native_first_state_process;
/* 6FF50 constructs the actual alternate front-end state. */
int ssx3_native_alt_frontend_construct(struct ssx3_native_game_state **,struct ssx3_native_startup_state_context *,int *native_error);
int ssx3_native_alt_frontend_is(const struct ssx3_native_game_state *,const struct ssx3_native_first_state_process *);
#endif
