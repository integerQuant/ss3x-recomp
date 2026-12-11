#ifndef SSX3_NATIVE_PLAYER_STEP_TIME_H
#define SSX3_NATIVE_PLAYER_STEP_TIME_H
struct ssx3_player_reset_services;
struct ssx3_player_step_time {unsigned rate;float seconds,legacy_frames;};
int ssx3_player_step_time_init(struct ssx3_player_step_time *,unsigned);
int ssx3_player_step_time_validate(const struct ssx3_player_step_time *);
int ssx3_player_step_time_decay(const struct ssx3_player_step_time *,float,float *);
int ssx3_player_step_time_read(const struct ssx3_player_reset_services *,struct ssx3_player_step_time *);
int ssx3_player_step_elapsed(const struct ssx3_player_reset_services *,float,float *);
int ssx3_player_step_frames(const struct ssx3_player_reset_services *,float,float *);
#endif
