#ifndef SSX3_NATIVE_UI_FONTS_H
#define SSX3_NATIVE_UI_FONTS_H
#include "rendering/fonts/font_resource.h"
#include "frontend/ui/file.h"
struct ssx3_ui_font_entry {
 const char *path;
 uint32_t name;
 struct ssx3_native_font_resource *font,*pending;
 struct ssx3_ui_file file;
 struct ssx3_font_resource_outcome outcome;size_t loan_count;
};
struct ssx3_ui_fonts {struct ssx3_ui_font_entry entries[4];unsigned count,load_cursor,close_cursor;};
/* E2366 registers fefont then hudfont and runs 1A7D30. Partial real
 * allocations and file owners remain available for source-order cleanup. */
struct ssx3_ui_font_loan {struct ssx3_ui_font_entry *entry;struct ssx3_native_font_resource *font;};
int ssx3_ui_fonts_lookup_loan(struct ssx3_ui_fonts *,uint32_t,struct ssx3_ui_font_loan *);
void ssx3_ui_fonts_release_loan(struct ssx3_ui_font_loan *);
void ssx3_ui_fonts_construct(struct ssx3_ui_fonts *);
int ssx3_ui_fonts_load(struct ssx3_ui_fonts *,struct ssx3_renderer *,struct ssx3_native_file_channel *,const int32_t *priority,int *native_error);
int ssx3_ui_fonts_close(struct ssx3_ui_fonts *,struct ssx3_renderer *,struct ssx3_native_file_channel *,int *native_error);
#endif
