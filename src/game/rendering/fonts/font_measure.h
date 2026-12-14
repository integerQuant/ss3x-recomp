#ifndef SSX3_NATIVE_FONT_MEASURE_H
#define SSX3_NATIVE_FONT_MEASURE_H
#include "rendering/fonts/font_draw.h"
/* 1B1480: the actor admits a terminated UTF16 string and a loaded font.
 * Bounds are four native floats, disjoint from font/text; NULL uses locals.
 * Returns the actual final third field, including the original shadow rule. */
float ssx3_native_font_measure16(const struct ssx3_native_font_instance *,
 float scale_x,float scale_y,const uint16_t *,float bounds[4],uint8_t use_advance);
/* 1B1AA0 sign-extends its byte before the shared 0A60F0 lookup. */
float ssx3_native_font_advance8(const struct ssx3_native_font *,uint8_t);
/* 1B1AD0 uses the full unsigned UTF16 code unit. */
float ssx3_native_font_advance16(const struct ssx3_native_font *,uint16_t);
#endif
