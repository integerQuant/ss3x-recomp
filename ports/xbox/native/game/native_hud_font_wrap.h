#ifndef SSX3_NATIVE_HUD_FONT_WRAP_H
#define SSX3_NATIVE_HUD_FONT_WRAP_H
#include <stddef.h>
struct ssx3_native_font_instance;

int ssx3_hud_font_wrap(const struct ssx3_native_font_instance *,float scale,const char *,float width,char *,size_t capacity,const char **next);
#endif
