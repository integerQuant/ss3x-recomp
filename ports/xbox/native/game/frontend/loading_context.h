#ifndef SSX3_NATIVE_LOADING_CONTEXT_H
#define SSX3_NATIVE_LOADING_CONTEXT_H
struct ssx3_native_loading_ui;
struct ssx3_ui_context;
enum ssx3_native_loading_context_kind { SSX3_LOADING_FE_IN_LODGE,
 SSX3_LOADING_GAME_OUT_LODGE, SSX3_LOADING_GAME_CONTROLS };
/* The caller selects the actual D9950/DA5B0 branch; this only constructs its
 * real UI context. It does not publish a game state or finish a load. */
int ssx3_native_loading_context_construct(struct ssx3_native_loading_ui *,enum ssx3_native_loading_context_kind,struct ssx3_ui_context **,int *);
#endif
