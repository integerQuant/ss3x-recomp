#ifndef SSX3_NATIVE_PLAYER_MANAGER_CONTACTS_H
#define SSX3_NATIVE_PLAYER_MANAGER_CONTACTS_H
#include "physics/contacts/impact.h"
struct ssx3_player_manager;struct ssx3_player;struct ssx3_player_reset_services;
int ssx3_player_manager_contact_handoff(const struct ssx3_player_manager *);
int ssx3_player_contact_order_select(const struct ssx3_player_manager *,uint64_t,unsigned,const struct ssx3_player_contact_order [6],const unsigned [6],unsigned,int *);
int ssx3_player_manager_contact_before_player(struct ssx3_player_manager *,struct ssx3_player *,const struct ssx3_player_reset_services *);
#endif
