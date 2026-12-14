#ifndef SSX3_NATIVE_PLAYER_JUMP_FRAME_H
#define SSX3_NATIVE_PLAYER_JUMP_FRAME_H
struct ssx3_player;struct ssx3_player_reset_services;struct ssx3_replay_input_record;
/*2DBA0 used by3AD00, on the real current channel pair. */
int ssx3_player_jump_quantize_axes(float *first,float *second,float angle_step,float dead_zone);
/*3AD00 on an already admitted packet; full Player dispatch is separate. */
int ssx3_player_jump_frame(struct ssx3_player *,const struct ssx3_player_reset_services *,const struct ssx3_replay_input_record *);
#endif
