#ifndef SSX3_NATIVE_PLAYER_SERVICE_SCALE_H
#define SSX3_NATIVE_PLAYER_SERVICE_SCALE_H
#include <stdint.h>
struct ssx3_character_process;struct ssx3_game_mode_selection;struct ssx3_game_services_data;
struct ssx3_menu_mesh_scene;
/* 4DDD0: the actual active player selection, session, and character database
 * determine the scale consumed by 209A00 and the Rider collision setup. */
int ssx3_player_service_scale(const struct ssx3_character_process *,
 const struct ssx3_game_mode_selection *,unsigned player,float *scale);
/* 51500 uses the actual 4AB40 saved-player profile mapping and the
 * independent 51060 current-selection character snapshot. */
int ssx3_player_profile_enabled(const struct ssx3_character_process *,
 const struct ssx3_game_services_data *,unsigned player,uint8_t *enabled);
int ssx3_player_service_stance(const struct ssx3_character_process *,unsigned player,uint8_t *stance);
/*57130: signed current stat/5 (unless a positive override), divided by
 * signed character limit[0]. Retain PC24 through36550's subsequent +1/-1. */
int ssx3_player_service_speed(const struct ssx3_character_process *,const struct ssx3_game_services_data *,
 unsigned player,int32_t override,double *ratio);
/*57250 uses the same mapping with current stat/limit column2. */
int ssx3_player_service_score_gain(const struct ssx3_character_process *,const struct ssx3_game_services_data *,
 unsigned player,int32_t override,double *ratio);
/* 56DD0/56E60 use the shared stat mapping with current/limit column 5. */
int ssx3_player_service_contact(const struct ssx3_character_process *,const struct ssx3_game_services_data *,
 unsigned player,int32_t override,double *ratio);
/*571C0: the same signed profile/stat mapping with column1. */
int ssx3_player_service_rotation(const struct ssx3_character_process *,const struct ssx3_game_services_data *,
 unsigned player,int32_t override,double *ratio);
/* 4AB00 and the 26910 state-6 switch; includes actual AI selections. */
int ssx3_player_character_animation_mask(const struct ssx3_character_process *,unsigned player,uint32_t *mask);
int ssx3_player_scene_apply_service_scale(struct ssx3_menu_mesh_scene *,
 const struct ssx3_character_process *,const struct ssx3_game_mode_selection *,unsigned player,float *scale);
/*569A0: actual seven-stat average level. */
int ssx3_player_service_level(const struct ssx3_character_process *,const struct ssx3_game_services_data *,unsigned player,int32_t *);
/*57360: snapshot-cheat gate and actual signed score/level threshold. */
int ssx3_player_service_score_achievement(const struct ssx3_character_process *,const struct ssx3_game_services_data *,unsigned player,int32_t delta,int *);
/* 4C5C0 and 4C7B0/4C870/4C930 share the real option snapshot/catalog. */
int ssx3_player_service_trick_choice(const struct ssx3_character_process *,
 const struct ssx3_game_services_data *,unsigned player,unsigned group,uint8_t alternate,
 unsigned field,uint32_t *choice);
/*56F80 uses the distinct signed column-6 handling statistic. */
int ssx3_player_service_mode4(const struct ssx3_character_process *,const struct ssx3_game_services_data *,
 unsigned,int32_t,double *);
/*56D40: distinct signed column-3 Ground handling statistic. */
int ssx3_player_service_ground(const struct ssx3_character_process *,const struct ssx3_game_services_data *,
 unsigned,int32_t,double *);
#endif
