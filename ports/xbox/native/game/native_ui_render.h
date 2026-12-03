#ifndef SSX3_NATIVE_UI_RENDER_H
#define SSX3_NATIVE_UI_RENDER_H
struct ssx3_ui_engine;
struct ssx3_renderer;
struct ssx3_command_banks;
struct ssx3_native_view_matrix_stack;
/* Real 1A78F0 renderer scope and 1AA960 manager traversal. The renderer,
 * both context lists and view-stack backing belong to the calling actor. */
int ssx3_ui_engine_draw(struct ssx3_ui_engine *,struct ssx3_renderer *,
                        struct ssx3_command_banks *,struct ssx3_native_view_matrix_stack *);
#endif
