#ifndef SSX3_NATIVE_UI_GEOMETRY_H
#define SSX3_NATIVE_UI_GEOMETRY_H
#include <stddef.h>
#include <stdint.h>
#include "rendering/commands/strip_producer.h"
struct ssx3_ui_geometry {
 const uint8_t *triangle_indices;
 size_t triangle_count;
 const float (*position)[3];
 const float (*uv)[2]; /* NULL is the original untextured branch. */
 const float (*color)[4]; /* Original alpha, red, green, blue order. */
 size_t vertex_count;
};
/* Loader/owner admission establishes all indexed ranges once. The caller
 * retains the live geometry and offset through real command submission. */
int ssx3_ui_geometry_admit(const struct ssx3_ui_geometry *);
void ssx3_ui_geometry_draw(struct ssx3_renderer *,struct ssx3_command_banks *,
 const struct ssx3_ui_geometry *,const float offset[3]);
#endif
