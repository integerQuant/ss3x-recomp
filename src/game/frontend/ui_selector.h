#ifndef SSX3_NATIVE_UI_SELECTOR_H
#define SSX3_NATIVE_UI_SELECTOR_H
#include "frontend/ui_object.h"
#include <stdint.h>
#include <stddef.h>
struct ssx3_ui_selector_entry {uint32_t locale_key,value;uint16_t *text;const char *literal;};
struct ssx3_ui_selector {
 struct ssx3_ui_object object;
 struct ssx3_ui_selector_entry entries[32];
 uint8_t count,selected,style;
 float shadow_color[4],disabled_color[4];
};
void ssx3_ui_selector_construct(struct ssx3_ui_selector *,struct ssx3_ui_screen *,const float initial[3]);
int ssx3_ui_selector_load(struct ssx3_ui_selector *,const unsigned char *,size_t,const struct ssx3_ui_node_definition *);
int ssx3_ui_selector_add_locale(struct ssx3_ui_selector *,uint32_t key,uint32_t value,int *error);
/* Literal is borrowed through clear/destruction, as in 1AD8D0. */
int ssx3_ui_selector_add_literal(struct ssx3_ui_selector *,const char *literal,uint32_t value,int *error);
/* 1ADA60 returns the selected item's borrowed narrow literal, or NULL. */
const char *ssx3_ui_selector_selected_literal(const struct ssx3_ui_selector *);
void ssx3_ui_selector_clear(struct ssx3_ui_selector *);
void ssx3_ui_selector_select(struct ssx3_ui_selector *,uint8_t index);
/* Actual selector selection and context notice, shared with native input. */
int ssx3_ui_selector_back(struct ssx3_ui_selector *,int *native_error);
int ssx3_ui_selector_choose(struct ssx3_ui_selector *,uint8_t index,int *native_error);
int ssx3_ui_selector_refresh(struct ssx3_ui_selector *,int *error);
#endif
