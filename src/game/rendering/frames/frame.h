#ifndef SSX3_NATIVE_RENDERER_FRAME_H
#define SSX3_NATIVE_RENDERER_FRAME_H
#include "rendering/renderer/internal.h"
#include "rendering/commands/command_banks.h"
#include "startup/graphics.h"
/* Real owner/device operations required by the original frame. These must be
 * connected to actual graphics, OS mutex, stream and scene-manager effects
 * before this frame routine may run. None is a success-only audit stub. */
int ssx3_renderer_frame_window_closed(const struct ssx3_renderer *);
uint32_t ssx3_renderer_frame_height(struct ssx3_renderer *);
uint32_t ssx3_renderer_frame_width(struct ssx3_renderer *);
int ssx3_renderer_frame_viewport(struct ssx3_renderer *,float,float);
int ssx3_renderer_frame_scene_prepare(struct ssx3_renderer *);
int ssx3_renderer_frame_lock(struct ssx3_renderer *);
int ssx3_renderer_frame_unlock(struct ssx3_renderer *);
int ssx3_renderer_frame_present(struct ssx3_renderer *);
int ssx3_renderer_frame_device_viewport(struct ssx3_renderer *,uint32_t,uint32_t,float,float);
int ssx3_renderer_frame_start_clear(struct ssx3_renderer *,const ssx3_native_graphics_clear *);
int ssx3_renderer_frame_clear_targets(struct ssx3_renderer *,const ssx3_native_graphics_clear *);
int ssx3_renderer_frame_fog_color(struct ssx3_renderer *,const uint8_t rgba[4]);
void ssx3_renderer_frame_advance(int32_t *,int32_t *,int);
int ssx3_renderer_frame_rotate_reset_map(struct ssx3_renderer *,struct ssx3_command_banks *,int);
void ssx3_native_renderer_ride_sample(struct ssx3_renderer *,struct ssx3_command_banks *);
void ssx3_native_renderer_sample_frame(struct ssx3_renderer *,struct ssx3_command_banks *);
void ssx3_native_renderer_frame(struct ssx3_renderer *,struct ssx3_command_banks *);
#endif
