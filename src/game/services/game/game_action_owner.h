#ifndef SSX3_NATIVE_GAME_ACTION_OWNER_H
#define SSX3_NATIVE_GAME_ACTION_OWNER_H
#include "scripts/actions/binding.h"
#include "frontend/ui/input.h"
#include "input/process_input.h"
/* E1C30 creates control storage; E22B3 loads both bindings; E22E2 then
 * connects four wrappers to that earlier storage and the first binding. */
struct ssx3_native_game_action_owner {
 struct ssx3_native_action_binding binding[2];
 struct ssx3_native_ui_controller controllers[4];
 struct ssx3_native_ui_controller *controller_slots[4];
 int attached;
 struct ssx3_native_process_input *input;
 unsigned player_borrowers;
};
int ssx3_native_game_actions_load(struct ssx3_native_game_action_owner *,
 struct ssx3_native_file_channel *,const int32_t *priority);
int ssx3_native_game_actions_attach(struct ssx3_native_game_action_owner *,
  struct ssx3_native_process_input *);
int ssx3_native_game_actions_acquire_player(struct ssx3_native_game_action_owner *,unsigned,unsigned,struct ssx3_native_ui_controller **);
int ssx3_native_game_actions_release_player(struct ssx3_native_game_action_owner *);
/* Camera constructors borrow the already-selected wrapper without rebinding
 * its action scheme, unlike139C0's Human input assignment. */
int ssx3_native_game_actions_acquire_controller(struct ssx3_native_game_action_owner *,unsigned,struct ssx3_native_ui_controller **);
int ssx3_native_game_actions_release_controller(struct ssx3_native_game_action_owner *);
/* The source actor has stopped all input consumers before teardown. */
int ssx3_native_game_actions_close(struct ssx3_native_game_action_owner *);
#endif
