#ifndef SSX3_NATIVE_PLAYER_START_INPUT_H
#define SSX3_NATIVE_PLAYER_START_INPUT_H
#include "physics/control/control.h"
struct ssx3_player;struct ssx3_player_reset_services;struct ssx3_player_process;
struct ssx3_replay_input_record;
/*399D0, including its four real states and motion/animation effects. */
int ssx3_player_start_input(struct ssx3_player *,const struct ssx3_replay_input_record *,
 const struct ssx3_player_reset_services *,const struct ssx3_player_process *);
/*1F360 -> concrete input virtual ->30900. Only reconstructed consumers are
 * admitted; this does not stand in for the enclosing Player frame update. */
int ssx3_player_update_input(struct ssx3_player *,const struct ssx3_player_reset_services *,
 const struct ssx3_player_process *);
/*119A0, the actual Player start-delay producer. */
void ssx3_player_set_start_delay(struct ssx3_player *,int);
#endif
