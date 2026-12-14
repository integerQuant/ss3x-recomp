#ifndef SSX3_NATIVE_SCRIPT_EMBEDDED_H
#define SSX3_NATIVE_SCRIPT_EMBEDDED_H
#include "scripts/runtime/script_handler_six.h"
#include "audio/process/event.h"
#include "player/state/focus.h"
#include <stdint.h>
/* F5610 owns one primary and nine subordinate handlers. Real selection,
 * ownership and the bounded class0 camera channel are typed; other camera
 * effects retain their guards at the actual selection boundary. */
struct ssx3_native_script_composite;
struct ssx3_transition_manager;
struct ssx3_game_view_script_object;
struct ssx3_native_script_runtime;
struct ssx3_native_script_composite_handler {
 struct ssx3_native_script_handler handler;
 struct ssx3_native_script_composite *owner;
 int32_t kind;
};
struct ssx3_native_script_composite {
 struct ssx3_native_script_handler primary;
 struct ssx3_native_script_composite_handler subordinate[9];
 struct ssx3_native_script_handler *members[10];
 struct ssx3_native_script_observer_module module;
 uint32_t live_counts[3];
 int32_t selectors[2];
 uint32_t pending_value;
 unsigned char flags[3],tail_flag;
 float limit;
 union {float vector[4];struct ssx3_player_focus_box focus_box;};
 struct ssx3_player_focus_list *focus_owner;
 int32_t selected_index;unsigned enter_declined,leave_selectors_cleared,leave_active;int leave_operation_error;
 struct ssx3_game_view_script_object *pending_target; /* Actual unpublished native enter prefix. */
 struct ssx3_game_view_script_object *channel_targets[2]; /* F5110 real GameView owners. */
 struct ssx3_transition_manager *transition;
 struct ssx3_native_script_runtime *runtime;
};
struct ssx3_wscript_process;struct ssx3_world_section_map;
struct ssx3_native_script_four_channel {
 struct ssx3_native_script_handler handler;
 struct ssx3_native_script_handler *members[1];
 struct ssx3_native_script_observer_module module;
 int32_t selectors[4][2];
 unsigned char enabled[4];
 struct ssx3_native_script_runtime *runtime;
 uint32_t pending_value,tail_value;
 unsigned char flags[2];
 struct ssx3_script_sound_resource *sound_resource;
 struct ssx3_native_sound_context *sound;
 struct ssx3_audio_event_retained partial;
 struct ssx3_sound_bank_monitor *launch_monitor;
 int32_t launch_frame,launch_handle;
 unsigned launch_active,launch_started;
 int launch_error;unsigned leave_active;int leave_operation_error,leave_cleanup_error,world_call_operation_error;
 struct ssx3_wscript_process *world_script;
 struct {uint32_t name,section;struct ssx3_world_section_map *map;} world_pairs[20];
 unsigned world_pair_count,world_pair_cursor;uint64_t world_generation,world_failed_generation;int world_error;
};
struct ssx3_sound_cancel_outcome;
struct ssx3_native_script_embedded {
 int remove_operation_error,remove_cleanup_error;unsigned removing;
 struct ssx3_native_script_composite composite[2];
 struct ssx3_native_script_handler_six six;
 struct ssx3_native_script_four_channel four_channel;
};
/* F87E0 constructs these objects before any FA060 module registration. */
void ssx3_native_script_embedded_construct(struct ssx3_native_script_embedded *);
int ssx3_native_script_embedded_register(struct ssx3_native_script_embedded *,struct ssx3_native_script_runtime *,int *);
int ssx3_native_script_embedded_remove_continue(struct ssx3_native_script_embedded *,struct ssx3_native_script_runtime *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_script_embedded_remove(struct ssx3_native_script_embedded *,struct ssx3_native_script_runtime *,int *);
int ssx3_native_script_embedded_transition(struct ssx3_native_script_embedded *,int32_t,struct ssx3_transition_manager *);
int ssx3_native_script_embedded_channel_bind(struct ssx3_native_script_embedded *,int32_t,struct ssx3_game_view_script_object *);
int ssx3_native_script_embedded_channel_unbind(struct ssx3_game_view_script_object *);
/* F56D0 and the FC0C0 pair followed by F5D90. */
int ssx3_native_script_composite_frame(struct ssx3_native_script_composite *);
int ssx3_native_script_embedded_frame(struct ssx3_native_script_embedded *);
#endif
