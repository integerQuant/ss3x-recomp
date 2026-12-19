#ifndef SSX3_NATIVE_GAME_SAVE_ENCODE_H
#define SSX3_NATIVE_GAME_SAVE_ENCODE_H
#include "services/saves/game_save_restore.h"
/* Native owner for339374. Only the file-boundary payload has packed offsets;
 * execution uses this allocation and ordinary native field references. */
struct ssx3_game_save_snapshot {size_t size;unsigned char bytes[];};
/*54F70/55100 replace the previous real snapshot before allocation. Returned
 * bytes borrow data->save_snapshot until its actual close/replacement. */
int ssx3_game_save_encode_settings(const struct ssx3_game_configuration *,
 const struct ssx3_game_score_entry scores[26][5],const struct ssx3_character_process *,
 struct ssx3_game_services_data *,const void **,size_t *,int *native_error);
int ssx3_game_save_snapshot_profile(const struct ssx3_character_process *,unsigned,unsigned char *);
int ssx3_game_save_encode_profile(struct ssx3_character_process *,
 struct ssx3_game_services_data *,unsigned profile,const void **,size_t *,int *native_error);
int ssx3_game_save_encode_state(const struct ssx3_character_process *,const struct ssx3_frontend_rules *,
 struct ssx3_game_services_data *,const void **,size_t *,int *native_error);
#endif
