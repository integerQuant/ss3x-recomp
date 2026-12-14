#ifndef SSX3_NATIVE_PLAYER_SPEECH_IDENTITY_H
#define SSX3_NATIVE_PLAYER_SPEECH_IDENTITY_H
#include <stdint.h>
struct ssx3_player;struct ssx3_game_services_owner;struct ssx3_game_services_data;
/* Actual live Player+164 rank, owned by Player rather than a Sound copy. */
int32_t ssx3_player_speech_rank(const struct ssx3_player *);
/* 1F760/1F790 each acquire the actual kind-1 service, then resolve the
 * Player selection through 51060 and read the signed character/variant. */
int ssx3_player_speech_identity(struct ssx3_game_services_owner *,const struct ssx3_game_services_data *,const struct ssx3_player *,int variant,int32_t *out);
#endif
