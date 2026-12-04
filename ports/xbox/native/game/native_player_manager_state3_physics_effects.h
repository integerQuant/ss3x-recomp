#ifndef SSX3_NATIVE_PLAYER_MANAGER_STATE3_PHYSICS_EFFECTS_H
#define SSX3_NATIVE_PLAYER_MANAGER_STATE3_PHYSICS_EFFECTS_H
struct ssx3_player_manager;
/* Source 121C0..122D2; each phase visits the actual Source roster before the next.
 * A failed admitted operation is retained until abort/retirement. */
int ssx3_player_manager_state3_physics_effects(struct ssx3_player_manager *,int *completed);
int ssx3_player_manager_state3_physics_effects_abort(struct ssx3_player_manager *);
/* Production join to the accepted wake/spark prefix. */
int ssx3_player_manager_state3_through_physics_effects(struct ssx3_player_manager *,int *completed);
int ssx3_player_manager_state3_through_physics_effects_abort(struct ssx3_player_manager *);
struct ssx3_sound_cancel_outcome;
int ssx3_player_manager_state3_physics_effects_abort_continue(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *);
struct ssx3_sound_cancel_outcome;
int ssx3_player_manager_state3_through_physics_effects_abort_continue(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *);
#endif
