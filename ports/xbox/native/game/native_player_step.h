#ifndef SSX3_NATIVE_PLAYER_STEP_H
#define SSX3_NATIVE_PLAYER_STEP_H
#include <stdint.h>
struct ssx3_player_manager;
struct ssx3_player_step;
struct ssx3_sound_cancel_outcome;
struct ssx3_player_reset_services;
struct ssx3_player;struct ssx3_native_ui_controller;
struct ssx3_native_control_snapshot;
int ssx3_player_step_input_cutoff(const struct ssx3_player_manager *,const struct ssx3_player *,uint64_t *);
int ssx3_player_step_input_view_snapshot(const struct ssx3_player_manager *,const struct ssx3_player *,struct ssx3_native_ui_controller *,struct ssx3_native_control_snapshot **,unsigned *);
int ssx3_player_physics_discontinuity(struct ssx3_player *);
int ssx3_player_manager_physics_epoch(struct ssx3_player_manager *);
int ssx3_player_step_poses_complete(struct ssx3_player_manager *);
void ssx3_player_step_poses_release(struct ssx3_player_step *);
int ssx3_player_step_inputs_bind(struct ssx3_player_step *);
int ssx3_player_step_inputs_validate(const struct ssx3_player_step *);
void ssx3_player_step_inputs_release(struct ssx3_player_step *);
int ssx3_player_step_input_view(const struct ssx3_player_manager *,const struct ssx3_player *,struct ssx3_native_ui_controller *);
int ssx3_player_manager_dispatch_countdown_owned(struct ssx3_player_manager *,const struct ssx3_player_step *);
int ssx3_player_manager_update_proximity_owned(struct ssx3_player_manager *,const struct ssx3_player_reset_services *,const struct ssx3_player_step *);
int ssx3_player_manager_proximity_abort_continue_owned(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *,const struct ssx3_player_step *);
int ssx3_player_step_admit(const struct ssx3_player_manager *,const struct ssx3_player_step *);
int ssx3_player_manager_state3_prefix_owned(struct ssx3_player_manager *,int *,const struct ssx3_player_step *);
int ssx3_player_manager_state3_prefix_abort_continue_owned(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *,const struct ssx3_player_step *);
int ssx3_player_manager_state3_preframe24_owned(struct ssx3_player_manager *,int *,const struct ssx3_player_step *);
int ssx3_player_manager_state3_preframe24_abort_continue_owned(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *,const struct ssx3_player_step *);
int ssx3_player_manager_state3_through_input_owned(struct ssx3_player_manager *,int *,const struct ssx3_player_step *);
int ssx3_player_manager_state3_through_input_abort_continue_owned(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *,const struct ssx3_player_step *);
int ssx3_player_manager_state3_through_control_owned(struct ssx3_player_manager *,int *,const struct ssx3_player_step *);
int ssx3_player_manager_state3_through_control_abort_continue_owned(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *,const struct ssx3_player_step *);
int ssx3_player_manager_state3_through_animation_owned(struct ssx3_player_manager *,int *,const struct ssx3_player_step *);
int ssx3_player_manager_state3_through_animation_abort_continue_owned(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *,const struct ssx3_player_step *);

int ssx3_player_step_bind(struct ssx3_player_manager *);
int ssx3_player_step_validate(const struct ssx3_player_manager *);
int ssx3_player_step_run(struct ssx3_player_manager *,int *completed);
#endif
