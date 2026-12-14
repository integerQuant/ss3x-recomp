#ifndef SSX3_NATIVE_UI_PROGRESS_H
#define SSX3_NATIVE_UI_PROGRESS_H
#include "frontend/ui_object.h"
/*1A9490 / kind9. Each resolved child transfers out of its intrusive list
 * into this allocation. The original integer fields retain32-bit arithmetic. */
struct ssx3_ui_progress {
 struct ssx3_ui_object object;
 struct ssx3_ui_object *background,*fill;
 int32_t value,extent_divisor,limit;
 float default_extent[3];
};
void ssx3_ui_progress_construct(struct ssx3_ui_progress *,struct ssx3_ui_screen *,const float initial[3]);
void ssx3_ui_progress_load(struct ssx3_ui_progress *,const struct ssx3_ui_node_definition *);
void ssx3_ui_progress_adopt(struct ssx3_ui_progress *,unsigned slot,struct ssx3_ui_object *);
void ssx3_ui_progress_set_value(struct ssx3_ui_progress *,int32_t);
#endif
