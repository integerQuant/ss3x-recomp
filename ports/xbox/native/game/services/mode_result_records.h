#ifndef SSX3_NATIVE_MODE_RESULT_RECORDS_H
#define SSX3_NATIVE_MODE_RESULT_RECORDS_H
#include <stdint.h>
struct ssx3_character_process;struct ssx3_game_result;struct ssx3_frontend_map_catalog;
/* 55370, actual stored selection, profile and statistics owners. score/time
 * are source signed DWORD parameters (-1 denotes absent). */
int ssx3_mode_result_update_records(struct ssx3_character_process *,const struct ssx3_frontend_map_catalog *,unsigned player,
 const struct ssx3_game_result *,int32_t score,int32_t time);
#endif
