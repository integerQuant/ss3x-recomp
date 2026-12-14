#ifndef SSX3_NATIVE_FE_REWARDS_ROOM_H
#define SSX3_NATIVE_FE_REWARDS_ROOM_H
#include <stdint.h>
struct ssx3_fe_rewards_room;struct ssx3_native_first_state;struct ssx3_ui_context;
int ssx3_fe_rewards_room_construct(struct ssx3_fe_rewards_room **,struct ssx3_native_first_state *,uint8_t,int *);
struct ssx3_ui_context *ssx3_fe_rewards_room_ui(struct ssx3_fe_rewards_room *);
int ssx3_fe_rewards_room_close(struct ssx3_fe_rewards_room **,int *);
#endif
