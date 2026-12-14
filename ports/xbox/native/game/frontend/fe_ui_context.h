#ifndef SSX3_NATIVE_FE_UI_CONTEXT_H
#define SSX3_NATIVE_FE_UI_CONTEXT_H
#include "frontend/ui_engine.h"
/* 1A84B0 base context and first-state 9C4C0 snow animation caller. The
 * owning first-state actor registers the context only after this call. */
uint32_t ssx3_ui_name_id(const char *);
struct ssx3_fe_ui_context {struct ssx3_ui_context base;};
/* 80A10 calls 9C4C0 once, then 1AAA30 sets flags, calls it a second
 * time, and appends this real context. Created screens remain engine-owned. */
enum ssx3_ui_engine_status ssx3_fe_ui_context_start(struct ssx3_fe_ui_context *,
 const float initial_vector[3]);
void ssx3_fe_ui_context_construct(struct ssx3_fe_ui_context *,struct ssx3_ui_engine *);
enum ssx3_ui_engine_status ssx3_fe_ui_context_open_snow(struct ssx3_fe_ui_context *,
 struct ssx3_ui_screen **partial,const float initial_vector[3]);
#endif
