#ifndef SSX3_NATIVE_HUD_QUAD_H
#define SSX3_NATIVE_HUD_QUAD_H
struct ssx3_ui_texture_element;
struct ssx3_renderer;
struct ssx3_command_banks;
int ssx3_hud_quad_draw(struct ssx3_renderer *,struct ssx3_command_banks *,
 const struct ssx3_ui_texture_element *,const float position[2],const float size[2],
 const float scale[2],const float color[4]);
#endif
