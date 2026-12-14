#ifndef SSX3_NATIVE_PLAYER_ANIMATION_EVENTS_H
#define SSX3_NATIVE_PLAYER_ANIMATION_EVENTS_H
struct ssx3_player;struct ssx3_menu_animation_owner;struct ssx3_menu_animation_node;
struct ssx3_native_sound_context;struct ssx3_native_speech_entity;
struct ssx3_player_animation_sound_operation;struct ssx3_player_script;
/* Player construction binds the real Sound publication, embedded attachment
 * and launch operation. Return the Script only during its real leave while it
 * owns the matching scope_entity loan; otherwise return NULL in that output.
 * Source serializes this borrow with Player teardown. */
int ssx3_player_rider_sound_binding(const struct ssx3_player *,struct ssx3_native_sound_context **,
 struct ssx3_native_speech_entity **,struct ssx3_player_animation_sound_operation **,
 const struct ssx3_player_script **existing_scope_loan);
/* The Player's own in-flight operation exists independently of whether Sound
 * is presently published; admission must not require a Sound effect early. */
struct ssx3_player_animation_sound_operation *ssx3_player_rider_sound_operation(const struct ssx3_player *);
/* Call once before 20E4F0 mutates nodes, then after each non-removed update. */
int ssx3_player_rider_sound_admit(const struct ssx3_player *);
int ssx3_player_rider_sound_events(const struct ssx3_menu_animation_owner *,
 struct ssx3_menu_animation_node *,const struct ssx3_player *);
#endif
