#ifndef SSX3_NATIVE_GAME_SERVICES_DATA_H
#define SSX3_NATIVE_GAME_SERVICES_DATA_H
#include <stddef.h>
#include "frontend/riders/character_process.h"
#include "services/modes/game_result.h"
/* Distinct live snapshots used by native service consumers. The character
 * process remains the authoritative owner of profiles and selection data. */
struct ssx3_game_save_snapshot;
struct ssx3_game_save_stream;
struct ssx3_game_services_owner;
struct ssx3_game_services_data {
 struct ssx3_game_services_owner *owner;
 /* The actual four-byte allocation returned by 4BD20; 70450 writes it. */
 uint32_t shared_word;
 struct ssx3_character_selection current_selections[6];
 struct ssx3_game_mode_selection *mode_selection;
 struct ssx3_game_save_snapshot *save_snapshot;
 struct ssx3_game_save_stream *save_stream;size_t save_stream_bytes;
 uint8_t save_status;
 struct ssx3_game_result_transfer results;
 uint8_t current_values[3][10][7];
 struct ssx3_character_option current_options[3][10][85];
};
/* Real service construction over typed process data; no guest addresses. */
/* 54ED0 releases the native save snapshot allocation when one exists. */
void ssx3_game_services_data_snapshot_close(struct ssx3_game_services_data *);
int ssx3_game_services_data_stream_open(struct ssx3_game_services_data *,size_t,uint8_t **);
size_t ssx3_game_services_data_stream_capacity(const struct ssx3_game_services_data *);
void ssx3_game_services_data_stream_close(struct ssx3_game_services_data *);
struct ssx3_game_save_stream *ssx3_game_services_data_stream_unpublish(struct ssx3_game_services_data *);
int ssx3_game_services_data_initialize(struct ssx3_game_services_data *,struct ssx3_character_process *,unsigned kind);
/* Called in 4B000 order, only after character process construction. */
void ssx3_game_services_selection_construct(struct ssx3_game_services_data *,struct ssx3_character_process *);
void ssx3_game_services_values_construct(struct ssx3_game_services_data *,const struct ssx3_character_process *);
void ssx3_game_services_options_construct(struct ssx3_game_services_data *,const struct ssx3_character_process *);
int ssx3_game_services_data_stream_view(struct ssx3_game_services_data *,const void **,size_t *);
#endif
