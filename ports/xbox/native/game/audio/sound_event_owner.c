#include "audio/sound_event_owner.h"
#include "audio/sound_clock.h"
#include "audio/world_audio_group.h"
#include "audio/sound_process.h"
#include "rendering/renderer_owner.h"
#include "rendering/renderer_source.h"
#include "services/process_callbacks.h"
#include "audio/audio_tick_owner.h"
#include <errno.h>
#include <stdlib.h>

int ssx3_sound_event_owner_construct(struct ssx3_sound_event_owner *owner,struct ssx3_sound_event_publication *publication,struct ssx3_audio_tick_owner *ticks,struct ssx3_sound_clock *clock)
{
 if(!owner||!publication||!ticks||!clock||owner->publication)return EINVAL;
 owner->publication=publication;owner->clock=clock;
 /* FF520 publishes first and then allocates its two four-frame arrays. */
 publication->base=owner;owner->base_published=1;
 owner->volumes=malloc(4*sizeof *owner->volumes);if(!owner->volumes)return ENOMEM;
 owner->attachments=malloc(4*sizeof *owner->attachments);if(!owner->attachments)return ENOMEM;
 /* 102360 resets the shared process sequencer and registers its tick first. */
 int error=ssx3_sound_midi_tick_construct(&owner->midi_tick,ticks);if(error)return error;
 owner->midi_frames=malloc(4*sizeof *owner->midi_frames);if(!owner->midi_frames)return ENOMEM;
 publication->midi=owner;owner->midi_published=1;
 owner->event_group_count=0;owner->event_groups=NULL;
 publication->events=owner;owner->events_published=1;return 0;
}

struct group_construct_call {struct ssx3_sound_event_owner *owner;struct ssx3_native_sound_context *sound;size_t count;int32_t bank;int error;};
static void group_construct_on_source(void *context)
{
 struct group_construct_call *c=context;
 c->error=ssx3_world_audio_group_construct(&c->owner->event_groups,c->sound,c->count,c->bank);
 if(c->owner->event_groups)c->owner->event_group_count=(int32_t)c->count;
}
int ssx3_sound_event_owner_open_groups(struct ssx3_sound_event_owner *owner,struct ssx3_native_sound_context *sound,
 struct ssx3_native_file_channel *files,int priority,size_t count,int32_t bank,const char *track_section)
{
 if(owner&&(owner->closing||owner->groups_closing))return EBUSY;
 if(!owner||!owner->events_published||!sound||&sound->events!=owner||!files||!track_section||!count||count>2)return EINVAL;
 if(owner->event_groups||owner->crowd.initialized)return EBUSY;
 struct group_construct_call call={owner,sound,count,bank,0};int native=0;
 if(sound->process&&ssx3_process_callbacks_is_actor(sound->process->callbacks))group_construct_on_source(&call);
 else{
  if(!sound->process||!sound->process->world||!sound->process->world->renderer)return ENODATA;
  if(!ssx3_renderer_source_call(sound->process->world->renderer,group_construct_on_source,&call,&native))return native?native:EIO;
 }
 if(call.error)return call.error;
 if(!owner->midi_tick.ticks||!owner->midi_tick.ticks->actor)return ENODEV;
 return ssx3_world_crowd_open(&owner->crowd,files,priority,track_section,owner->midi_tick.ticks->actor);
}
static void event_owner_child(struct ssx3_sound_cancel_outcome *parent,const struct ssx3_sound_cancel_outcome *child)
{
 if(child->operation_error&&!parent->operation_error)parent->operation_error=child->operation_error;
 if(child->cleanup_error&&!parent->cleanup_error)parent->cleanup_error=child->cleanup_error;
}
int ssx3_sound_event_owner_close_groups_continue(struct ssx3_sound_event_owner *owner,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!owner||!owner->publication)return EINVAL;
 owner->groups_closing=1;struct ssx3_sound_cancel_outcome child={0};int error=0;
 if(owner->event_groups){error=ssx3_world_audio_group_close_continue(&owner->event_groups,&child);
  event_owner_child(&owner->group_close_out,&child);if(!child.completed)goto pending;owner->event_group_count=0;}
 if(owner->crowd.initialized){child=(struct ssx3_sound_cancel_outcome){0};error=ssx3_world_crowd_close_continue(&owner->crowd,&child);
  event_owner_child(&owner->group_close_out,&child);if(!child.completed)goto pending;}
 *out=owner->group_close_out;out->completed=1;owner->group_close_out=(struct ssx3_sound_cancel_outcome){0};
 owner->groups_closing=0;return out->cleanup_error;
