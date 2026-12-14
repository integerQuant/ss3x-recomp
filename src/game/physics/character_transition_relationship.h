#ifndef SSX3_NATIVE_CHARACTER_TRANSITION_RELATIONSHIP_H
#define SSX3_NATIVE_CHARACTER_TRANSITION_RELATIONSHIP_H
#include <stdint.h>
struct ssx3_game_services_owner;struct ssx3_character_process;struct ssx3_player_reset_services;
/* A2C50, shared with the Player-pair outcome operation. */
int ssx3_character_relationship_peer_notice(struct ssx3_game_services_owner *,struct ssx3_character_process *,
 const struct ssx3_player_reset_services *,int other_character,int points);
/* 4C130. Retain and serialize the actual character, service, replay, UI and
 * renderer owners for the call. Failures latch after potentially irreversible
 * notice/RNG effects; they must not cause Source work to be replayed. */
struct ssx3_character_transition_relationship {uint32_t player,peer;int error;};
int ssx3_character_transition_relationship_update(struct ssx3_character_transition_relationship *,
 struct ssx3_game_services_owner *,struct ssx3_character_process *,const struct ssx3_player_reset_services *);
#endif
