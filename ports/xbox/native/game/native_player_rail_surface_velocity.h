#ifndef SSX3_NATIVE_PLAYER_RAIL_SURFACE_VELOCITY_H
#define SSX3_NATIVE_PLAYER_RAIL_SURFACE_VELOCITY_H
struct ssx3_player_rail;struct ssx3_player_ground_contact;
/* Real FloatRail 1DAD90 / SpringRail 1DB3B0 virtual +A4: add the current
 * actor-owned surface velocity to the same borrowed contact. */
int ssx3_player_rail_surface_velocity(const struct ssx3_player_rail *,struct ssx3_player_ground_contact *);
#endif
