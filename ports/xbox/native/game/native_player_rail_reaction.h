#ifndef SSX3_NATIVE_PLAYER_RAIL_REACTION_H
#define SSX3_NATIVE_PLAYER_RAIL_REACTION_H
struct ssx3_player_rail;struct ssx3_player_ground_contact;
/* 1DAD00 / 1DB1B0: genuine actor+88 virtual A8 impulse consumers.
 * Contact is the nearest-query result borrowed from this same live rail. */
int ssx3_player_rail_contact_reaction(struct ssx3_player_rail *,
 const struct ssx3_player_ground_contact *,const float impulse[4]);
int ssx3_player_rail_contact_reaction_scaled(struct ssx3_player_rail *,const struct ssx3_player_ground_contact *,const float [4],float);
#endif
