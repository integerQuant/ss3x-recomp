#ifndef SSX3_NATIVE_MENU_ANIMATION_OWNER_H
#define SSX3_NATIVE_MENU_ANIMATION_OWNER_H
#include "frontend/scenes/mesh_scene.h"
#include <stdint.h>
struct ssx3_menu_animation_modifier {
 struct ssx3_menu_animation_modifier *next;
 uint32_t key;
 float value;
 uint8_t is_filter;
};
struct ssx3_menu_animation_node {
 struct ssx3_menu_animation_node *next;
 struct ssx3_menu_animation_modifier *modifiers;
 /* Three channels carry original meaningful packed clip selectors. */
 struct {
  uint32_t clip_selector;
  float time,speed,end_time,weight;
  uint32_t mode;
  uint8_t enabled;
 } channel[3];
 float transform[8],gain,fade_in,fade_out;
 float target_gain,transition_remaining;
 uint32_t transform_parameter;
 uint8_t transition_removes;
 uint64_t event_active,event_new;
 uint8_t events_wrapped;
 uint32_t identifier;
 uint8_t changed;
 int32_t priority;
 uint32_t mask[2];
 uint8_t transform_enabled;
};
struct ssx3_menu_animation_list {struct ssx3_menu_animation_node *head;uint32_t count;};
struct ssx3_animation_registry;
struct ssx3_menu_animation_owner {
 struct ssx3_menu_animation_list *lists;
 struct ssx3_menu_mesh_scene *scene;
 const struct ssx3_animation_registry *registry;
 uint32_t current[6];
 float transform[8];
 uint32_t transform_parameter,mask[2];
 uint8_t transform_enabled;
 int32_t range_start,range_end;
};
struct ssx3_animation_registry;
/* 20F400/20F380: actual list allocation and clip binding. The native bank
 * registry is the process owner of the admitted packed clip selector. */
struct ssx3_menu_animation_node *ssx3_menu_animation_node_create(
 struct ssx3_menu_animation_owner *,unsigned list,uint32_t identifier,const float identity[8]);
int ssx3_menu_animation_channel_set_clip(struct ssx3_menu_animation_node *,unsigned channel,
 uint32_t selector,const struct ssx3_animation_registry *);
/* 20DAD0/20D750 + 27720. Identity is the live process transform. */
int ssx3_menu_animation_owner_create(struct ssx3_menu_animation_owner **,
 struct ssx3_menu_mesh_scene *,const float identity_transform[8]);
/* 20D750 resets the actual shared owner for FE and Player callers. */
void ssx3_menu_animation_owner_reset(struct ssx3_menu_animation_owner *,const float identity[8]);
/*20D7F0: remove filter63, start/shorten every real outgoing node fade,
 *then publish this list's empty-selection sentinel. */
int ssx3_menu_animation_list_fade(struct ssx3_menu_animation_owner *,unsigned list,float duration);
/* 24210→20D6F0→20F5C0→20EA20, real lists/modifiers only. */
void ssx3_menu_animation_owner_destroy(struct ssx3_menu_animation_owner **);
#endif
