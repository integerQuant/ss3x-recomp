#ifndef SSX3_NATIVE_WSCRIPT_MISSION_ASSET_H
#define SSX3_NATIVE_WSCRIPT_MISSION_ASSET_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_game_world_parent;
struct ssx3_grid_metadata;struct ssx3_wscript_mission_node;
/* 168680/168F10's selectors resolve to program data in the actual active
 * metadata bodies. The enclosing world actor must retain those bodies until
 * all WScript nodes created from this asset have retired. */
struct ssx3_wscript_mission_program_ref {
 struct ssx3_grid_metadata *owner;
 const unsigned char *data;size_t available;
};
int ssx3_wscript_mission_program_resolve(const struct ssx3_game_world_parent *,uint32_t,struct ssx3_wscript_mission_program_ref *);
int ssx3_wscript_mission_program_retain(struct ssx3_wscript_mission_program_ref *);
void ssx3_wscript_mission_program_release(struct ssx3_wscript_mission_program_ref *);
struct ssx3_wscript_mission_child {
 int32_t source_kind,state; /* 168ED0/168F10 child +8 / +4 */
 struct ssx3_wscript_mission_node *parent;
 struct ssx3_wscript_mission_program_ref handlers[13];
};
struct ssx3_wscript_mission_definition {
 int32_t source_kind;size_t child_count;
 struct ssx3_wscript_mission_program_ref handlers[13];
 struct ssx3_wscript_mission_child *children;
 /* 168370 subtype: record+40..+4C programs, +50 kind. */
 struct ssx3_wscript_mission_program_ref challenge_handlers[4];int32_t challenge_kind;
};
struct ssx3_wscript_mission_asset {
 struct ssx3_wscript_mission_definition *records;size_t count,constructed;uint8_t challenge_records;
};
/* 1A2C40/1A2C70, 168680 and 168F10: decode one active world section.
 * No mission nodes are published by this asset operation. */
int ssx3_wscript_mission_asset_open(struct ssx3_wscript_mission_asset *,const struct ssx3_game_world_parent *,unsigned section);
/* 167E30/1A2CA0/1A2CD0, only at the real category-4 caller. */
int ssx3_wscript_challenge_asset_open(struct ssx3_wscript_mission_asset *,const struct ssx3_game_world_parent *,unsigned section);
void ssx3_wscript_mission_asset_close(struct ssx3_wscript_mission_asset *);
#endif
