#ifndef SSX3_NATIVE_PLAYER_SCRIPT_MARKER_SCENE_H
#define SSX3_NATIVE_PLAYER_SCRIPT_MARKER_SCENE_H
#include "scene/assets/world_resource_slots.h"
#include "player/state/script_markers.h"
struct ssx3_player_track_identifiers;
struct ssx3_player_script_marker_load {
 struct ssx3_world_resource_pending pending;
 struct ssx3_player_script_marker_group *group;
 int native_error;unsigned published,empty;
};
struct ssx3_player_script_marker_retirement {
 struct ssx3_player_script_marker_group *group;
 struct ssx3_world_resource_uses *uses;
 uint8_t identifier;unsigned active,clear_table;
};
/* Native kind-18 record and actual Source publication/last-use retirement. */
int ssx3_player_script_marker_scene_load(struct ssx3_player_script_marker_load *,
 struct ssx3_player_script_markers *,const struct ssx3_player_track_identifiers *,
 struct ssx3_world_resource_collection *,struct ssx3_world_resource_uses *,uint32_t,
 const void *,size_t);
int ssx3_player_script_marker_scene_load_close(struct ssx3_player_script_marker_load *,
 struct ssx3_player_script_markers *,const struct ssx3_player_track_identifiers *);
int ssx3_player_script_marker_scene_retire(struct ssx3_player_script_marker_retirement *,
 struct ssx3_player_script_markers *,const struct ssx3_player_track_identifiers *,
 struct ssx3_world_resource_collection *,struct ssx3_world_resource_uses *,unsigned index);
#endif
