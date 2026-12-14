#ifndef SSX3_NATIVE_LOADING_FRONTEND_H
#define SSX3_NATIVE_LOADING_FRONTEND_H
struct ssx3_native_startup_state_context;
struct ssx3_native_game_state;
int ssx3_native_loading_frontend_construct(struct ssx3_native_game_state **,struct ssx3_native_startup_state_context *,int *);
#endif
