#ifndef SSX3_NATIVE_CAMERA_H
#define SSX3_NATIVE_CAMERA_H
#include "rendering/renderer_owner.h"
/* Native reconstruction of title display metadata. Device selection/reset is
 * a separate real resource operation and must commit owner.display_mode there. */
void ssx3_renderer_display_modes_initialize(struct ssx3_renderer *);
uint32_t ssx3_renderer_frame_width(struct ssx3_renderer *);
uint32_t ssx3_renderer_frame_height(struct ssx3_renderer *);
void ssx3_renderer_set_viewport_limit_mode(struct ssx3_renderer *,int32_t);
int ssx3_renderer_set_camera_viewport(struct ssx3_renderer *,const float[4],unsigned relative);
int ssx3_renderer_frame_viewport(struct ssx3_renderer *,float width,float height);
int ssx3_renderer_set_perspective(struct ssx3_renderer *,float field_of_view,float near_depth,float far_depth);
int ssx3_renderer_refresh_default_perspectives(struct ssx3_renderer *);
int ssx3_renderer_set_full_frame_orthographic(struct ssx3_renderer *);
void ssx3_renderer_set_orthographic(struct ssx3_renderer *,float x,float y,
 float width,float height,float near_depth,float far_depth,
 unsigned expand_border,unsigned calibrate);
#endif
