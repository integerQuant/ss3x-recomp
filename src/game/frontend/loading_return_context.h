#ifndef SSX3_NATIVE_LOADING_RETURN_CONTEXT_H
#define SSX3_NATIVE_LOADING_RETURN_CONTEXT_H
#include <stdint.h>
struct ssx3_native_loading_ui;
struct ssx3_ui_context;
int ssx3_native_loading_return_context_construct(struct ssx3_native_loading_ui *,const int32_t *,struct ssx3_ui_context **,int *);
#endif
