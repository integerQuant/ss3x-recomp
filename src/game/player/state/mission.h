#ifndef SSX3_NATIVE_PLAYER_MISSION_H
#define SSX3_NATIVE_PLAYER_MISSION_H
#include "physics/control/human.h"
/* 11020 constructs the Human base in the same native allocation. */
struct ssx3_course_input_controller;
struct ssx3_mission_rider {
 struct ssx3_player_human human;
 struct ssx3_course_input_controller *controller_loan; /* native lifetime, not a Source field */
};
#endif
