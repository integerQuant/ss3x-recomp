#ifndef SSX3_NATIVE_GAME_VIEW_CONTROLLER_H
#define SSX3_NATIVE_GAME_VIEW_CONTROLLER_H
#include "audio/process/sound_cancel_outcome.h"
#include "gameplay/views/chase.h"
#include "player/spray/game_splash.h"
#include "gameplay/views/algorithm.h"
#include "physics/triggers/course_trigger_data.h"
struct ssx3_game_view_chase_controller;
struct ssx3_game_view_replay_operation {
 struct ssx3_game_view_chase_controller *controller;
 struct ssx3_game_view_algorithm *created;
 struct ssx3_game_view *restart_view;
 uint32_t tick,old_flags;int32_t selection,target,old_active,old_last;
 unsigned stage,clear,old_list_touched,cancel_running,cancelling;uint8_t old_restart_flag;int error;struct ssx3_sound_cancel_outcome cancel;
};
struct ssx3_game_view_chase_controller {
 struct ssx3_game_view_algorithm_list *algorithms;
 struct ssx3_game_view_chase *chase;
 const struct ssx3_game_view *outer_view;
 struct ssx3_game_splash_views *splash_views;
 struct ssx3_native_ui_controller *input;
 struct ssx3_native_game_action_owner *actions;
 struct ssx3_game_view_algorithm *pending_algorithm;
 int32_t selected,default_selection,requested,active_selection,last_added;
 int32_t mode_argument_34,counter_40;
 struct ssx3_course_trigger_event requested_event;unsigned requested_event_present;
 uint32_t flags;
 float elapsed;
 uint8_t state;
 int update_error;unsigned replay_busy;struct ssx3_game_view_replay_operation frame_replay_op;
};
/* 5E7F0/66F30/66EF0. The native allocation starts zero-initialized. Target,
 * process and view are real GameModule borrows which outlive the controller. */
int ssx3_game_view_controller_construct(struct ssx3_game_view_chase_controller *,
 struct ssx3_game_view_chase *,const struct ssx3_game_view *,struct ssx3_game_splash_views *,unsigned view_index);
/* 5E930: actual empty list, 5B0C0/641B0, then 14E6D0. */
int ssx3_game_view_controller_reset(struct ssx3_game_view_chase_controller *,uint32_t manager_tick);
/*66DB0/5EA60 supported camera selections. */
struct ssx3_course_trigger_event;
int ssx3_game_view_controller_select_event(struct ssx3_game_view_chase_controller *,int32_t,const struct ssx3_course_trigger_event *,float,uint32_t);
int ssx3_game_view_controller_select(struct ssx3_game_view_chase_controller *,int32_t selection,
 int32_t argument,float blend,uint32_t tick);
int ssx3_game_view_controller_replay_preflight(struct ssx3_game_view_chase_controller *,int32_t,int);
int ssx3_game_view_controller_replay_override_preflight(struct ssx3_game_view_chase_controller *,int32_t);
int ssx3_game_view_controller_replay_restore_preflight(struct ssx3_game_view_chase_controller *);
int ssx3_game_view_controller_replay_restart_preflight(struct ssx3_game_view_chase_controller *);
int ssx3_game_view_controller_replay_change(struct ssx3_game_view_replay_operation *,struct ssx3_game_view_chase_controller *,int32_t,int,uint32_t,int *);
int ssx3_game_view_controller_replay_abort(struct ssx3_game_view_replay_operation *,int *);
int ssx3_game_view_controller_replay_override(struct ssx3_game_view_replay_operation *,struct ssx3_game_view_chase_controller *,int32_t,uint32_t,int *);
int ssx3_game_view_controller_replay_restore(struct ssx3_game_view_replay_operation *,struct ssx3_game_view_chase_controller *,uint32_t,int *);
int ssx3_game_view_controller_replay_restart(struct ssx3_game_view_replay_operation *,struct ssx3_game_view_chase_controller *,uint32_t,int *);
int ssx3_game_view_controller_restart(struct ssx3_game_view_chase_controller *,uint32_t);
int ssx3_game_view_controller_finish(struct ssx3_game_view_chase_controller *,uint32_t tick);
void ssx3_game_view_controller_clear_trigger(struct ssx3_game_view_chase_controller *);
int ssx3_game_view_controller_close(struct ssx3_game_view_chase_controller *);
struct ssx3_native_replay;
int ssx3_game_view_controller_frame(struct ssx3_game_view_chase_controller *,uint32_t tick,const struct ssx3_native_replay *);
int ssx3_game_view_controller_preferred(struct ssx3_game_view_chase_controller *,int32_t,uint32_t);
int ssx3_game_view_controller_replay_abort_continue(struct ssx3_game_view_replay_operation *,struct ssx3_sound_cancel_outcome *);
int ssx3_game_view_controller_selection_abort_continue(struct ssx3_game_view_chase_controller *,struct ssx3_sound_cancel_outcome *);
#endif
