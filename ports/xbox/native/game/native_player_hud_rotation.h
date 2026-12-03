#ifndef SSX3_NATIVE_PLAYER_HUD_ROTATION_H
#define SSX3_NATIVE_PLAYER_HUD_ROTATION_H
#include <stdint.h>
struct ssx3_player_rotation_pose;struct ssx3_player;
float ssx3_player_hud_jump_input(const struct ssx3_player *,uint8_t *neutral);
/* Read the real 3D650 rotation owner; none of these advances it. */
float ssx3_player_hud_rotation_direction(const struct ssx3_player_rotation_pose *,uint8_t *neutral);
float ssx3_player_hud_rotation_input(const struct ssx3_player_rotation_pose *,uint8_t *neutral);
float ssx3_player_hud_rotation_primary(const struct ssx3_player_rotation_pose *);
float ssx3_player_hud_rotation_secondary(const struct ssx3_player_rotation_pose *);
#endif
