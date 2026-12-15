#ifndef SSX3_NATIVE_UI_SPRITE_H
#define SSX3_NATIVE_UI_SPRITE_H
#include "frontend/ui/object.h"
#include "frontend/ui/textures.h"
/* Actual UI texture-element ownership remains with UIEngine until its
 * source teardown; a sprite holds a borrowed native element pointer. */
struct ssx3_ui_sprite {
 struct ssx3_ui_object object;
 const struct ssx3_ui_texture_element *texture;
 int32_t fallback_texture_selector;
 unsigned char rendering_flags;
 float horizontal_percent,vertical_percent;
};
void ssx3_ui_sprite_construct(struct ssx3_ui_sprite *,const float initial[3]);
void ssx3_ui_sprite_set_texture(struct ssx3_ui_sprite *,const struct ssx3_ui_textures *,uint32_t identifier);
void ssx3_ui_sprite_set_percent(struct ssx3_ui_sprite *,float horizontal,float vertical);
void ssx3_ui_sprite_matrix_multiply(float destination[9],const float right[9]);
int ssx3_ui_sprite_axis_rotation(float destination[9],const float axis[3],float angle);
int ssx3_ui_sprite_rotate(float matrix[9],const float axis[3],float angle);
int ssx3_ui_sprite_rotation_matrix(float matrix[9],const struct ssx3_ui_sprite *);
/* Operands are distinct stack-owned objects at the original draw caller. */
void ssx3_ui_sprite_transform(float destination[4],const float matrix[9],const float input[4]);
void ssx3_ui_sprite_anchor(float position[3],const float size[3],uint32_t object_flags);
int ssx3_ui_sprite_texture_coordinates(const struct ssx3_ui_sprite *,int16_t *selector,float uv[4][2]);
void ssx3_ui_sprite_colors(const struct ssx3_ui_sprite *,int32_t rgba[4]);
int ssx3_ui_sprite_positions(const struct ssx3_ui_sprite *,float parent_x,float parent_y,float positions[4][4]);
void ssx3_ui_sprite_fit_snow(const struct ssx3_ui_sprite *,float margin,float positions[4][4]);
/* 1AEA40. The containing screen has already admitted the complete record. */
void ssx3_ui_sprite_load(struct ssx3_ui_sprite *,const void *record,
 const struct ssx3_ui_node_definition *,const struct ssx3_ui_textures *);
#endif
