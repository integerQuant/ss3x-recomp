#ifndef SSX3_NATIVE_UI_GRAPH_H
#define SSX3_NATIVE_UI_GRAPH_H
#include "frontend/ui_object.h"
/* The screen owns this native pointer array; individual objects own their
 * animation instances, and the LUI owner outlives them. */
struct ssx3_ui_graph {
 struct ssx3_ui_object **objects;
 size_t count;
 const struct ssx3_ui_animations *animations;
};
enum ssx3_ui_bind_result {SSX3_UI_BIND_OK,SSX3_UI_BIND_NOT_FOUND,SSX3_UI_BIND_NOMEM,SSX3_UI_BIND_INVALID};
struct ssx3_ui_object *ssx3_ui_graph_find(const struct ssx3_ui_graph *,uint32_t identifier);
/* 1A9DB0 consumes actual object and animation IDs plus mode and start time.
 * Subclass references are admitted once before ownership transfers. */
enum ssx3_ui_bind_result ssx3_ui_graph_bind_animation(struct ssx3_ui_graph *,
 uint32_t object_id,uint32_t animation_id,uint8_t mode,uint16_t start);
#endif
