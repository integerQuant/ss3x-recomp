#ifndef SSX3_NATIVE_MOUNTAIN_DATA_H
#define SSX3_NATIVE_MOUNTAIN_DATA_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_character_reward;
struct ssx3_frontend_map_catalog;
struct ssx3_game_services_owner;
/* Source 531F0 and 53620: raw player and current selected character. The
 * reward strings are borrowed from the live kind-13 resource owner. */
int ssx3_mountain_peak_reward(struct ssx3_game_services_owner *,
 const struct ssx3_frontend_map_catalog *,unsigned player,unsigned peak,unsigned kind,
 const struct ssx3_character_reward **reward,int *complete,int *error);
/* Source 938D0/93900: real goal count and medal index, -1 means none. */
int ssx3_mountain_goal(struct ssx3_game_services_owner *,const struct ssx3_frontend_map_catalog *,
 unsigned player,unsigned peak,unsigned kind,unsigned row,unsigned *count,int32_t *medal,int *error);
/* 986F0/53230: highest unlocked peak, raw selected character and pass row. */
int ssx3_mountain_pass_reward(struct ssx3_game_services_owner *,unsigned player,
 unsigned *character,unsigned *peak,const struct ssx3_character_reward **reward,int32_t *level,int *error);
/* 94400: exact current score or marked/total or earned value. */
int ssx3_mountain_goal_value(struct ssx3_game_services_owner *,const struct ssx3_frontend_map_catalog *,
 unsigned player,unsigned peak,unsigned kind,unsigned row,uint32_t *value,uint32_t *total,int *error);
#endif
