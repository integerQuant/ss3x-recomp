#ifndef SSX3_NATIVE_UI_RENDER_H
#define SSX3_NATIVE_UI_RENDER_H
#include <stdint.h>
struct ssx3_ui_engine;
struct ssx3_host_menu_input_event;
struct ssx3_renderer;
struct ssx3_command_banks;
struct ssx3_native_view_matrix_stack;
int ssx3_ui_pointer_map(const struct ssx3_renderer *,const struct ssx3_host_menu_input_event *,int32_t,int32_t,float *,float *);
/* Real 1A78F0 renderer scope and 1AA960 manager traversal. The renderer,
 * both context lists and view-stack backing belong to the calling actor. */
int ssx3_ui_engine_draw(struct ssx3_ui_engine *,struct ssx3_renderer *,
                        struct ssx3_command_banks *,struct ssx3_native_view_matrix_stack *);
#endif
