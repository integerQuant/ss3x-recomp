#ifndef SSX3_NATIVE_PLAYER_RECOVERY_H
#define SSX3_NATIVE_PLAYER_RECOVERY_H
#include <stdint.h>
struct ssx3_player;struct ssx3_player_reset_services;
int ssx3_player_challenge_recovery(struct ssx3_player *,const struct ssx3_player_reset_services *);
/*2E2D0: complete conditional submode9/white fade/Sound/Replay handoff.
 *The enclosing ground dispatch and submode9 frame remain separate owners. */
int ssx3_player_recovery_handoff(struct ssx3_player *,const struct ssx3_player_reset_services *,
 uint8_t requested,int32_t reason,int *taken);
/*35DB0 and complete3BDE0 over already owned path/effect/camera/Rider state.
 * The full Player frame/Replay admission remains separate. */
int ssx3_player_reselect_recovery_track(struct ssx3_player *,const struct ssx3_player_reset_services *);
int ssx3_player_recovery_frame(struct ssx3_player *,const struct ssx3_player_reset_services *);
#endif
