#ifndef SSX3_NATIVE_UI_ACTIONS_H
#define SSX3_NATIVE_UI_ACTIONS_H
#include "frontend/ui_graph.h"
#include <stddef.h>
#include <stdint.h>
enum ssx3_ui_action_command_kind { SSX3_UI_ACTION_IGNORED,SSX3_UI_ACTION_STOP,SSX3_UI_ACTION_JUMP,SSX3_UI_ACTION_ENQUEUE,SSX3_UI_ACTION_BIND_ANIMATION,SSX3_UI_ACTION_SET_PROPERTIES,
 SSX3_UI_ACTION_CONTEXT_COMMAND,SSX3_UI_ACTION_CONTEXT_MODE3,SSX3_UI_ACTION_HIDE_AND_MODE6,SSX3_UI_ACTION_STOP_AND_MODE7 };
struct ssx3_ui_action_command {
 enum ssx3_ui_action_command_kind kind;
 uint8_t animation_mode;
 uint32_t object_id,animation_id,target_action_id,context_command;
 size_t property_count;struct ssx3_ui_property_value *properties;
};
struct ssx3_ui_action {uint32_t id;uint16_t number;size_t count;struct ssx3_ui_action_command *commands;};
struct ssx3_ui_actions {size_t count;struct ssx3_ui_action *actions;};
struct ssx3_ui_event {struct ssx3_ui_event *next,*previous_event;
 uint16_t current,previous,end;int8_t step;uint8_t flags;};
struct ssx3_ui_screen;
struct ssx3_ui_events {struct ssx3_ui_event *first,*last;};
enum ssx3_ui_action_status {SSX3_UI_ACTION_OK,SSX3_UI_ACTION_INVALID,
 SSX3_UI_ACTION_NOMEM,SSX3_UI_ACTION_UNSUPPORTED};
/* Decode the complete action table at the screen-asset boundary. Unknown
 * source opcodes that originally fall through are preserved as ignored. */
enum ssx3_ui_action_status ssx3_ui_actions_decode(struct ssx3_ui_actions *,const void *,size_t);
void ssx3_ui_actions_close(struct ssx3_ui_actions *);
const struct ssx3_ui_action *ssx3_ui_action_by_number(const struct ssx3_ui_actions *,uint16_t);
const struct ssx3_ui_action *ssx3_ui_action_by_id(const struct ssx3_ui_actions *,uint32_t);
/* Executes in source order; a missing real callback fails explicitly.
 * Animation start uses the current action definition's number (+8). */
enum ssx3_ui_action_status ssx3_ui_action_run(const struct ssx3_ui_action *,struct ssx3_ui_graph *,const struct ssx3_ui_actions *,struct ssx3_ui_events *,struct ssx3_ui_screen *,struct ssx3_ui_event *,size_t *next_command);
/* 1AA3D0 updates the event first and executes its old action number. */
enum ssx3_ui_action_status ssx3_ui_action_tick(const struct ssx3_ui_actions *,struct ssx3_ui_graph *,struct ssx3_ui_events *,struct ssx3_ui_screen *,struct ssx3_ui_event *,size_t *next_command);
enum ssx3_ui_action_status ssx3_ui_event_enqueue(struct ssx3_ui_events *,uint16_t number,int secondary);
void ssx3_ui_event_remove(struct ssx3_ui_events *,struct ssx3_ui_event *);
void ssx3_ui_events_close(struct ssx3_ui_events *);
#endif
