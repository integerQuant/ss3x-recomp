#ifndef SSX3_NATIVE_LOADING_HINT_H
#define SSX3_NATIVE_LOADING_HINT_H
#include <stdint.h>
struct ssx3_native_loading_ui;struct ssx3_ui_context;
/* D8460/D6EB0: the actual process owns 33A638's zero-initialized cursor;
 * the caller retains it and the parent-owned image selector through close;
 * D85D0 publishes that selector after the context is constructed. */
int ssx3_native_loading_hint_construct(struct ssx3_native_loading_ui *,uint8_t *cursor,const int32_t *image,struct ssx3_ui_context **,int *);
#endif
