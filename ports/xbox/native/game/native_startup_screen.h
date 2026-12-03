#ifndef SSX3_NATIVE_STARTUP_SCREEN_H
#define SSX3_NATIVE_STARTUP_SCREEN_H
#include <stdint.h>
/* Process-owned D6AC0/D7730 screen state. Real asset and renderer owners
 * must outlive every state that draws it. */
struct ssx3_native_startup_screen {
 float phase, opacity;
 uint32_t image_mode;
 float color[4];
};
void ssx3_native_startup_screen_init(struct ssx3_native_startup_screen *);
void ssx3_native_startup_screen_advance(struct ssx3_native_startup_screen *);
void ssx3_native_startup_screen_fade_in(struct ssx3_native_startup_screen *);
void ssx3_native_startup_screen_fade_out(struct ssx3_native_startup_screen *);
struct ssx3_renderer;
struct ssx3_command_banks;
struct ssx3_native_view_matrix_stack;
struct ssx3_native_startup_images;
int ssx3_native_startup_screen_draw(struct ssx3_native_startup_screen *,struct ssx3_renderer *,
 struct ssx3_command_banks *,struct ssx3_native_view_matrix_stack *,const struct ssx3_native_startup_images *);
#endif
