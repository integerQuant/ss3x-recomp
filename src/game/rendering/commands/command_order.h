#ifndef SSX3_NATIVE_COMMAND_ORDER_H
#define SSX3_NATIVE_COMMAND_ORDER_H
#include "rendering/renderer/renderer.h"
enum ssx3_render_layer {SSX3_RENDER_LAYER_SCENE,SSX3_RENDER_LAYER_POSTPROCESS,SSX3_RENDER_LAYER_UI};
unsigned ssx3_command_order_group(unsigned,enum ssx3_render_layer,const struct ssx3_render_state *);
int ssx3_command_order_compare(const struct ssx3_render_state *,unsigned,const struct ssx3_render_state *,unsigned);
#endif
