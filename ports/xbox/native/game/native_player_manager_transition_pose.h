#ifndef SSX3_NATIVE_PLAYER_MANAGER_TRANSITION_POSE_H
#define SSX3_NATIVE_PLAYER_MANAGER_TRANSITION_POSE_H
#include <stdint.h>
struct ssx3_player_manager;
struct ssx3_player_reset_services;
/* 12320: native continuation for the actual per-Player animation/pose pass.
 * The caller serializes and retains the Manager, its Players, scenes and all
 * reset-services owners until completion or teardown. A failure is terminal:
 * a partially executed animation/pose operation must never be replayed. */
struct ssx3_player_transition_pose {
 struct ssx3_player_manager *manager;
 const struct ssx3_player_reset_services *services;
 int32_t index;
 unsigned stage;
 int error;
};
int ssx3_player_manager_transition_pose(struct ssx3_player_transition_pose *,
 struct ssx3_player_manager *,const struct ssx3_player_reset_services *);
#endif
