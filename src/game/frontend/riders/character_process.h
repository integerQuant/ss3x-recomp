#ifndef SSX3_NATIVE_CHARACTER_PROCESS_H
#define SSX3_NATIVE_CHARACTER_PROCESS_H
#include "frontend/riders/character_settings.h"
#include "frontend/riders/character_rewards.h"
#include "frontend/ui/file.h"

/* Strings retain their fixed loaded widths; numeric attributes are decoded
 * into native integers when the database is admitted. */
struct ssx3_character_metadata {
 char primary[32];
 char names[5][16];
 uint32_t attributes[6];
};
struct ssx3_character_selection {
 char name[12];
 int32_t identity;
 uint32_t flags;
 int8_t character, variant;
 uint8_t values[10];
};
struct ssx3_character_value_defaults {
 uint8_t mode, values[7], limits[7];
};
struct ssx3_character_threshold { int32_t first,second; };
struct ssx3_character_process {
 struct ssx3_character_defaults defaults;
 uint8_t base_values[11][7];
 struct ssx3_character_value_defaults value_defaults[11];
 struct ssx3_character_metadata characters[10];
 char variant_names[20][8];
 struct ssx3_character_selection selections[6];
 struct ssx3_character_threshold thresholds[85];
 int32_t event_groups[22];
 uint32_t saved_flags[2];
 uint32_t active_selections[19];
 struct ssx3_character_settings profiles[3][10];
 struct ssx3_character_rewards rewards;
 struct ssx3_ui_file database_file;
 struct ssx3_native_file_channel *channel;
 struct ssx3_bolt_catalog *catalog,*frontend_catalog;
 unsigned profiles_initialized;
 int priority;
};
/* 52780 counts the first 20 bits beginning at original mode offset F57. */
int ssx3_character_rider_detail_count(const struct ssx3_character_process *,unsigned profile,unsigned character,unsigned *count);

/* Called at process construction, once; later writers mutate these owners. */
void ssx3_character_process_construct(struct ssx3_character_process *process);
/* Admits the real character database, then performs the 3x10 character and
 * equipment initialization. Partial file/equipment owners remain closable. */
enum ssx3_bolt_result ssx3_character_process_open(
 struct ssx3_character_process *, struct ssx3_bolt_catalog *,
 struct ssx3_native_file_channel *, int priority);
enum ssx3_bolt_result ssx3_character_profile_reset(
 struct ssx3_character_process *, unsigned profile, int reset_equipment);
/* 4B2D0 copies ten corresponding mode owners, preserving each destination's
 * own reverse allocation and rebuilding it from the copied entries. */
enum ssx3_bolt_result ssx3_character_profile_copy(
 struct ssx3_character_settings destination[10],
 const struct ssx3_character_settings source[10]);
int ssx3_character_profile_reset_mode_slots(struct ssx3_character_process *,unsigned profile);
/* Source 4CE60/58460: update all profiles and filter the shared catalog. */
struct ssx3_character_equipment_selectors {
 void *context;
 int (*open)(void *);
 int (*variant)(void *,unsigned,int32_t *);
 int (*character)(void *,unsigned,int32_t *);
};
enum ssx3_bolt_result ssx3_character_prepare_game_equipment(struct ssx3_character_process *,
 const struct ssx3_character_equipment_selectors *,int *native_error);
/* 4D230 restores live active bits from saved flags across all 30 owners. */
int ssx3_character_process_restore_active(struct ssx3_character_process *);
struct ssx3_character_settings *ssx3_character_profile_mode(
 struct ssx3_character_process *,unsigned profile,unsigned mode);
const struct ssx3_character_metadata *ssx3_character_selected_metadata(
 const struct ssx3_character_process *,unsigned selection);
const char *ssx3_character_selected_name(const struct ssx3_character_process *,unsigned selection);
const char *ssx3_character_name(const struct ssx3_character_process *,int32_t character,int32_t variant);
int ssx3_character_selected_category(const struct ssx3_character_process *,unsigned selection,int32_t *category);
int ssx3_character_find_selection(const struct ssx3_character_process *,int32_t flag,int32_t *selection);
const struct ssx3_character_threshold *ssx3_character_threshold(
 const struct ssx3_character_process *,unsigned index);
/* 58BC0/4AD50 resolve the live score object; an absent mapping returns NULL. */
struct ssx3_character_score *ssx3_character_score_for_event(
 struct ssx3_character_settings *,int32_t event,int32_t variant);
int ssx3_character_score_update_value(struct ssx3_character_settings *,
 int32_t event,int32_t variant,uint32_t value);
int ssx3_character_score_update_rank(const struct ssx3_character_process *,struct ssx3_character_settings *,
 int32_t event,int32_t variant,int32_t rank);
void ssx3_character_progress_set(struct ssx3_character_settings *,unsigned bit,int enabled);
int ssx3_character_progress_category(const struct ssx3_character_settings *,unsigned category);
/* Local-settings branch of 4EE80/4ED80; the separate active-world branch
 * remains owned by its real caller. */
int ssx3_character_local_group_count(const struct ssx3_character_process *,
 unsigned profile,unsigned mode,int32_t group,uint32_t *count);
/* The caller owns the Source actor and the live process throughout this
 * synchronous action update. */
int ssx3_character_update_particle_actions(struct ssx3_character_process *,
 struct ssx3_menu_particle_actions *,const struct ssx3_ui_engine *,struct ssx3_render_world *);
int ssx3_character_process_close(struct ssx3_character_process *);
int ssx3_character_process_close_result(struct ssx3_character_process *,
 struct ssx3_native_file_result *failure);
#endif
