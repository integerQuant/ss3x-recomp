#ifndef SSX3_NATIVE_PLAYER_WALL_SUBMODE_H
#define SSX3_NATIVE_PLAYER_WALL_SUBMODE_H
#include <stdint.h>
struct ssx3_player;struct ssx3_player_process;struct ssx3_player_reset_services;
struct ssx3_player_ground_contact;
struct ssx3_replay_input_record;
struct ssx3_player_step_time;
/*39AA0's actual Physics+390 subowner, not the separate mode5 body. */
struct ssx3_player_wall_submode {float duration,elapsed;uint8_t fast,object_flag;uint32_t reverse;};
int ssx3_player_wall_submode_configure(struct ssx3_player_wall_submode *,const struct ssx3_player *,
 const struct ssx3_player_process *,float duration,const struct ssx3_player_ground_contact *,int reverse);
int ssx3_player_wall_submode_enter(struct ssx3_player *,const struct ssx3_player_reset_services *);
/*39B70: real quaternion turn and Rider selection from27F540. */
int ssx3_player_wall_select_animation(struct ssx3_player *,const struct ssx3_player_reset_services *,unsigned kind,unsigned reverse);
/*39D80's case2 updates its actual duration and smoothing channels. */
int ssx3_player_wall_balance(struct ssx3_player *,const struct ssx3_player_process *,const struct ssx3_replay_input_record *,int *departed);
int ssx3_player_wall_balance_timed(struct ssx3_player *,const struct ssx3_player_process *,const struct ssx3_replay_input_record *,int *,const struct ssx3_player_step_time *);
/*Full39D80 packet consumer; whole Player/Replay frame admission is separate. */
int ssx3_player_wall_submode_frame(struct ssx3_player *,const struct ssx3_player_reset_services *,const struct ssx3_replay_input_record *);
#endif
