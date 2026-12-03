#ifndef SSX3_NATIVE_PLAYER_MANAGER_RULES_H
#define SSX3_NATIVE_PLAYER_MANAGER_RULES_H
struct ssx3_player;struct ssx3_frontend_rules;
struct ssx3_player_manager;struct ssx3_game_services_owner;
/* 134C0 and 1F240 with the real process-wide 33923C rules owner. */
int ssx3_player_manager_apply_rules(struct ssx3_player *,const struct ssx3_frontend_rules *);
/* 13370 over the real player-specific frontend rule record. */
int ssx3_player_manager_apply_human_rules(struct ssx3_player *,const struct ssx3_frontend_rules *,unsigned);
/* 16CA0: real kind3/kind0 accesses, course-peak selection and 56A90. */
int ssx3_player_manager_prepare_computer_values(struct ssx3_player_manager *,struct ssx3_player *,struct ssx3_game_services_owner *);
#endif
