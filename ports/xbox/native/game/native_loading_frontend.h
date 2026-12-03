#ifndef SSX3_NATIVE_LOADING_FRONTEND_H
#define SSX3_NATIVE_LOADING_FRONTEND_H
struct ssx3_native_startup_state_context;
struct ssx3_native_game_state;
/* Actual cLoadFE (292FF0) state, restricted to Lodge or ordinary session0
 * with replay inactive. E1A40 selects the real/alternate frontend successor.
 * The state copies the native context
 * tuple; its actual process owners outlive task, stop and destruction.
 * Other loading branches remain unadmitted. */
int ssx3_native_loading_frontend_construct(struct ssx3_native_game_state **,struct ssx3_native_startup_state_context *,int *);
#endif
