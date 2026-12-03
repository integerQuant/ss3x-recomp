#ifndef SSX3_NATIVE_MENU_ASSET_RELEASE_H
#define SSX3_NATIVE_MENU_ASSET_RELEASE_H
#include "native_scene_asset_release.h"
#include "native_scene_lookup.h"
#include <stddef.h>
#include <stdint.h>
/* The process descriptor owns the live identifier entries. The actor owns
 * its two selector fields;81550 captures the descriptor count once, then
 * reloads each identifier/category and the actual process lookup per call. */
struct ssx3_menu_asset_identifier {int16_t identifier;uint16_t attributes;};
struct ssx3_menu_asset_release {
 struct ssx3_scene_asset_manager *manager;
 struct ssx3_native_scene_lookup **lookup_owner;
 const struct ssx3_menu_asset_identifier *identifiers;
 size_t count,cursor;
 const size_t *live_count;
 int32_t *live_group,*live_category;
 int phase,failed;
};
enum ssx3_menu_asset_release_result {SSX3_MENU_ASSETS_DONE,
 SSX3_MENU_ASSETS_INVALID,SSX3_MENU_ASSETS_RELEASE_FAILED};
/* 81550. A release that returns PENDING has performed the source decrement;
 * do not decrement again. A genuine native error retains phase and all owners. */
enum ssx3_menu_asset_release_result ssx3_menu_asset_release_run(struct ssx3_menu_asset_release *);
#endif
