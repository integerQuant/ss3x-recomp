#ifndef SSX3_NATIVE_UI_SLIDER_H
#define SSX3_NATIVE_UI_SLIDER_H
#include "frontend/ui_object.h"
#include <stdint.h>
struct ssx3_ui_screen;
/* 1A9520: real slider owns its background and movable thumb. */
struct ssx3_ui_slider {struct ssx3_ui_object object;struct ssx3_ui_object *track,*thumb;int32_t value,count,field_7c,limit;};
void ssx3_ui_slider_construct(struct ssx3_ui_slider *,struct ssx3_ui_screen *,const float initial[3]);
void ssx3_ui_slider_load(struct ssx3_ui_slider *,const struct ssx3_ui_node_definition *);
void ssx3_ui_slider_adopt(struct ssx3_ui_slider *,unsigned,struct ssx3_ui_object *);
/* Actual 1AF6A0 admitted change; direction is -1 or 1. */
int ssx3_ui_slider_step(struct ssx3_ui_slider *,int direction,int *changed,int *error);
#endif
