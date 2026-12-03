#ifndef SSX3_NATIVE_UI_CONTEXT_LOOKUP_H
#define SSX3_NATIVE_UI_CONTEXT_LOOKUP_H
#include <stdint.h>
struct ssx3_ui_context;
struct ssx3_ui_engine;
/* 1AAE60: primary contexts precede ordinary contexts in list order. */
struct ssx3_ui_context *ssx3_ui_context_find_identity(const struct ssx3_ui_engine *,int32_t identity);
#endif
