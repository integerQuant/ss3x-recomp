#ifndef SSX3_NATIVE_UI_GROUP_H
#define SSX3_NATIVE_UI_GROUP_H
#include "frontend/ui/object.h"
/* 1A7E40: the group owns its children in insertion order. */
struct ssx3_ui_group {
 struct ssx3_ui_object object;
 struct ssx3_ui_object *first,*last;
};
void ssx3_ui_group_construct(struct ssx3_ui_group *,const float initial[3]);
int ssx3_ui_group_is(const struct ssx3_ui_object *);
void ssx3_ui_group_append(struct ssx3_ui_group *,struct ssx3_ui_object *);
void ssx3_ui_group_remove(struct ssx3_ui_group *,struct ssx3_ui_object *);
#endif
