#ifndef SSX3_NATIVE_GAMEPLAY_ORDERING_H
#define SSX3_NATIVE_GAMEPLAY_ORDERING_H
#include <stdint.h>
/* Borrow the already-established process GameMode storage: slots=33A550,
 * ranks=33A578, results=33A5B4, player_status=33A5A8. */
struct ssx3_game_mode_process;
struct ssx3_player_manager;struct ssx3_player;struct ssx3_character_process;struct ssx3_game_services_data;
/* 51AF0(0), after the actual kind-1 service acquisition. */
int ssx3_gameplay_ordering_first_selected(const struct ssx3_character_process *,const struct ssx3_game_services_data *,int32_t *slot);
/* 12AA0 walks the actual human Players and their +4D0 values. */
int ssx3_gameplay_ordering_competitors_ready(const struct ssx3_player_manager *,int *ready);
int ssx3_gameplay_ordering_competitors_ready_for_player(const struct ssx3_player_manager *,const struct ssx3_player *,int *ready);
/* CD2F0 invalidates one inverse entry. */
int ssx3_gameplay_ordering_invalidate(struct ssx3_game_mode_process *,unsigned);
struct ssx3_rider_metrics;struct ssx3_player;
/* 22E60: Player +538 is its real manager-published starting baseline. */
int ssx3_gameplay_ordering_project_score(const struct ssx3_player *,uint32_t *out);
/* Actual 13FC0 setter and the corresponding 14107 manager source. */
void ssx3_gameplay_ordering_set_course_baseline(struct ssx3_player *,float);
void ssx3_gameplay_ordering_capture_course_baseline(struct ssx3_player *);
/* D0390..D03D5: disabled is the actual live Player +4E0 byte. */
int ssx3_gameplay_ordering_record_total(struct ssx3_game_mode_process *,unsigned,const struct ssx3_player *);
/* CDAF0/CDBC0: count is the actual GameMode participant count. descending
 * selects CDAF0; false selects CDBC0. */
int ssx3_gameplay_ordering_sort(struct ssx3_game_mode_process *,unsigned count,int descending);
#endif
