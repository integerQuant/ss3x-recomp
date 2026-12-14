#ifndef SSX3_NATIVE_WORLD_AUDIO_TRIGGERS_H
#define SSX3_NATIVE_WORLD_AUDIO_TRIGGERS_H
struct ssx3_player_reset_services;
#include "frontend/ui/file.h"
#include "audio/process/sound_cancel_outcome.h"
#include "audio/process/sound_context.h"
#include "audio/process/event.h"
#include <stddef.h>
#include <stdint.h>
#include <stdatomic.h>
struct ssx3_native_file_channel;
struct ssx3_native_sound_process;
struct ssx3_grid_object;
struct ssx3_grid_property_caches;
struct ssx3_sound_bank_monitor;
struct ssx3_game_random;
/* 11D7D0's typed index. The two reserved identifiers are never indexed by
 * the original query methods. Effect fields are decoded once from the
 * serialized definition for the native live sound consumer. */
struct ssx3_world_audio_definition {
 int32_t kind;
 int32_t primary_condition,first_condition,second_condition;
 int32_t effect_type,effect_id;
 int32_t weighted_effects[4],weights[4],weight_total;
 char name[32];
};
struct ssx3_world_audio_instance {
 uint8_t active,secondary_active,stream_kind,playing,flag,flag2,grouped,retrigger_pending;
 int32_t sound_handle;
 struct ssx3_sound_context_attachment position;
 float gain,attenuation;
 int32_t pending_a,pending_b;
 int named_load_error;char named_bank[32]; /* Source +3C, copied from actual kind-3 definition. */
 void *object,*source,*association,*auxiliary;
 struct ssx3_grid_object *property_object;
 struct ssx3_grid_property_caches *property_source;
 int32_t property_id,property_listener,property_shape_index;float property_strength;uint8_t property_mode,property_refreshed;
 struct ssx3_sound_bank_monitor *monitor;
 unsigned launch_phase,context_pushed;int32_t context_frame,group_context_frame;int launch_error;int32_t launch_volume;
 struct ssx3_audio_event_retained launch_retained;
 unsigned group_launch_phase,group_context_pushed,group_retiring;int group_launch_error;
 /* Native continuation for the real 11D750 stop; retained after active clears. */
 unsigned retirement_phase;int retirement_error;
 unsigned launch_aborting,group_aborting;
 struct ssx3_sound_cancel_outcome launch_cancel,group_cancel,retire_cancel;
};
struct ssx3_world_audio_triggers {
 struct ssx3_sound_attachment_owner attachment_owner;
 struct ssx3_ui_file input;
 struct ssx3_native_file_channel *files;
 struct ssx3_world_audio_definition *definitions;
 size_t definition_count;
 struct ssx3_world_audio_instance *instances;
 struct ssx3_grid_object *selected[200],*current,*previous;
 struct ssx3_scene_spatial_lifetime *current_lifetime;
 int32_t selected_count;
 uint8_t matched,selection_cached,enabled;
 int instance_allocation_error;
 unsigned initialized,complete,definitions_available;
};
/* Publication occurs only after the constructor returns. A separate native
 * owner retains partial allocation and file effects on failure. */
struct ssx3_world_audio_process {
 struct ssx3_world_audio_triggers *published,*constructing;
 struct ssx3_native_sound_process *sound_borrower;
 atomic_uint operation_active;
 int retirement_error;
 unsigned retirement_active,retirement_cursor;
 struct ssx3_world_audio_triggers *retirement_owner;
 struct ssx3_sound_cancel_outcome retire_out;
 unsigned tick_active,tick_cursor;
};
int ssx3_world_audio_triggers_open(struct ssx3_world_audio_process *process,
 struct ssx3_native_file_channel *files,const int *live_priority);
/* 11DF60's fully defined kind-1/2/3 branch. A kind-4 special action is
 * owned by the gameplay speech path and is not synthesized here. */
int ssx3_world_audio_resolve_definition(const struct ssx3_world_audio_triggers *,int32_t,
 struct ssx3_game_random *,int32_t *effect_type,int32_t *effect_id,int *found);
/* 11DE10: actual owner instance admission. A newly active instance retains
 * the property object until the source's real sound retirement consumes it. */
int ssx3_world_audio_property_submit(struct ssx3_world_audio_process *,struct ssx3_grid_object *,
 struct ssx3_grid_property_caches *source,int32_t shape_index,int32_t property_id,int32_t listener,float strength,uint8_t mode,const float position[3]);
/* 11D9F0/11DA30: actual selected-object lifetime and membership cache. */
int ssx3_world_audio_select_object(struct ssx3_world_audio_process *,struct ssx3_grid_object *);
int ssx3_world_audio_object_selected(struct ssx3_world_audio_triggers *,struct ssx3_grid_object *);
/* 11E460: resolve real object selection and collision event under the owner loan. */
int ssx3_world_audio_collision_resolve(struct ssx3_world_audio_process *,struct ssx3_native_sound_process *,const struct ssx3_player_reset_services *,struct ssx3_grid_object *,int32_t,struct ssx3_game_random *,int32_t *,int32_t *,int *);
int ssx3_world_audio_forget_object(struct ssx3_world_audio_process *,struct ssx3_grid_object *);
int ssx3_world_audio_clear_selected(struct ssx3_world_audio_process *);
int ssx3_world_audio_property_borrows(struct ssx3_world_audio_process *,struct ssx3_native_sound_process *,const struct ssx3_grid_property_caches *,size_t *);
int ssx3_world_audio_triggers_close(struct ssx3_world_audio_process *process);
int ssx3_world_audio_bind_sound(struct ssx3_world_audio_process *,struct ssx3_native_sound_process *);
int ssx3_world_audio_unbind_sound(struct ssx3_world_audio_process *,struct ssx3_native_sound_process *);
/* Borrow only for a Source-serialized operation; a concurrent or reentrant
 * construction/retirement declines before exposing its partial owner. */
int ssx3_world_audio_triggers_get(struct ssx3_world_audio_process *,const struct ssx3_world_audio_triggers **);
/* Original 11D960, 11DA80 and 11DAB0. Native admission separates an
 * unavailable or out-of-range definition from the original boolean. */
int ssx3_world_audio_primary_condition(const struct ssx3_world_audio_triggers *,int32_t,int *);
int ssx3_world_audio_first_condition(const struct ssx3_world_audio_triggers *,int32_t,int *);
int ssx3_world_audio_second_condition(const struct ssx3_world_audio_triggers *,int32_t,int *);
#endif
