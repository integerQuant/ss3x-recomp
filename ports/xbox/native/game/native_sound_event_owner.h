#ifndef SSX3_NATIVE_SOUND_EVENT_OWNER_H
#define SSX3_NATIVE_SOUND_EVENT_OWNER_H
#include "native_sound_midi_tick.h"
#include "native_world_audio_crowd.h"
#include <stdint.h>
struct ssx3_audio_event_attachment;
struct ssx3_world_audio_group_owner;
struct ssx3_native_sound_context;
struct ssx3_native_file_channel;
struct ssx3_audio_tick_owner;
struct ssx3_sound_clock;
struct ssx3_sound_event_owner;
struct ssx3_sound_event_publication {
 struct ssx3_sound_event_owner *base,*midi,*events;
};
struct ssx3_sound_midi_frame { int32_t effect,channel; };
/* FF520 -> 102360 -> 101980. The allocated per-frame values are assigned by
 * their real frame-push producers, before the matching consumers use them. */
struct ssx3_sound_event_owner {
 struct ssx3_sound_event_publication *publication;
 struct ssx3_sound_clock *clock;
 int32_t *volumes;
 struct ssx3_audio_event_attachment **attachments;
 struct ssx3_sound_midi_frame *midi_frames;
 struct ssx3_sound_midi_tick midi_tick;
 struct ssx3_world_crowd_config crowd;
 struct ssx3_world_audio_group_owner *event_groups;
 int32_t event_group_count;
 int group_close_error;
 unsigned closing,groups_closing;struct ssx3_sound_cancel_outcome close_out,group_close_out;
 unsigned base_published,midi_published,events_published;
};
int ssx3_sound_event_owner_construct(struct ssx3_sound_event_owner *,struct ssx3_sound_event_publication *,struct ssx3_audio_tick_owner *,struct ssx3_sound_clock *);
int ssx3_sound_event_owner_close(struct ssx3_sound_event_owner *);
int ssx3_sound_event_owner_open_groups(struct ssx3_sound_event_owner *,struct ssx3_native_sound_context *,struct ssx3_native_file_channel *,int priority,size_t count,int32_t bank,const char *track_section);
int ssx3_sound_event_owner_close_groups(struct ssx3_sound_event_owner *,int *consumed);
int ssx3_sound_event_owner_group_play(struct ssx3_sound_event_owner *,unsigned listener,unsigned profile,unsigned cue_kind);
int ssx3_sound_event_owner_group_stop(struct ssx3_sound_event_owner *,unsigned listener);
int ssx3_sound_event_owner_close_continue(struct ssx3_sound_event_owner *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_event_owner_close_groups_continue(struct ssx3_sound_event_owner *,struct ssx3_sound_cancel_outcome *);
#endif
