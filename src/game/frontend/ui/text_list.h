#ifndef SSX3_NATIVE_UI_TEXT_LIST_H
#define SSX3_NATIVE_UI_TEXT_LIST_H
#include "frontend/ui/group.h"
struct ssx3_native_font_resource;
struct ssx3_ui_scrollbar;
/* Original 1AD670. Rows and serialized child references become owned native
 * allocations; no packed pointer or original address survives loading. */
struct ssx3_ui_text_list {
 struct ssx3_ui_group children;
 uint16_t **rows;
 uint16_t row_count,first_row,selected;
 uint8_t style,navigation[4];
 uint32_t locale_key;
 float shadow_color[4],selected_color[4],offset;
 struct ssx3_ui_scrollbar *scrollbar; /* borrowed from the owned screen graph */
};
void ssx3_ui_text_list_construct(struct ssx3_ui_text_list *,struct ssx3_ui_screen *,const float initial[3]);
int ssx3_ui_text_list_load(struct ssx3_ui_text_list *,const void *,size_t,const struct ssx3_ui_node_definition *,int *);
void ssx3_ui_text_list_clear(struct ssx3_ui_text_list *);
int ssx3_ui_text_list_append_row(struct ssx3_ui_text_list *,const uint16_t *,int *);
int ssx3_ui_text_list_append_wrapped(struct ssx3_ui_text_list *,const uint16_t *,int *);
int ssx3_ui_text_list_append_locale(struct ssx3_ui_text_list *,uint32_t,int *);
int ssx3_ui_text_list_refresh(struct ssx3_ui_text_list *,int *);
struct ssx3_native_font_resource *ssx3_ui_text_list_font(struct ssx3_ui_text_list *);
/* Signed-byte visible-row result and original selection/scroll decisions. */
int ssx3_ui_text_list_visible_rows(struct ssx3_ui_text_list *);
int ssx3_ui_text_list_step(struct ssx3_ui_text_list *,int,int *);
const uint16_t *ssx3_ui_text_list_row(const struct ssx3_ui_text_list *,int32_t);
#endif
