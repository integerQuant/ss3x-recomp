#ifndef SSX3_NATIVE_MODE_RIVAL_NOTICE_H
#define SSX3_NATIVE_MODE_RIVAL_NOTICE_H
#include <stdint.h>
struct ssx3_rider_award_services;struct ssx3_game_services_data;struct ssx3_native_replay;
/* A31A0 -> A2810/A2A30, real 51140/51F40 owners and Replay state. */
int ssx3_mode_result_rival_notice(struct ssx3_rider_award_services *,const struct ssx3_game_services_data *,
 const struct ssx3_native_replay *,int32_t event,int32_t course,int32_t rank);
#endif
