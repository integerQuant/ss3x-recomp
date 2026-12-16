#ifndef SSX3_NATIVE_ANIMATION_PROCESS_H
#define SSX3_NATIVE_ANIMATION_PROCESS_H
#include "player/animation/assets.h"
#include "frontend/animation/install.h"
#define SSX3_ANIMATION_NAME_COUNT 0x206u
#define SSX3_ANIMATION_SELECTION_COUNT 0x1b5u
struct ssx3_animation_game_metadata {
 uint32_t category,update_kind,completion_kind,list;
 float default_fade,first_transition,fade_out;
};
/* Process-owned mutable game animation catalog and actual bank registry. */
struct ssx3_animation_process {
 uint32_t name_hash[SSX3_ANIMATION_NAME_COUNT];
 uint32_t selector[SSX3_ANIMATION_NAME_COUNT];
 struct ssx3_animation_game_metadata metadata[SSX3_ANIMATION_SELECTION_COUNT];
 struct ssx3_animation_registry *registry;
 unsigned metadata_initialized;
};
/* process storage is initially zero-initialized by its real process owner. */
void ssx3_animation_process_initialize(struct ssx3_animation_process *,struct ssx3_animation_registry *);
/* 209270/2092C0: actual bank registration/removal by decoded name hash. */
int ssx3_animation_process_register_bank(struct ssx3_animation_process *,unsigned bank);
int ssx3_animation_process_unregister_bank(struct ssx3_animation_process *,unsigned bank);
/* 20DB60 reads record+0 for the live selection, not the update dispatch. */
int ssx3_animation_process_category(const struct ssx3_animation_process *,const struct ssx3_menu_animation_owner *,unsigned list,uint32_t *category);
int ssx3_animation_has_trick_motion(const struct ssx3_animation_process *,const struct ssx3_menu_animation_owner *);
/* 20E0B0 after the concrete actor has resolved its selection through 20D5D0. */
int ssx3_animation_process_apply(struct ssx3_animation_process *,
 struct ssx3_menu_animation_owner *,uint32_t selection,uint32_t resolved,
 uint8_t restart,float fade,const float identity[8],uint32_t *result);
#endif
