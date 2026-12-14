#ifndef SSX3_NATIVE_MENU_MESH_BUILDER_H
#define SSX3_NATIVE_MENU_MESH_BUILDER_H
#include <stdint.h>
struct ssx3_menu_mesh_scene;
struct ssx3_scene_asset_entry;
/* 20E790/20E690/209830: the scene owns the extracted allocation. A missing
 * name succeeds with inserted=0; errors preserve prior committed inserts. */
int ssx3_menu_mesh_builder_insert(struct ssx3_menu_mesh_scene *,
 struct ssx3_scene_asset_entry *,const char *,int8_t,int *inserted,int *native_error);
/* Actual 209830 pass argument; menu uses pass zero. */
int ssx3_menu_mesh_builder_insert_pass(struct ssx3_menu_mesh_scene *,
 struct ssx3_scene_asset_entry *,const char *,unsigned,int8_t,int *,int *);
#endif
