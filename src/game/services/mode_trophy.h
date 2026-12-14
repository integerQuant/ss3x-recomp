#ifndef SSX3_NATIVE_MODE_TROPHY_H
#define SSX3_NATIVE_MODE_TROPHY_H
#include <stdint.h>
struct ssx3_rider_award_services;
/* 54040 cases17..31: actual 52590 equipment selection and 4D5C0 unlock. */
int ssx3_mode_grant_trophy(struct ssx3_rider_award_services *,int32_t profile,int32_t character,unsigned reward_id);
#endif
