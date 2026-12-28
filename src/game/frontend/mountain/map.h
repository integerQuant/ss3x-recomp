#ifndef SSX3_NATIVE_FRONTEND_MAP_H
#define SSX3_NATIVE_FRONTEND_MAP_H
#include <stdint.h>
#include <stddef.h>
struct ssx3_game_services_owner;
struct ssx3_character_process;
struct ssx3_character_settings;
struct ssx3_native_gameplay_state;
struct ssx3_map_textures;
struct ssx3_ui_sprite;
struct ssx3_ui_screen;
struct ssx3_game_mode_process;
struct ssx3_ui_locale;
struct ssx3_game_configuration;
int32_t ssx3_frontend_map_event_type(int32_t course); /* 50270 */
int ssx3_frontend_map_format_time(struct ssx3_game_mode_process *,const struct ssx3_game_configuration *,int32_t seconds,const char **out);
/* B5E00 copies an authored 100-byte event descriptor; serialized fields are
 * decoded once before any live map context borrows this title data. */
struct ssx3_frontend_map_event {
 int32_t id,mode,argument;
 uint8_t flag[2];char title[30],help[35],path[21];
};
struct ssx3_frontend_map_catalog {
 struct ssx3_frontend_map_event first[12],second[15],third[24];
 int8_t score_requirements[3][4][5][2]; /* serialized (event kind, course) */
 int32_t group_thresholds[3][4],marked_thresholds[3][4],progress_thresholds[3];
 int32_t descriptor_groups[88],descriptor_courses[88];
 int32_t descriptor_ids[88],descriptor_next[88];int16_t descriptor_kind[88],descriptor_sound_kind[88];
 uint32_t descriptor_name[88],descriptor_detail[88]; /* 4F0B0/4F110 locale keys */
 int32_t course_id[23],course_peak[23];char course_name[23][32];int8_t course_collectibles[23];
 /* 4FD80/4FDC0 title fields used by the real alternate menu. */
 char course_section[22][16],course_world[22][16];int32_t course_station[22],course_difficulty[22];
 char track_section[50][16]; /* Distinct mutable 4FE20 source table. */
 /*Actual shared mutable title records:50090/500B0 read different words
  *of the SAME20-byte event record. No6x4 timing/prize snapshot. */
 int16_t competition_scores[30][8]; /*2F3830. */
 uint16_t competition_events[18][10]; /*2F3A10. */
 uint32_t competition_awards[17][5]; /*2F3298,4E320. */
 uint16_t lodge_interleaved[20]; /* even WORDs at 2F3B78..2F3BC4 */
 int16_t lodge_targets[20]; /* 2F3B7A packed signed thresholds, admitted once. */
 char lodge_trick_name[8][100],lodge_trick_detail[8][100];
 uint16_t trick_fragment_offsets[17][128],trick_fragment_used;char trick_fragment_pool[8192];
};
int ssx3_frontend_map_catalog_decode(struct ssx3_frontend_map_catalog *,const void *xbe,size_t bytes);
int ssx3_frontend_map_format_trick(const struct ssx3_frontend_map_catalog *,uint32_t,uint32_t,char *,size_t);
const struct ssx3_frontend_map_event *ssx3_frontend_map_catalog_event(
 const struct ssx3_frontend_map_catalog *,int32_t peak,unsigned row);
/* The B6C60 result is owned by the actual map context. */
/* B5ED0 evaluates the authored descriptor against the actual resolved
 * player/character settings; result zero is the original negative outcome. */
int ssx3_frontend_map_event_completed(struct ssx3_character_settings *flag_settings,
 struct ssx3_character_settings *score_settings,const struct ssx3_frontend_map_event *,
 int32_t peak,int *completed);
struct ssx3_frontend_map_career_stats {
 int32_t gold,rival,items,item_total,challenges,challenge_total,high;
};
int32_t ssx3_frontend_map_career_percent(const struct ssx3_frontend_map_career_stats *);
int ssx3_frontend_map_career_stats(const struct ssx3_frontend_map_catalog *,
 struct ssx3_character_settings *mapped,struct ssx3_character_settings *raw,
 struct ssx3_frontend_map_career_stats *out);
/* 4E680/4E7A0 and 4EA50/4F480 career totals. The mapped profile and
 * raw player-zero score profile are distinct original inputs. */
int ssx3_frontend_map_world_profiles(const struct ssx3_character_process *characters,unsigned player,
 const struct ssx3_character_settings **mapped,const struct ssx3_character_settings **raw);
int ssx3_frontend_map_challenge_credit(const struct ssx3_frontend_map_catalog *,struct ssx3_character_settings *,int,int32_t *);
int ssx3_frontend_map_challenge_retire(const struct ssx3_frontend_map_catalog *,struct ssx3_character_settings *,int,int32_t *);
int ssx3_frontend_map_challenge_unlock(const struct ssx3_frontend_map_catalog *,struct ssx3_character_settings *,int32_t,int *);
int ssx3_frontend_map_career_group(const struct ssx3_frontend_map_catalog *,
 const struct ssx3_character_settings *mapped,const struct ssx3_character_settings *raw,
 int32_t peak,int32_t *items,int32_t *item_total,int32_t *challenges,int32_t *challenge_total);
int ssx3_frontend_map_event_unlocked(const struct ssx3_character_settings *,
 int32_t context_kind,int32_t mode,int32_t peak,int *unlocked);
struct ssx3_frontend_map_location_stats {
 int32_t event_type,rank,high_score,items,item_total,challenges,challenge_total;
 const char *time_text; /* title-owned, survives until the next C48F0 call */
};
int ssx3_frontend_map_location_stats(struct ssx3_game_services_owner *,
 struct ssx3_game_mode_process *,const struct ssx3_frontend_map_catalog *,
 struct ssx3_character_settings *mapped,struct ssx3_character_settings *raw,
 const struct ssx3_frontend_map_event *,unsigned group,
 struct ssx3_frontend_map_location_stats *,int *native_error);
struct ssx3_frontend_map_peaks {uint8_t unavailable[3];};
struct ssx3_frontend_map_image {int32_t slot,displayed,pending;uint8_t owned,phase,ready;float opacity;};
/* BC0D0/713F0 admits a real slot; B6F30 retains release/queue progress. */
int ssx3_frontend_map_image_open(struct ssx3_frontend_map_image *,struct ssx3_map_textures *);
int ssx3_frontend_map_image_select(struct ssx3_frontend_map_image *,struct ssx3_map_textures *,int32_t stage,int32_t peak);
int ssx3_frontend_map_image_close(struct ssx3_frontend_map_image *,struct ssx3_map_textures *);
/* B6CF0 after its caller's real kind-0 service access. All arguments are the
 * live map context's state, not a separate timing or presentation mode. */
int ssx3_frontend_map_image_update(struct ssx3_frontend_map_image *,struct ssx3_map_textures *,
 struct ssx3_ui_screen *background,struct ssx3_ui_sprite *,int32_t stage,int32_t context_kind,
 int32_t selected_peak,int map_tab,int closing);
int ssx3_frontend_map_refresh_peaks(struct ssx3_frontend_map_peaks *,
 struct ssx3_game_services_owner *,int8_t session,int *native_error);
int ssx3_frontend_map_score_complete(const struct ssx3_frontend_map_catalog *,
 struct ssx3_character_process *,const struct ssx3_native_gameplay_state *,
 unsigned profile,unsigned character,unsigned peak,unsigned kind,int *complete,int *native_error);
#endif
