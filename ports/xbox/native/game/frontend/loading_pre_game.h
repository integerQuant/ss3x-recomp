#ifndef SSX3_NATIVE_LOADING_PRE_GAME_H
#define SSX3_NATIVE_LOADING_PRE_GAME_H
struct ssx3_native_game_state;struct ssx3_native_startup_state_context;
/* D7D40 predecessor; D8890 queues the separate game-loading UI state. */
int ssx3_native_loading_pre_game_construct(struct ssx3_native_game_state **,struct ssx3_native_startup_state_context *,int *);
#endif
