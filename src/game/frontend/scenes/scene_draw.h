#ifndef SSX3_NATIVE_MENU_SCENE_DRAW_H
#define SSX3_NATIVE_MENU_SCENE_DRAW_H
#include "frontend/scenes/scene_lifetime.h"
#include "rendering/commands/command_banks.h"
/* 20BDD0. `actor_owner` is a real strong actor loan acquired before reading
 * the scene; pose is its real live pose owner, not a copied guest address. */
void ssx3_menu_scene_draw(struct ssx3_menu_scene_lifetime *actor_owner,
 struct ssx3_renderer *,struct ssx3_command_banks *,unsigned pass,
 unsigned char type2_mode,unsigned char other_mode);
struct ssx3_menu_pose_snapshot;
void ssx3_menu_scene_draw_pose(struct ssx3_menu_scene_lifetime *,struct ssx3_renderer *,struct ssx3_command_banks *,unsigned,unsigned char,unsigned char,struct ssx3_menu_pose_snapshot *);
void ssx3_menu_scene_draw_secondary_pose(struct ssx3_menu_scene_lifetime *,struct ssx3_renderer *,struct ssx3_command_banks *,unsigned,const float [4],const float [4],struct ssx3_menu_pose_snapshot *);
void ssx3_menu_scene_draw_secondary(struct ssx3_menu_scene_lifetime *,struct ssx3_renderer *,struct ssx3_command_banks *,unsigned,const float [4],const float [4]);
#endif
