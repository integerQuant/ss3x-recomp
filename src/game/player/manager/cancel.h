#ifndef SSX3_NATIVE_PLAYER_MANAGER_CANCEL_H
#define SSX3_NATIVE_PLAYER_MANAGER_CANCEL_H
#include "services/process/runtime_cancel.h"
struct ssx3_player_manager_cancellations {
 struct ssx3_runtime_cancel frame,prefix,preframe,input,control,animation,pose,course,
  effects,wake,spark,physics,through_physics,proximity,course_reset,construction,retire_phase,mission_construct,mission_retire,populated,roster,retire_human;
};
struct ssx3_player_manager;
int ssx3_player_manager_cancellation_busy(const struct ssx3_player_manager *);
int ssx3_player_manager_roster_cancellation_conflict(const struct ssx3_player_manager *);
#endif
