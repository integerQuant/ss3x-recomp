#ifndef SSX3_NATIVE_GAME_VIEW_RECOVERY_H
#define SSX3_NATIVE_GAME_VIEW_RECOVERY_H
#include "gameplay/game_view_motion.h"
/* 66020 owns these retained camera vectors and its 9-point source curve. */
struct ssx3_game_view_recovery {
 struct ssx3_game_view_position *position;
 struct ssx3_game_view_curve curve;
 float from[4],toward[4],axis[4],rotation[4],projection[4],offset[4];
 float prior_difference[4],prior_motion[4];
 float elapsed,duration,angle,return_time,blend_time,blend_duration;
};
struct ssx3_game_view_recovery_publication {
 struct ssx3_game_view_curve *curve; /* 339598 */
 uint8_t enabled;                  /* 3395A5 */
};
/* Seven live process tuning values at 2F7AB0..2F7AC8. */
int ssx3_game_view_recover(struct ssx3_game_view_recovery *,
 const struct ssx3_game_view_sample *,float return_duration,const float values[7],
 struct ssx3_game_view_recovery_publication *,const float up[4]);
int ssx3_game_view_recovery_close(struct ssx3_game_view_recovery *,
 struct ssx3_game_view_recovery_publication *);
#endif
