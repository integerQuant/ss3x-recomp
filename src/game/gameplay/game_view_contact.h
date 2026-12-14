#ifndef SSX3_NATIVE_GAME_VIEW_CONTACT_H
#define SSX3_NATIVE_GAME_VIEW_CONTACT_H
#include "gameplay/game_view_target.h"
/* Real 5F730 and 5F7A0 contact consumers. The Player owns the initialized
 * 14C10 contact object and the process supplies its actual 37E140 vector. */
int ssx3_game_view_target_contact_state(const struct ssx3_game_view_target *,int *);
int ssx3_game_view_target_contact_angle(const struct ssx3_game_view_target *,const float process_vector[4],float *);
#endif
