#ifndef SSX3_NATIVE_UI_OBJECT_H
#define SSX3_NATIVE_UI_OBJECT_H
#include "frontend/ui_animation.h"
/* Common native UI object state shared by the actual drawable subclasses.
 * The renderer-facing child objects are owned separately, and must be wired
 * before a subclass is admitted for drawing. */
struct ssx3_ui_node_definition;
struct ssx3_renderer;struct ssx3_command_banks;struct ssx3_ui_screen;
struct ssx3_ui_object;struct ssx3_ui_group;struct ssx3_native_ui_input;
struct ssx3_ui_node_ops {
 void (*draw)(struct ssx3_ui_object *,struct ssx3_renderer *,struct ssx3_command_banks *,float,float);
 void (*destroy)(struct ssx3_ui_object *);
 void (*update)(struct ssx3_ui_object *,uint32_t);
 int (*set_active)(struct ssx3_ui_object *,int,int *native_error);
 int (*input)(struct ssx3_ui_object *,struct ssx3_native_ui_input *,int *consumed,int *native_error);
 void (*extent)(const struct ssx3_ui_object *,float out[3]);
 void (*set_extent)(struct ssx3_ui_object *,const float value[3]);
 void (*set_color)(struct ssx3_ui_object *,const float color[4]);
};
struct ssx3_ui_object {
 struct ssx3_ui_property_target property_target;
 struct ssx3_ui_object *next,*previous,*parent;
 /* Actual intrusive-list owner is distinct from the transform parent. */
 struct ssx3_ui_group *list_group;
 struct ssx3_ui_screen *list_screen;
 struct ssx3_ui_screen *screen;
 const struct ssx3_ui_node_ops *node_ops;
 struct ssx3_ui_animation *animation;
 uint32_t identifier;
 uint32_t command; /* Original +18, assigned by the actual context callback. */
 uint32_t navigation_action[2];
 const struct ssx3_ui_node_definition *definition;
 uint8_t animation_mode;
 uint32_t flags;
 float position[3],scale[3],rotation[3],color[4],parameters[3];
};
/* 1AC040 on a mesh: the native definition owner retains the decoded node. */
void ssx3_ui_object_load_mesh_header(struct ssx3_ui_object *,uint32_t id,uint32_t source_flags,
 const struct ssx3_ui_node_definition *);
void ssx3_ui_object_set_property(struct ssx3_ui_property_target *,uint16_t,float);
void ssx3_ui_object_construct(struct ssx3_ui_object *,const float initial_vector[3]);
void ssx3_ui_object_bind_properties(struct ssx3_ui_object *);
/* 1ABF50: apply before stepping; both animation and mode are reloaded
 * after real property callbacks. */
/* 1ABFD0 takes ownership of the new heap animation and destroys any
 * different previous instance. Definition owner must outlive the object. */
void ssx3_ui_object_set_animation(struct ssx3_ui_object *,struct ssx3_ui_animation *,uint8_t mode,uint16_t start);
void ssx3_ui_object_clear_animation(struct ssx3_ui_object *);
/* Base destruction releases animation, then unlinks actual list membership. */
void ssx3_ui_object_destroy_base(struct ssx3_ui_object *);
void ssx3_ui_object_update(struct ssx3_ui_object *,uint32_t frame);
int ssx3_ui_node_input(struct ssx3_ui_object *,struct ssx3_native_ui_input *,int *consumed,int *native_error);
/* Native +50 dispatch; the inherited B9D90 setter copies three cells. */
void ssx3_ui_node_set_extent(struct ssx3_ui_object *,const float value[3]);
/* Native +28 dispatch; inherited B9D20 copies color[0..3], UIMesh updates vertices. */
void ssx3_ui_node_set_color(struct ssx3_ui_object *,const float color[4]);
void ssx3_ui_node_update(struct ssx3_ui_object *,uint32_t frame);
/* B9D00 / original virtual+20: display visibility, separate from input. */
void ssx3_ui_object_set_visible(struct ssx3_ui_object *,int visible);
int ssx3_ui_node_set_active(struct ssx3_ui_object *,int active,int *native_error);
#endif
