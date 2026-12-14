#ifndef SSX3_NATIVE_UI_SCREEN_H
#define SSX3_NATIVE_UI_SCREEN_H
#include "frontend/ui_graph.h"
#include "frontend/ui_actions.h"
#include "frontend/ui_screen_asset.h"
#include "frontend/ui_mesh.h"
struct ssx3_ui_context;
struct ssx3_ui_node_definition {
 uint32_t identifier,source_flags;
 unsigned node_kind;
 /* First ten source record action slots; 0xffff means none. Other indexed
  * accesses require their actual class/caller admission. */
 uint16_t action_numbers[10];
};
struct ssx3_ui_screen {
 struct ssx3_ui_screen *next_screen,*previous_screen;
 /* 1A7F60 sets the screen's input-admission bit before registration. */
 unsigned char input_enabled;
 uint32_t asset_id;
 struct ssx3_ui_screen_asset asset;
 struct ssx3_ui_context *context;
 struct ssx3_ui_graph graph;
 struct ssx3_ui_actions actions;
 struct ssx3_ui_events events;
 struct ssx3_ui_object root;
 struct ssx3_ui_object *first,*last;
 struct ssx3_ui_node_definition *definitions;

};
enum ssx3_ui_screen_result {SSX3_UI_SCREEN_OK,SSX3_UI_SCREEN_INVALID,
 SSX3_UI_SCREEN_UNSUPPORTED,SSX3_UI_SCREEN_NOMEM};
/* The owner must start zero-initialized; construct its root at the real
 * screen-constructor point before use.
 * 1AA560 admits the native type-0 group and type-8 meshes here; other
 * source classes remain explicitly unsupported.
 * Original out-of-switch types are skipped; other classes explicitly decline.
 * Unused allocator high bits are absent from these native components. */
enum ssx3_ui_screen_result ssx3_ui_screen_load_nodes(struct ssx3_ui_screen *,
 const void *records,size_t bytes,const float initial_vector[3]);
/* Source 1AF5A0 updates children before its own animation; 1AF550 draws
 * visible children in live list order. */
int ssx3_ui_screen_set_active(struct ssx3_ui_screen *,int active,int *native_error);
void ssx3_ui_screen_update(struct ssx3_ui_screen *,uint32_t frame);
/* 1AA660 executes the live event list, then updates the UI root. */
enum ssx3_ui_action_status ssx3_ui_screen_tick(struct ssx3_ui_screen *);
/* 1A9780 -> 1AF4D0. The currently admitted group/mesh graph has only
 * B9D40 input leaves, which return false. */
int ssx3_ui_screen_handle_input(struct ssx3_ui_screen *,struct ssx3_native_ui_input *,int *consumed,int *native_error);
const struct ssx3_ui_object *ssx3_ui_screen_badge(const struct ssx3_ui_screen *);
int ssx3_ui_screen_heading(const struct ssx3_ui_object *);
void ssx3_ui_screen_draw(struct ssx3_ui_screen *,struct ssx3_renderer *,
 struct ssx3_command_banks *,float parent_x,float parent_y);
/* Source teardown releases the lookup and expanded asset before child nodes. */
int ssx3_ui_screen_append_dynamic(struct ssx3_ui_screen *,struct ssx3_ui_object *);
void ssx3_ui_screen_detach(struct ssx3_ui_screen *,struct ssx3_ui_object *);
void ssx3_ui_screen_release_lookup(struct ssx3_ui_screen *);
void ssx3_ui_screen_close(struct ssx3_ui_screen *);
#endif
