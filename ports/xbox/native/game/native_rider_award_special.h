#ifndef SSX3_NATIVE_RIDER_AWARD_SPECIAL_H
#define SSX3_NATIVE_RIDER_AWARD_SPECIAL_H
#include <stdint.h>
struct ssx3_rider_metrics;struct ssx3_rider_award_services;struct ssx3_player;
/* Real Player virtual+18 and actual kind1 4AB40/4AB00 owner methods. These
 * perform the original owner acquisition; no value may be substituted. */
int ssx3_rider_award_player_identity(struct ssx3_player *,int32_t *identity);
int ssx3_rider_award_resolve_profile(struct ssx3_rider_award_services *,int32_t identity,int32_t *profile,int32_t *character);
/* Acquire actual kind13 service, after the source mode gate. */
int ssx3_rider_award_acquire_kind13(struct ssx3_rider_award_services *);
int ssx3_rider_award_special(struct ssx3_rider_award_services *,struct ssx3_rider_metrics *,int32_t kind,int32_t amount);
#endif