pending:
 *out=owner->group_close_out;return error?error:EBUSY;
}
int ssx3_sound_event_owner_close_groups(struct ssx3_sound_event_owner *owner,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_sound_event_owner_close_groups_continue(owner,&out);*consumed=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
/* 100B60/100B80/100BA0 decline silently when the group array is absent. */
int ssx3_sound_event_owner_group_play(struct ssx3_sound_event_owner *owner,unsigned listener,unsigned profile,unsigned cue_kind)
{
 if(owner&&(owner->closing||owner->groups_closing))return EBUSY;if(!owner)return EINVAL;if(!owner->event_groups)return 0;return ssx3_world_audio_group_play(owner->event_groups,listener,profile,cue_kind);}
int ssx3_sound_event_owner_group_stop(struct ssx3_sound_event_owner *owner,unsigned listener)
{
 if(owner&&(owner->closing||owner->groups_closing))return EBUSY;if(!owner)return EINVAL;if(!owner->event_groups)return 0;return ssx3_world_audio_group_stop_action(owner->event_groups,listener);}
int ssx3_sound_event_owner_close_continue(struct ssx3_sound_event_owner *owner,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!owner)return EINVAL;
 if(!owner->publication){out->completed=1;return 0;}owner->closing=1;int error=0;
 if(owner->event_groups){struct ssx3_sound_cancel_outcome child={0};error=ssx3_world_audio_group_close_continue(&owner->event_groups,&child);
  event_owner_child(&owner->close_out,&child);if(!child.completed)goto pending;owner->event_group_count=0;}
 error=ssx3_sound_clock_ready_to_retire(owner->clock);if(error)goto pending;
 if(owner->events_published){owner->publication->events=NULL;owner->events_published=0;}
 free(owner->midi_frames);owner->midi_frames=NULL;
 if(owner->midi_published){owner->publication->midi=NULL;owner->midi_published=0;}
 if(owner->midi_tick.initialized){struct ssx3_sound_cancel_outcome child={0};error=ssx3_sound_midi_tick_close_continue(&owner->midi_tick,&child);
  event_owner_child(&owner->close_out,&child);if(!child.completed)goto pending;}
 if(owner->crowd.initialized){struct ssx3_sound_cancel_outcome child={0};error=ssx3_world_crowd_close_continue(&owner->crowd,&child);
  event_owner_child(&owner->close_out,&child);if(!child.completed)goto pending;}
 if(owner->groups_closing){event_owner_child(&owner->close_out,&owner->group_close_out);owner->groups_closing=0;owner->group_close_out=(struct ssx3_sound_cancel_outcome){0};}
 free(owner->volumes);owner->volumes=NULL;free(owner->attachments);owner->attachments=NULL;
 if(owner->base_published){owner->publication->base=NULL;owner->base_published=0;}
 owner->clock=NULL;owner->publication=NULL;*out=owner->close_out;out->completed=1;
 owner->closing=0;owner->close_out=(struct ssx3_sound_cancel_outcome){0};return out->cleanup_error;
pending:
 *out=owner->close_out;return error?error:EBUSY;
}
int ssx3_sound_event_owner_close(struct ssx3_sound_event_owner *owner)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_event_owner_close_continue(owner,&out);return out.completed&&out.operation_error?out.operation_error:e;}
