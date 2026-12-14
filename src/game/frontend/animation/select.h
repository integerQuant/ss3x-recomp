#ifndef SSX3_NATIVE_MENU_ANIMATION_SELECT_H
#define SSX3_NATIVE_MENU_ANIMATION_SELECT_H
#include "services/numeric/game_random.h"
#include <stddef.h>
#include <stdint.h>
/* Native decoded animation-selection assets. Each admitted selection span
 * indexes actual choices; flags are meaningful 32-bit game masks. */
struct ssx3_menu_animation_choice { uint32_t animation,weight,flags; };
struct ssx3_menu_animation_selection { int16_t first,count; };
struct ssx3_menu_animation_catalog {
    const struct ssx3_menu_animation_selection *selections;
    size_t selection_count;
    const struct ssx3_menu_animation_choice *choices;
    size_t choice_count;
};
enum ssx3_menu_animation_select_result { SSX3_MENU_ANIMATION_SELECTED,
    SSX3_MENU_ANIMATION_INVALID,SSX3_MENU_ANIMATION_DIVIDE_BY_ZERO };
/* 20D5D0. The process RNG is shared with all other game actors. The catalog
 * owner admits the actual serialized tables once before this operation. */
enum ssx3_menu_animation_select_result ssx3_menu_animation_select(
    const struct ssx3_menu_animation_catalog *,size_t selection,uint32_t flags,
    struct ssx3_game_random *,uint32_t *animation);
#endif
