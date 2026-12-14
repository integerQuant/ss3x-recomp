#ifndef SSX3_NATIVE_UI_INPUT_H
#define SSX3_NATIVE_UI_INPUT_H
#include "scripts/actions/map.h"
#include "frontend/ui/context.h"
struct ssx3_native_controller;
struct ssx3_native_process_input;
struct ssx3_host_menu_input;
struct ssx3_native_ui_controller {
 const struct ssx3_native_action_map *actions;
 const struct ssx3_native_game_controls *controls;
 const struct ssx3_native_controller *device;
 struct ssx3_native_process_input *source;unsigned source_port;
};
/* The process owns these four live controller references. The FE input owner
 * keeps the selected controller, just as 75D50 does on each slot visit. */
struct ssx3_native_ui_input {
 /* Process-owned live slots, reloaded by 75D50 for each controller. */
 struct ssx3_native_ui_controller *const *controllers;
 struct ssx3_native_ui_controller *selected;
 struct ssx3_host_menu_input *desktop;
 uint8_t selected_index,override_active;
};
/* 758F0 evaluates one of the eight real FE directional actions; other
 * signed-byte slots evaluate action zero, as the source switch does. */
int ssx3_native_ui_input_navigation(struct ssx3_native_ui_input *,int8_t slot,int *value);
int ssx3_native_ui_input_action(struct ssx3_native_ui_input *,uint8_t action,int *value);
/* 75D50/75BF0: select and evaluate the actual controller slot. */
int ssx3_native_ui_input_select_active(struct ssx3_native_ui_input *,unsigned slot,int *active);
/* 1A8250 for the FE contexts and admitted group/mesh screen nodes.
 * Their actual input virtuals return false. A native evaluator failure stops
 * the operation and is not treated as a controller with no activity. */
int ssx3_native_ui_input_fe_update(struct ssx3_native_ui_input *,struct ssx3_ui_context *);
#endif
