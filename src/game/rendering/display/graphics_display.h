#ifndef SSX3_NATIVE_GRAPHICS_DISPLAY_H
#define SSX3_NATIVE_GRAPHICS_DISPLAY_H
struct ssx3_graphics;
struct ssx3_native_display_mode;
struct ssx3_renderer_owner;
/* Native mode values and genuine producer/resource ownership. The caller
 * retires its actual default-image/surface references before replacement. */
int ssx3_graphics_display_reset_admit(const struct ssx3_graphics *);
int ssx3_graphics_display_mode_supported(const struct ssx3_native_display_mode *);
int ssx3_graphics_reset_display(struct ssx3_graphics *,const struct ssx3_native_display_mode *);
/* Settle only this owner's retained actual request; no game success or frame
 * is published by cleanup. Any partial factory resource remains core-owned. */
int ssx3_graphics_settle_display_reset(struct ssx3_graphics *);
int ssx3_renderer_reset_initial_display(struct ssx3_renderer_owner *);
#endif
