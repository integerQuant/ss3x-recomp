#ifndef SSX3_NATIVE_RIDER_AWARD_GRANT_H
#define SSX3_NATIVE_RIDER_AWARD_GRANT_H
#include <stdint.h>
struct ssx3_character_settings;
/* Free-reward path of 53A20/53AD0/53B80/53C30. count is the live decoded
 * reward-category count, choice is the actual 53E10 result. */
int ssx3_rider_award_grant_free(struct ssx3_character_settings *,unsigned kind,int32_t count,int32_t choice);
#endif
