#ifndef SSX3_NATIVE_PLAYER_CONTACT_FORCE_H
#define SSX3_NATIVE_PLAYER_CONTACT_FORCE_H
struct ssx3_player;
/* 42BF0: the embedded 43D00 physics owner supplies its +4/+8 values and
 * the live material's +0/+1C floats; normal_speed is the second argument. */
int ssx3_player_contact_force(struct ssx3_player *,float owner_4,float owner_8,
 float material_0,float material_1c,float normal_speed,float lateral_speed,
 float *force);
#endif
