#ifndef SSX3_NATIVE_WORLD_AUDIO_GROUP_H
#define SSX3_NATIVE_WORLD_AUDIO_GROUP_H
#include "native_sound_cancel_outcome.h"
#include "native_sound_context.h"
#include "native_sound_inherited.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_sound_context;
struct ssx3_sound_bank_monitor;
struct ssx3_world_crowd_cue;
struct ssx3_world_audio_group_owner;
/* 101A90 owns one group per admitted listener. Each group owns the three
 * shared effect clusters and the fifteen real member loans. */
struct ssx3_world_audio_group_member {
 struct ssx3_sound_context_attachment *position;
 int32_t volume;
 struct ssx3_sound_attachment_owner *position_owner;
 int32_t cluster;
};
struct ssx3_world_audio_group_cluster {
 int32_t event,handle,count;
 struct ssx3_sound_context_attachment position;
 struct ssx3_sound_bank_monitor *monitor;
};
struct ssx3_world_audio_group {
 struct ssx3_world_audio_group_owner *owner;
 struct ssx3_sound_context_attachment position;
 struct ssx3_world_audio_group_member members[15];
 struct ssx3_world_audio_group_cluster clusters[3];
 int32_t count,cluster_count,midi_handle;
 int32_t state,profile,action;
 int32_t bank,viewport,volume,midi_bank_slot;
 float *volume_control;
 float fade;
 /* A native failure after the original removal prefix retains this exact
  * group operation until its actual monitor work has completed. */
 int32_t retiring_member,retiring_cluster,retire_phase;
 float retire_seconds;
 int retire_error;
 struct ssx3_sound_bank_monitor *bend_monitor;
 int32_t bend_value;unsigned bend_pending;
 int32_t adding_member,adding_cluster;unsigned add_phase,context_pushed;int32_t context_frame;
 int add_error;int32_t launch_volume,midi_volume;
 unsigned add_aborting,play_aborting;
 struct ssx3_sound_cancel_outcome add_cancel,play_cancel,remove_out,stop_out;
 unsigned restarting;int32_t restart_volume;
 const struct ssx3_world_crowd_cue *midi_cue;
 struct ssx3_sound_bank_monitor *midi_monitor;
 unsigned midi_phase,midi_context_pushed,midi_kind,stop_pending,midi_start_attempted;int32_t midi_context_frame;
 int midi_error;
 float update_position[4],update_clusters[3][4];
 int32_t update_volume,update_cluster_volume[3],update_cluster_member[3];
 int32_t update_pitch_scale,update_vol_scale,update_tier;
 unsigned update_phase,update_cursor,update_midi_launching;
};
struct ssx3_world_audio_group_owner {
 struct ssx3_sound_attachment_owner attachment_owner;
 struct ssx3_native_sound_context *sound;
 struct ssx3_world_audio_group *groups;
 size_t count;
 int32_t active_listener;unsigned active_kind;
 int close_error;
 struct ssx3_sound_cancel_outcome close_out;
 unsigned callbacks_retired,closing;
 struct ssx3_sound_callback_reset callback_reset;
};
int ssx3_world_audio_group_construct(struct ssx3_world_audio_group_owner **,struct ssx3_native_sound_context *,size_t,int32_t bank);
int ssx3_world_audio_group_add(struct ssx3_world_audio_group_owner *,unsigned listener,
 struct ssx3_sound_context_attachment *,int32_t volume,int32_t event,int32_t *handle);
int ssx3_world_audio_group_abort_add(struct ssx3_world_audio_group_owner *,unsigned listener,int *consumed);
int ssx3_world_audio_group_play(struct ssx3_world_audio_group_owner *,unsigned listener,unsigned profile,unsigned cue_kind);
int ssx3_world_audio_group_stop_action(struct ssx3_world_audio_group_owner *,unsigned listener);
int ssx3_world_audio_group_abort_play(struct ssx3_world_audio_group_owner *,unsigned listener,int *consumed);
int ssx3_world_audio_group_remove(struct ssx3_world_audio_group_owner *,int32_t handle,float seconds);
int ssx3_world_audio_group_set_volume(struct ssx3_world_audio_group_owner *,int32_t handle,int32_t volume);
int ssx3_world_audio_group_update(struct ssx3_world_audio_group_owner *,unsigned listener);
int ssx3_world_audio_group_close(struct ssx3_world_audio_group_owner **);
int ssx3_world_audio_group_quiesce(struct ssx3_world_audio_group_owner *,int *consumed);
int ssx3_world_audio_group_abort_add_continue(struct ssx3_world_audio_group_owner *,unsigned,struct ssx3_sound_cancel_outcome *);
int ssx3_world_audio_group_abort_play_continue(struct ssx3_world_audio_group_owner *,unsigned,struct ssx3_sound_cancel_outcome *);
int ssx3_world_audio_group_remove_continue(struct ssx3_world_audio_group_owner *,int32_t,float,struct ssx3_sound_cancel_outcome *);
int ssx3_world_audio_group_quiesce_continue(struct ssx3_world_audio_group_owner *,struct ssx3_sound_cancel_outcome *);
int ssx3_world_audio_group_close_continue(struct ssx3_world_audio_group_owner **,struct ssx3_sound_cancel_outcome *);
int ssx3_world_audio_group_stop_action_continue(struct ssx3_world_audio_group_owner *,unsigned,struct ssx3_sound_cancel_outcome *);
#endif
