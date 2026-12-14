#ifndef SSX3_NATIVE_UI_ANIMATION_H
#define SSX3_NATIVE_UI_ANIMATION_H
#include <stddef.h>
#include <stdint.h>
/* Decoded once from the owned LUI animation section. References below are
 * native pointers into native allocations, never offsets into the input. */
struct ssx3_ui_key { uint16_t duration; int16_t value; };
struct ssx3_ui_curve { uint16_t property; size_t count; struct ssx3_ui_key *keys; };
struct ssx3_ui_animation_definition {
 uint32_t id; uint16_t duration; size_t count; struct ssx3_ui_curve *curves;
};
struct ssx3_ui_animations { size_t count; struct ssx3_ui_animation_definition *definitions; };
struct ssx3_ui_animation {
 const struct ssx3_ui_animation_definition *definition;
 int16_t previous_frame,frame; uint16_t start_frame; uint8_t reverse;
};
/* Implemented by the actual native UI object, preserving its own property
 * behavior and reentry; this is the original +2C object operation. */
struct ssx3_ui_property_target;
struct ssx3_ui_property_value {int16_t property,value;};
struct ssx3_ui_property_ops {
 void (*set)(struct ssx3_ui_property_target *,uint16_t,float);
 void (*set_batch)(struct ssx3_ui_property_target *,const struct ssx3_ui_property_value *,size_t);
 /* One-time owner admission of definition references, not a draw check. */
 int (*admit)(struct ssx3_ui_property_target *,const struct ssx3_ui_animation_definition *);
};
struct ssx3_ui_property_target { const struct ssx3_ui_property_ops *ops; };
int ssx3_ui_animations_decode(struct ssx3_ui_animations *,const void *,size_t);
void ssx3_ui_animations_close(struct ssx3_ui_animations *);
int ssx3_ui_animation_open(struct ssx3_ui_animation *,const struct ssx3_ui_animations *,uint32_t id);
void ssx3_ui_animation_start(struct ssx3_ui_animation *,uint8_t mode,uint16_t start_frame);
void ssx3_ui_animation_advance(struct ssx3_ui_animation *,uint8_t mode);
void ssx3_ui_animation_apply(struct ssx3_ui_animation *,struct ssx3_ui_property_target *,uint8_t mode,uint32_t frame);
#endif
