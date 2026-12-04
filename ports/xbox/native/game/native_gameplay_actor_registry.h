#ifndef SSX3_NATIVE_GAMEPLAY_ACTOR_REGISTRY_H
#define SSX3_NATIVE_GAMEPLAY_ACTOR_REGISTRY_H
#include "native_grid_actor_process.h"
#include "native_grid_actor_change_queue.h"
#include "native_grid_script_actor_ops.h"
/* Native owner for the GameModule's real registry loan and its FocusMan
 * change queue. The process retains source identifiers across modules. */
struct ssx3_gameplay_world;struct ssx3_player_manager;
struct ssx3_gameplay_actor_registry {
 struct ssx3_gameplay_world *world;struct ssx3_player_manager *manager;
 struct ssx3_grid_actor_change_queue changes;
 struct ssx3_grid_actor_process actors;
 struct ssx3_grid_script_actor_services services;
 struct ssx3_wscript_process *script_loan;
 unsigned queue_bound,actors_open,registry_bound;
 struct ssx3_sound_cancel_outcome retirement;
};
#endif
