#ifndef SSX3_NATIVE_PLAYER_LOAD_H
#define SSX3_NATIVE_PLAYER_LOAD_H
struct ssx3_player;struct ssx3_character_process;struct ssx3_native_file_channel;
struct ssx3_player_reset_services;
struct ssx3_sound_cancel_outcome;
/* 26910 states0..6: actual Player contact/scene/AttachedEmitter/list ownership.
 * Real process numeric inputs are borrowed for this call. The caller owns
 * the completed Player construction and Source actor throughout the load.
 * Resource-ready means admission to the following state6 animation/reset
 * operation, not Player readiness or permission to publish state7. */
int ssx3_player_load_scene(struct ssx3_player *,struct ssx3_character_process *,
 struct ssx3_native_file_channel *,const float contact_origin[4],
 const float contact_axis[4],const float contact_defaults[2],int *resources_ready);
/* Transfer the real scene to the Player lifetime and publish that same
 * backing to its already-bound AttachedEmitter collection. */
int ssx3_player_load_adopt_scene(struct ssx3_player *);
/*26910, including case6 and its actual state7-before-264E0 publication.
 * The real manager has already assigned identity/input and created Focus and
 * RiderMetrix. ready means this load/reset call completed, not game readiness.
 * Failures retain all owned state for destruction; no partial prefix is replayed. */
int ssx3_player_load(struct ssx3_player *,struct ssx3_character_process *,
 struct ssx3_native_file_channel *,const struct ssx3_player_reset_services *,int *ready);
int ssx3_player_load_progress(struct ssx3_player *,struct ssx3_character_process *,
 struct ssx3_native_file_channel *,const struct ssx3_player_reset_services *,int *,struct ssx3_sound_cancel_outcome *);
#endif
