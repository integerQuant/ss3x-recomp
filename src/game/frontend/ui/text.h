#ifndef SSX3_NATIVE_UI_TEXT_H
#define SSX3_NATIVE_UI_TEXT_H
#include "frontend/ui/object.h"
#include <stddef.h>
struct ssx3_ui_text_globals {
 uint16_t separator;
 float shadow_x,shadow_y,default_vector[4];
 uint16_t debug_w_text[1024];
};
/* Ordinary process-lifetime storage replaces the original image globals.
 * Screens borrow it; their destruction never resets its mutable values. */
extern struct ssx3_ui_text_globals ssx3_native_process_ui_text;
/* Process storage has the original image-initialized values; game writers
 * update this owner directly once their actual callers are converted. */
void ssx3_ui_text_globals_initialize(struct ssx3_ui_text_globals *);
/* 1A8B30/1A8CC0 class. Text and font owners must be joined before this
 * node may be admitted for drawing. */
struct ssx3_ui_text {
 struct ssx3_ui_object object;
 unsigned char text_flags;
 float explicit_color[4],default_first[4],default_second[4];
 int32_t line_count;
 uint16_t **line_starts;
 uint16_t *text_buffer;
 uint32_t text_key;
 uint16_t text_capacity,line_capacity;
};
struct ssx3_ui_locale;
struct ssx3_native_font_instance;
struct ssx3_native_font_resource;
void ssx3_ui_text_bind_node(struct ssx3_ui_text *);
int ssx3_ui_text_is(const struct ssx3_ui_object *);
int ssx3_ui_text_line_bounds(const struct ssx3_ui_text *,float [4]);
void ssx3_ui_text_construct(struct ssx3_ui_text *,struct ssx3_ui_screen *,const float initial[3],const float default_vector[4]);
int ssx3_ui_text_load(struct ssx3_ui_text *,const void *,size_t,const struct ssx3_ui_node_definition *);
/* The localization owner admits a distinct, terminated UTF-16 source and
 * supplies its length and the live process line separator. */
int ssx3_ui_text_set_wide(struct ssx3_ui_text *,const uint16_t *,size_t,const uint16_t *separator,int *native_error);
int ssx3_ui_text_set_wrapped(struct ssx3_ui_text *,const uint16_t *,size_t,const uint16_t *separator,int *native_error);
void ssx3_ui_text_clear(struct ssx3_ui_text *);
int ssx3_ui_text_resolve(struct ssx3_ui_text *,struct ssx3_ui_locale *,const uint16_t *separator,int *native_error);
int ssx3_ui_text_begin_draw(struct ssx3_ui_text *,struct ssx3_ui_text_globals *,
 struct ssx3_native_font_resource **,int *native_error);
void ssx3_ui_text_prepare_font(const struct ssx3_ui_text *,struct ssx3_native_font_instance *,float base_x,float base_y,const struct ssx3_ui_text_globals *);
#endif
