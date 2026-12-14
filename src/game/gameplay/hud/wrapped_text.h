#ifndef SSX3_NATIVE_HUD_WRAPPED_TEXT_H
#define SSX3_NATIVE_HUD_WRAPPED_TEXT_H
#include <stdint.h>
struct ssx3_hud_notice;
struct ssx3_renderer;
struct ssx3_command_banks;
struct ssx3_native_font_resource;
struct ssx3_hud_layout;
int ssx3_hud_wrapped_text_draw(struct ssx3_hud_notice *,struct ssx3_renderer *,
 struct ssx3_command_banks *,struct ssx3_native_font_resource *,const struct ssx3_hud_layout *,
 unsigned,const uint16_t *,unsigned,float[4]);
#endif
