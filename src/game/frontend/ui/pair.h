#ifndef SSX3_NATIVE_UI_PAIR_H
#define SSX3_NATIVE_UI_PAIR_H
#include "frontend/ui/object.h"
/* 1A9B70/2E66B8: owns two independently resolved children. Their list
 * memberships are removed before transfer; their transform parent is pair. */
struct ssx3_ui_pair {
 struct ssx3_ui_object object;
 struct ssx3_ui_object *first,*second;
};
int ssx3_ui_pair_action(struct ssx3_ui_pair *,unsigned choice,int *error);
void ssx3_ui_pair_construct(struct ssx3_ui_pair *,struct ssx3_ui_screen *,const float initial[3]);
void ssx3_ui_pair_adopt(struct ssx3_ui_pair *,unsigned slot,struct ssx3_ui_object *);
#endif
