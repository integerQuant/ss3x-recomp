#ifndef SSX3_NATIVE_LOADING_PRE_FRONTEND_H
#define SSX3_NATIVE_LOADING_PRE_FRONTEND_H
struct ssx3_native_game_state;struct ssx3_native_startup_state_context;
/* D7DB0's real allocation/constructor. The published state remains loop-owned
 * through its empty task and the loading successor's worker. */
int ssx3_native_loading_pre_frontend_construct(struct ssx3_native_game_state **,struct ssx3_native_startup_state_context *,int *);
#endif
