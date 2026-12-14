#ifndef SSX3_NATIVE_ABORT_TEXT_H
#define SSX3_NATIVE_ABORT_TEXT_H
#include "rendering/fonts/glyph_producer.h"
#include "services/errors/abort_font.h"
#include "rendering/geometry/immediate_quads.h"
/* Fatal-font style belongs to the immediate console, not menu font state. */
struct ssx3_abort_text_style {float scale_x,scale_y,offset_x,offset_y;};
void ssx3_abort_text_measure(const struct ssx3_native_abort_font *,const struct ssx3_abort_text_style *,const uint16_t *,size_t,float,float bounds[4]);
int ssx3_abort_text_draw(struct ssx3_native_abort_font *,const struct ssx3_abort_text_style *,struct ssx3_immediate_quads *,struct ssx3_native_texture *,const uint16_t *,size_t,float,float,float,const float color[4]);
#endif
