#ifndef SSX3_NATIVE_ANIMATION_SELECTION_OWNER_H
#define SSX3_NATIVE_ANIMATION_SELECTION_OWNER_H
#include "frontend/menu_animation_select.h"
/* 20D690/20C1E0: native process-owned selection spans and choices. */
struct ssx3_animation_selection_owner {
 struct ssx3_menu_animation_selection selections[0x1b5];
 struct ssx3_menu_animation_choice choices[0x1d8];
 struct ssx3_menu_animation_catalog catalog;
};
struct ssx3_animation_selection_owner *ssx3_animation_selection_create(void);
void ssx3_animation_selection_destroy(struct ssx3_animation_selection_owner **);
#endif
