#ifndef SSX3_NATIVE_WORLD_AUDIO_CROWD_H
#define SSX3_NATIVE_WORLD_AUDIO_CROWD_H
#include "frontend/ui_file.h"
#include "audio/sound_cancel_outcome.h"
#include <stddef.h>
struct ssx3_native_file_channel;
struct ssx3_audio_channel_actor;
/* 101A90/100940: three crowd profiles own the EAM buffers they load. */
struct ssx3_world_crowd_event {unsigned char delay,kind,channel,data,extra,has_extra;};
struct ssx3_world_crowd_cue {
 struct ssx3_ui_file input;
 struct ssx3_world_crowd_event *events;size_t event_count;
};
struct ssx3_world_crowd_profile {
 struct ssx3_world_crowd_cue cues[3][5];
 size_t cue_count[3];
 float attack,decay,max_bend;
};
struct ssx3_world_crowd_config {
 struct ssx3_native_file_channel *files;
 /* Real device actor outlives this config and every MIDI reader. */
 struct ssx3_audio_channel_actor *actor;
 int priority;
 struct ssx3_ui_file input;
 struct ssx3_world_crowd_profile profiles[3];
 size_t readers;
 unsigned initialized,complete,closing,close_cursor;
 int operation_error;struct ssx3_sound_cancel_outcome close_out;
};
int ssx3_world_crowd_open(struct ssx3_world_crowd_config *,struct ssx3_native_file_channel *,int priority,const char *track_section,struct ssx3_audio_channel_actor *);
/* MIDI admissions and releases are serialized by the real audio actor;
 * close commits admission under that same actor before retiring files outside
 * it. No subsequent cue may retain closing backing. */
int ssx3_world_crowd_retain(struct ssx3_world_crowd_config *);
int ssx3_world_crowd_release(struct ssx3_world_crowd_config *);
int ssx3_world_crowd_close(struct ssx3_world_crowd_config *);
int ssx3_world_crowd_close_continue(struct ssx3_world_crowd_config *,struct ssx3_sound_cancel_outcome *);
#endif
