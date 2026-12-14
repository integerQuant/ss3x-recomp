#ifndef SSX3_NATIVE_PLAYER_LANDING_H
#define SSX3_NATIVE_PLAYER_LANDING_H
#include <stdint.h>
struct ssx3_player;struct ssx3_player_reset_services;struct ssx3_player_process;
struct ssx3_player_ground_contact;
/* 2F410: the actual landing sequence. The contact and all service owners are
 * borrowed for this one serialized Player operation. */
int ssx3_player_finish_landing(struct ssx3_player *,const struct ssx3_player_reset_services *,
 const struct ssx3_player_process *,int32_t first,int32_t air,int32_t ground,
 const struct ssx3_player_ground_contact *,float strength);
#endif
