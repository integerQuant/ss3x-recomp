#ifndef SSX3_NATIVE_PARTICLE_ACTION_UPDATE_H
#define SSX3_NATIVE_PARTICLE_ACTION_UPDATE_H
#include <stddef.h>
#include <stdint.h>
#include "frontend/scenes/asset_release.h"
struct ssx3_menu_particle_actions;
struct ssx3_render_world;
struct ssx3_ui_engine;
/* The process metadata owner publishes its real decoded 56-byte records as
 * native fields and retains the arrays through each actor operation. */
struct ssx3_particle_action_record {
 int16_t equipment_id;
 int8_t preset,attachments[2];
};
struct ssx3_particle_action_span {
 const struct ssx3_particle_action_record *records;
 size_t count;
};
struct ssx3_particle_equipment {
 const int16_t *index;
 size_t index_count;
 const struct ssx3_menu_asset_identifier *entries;
 size_t entry_count;
};
/* Live process owners corresponding to 4CE70, 4CD00 and the live UI context-list owner. These are actual borrowed owners, not completion providers. */
struct ssx3_particle_action_game_data {
 const struct ssx3_particle_action_span *modes;
 size_t mode_count;
 const struct ssx3_particle_equipment *equipment;
 size_t category_count,equipment_count;
 const struct ssx3_ui_engine *ui;
};
/* 13FA10→13F850, on the admitted game actor. */
int ssx3_menu_particle_actions_update(struct ssx3_menu_particle_actions *,
 const struct ssx3_particle_action_game_data *,struct ssx3_render_world *);
#endif
