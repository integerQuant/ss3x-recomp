#ifndef SSX3_NATIVE_RIDER_AWARD_PROGRESS_H
#define SSX3_NATIVE_RIDER_AWARD_PROGRESS_H
#include <stdint.h>
struct ssx3_character_process;struct ssx3_frontend_map_catalog;
/* Original 4E010, 4E0A0, 52DB0. These act on the actual settings owner;
 * the enclosing 53D30 still owns threshold transitions and reward effects. */
int ssx3_rider_award_progress_get(struct ssx3_character_process *,int32_t profile,int32_t character,uint32_t *);
int ssx3_rider_award_progress_add(struct ssx3_character_process *,int32_t profile,int32_t character,uint32_t amount);
int ssx3_rider_award_next_threshold(struct ssx3_character_process *,const struct ssx3_frontend_map_catalog *,int32_t profile,int32_t character,uint32_t *);
#endif
