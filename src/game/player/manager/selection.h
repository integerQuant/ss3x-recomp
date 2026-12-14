#ifndef SSX3_NATIVE_PLAYER_MANAGER_SELECTION_H
#define SSX3_NATIVE_PLAYER_MANAGER_SELECTION_H
#include <stdint.h>
struct ssx3_character_process;struct ssx3_game_services_data;struct ssx3_game_mode_selection;
/* 51D00 and 51E80. Both inspect the live 51060 mapping separately at their
 * actual 139C0 call sites; the character process and selection data are the
 * real kind-1 service borrows, never a copied startup snapshot. */
int ssx3_player_manager_controller(const struct ssx3_character_process *,const struct ssx3_game_services_data *,unsigned,int32_t *);
int ssx3_player_manager_selection_value(const struct ssx3_character_process *,const struct ssx3_game_services_data *,unsigned,int32_t *);
/* 51D60 and 51CC0/51D20, used while appending the real 13C60 AI owner. */
int ssx3_player_manager_character(const struct ssx3_character_process *,const struct ssx3_game_services_data *,unsigned,int32_t *);
int ssx3_player_manager_computer_selection(struct ssx3_character_process *,struct ssx3_game_services_data *,unsigned,int32_t);
/* 51D80: special-computer constructor writes the mapped variant byte. */
int ssx3_player_manager_set_variant(struct ssx3_character_process *,struct ssx3_game_services_data *,unsigned,int32_t);
/* 4FE60's two live ordering writes, used after the real Player calls. */
int ssx3_player_manager_selection_order(struct ssx3_game_mode_selection *,unsigned,unsigned);
/* 56A90: set all seven actual kind3 current-values for the active
 * selection's source profile and character, using the source byte level. */
int ssx3_player_manager_set_computer_values(const struct ssx3_character_process *,struct ssx3_game_services_data *,unsigned selection,int32_t level);
#endif
