#ifndef SSX3_NATIVE_MENU_ANIMATION_INSTALL_H
#define SSX3_NATIVE_MENU_ANIMATION_INSTALL_H
#include <stdint.h>
struct ssx3_menu_animation_owner;
struct ssx3_animation_registry;
/* Decoded 20C1D0 catalog entry. All fields remain mutable game data. */
struct ssx3_menu_animation_catalog_entry {
 uint32_t update_kind, completion_kind;
 float first_transition, fade_out;
};
enum ssx3_menu_animation_install_result {
 SSX3_MENU_ANIMATION_INSTALL_OK,
 SSX3_MENU_ANIMATION_INSTALL_INVALID,
 SSX3_MENU_ANIMATION_INSTALL_NO_MEMORY,
 SSX3_MENU_ANIMATION_INSTALL_CORRUPT_LIST
};
/* 20DC80 list installation and transition. Pose evaluation is separate. */
enum ssx3_menu_animation_install_result ssx3_menu_animation_install(
 struct ssx3_menu_animation_owner *,unsigned list,uint32_t identifier,
 uint32_t selector,uint8_t restart,float fade,int32_t priority,
 const struct ssx3_menu_animation_catalog_entry *,
 const struct ssx3_animation_registry *,const float identity[8]);
#endif
