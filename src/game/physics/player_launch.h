#ifndef SSX3_NATIVE_PLAYER_LAUNCH_H
#define SSX3_NATIVE_PLAYER_LAUNCH_H
#include <stdint.h>
struct ssx3_player;struct ssx3_player_process;struct ssx3_render_world;
struct ssx3_player_manager;
/* Ordinary native locals retained across2CD00's effectful Replay/metrics/
 * score-gain calls. These motion stages do not implement or skip those calls,
 * admit37B30, read Replay input, or announce a completed jump. */
struct ssx3_player_launch_motion {
 float previous_velocity[4],previous_speed,charge,cosine_50,cosine_70;
 uint8_t redirected;
};
/*2CD00..2D1B2: authentic impulse, including the projected uphill branch. */
int ssx3_player_launch_motion_begin(struct ssx3_player *,const struct ssx3_player_process *,
 const struct ssx3_render_world *,float charge,struct ssx3_player_launch_motion *);
/*2D211..2D703, only AFTER the real intervening calls have succeeded.
 * flags is the retained Player344 surface-patch attribute word, authored by
 *23943 from the actual patch record+0A, not an input packet. */
int ssx3_player_launch_motion_finish(struct ssx3_player *,const struct ssx3_player_process *,
 const struct ssx3_render_world *,const struct ssx3_player_manager *,uint32_t surface_patch_flags,
 const struct ssx3_player_launch_motion *);
#endif
