#ifndef SSX3_NATIVE_PLAYER_CONTACT_SCRIPT_H
#define SSX3_NATIVE_PLAYER_CONTACT_SCRIPT_H
struct ssx3_player;struct ssx3_player_reset_services;
/* 24CD0 collision-script prefix, followed in Source by other Player phases. */
int ssx3_player_contact_script(struct ssx3_player *,const struct ssx3_player_reset_services *);
#endif
