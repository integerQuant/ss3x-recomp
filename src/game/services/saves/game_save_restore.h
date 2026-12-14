#ifndef SSX3_NATIVE_GAME_SAVE_RESTORE_H
#define SSX3_NATIVE_GAME_SAVE_RESTORE_H
#include "frontend/riders/character_process.h"
#include "services/game/game_configuration.h"
#include "services/game/game_score_defaults.h"
#include "services/game/game_services_data.h"
#include "frontend/menus/rules.h"
#include <stddef.h>
#include <stdint.h>
enum {SSX3_GAME_SAVE_SETTINGS_BYTES=0xa4c,SSX3_GAME_SAVE_PROFILE_BYTES=0x9b61,SSX3_GAME_SAVE_STATE_BYTES=0xbb90};
/*17B0F0: shared file-boundary CRC, reflectedA001 with seedFBEA. */
uint16_t ssx3_game_save_checksum(const void *,size_t);
/* The input is the actual retired save-device payload. On a game CRC decline
 * accepted is zero and owners are unchanged; native_error is separate. */
int ssx3_game_save_restore_settings(struct ssx3_game_configuration *,
 struct ssx3_game_score_entry scores[26][5],struct ssx3_character_process *,
 struct ssx3_game_services_data *,const void *,size_t,int *accepted,int *native_error);
int ssx3_game_save_restore_profile(struct ssx3_character_process *,
 struct ssx3_game_services_data *,unsigned profile,const void *,size_t,
 int *accepted,int *native_error);
int ssx3_game_save_restore_state(struct ssx3_character_process *,
 struct ssx3_game_services_data *,struct ssx3_frontend_rules *,const void *,size_t,
 int *accepted,int *native_error);
#endif
