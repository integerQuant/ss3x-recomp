#ifndef SSX3_NATIVE_LOADING_GAME_H
#define SSX3_NATIVE_LOADING_GAME_H
struct ssx3_native_game_state;struct ssx3_native_startup_state_context;
/* D8890 allocates this distinct 292FD4 UI state; the game loop submits its task. */
int ssx3_native_loading_game_construct(struct ssx3_native_game_state **,struct ssx3_native_startup_state_context *,int *);
#endif
