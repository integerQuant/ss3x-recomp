#include "scripts/runtime/script_archive_slots.h"
#include "rendering/scene/grid_crowd2d.h"
#include "rendering/scene/grid_crowd3d.h"
#include "rendering/scene/grid_effect_groups.h"
#include <stdio.h>
#include "gameplay/course/course.h"
#include "grid/actors/actor_binding.h"
#include "grid/objects/object.h"
#include "grid/resources/property.h"
#include "audio/world/triggers.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "grid/actors/actor_process.h"
#include "grid/effects/surface_effect_manager.h"
#include "grid/effects/surface_effect_snapshot.h"
#include <stddef.h>
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "audio/process/sound_process.h"
#include "physics/sound/player_finish.h"
#include "audio/music/script_music.h"
#include "player/manager/manager.h"
#include "player/manager/frame.h"
#include "player/state/focus.h"
#include "physics/control/manager_empty.h"
#include "player/state/lifecycle.h"
#include "physics/control/human.h"
#include "physics/world/world_owner.h"
#include "gameplay/course/course_input.h"
#include "gameplay/session/replay_recording.h"
#include "replay/replay_file.h"
#include "replay/replay_owner.h"
#include "gameplay/states/state_transition.h"
#include "rendering/renderer/owner.h"
#include "rendering/frames/source.h"
#include "scripts/world/process.h"
#include "services/process/process_callbacks.h"
#include "scene/lighting/palette_file.h"
#include "rendering/textures/texture_table.h"
#include "services/process/game_loop.h"
#include "services/process/execution_manager.h"
#include <stdatomic.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
int ssx3_native_gameplay_return_from_challenge(struct ssx3_native_gameplay_state *g,int32_t action)
{
 if(!g||!g->constructed||!g->course||!g->process||!g->process->frontend||!g->process->frontend->services||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_gameplay_course_owner *o=g->course;struct ssx3_game_services_owner *services=g->process->frontend->services;
 struct ssx3_game_mode_process *mode=&g->process->game_mode;int e=0,present=0,native=0,matched=0;
 if(o->return_stage){if(o->return_action!=action)return EBUSY;if(o->return_error)return o->return_error;}
 else{
  e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;if(!present)return ENODATA;
  if(mode->selection.session!=0||mode->selection.category!=4)return 0;
  int32_t course=o->mapping.selection;if(course==14||course==15||course==16||action==1)return 0;
  o->return_action=action;o->return_stage=1;o->return_index=o->return_phase=0;
 }
 if(o->return_stage==1){if(!ssx3_game_services_select_provider(services,0,&native)){e=native?native:EIO;goto failed;}o->return_stage=2;}
 if(o->return_stage==2){if(!g->state_service.initialized||!g->state_service.current_present){e=ENODATA;goto failed;}
  if(g->state_service.current!=4){o->return_stage=0;return 0;}o->return_stage=3;}
 if(o->return_stage==3){e=ssx3_player_manager_commit_and_reset_metrics(g->players,services,&o->return_index,&o->return_phase);if(e)goto failed;o->return_stage=4;}
 if(o->return_stage==4){g->players->state_ticks=0;o->return_stage=5;}
 if(o->return_stage==5){
  int32_t course=o->mapping.selection,category=-1;
  if(course==14||course==15||course==16)category=4;
  else if(action>=2&&action<=6){static const int32_t categories[5]={0,1,2,3,5};category=categories[action-2];}
  if(category>=0&&!ssx3_game_services_mode_category(services,category,&matched,&native)){e=native?native:EIO;goto failed;}
  o->return_stage=6;
 }
 if(o->return_stage==6){
  int32_t course=o->mapping.selection,event=-1;
  if(course==14||course==15||course==16)event=12;
  else if(action>=2&&action<=6){static const int32_t events[5]={0,1,3,2,4};event=events[action-2];}
  if(event>=0&&!ssx3_game_services_mode_event(services,event,&matched,&native)){e=native?native:EIO;goto failed;}
  o->return_stage=7;
 }
 if(o->return_stage==7){if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)){e=native?native:EIO;goto failed;}o->return_stage=8;}
 if(o->return_stage==8){
  struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
  e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)goto failed;int32_t event=mode->selection.event;
  if(event<0||event>=13){e=ENOTSUP;goto failed;}
  int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_game_mode_select_event_owned_continue(mode,event,g->players,services,characters,data,o,&retained,&child);
  o->return_mode_owned=retained;if(e||child.operation_error||child.cleanup_error){if(!e)e=child.operation_error?child.operation_error:child.cleanup_error;goto failed;}if(!child.completed){e=EBUSY;goto failed;}o->return_stage=9;
 }
 if(o->return_stage==9){e=ssx3_gameplay_state_request_deferred(g,1,1);if(e)goto failed;
  o->return_stage=o->return_index=o->return_phase=0;o->return_error=0;return 0;}
 e=EINVAL;
 failed:o->return_error=e;return e;
}
int ssx3_native_gameplay_return_from_challenge_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);
 if(!g||!g->course||!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_gameplay_course_owner *o=g->course;out->operation_error=o->return_error;
 if(o->return_mode_owned){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_game_mode_start_selected_owned_abort_continue(&g->process->game_mode,o,&child);
  if(child.operation_error&&!out->operation_error)out->operation_error=child.operation_error;if(child.cleanup_error&&!out->cleanup_error)out->cleanup_error=child.cleanup_error;
  if(!child.completed)return e?e:EBUSY;o->return_mode_owned=0;}
 o->return_stage=o->return_index=o->return_phase=0;o->return_error=0;out->completed=1;return out->cleanup_error;
}
int ssx3_native_gameplay_return_from_challenge_abort(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_gameplay_return_from_challenge_abort_continue(g,&out);
 return out.completed&&out.operation_error?out.operation_error:e;
}

int ssx3_native_gameplay_current_course(struct ssx3_native_gameplay_state *g,int32_t *course)
{
 if(!g||!g->constructed||!g->process||!g->process->frontend||!g->process->frontend->services||!course)return EINVAL;
 int present=0;int e=ssx3_game_services_kind_access(g->process->frontend->services,0,&present);if(e)return e;
 if(!present)return ENODATA;
 *course=g->process->game_mode.selection.course;
 return *course<0||*course>=23?ENOTSUP:0;
}
/* CC49D/CC4B4. The map and request list are parts of one actual owner. */
int ssx3_native_gameplay_open_course(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->world||!g->world->constructing||g->world->closing)return EINVAL;
 if(g->course)return EBUSY;
 if(!g->world->palette_owner){
  if(!g->process||!g->process->frontend||!g->process->frontend->light_palette)return ENODATA;
  int e=ssx3_gameplay_world_bind_palette(g->world,g->process->frontend->light_palette);if(e)return e;
 }
 if(g->world->course_borrowers==UINT_MAX)return EOVERFLOW;
 struct ssx3_gameplay_course_owner *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 int e=ssx3_player_effect_course_bind_sections(&o->mapping,&g->world->parent.grid.descriptor);
 if(!e)e=ssx3_course_requests_open(&o->requests,g,&o->mapping);
 if(e){free(o);return e;}
 o->world=g->world;++o->world->course_borrowers;g->course=o;return 0;
}
/* CC822/DF610. Ordinary pending Source requests are not a forced unload. */
int ssx3_native_gameplay_close_course(struct ssx3_native_gameplay_state *g)
{
 if(g&&(g->replay_restore_active||g->state_service.module_snapshot_active))return EBUSY;
 if(ssx3_gameplay_pause_transition_retained(g))return EBUSY;
 if(g&&g->simulation_frame.stage)return EBUSY;
 if(!g)return EINVAL;if(!g->course)return 0;
 if(g->world&&g->world->cc370_owner&&!g->world->cc370_owner->closing)return EBUSY;
 if(g->state_two.active||g->state_three.stage||g->state_three_update.stage||g->state_service.state_four_stage)return EBUSY;
 if(g->players&&(g->players->state3_effect_frame.stage||g->players->state3_post_effects.stage||g->players->state3_wake_frame.stage||g->players->state3_spark_frame.stage||g->players->mission_construct.stage||g->players->frame.active||g->players->state3_physics_effects.active||g->players->state3_through_physics_effects.stage))return EBUSY;
 struct ssx3_gameplay_course_owner *o=g->course;
 if(g->stream_frame.stage||o->return_stage||o->requests.release_pending||o->requests.completion_stage||o->requests.producer_pending||
    g->state_service.course_transition_stage||g->state_service.course_entry_stage||g->state_service.course_caller_stage||g->course_phase.script)return EBUSY;
 int e=ssx3_course_requests_close(&o->requests);if(e)return e;
 --o->world->course_borrowers;free(o);g->course=NULL;return 0;
}
/* Only the enclosing CC370 owner may cancel its joined fresh load. All
 * admitted World resources remain owned by World for real async retirement. */
static int cc370_cancel_course(struct ssx3_native_gameplay_state *g)
{
 if(g&&(g->replay_restore_active||g->state_service.module_snapshot_active))return EBUSY;
 if(ssx3_gameplay_pause_transition_retained(g))return EBUSY;
 if(!g||!g->course)return 0;
 struct ssx3_gameplay_course_owner *c=g->course;
 if(!g->world||!g->world->cc370_owner||!g->world->cc370_owner->closing)return EBUSY;
 if(g->stream_frame.stage||c->return_stage||g->state_two.active||g->state_three.stage||g->state_three_update.stage||
    g->state_service.state_four_stage||g->state_service.course_transition_stage||
    g->state_service.course_entry_stage||g->state_service.course_caller_stage||g->course_phase.script)return EBUSY;
 if(g->module_stop_active&&!g->players&&!g->actor_registry&&
    (c->requests.transition_state||c->requests.transition_caller_active||c->requests.select_transition))return ssx3_native_gameplay_close_course(g);
 int e=ssx3_course_requests_cancel_initial(&c->requests);if(e)return e;
 --c->world->course_borrowers;free(c);g->course=NULL;return 0;
}
int ssx3_native_gameplay_begin_course_load(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->course||!g->world||g->course->world!=g->world)return EINVAL;
 struct ssx3_gameplay_course_owner *o=g->course;
 if(o->loading_phase)return EBUSY;
 /* CC50A commits before the actual kind0 query and initial E02C0 request. */
 int e=ssx3_grid_world_set_stream_pacing(&g->world->parent.grid.world,0);if(e)return e;
 o->loading_phase=1;return 0;
}
int ssx3_native_gameplay_step_course_load(struct ssx3_native_gameplay_state *g,int *ready)
{
 if(!g||!g->course||!ready||!g->process||!g->process->frontend||!g->process->frontend->game_loop||!g->process->callbacks)return EINVAL;
 struct ssx3_gameplay_course_owner *o=g->course;*ready=0;
 if(!o->loading_phase)return EINVAL;
 int e=0;
 if(o->loading_phase==1){e=ssx3_native_gameplay_current_course(g,&o->loading_course);if(e)return e;o->loading_phase=2;}
 if(o->loading_phase==2){e=ssx3_course_requests_select(&o->requests,(unsigned)o->loading_course,1,0);if(e)return e;o->loading_phase=3;}
 if(o->loading_phase==3){e=ssx3_course_requests_allow_sky(&o->requests);if(e)return e;o->loading_phase=4;}
 if(o->loading_phase==4){
  e=ssx3_course_requests_ready(&o->requests,(unsigned)o->loading_course,ready);if(e)return e;
  if(!*ready){
   e=ssx3_course_requests_tick(&o->requests);if(e)return e;
   uint32_t a=atomic_load_explicit(&g->process->frontend->game_loop->game_updates,memory_order_relaxed);
   uint32_t b=atomic_load_explicit(&g->process->callbacks->elapsed_ticks,memory_order_relaxed);
   memcpy(&o->pending_tick,&a,4);memcpy(&o->pending_elapsed,&b,4);o->loading_phase=5;
  }
 }
 if(o->loading_phase==5){
  e=ssx3_gameplay_world_tick(g->world,o->pending_tick,o->pending_elapsed);if(e)return e;
  o->loading_phase=4;
  e=ssx3_course_requests_ready(&o->requests,(unsigned)o->loading_course,ready);if(e)return e;
 }
 if(*ready){e=ssx3_grid_world_set_stream_pacing(&g->world->parent.grid.world,1);if(e)return e;o->loading_phase=0;}
 return 0;
}
int ssx3_native_gameplay_request_course(struct ssx3_native_gameplay_state *g,int activate,int transition)
{
 if(!g||!g->course)return EINVAL;
 if(g->course->loading_phase)return EBUSY;
 int32_t course;int e=ssx3_native_gameplay_current_course(g,&course);if(e)return e;
 return ssx3_course_requests_select(&g->course->requests,(unsigned)course,activate,transition);
}

/* D5C57..D5C6E: target is the transition object field, not kind0. */
int ssx3_native_gameplay_preload_transition_course(struct ssx3_native_gameplay_state *g,unsigned course)
{
 if(!g||!g->course)return EINVAL;
 if(g->course->loading_phase)return EBUSY;
 g->course->requests.transition_caller_active=1;
 return ssx3_course_requests_select(&g->course->requests,course,0,7);
}
/* D5FC8..D5FCF: clear the flag before activating the stored Course selection. */
int ssx3_native_gameplay_activate_transition_course(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->course)return EINVAL;
 if(g->course->loading_phase)return EBUSY;
 g->course->requests.transition_caller_active=0;
 return ssx3_course_requests_select(&g->course->requests,(unsigned)g->course->mapping.selection,1,7);
}

/* CC370 normal selected-map path. This owner and all supplied parents must
 * survive through close, including asynchronous STRM/file retirement. */
#include "gameplay/world/sky.h"
#include "services/io/file_channel.h"
#include "scripts/runtime/script_runtime.h"
#include "audio/process/sound_process.h"
#include "services/numeric/renderer_numeric.h"
#include "physics/triggers/course_trigger.h"
#include <stdio.h>

static int cc370_file_job(struct ssx3_gameplay_cc370 *o,struct ssx3_native_file_request *q)
{
 if(!ssx3_native_file_submit(o->files,q))return q->result.native_error?q->result.native_error:EIO;
 int error=0,waited=ssx3_native_file_wait(o->files,q,&error);
 int retired=ssx3_native_file_retire(o->files,q);
 if(q->job==SSX3_NATIVE_FILE_MOUNT_BIGF&&q->result.provider)*o->archive_ref=q->result.provider;
 if(q->job==SSX3_NATIVE_FILE_UNMOUNT&&!q->input.unmount.provider)*o->archive_ref=NULL;
 if(!retired||!waited)return error?error:EIO;
 if(q->result.native_error)return q->result.native_error;
 if(q->result.status!=SSX3_NATIVE_FILE_OK){
  if(q->result.status==SSX3_NATIVE_FILE_UNSUPPORTED)return ENOTSUP;
  if(q->result.status==SSX3_NATIVE_FILE_RESOURCE)return ENOMEM;
  if(q->result.status==SSX3_NATIVE_FILE_PRIORITY)return EAGAIN;
  return EIO;
 }
 return 0;
}
static int cc370_fail(struct ssx3_gameplay_cc370 *o,int e)
{if(e&&!o->error)o->error=e;return e;}
int ssx3_gameplay_cc370_begin(struct ssx3_gameplay_cc370 *o,struct ssx3_native_gameplay_state *g,
 struct ssx3_native_sound_process *sound,struct ssx3_native_script_runtime *scripts,
 struct ssx3_gameplay_cached_object **const *players,size_t player_count)
{
 if(!o||!g||!g->constructed||!g->process||!g->process->frontend||!g->world||
    !g->world->constructing||g->world->closing||!sound||!scripts||(player_count&&!players))return EINVAL;
 if(o->game||g->roster||g->world->cc370_owner||g->sky||g->fog||g->lens||g->effect_settings||g->course||g->surfaces||g->property_caches||
    (g->player_world&&(!g->player_world_early||g->player_world->world))||g->world->parent.grid.world.world)return EBUSY;
 if(!g->published||g->process->gameplay!=g||ssx3_native_game_process_current()!=g->process||
    !scripts->initialized||g->script_channels!=scripts)return EINVAL;
 /* CCD0E creates the PlayerManager only after CCC7F returns. */
 if(g->players||player_count)return ENOTSUP;
 if(!g->process->game_mode.event_selected)return ENOTSUP; /* CC3D9 alternate +34 route. */
 if(!g->occlusion||!g->process->player.course_triggers.constructed)return ENODATA; /* CCAB7/CCAE8 precede CC370. */
 if(g->process->ai_paths.initialized||g->process->ai_paths.manager||g->process->ai_paths.replacing||g->process->ai_paths.retiring)return EBUSY;
 struct ssx3_native_first_state_process *fe=g->process->frontend;
 if(!fe->files||!fe->services||(!ssx3_native_file_is_designated_actor(fe->files)&&!ssx3_gameplay_prefix_is_worker(g)))return EPERM;
 if(!sound->published||sound->world!=g->world->render||sound->services!=fe->services||sound->published->files!=fe->files||
    sound->callbacks!=g->process->callbacks)return EINVAL;
 int32_t course,frequency;int e=ssx3_native_gameplay_current_course(g,&course);if(e)return e;
 if(course<0||course>=22)return ENOTSUP;
 e=ssx3_native_game_process_frequency(g->process,&frequency);if(e)return e;
 if(frequency<=0)return EINVAL;
 const char *section=g->process->game_mode.map_catalog.course_world[course];
 size_t n=strnlen(section,16);if(!n||n==16)return ENODATA;
 for(size_t i=0;i<n;i++)if(section[i]=='/'||section[i]=='\\'||section[i]=='|')return EINVAL;
 int count=snprintf(o->name,sizeof o->name,"data/worlds/%.*s",(int)n,section);
 if(count<0||(size_t)count>=sizeof o->name)return EOVERFLOW;
 count=snprintf(o->path,sizeof o->path,"%s.big",o->name);
 if(count<0||(size_t)count>=sizeof o->path)return EOVERFLOW;
 if(scripts->world_marker_borrowers==UINT_MAX)return EOVERFLOW;
 int committed=0;e=ssx3_native_sound_process_acquire_world_resource_attempt(sound,&committed);
 if(!committed)return e?e:EIO;
 ++scripts->world_marker_borrowers;o->markers_borrowed=1;o->sound_borrowed=1;
 o->game=g;g->world->cc370_owner=o;o->archive_ref=g->course_archive?&g->course_archive->provider:&o->archive;o->files=fe->files;o->sound=sound;o->scripts=scripts;o->players=players;
 o->player_count=player_count;o->course=course;
 if(e)return e;
 /* 1A4670: FILD frequency, FSTP binary32, multiply the authored F32 0.1,
  * then 212958 truncation. This is the group expiration, not the clock rate. */
 const uint32_t tenth_bits=0x3dcccccdu;float tenth;memcpy(&tenth,&tenth_bits,4);
 float frequency_f32=ssx3_native_original_i32_f32(frequency);
 uint32_t expiry_bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(frequency_f32,tenth));
 memcpy(&o->frequency,&expiry_bits,sizeof expiry_bits);o->stage=1;
 return 0;
}
int ssx3_gameplay_cc370_step(struct ssx3_gameplay_cc370 *o,int *ready)
{
 if(!o||!o->game||!ready||o->closing)return EINVAL;*ready=0;
 if(o->error)return o->error;
 struct ssx3_native_gameplay_state *g=o->game;struct ssx3_gameplay_world *gw=g->world;
 int32_t current;int e=ssx3_native_gameplay_current_course(g,&current);if(e)return cc370_fail(o,e);
 if(current!=o->course||!g->process->game_mode.event_selected)return cc370_fail(o,EBUSY);
 if(o->stage==1){struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
   .input.mount={o->path,""}};
  e=cc370_file_job(o,&q);if(e)return cc370_fail(o,e);o->stage=2;}
 if(o->stage==2){
  e=ssx3_gameplay_world_load(gw,o->players,o->player_count,o->name,o->frequency);
  if(e)return cc370_fail(o,e);o->stage=3;}
 struct ssx3_grid_world *w=&gw->parent.grid.world;
 if(o->stage==3){const char *names[50];
  for(unsigned i=0;i<50;i++)names[i]=g->process->game_mode.map_catalog.track_section[i];
  e=ssx3_player_track_identifiers_construct(&o->ids,g->process->frontend->services,
   &gw->parent.grid.descriptor,names);if(e)return cc370_fail(o,e);o->stage=4;}
 if(o->stage==4){e=ssx3_grid_world_bind_ai_paths(w,g->process,g->process->frontend->services,&o->ids,g->players);
  if(e)return cc370_fail(o,e);o->stage=5;}
 if(o->stage==5){e=ssx3_grid_world_bind_sound(w,o->sound);if(e)return cc370_fail(o,e);o->stage=6;}
 if(o->stage==6){if(!ssx3_grid_world_bind_course_progress(w,&g->process->course_progress))return cc370_fail(o,EBUSY);o->stage=7;}
 if(o->stage==7){
  if(!ssx3_grid_world_bind_script_markers(w,&o->scripts->markers,&o->ids))return cc370_fail(o,EBUSY);
  o->stage=8;}
 if(o->stage==8){e=ssx3_native_gameplay_open_sky(g);if(e)return cc370_fail(o,e);o->stage=9;}
 if(o->stage==9){e=ssx3_native_gameplay_open_course(g);if(e)return cc370_fail(o,e);o->stage=10;}
 if(o->stage==10){e=ssx3_native_gameplay_open_surfaces(g);if(e)return cc370_fail(o,e);o->stage=11;}
 if(o->stage==11){e=ssx3_native_gameplay_open_property_caches(g,gw->render);if(e)return cc370_fail(o,e);o->stage=12;}
 if(o->stage==12){e=ssx3_native_gameplay_bind_property_caches(g);if(e)return cc370_fail(o,e);o->stage=13;}
 if(o->stage==13){e=ssx3_native_gameplay_start_player_world(g);if(e)return cc370_fail(o,e);o->stage=14;}
 if(o->stage==14){e=ssx3_native_gameplay_begin_course_load(g);if(e)return cc370_fail(o,e);o->stage=15;}
 if(o->stage==15){e=ssx3_native_gameplay_step_course_load(g,ready);if(e)return cc370_fail(o,e);
  if(!*ready)return 0;*ready=0;o->stage=16;}
 /* CC5E5 calls 6C770, an authenticated ret 4; it does not open .cam. */
 if(o->stage==16){e=ssx3_native_gameplay_open_fog(g);if(e)return cc370_fail(o,e);o->stage=17;}
 if(o->stage==17){e=ssx3_native_gameplay_open_lens(g);if(e)return cc370_fail(o,e);o->stage=18;}
 if(o->stage==18){e=ssx3_native_gameplay_open_effect_settings(g);if(e)return cc370_fail(o,e);o->stage=19;}
 if(o->stage==19){*ready=1;return 0;}
 return cc370_fail(o,EINVAL);
}
/* Only call after the real CC370 task and all consumers join. On EAGAIN or
 * EBUSY retain this object, World, Script, Sound, and file service and retry
 * after their real outstanding work progresses. A consumed native error is
 * remembered while retirement continues; no synthetic stream completion. */
static int close_cc370(struct ssx3_gameplay_cc370 *o,struct ssx3_grid_retirement_outcome *out)
{
 if(!o)return EINVAL;if(!o->game){out->completed=1;return 0;}
 if(o->roster&&!o->roster->children_retired)return EBUSY;o->closing=1;
 struct ssx3_native_gameplay_state *g=o->game;int e;
 e=ssx3_native_gameplay_close_surfaces(g);if(e){static unsigned reports;if(reports++<32)fprintf(stderr,"CC370_CLOSE_FAILURE stage=surfaces error=%d world=%d sound_borrowed=%u\n",e,g->world!=NULL,o->sound_borrowed);}if(e)return e;
 e=ssx3_native_gameplay_close_sky(g);if(e){static unsigned reports;if(reports++<32)fprintf(stderr,"CC370_CLOSE_FAILURE stage=sky error=%d world=%d sound_borrowed=%u\n",e,g->world!=NULL,o->sound_borrowed);}if(e)return e;
 e=ssx3_native_gameplay_close_fog(g);if(e){static unsigned reports;if(reports++<32)fprintf(stderr,"CC370_CLOSE_FAILURE stage=fog error=%d world=%d sound_borrowed=%u\n",e,g->world!=NULL,o->sound_borrowed);}if(e)return e;
 e=ssx3_native_gameplay_close_lens(g);if(e){static unsigned reports;if(reports++<32)fprintf(stderr,"CC370_CLOSE_FAILURE stage=lens error=%d world=%d sound_borrowed=%u\n",e,g->world!=NULL,o->sound_borrowed);}
 if(e&&g->lens)return e;if(e&&!o->cleanup_error)o->cleanup_error=e;
 e=ssx3_native_gameplay_stop_player_world(g);if(e){static unsigned reports;if(reports++<32)fprintf(stderr,"CC370_CLOSE_FAILURE stage=player_world error=%d world=%d sound_borrowed=%u\n",e,g->world!=NULL,o->sound_borrowed);}if(e)return e;
 e=ssx3_native_gameplay_close_effect_settings(g);if(e){static unsigned reports;if(reports++<32)fprintf(stderr,"CC370_CLOSE_FAILURE stage=effects error=%d world=%d sound_borrowed=%u\n",e,g->world!=NULL,o->sound_borrowed);}if(e)return e;
 /* CC7C5's real 6BF20 unpublishes the process trigger records before World
  * destruction. Their independent kind-17 wire resource remains World-owned.
  * Keep the earlier process owner constructed for this component's reentry. */
 struct ssx3_player_course_trigger *triggers=&g->process->player.course_triggers;
 if(triggers->world==g->world){e=ssx3_player_course_trigger_unload(triggers);if(e){static unsigned reports;if(reports++<32)fprintf(stderr,"CC370_CLOSE_FAILURE stage=triggers error=%d world=%d sound_borrowed=%u\n",e,g->world!=NULL,o->sound_borrowed);}if(e)return e;}
 e=cc370_cancel_course(g);if(e){static unsigned reports;if(reports++<32)fprintf(stderr,"CC370_CLOSE_FAILURE stage=cancel_course error=%d world=%d sound_borrowed=%u\n",e,g->world!=NULL,o->sound_borrowed);}if(e)return e;
 if(g->world){
  if(g->world->cc370_owner!=o)return EINVAL;
  struct ssx3_grid_retirement_outcome child={0};g->world->cc370_owner=NULL;e=ssx3_gameplay_world_close_continue(g->world,&child);
  if(child.operation_error&&!o->error)o->error=child.operation_error;
  if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
  int failure=ssx3_gameplay_world_close_diagnostic(e,&child);
  if(failure){static unsigned reports;if(reports++<32)fprintf(stderr,"CC370_CLOSE_FAILURE stage=world error=%d world=%d sound_borrowed=%u\n",failure,g->world!=NULL,o->sound_borrowed);}
  if(!child.completed){g->world->cc370_owner=o;return e?e:EBUSY;}g->world=NULL;}
 if(o->markers_borrowed){
  if(!o->scripts->world_marker_borrowers)return EINVAL;
  --o->scripts->world_marker_borrowers;o->markers_borrowed=0;
 }
 /* CC705 resets the real EB920 AIPaths singleton once its World resource
  * borrows have gone. The manager may still be needed by other consumers. */
 if(g->process->ai_paths.manager){
  e=ssx3_ai_paths_detach_manager(&g->process->ai_paths,g->players);if(e){static unsigned reports;if(reports++<32)fprintf(stderr,"CC370_CLOSE_FAILURE stage=ai_detach error=%d world=%d sound_borrowed=%u\n",e,g->world!=NULL,o->sound_borrowed);}if(e)return e;
 }
 e=ssx3_ai_paths_close(&g->process->ai_paths);if(e){static unsigned reports;if(reports++<32)fprintf(stderr,"CC370_CLOSE_FAILURE stage=ai_close error=%d world=%d sound_borrowed=%u\n",e,g->world!=NULL,o->sound_borrowed);}if(e)return e;
 struct ssx3_gameplay_cc990_prefix *prefix=g->loading_prefix;
 if(prefix&&prefix->deferred_property_caches&&prefix->deferred_property_caches!=g->property_caches)return EINVAL;
 if(!prefix||&prefix->course!=o||prefix->deferred_property_caches!=g->property_caches){
  e=ssx3_native_gameplay_close_property_caches(g);
  if(e==EBUSY&&g->property_caches&&!g->property_caches->records&&g->property_caches->audio_borrows&&prefix&& &prefix->course==o&&
     !prefix->deferred_property_caches&&!prefix->deferred_sound_world&&g->post_menu&&g->post_menu->closing&&g->post_menu->sound_started&&!g->post_menu->sound_retire_stage&&
     o->sound_borrowed&&o->sound&&prefix->sound==o->sound&&o->sound->published==g->post_menu->sound&&o->sound->world_audio){
   size_t count=0;e=ssx3_world_audio_property_borrows(o->sound->world_audio,o->sound,g->property_caches,&count);
   if(e)return e;if(!count)return EBUSY;
   prefix->deferred_property_caches=g->property_caches;e=0;
  }
  if(e){static unsigned reports;if(reports++<8)fprintf(stderr,"CC370_CLOSE_FAILURE stage=property_caches error=%d world=%d sound_borrowed=%u records=%zu audio_borrows=%zu\n",e,g->world!=NULL,o->sound_borrowed,g->property_caches?g->property_caches->records:0,g->property_caches?g->property_caches->audio_borrows:0);return e;}
 }
 if(!g->course_archive&&*o->archive_ref){struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,
   .input.unmount={*o->archive_ref}};e=cc370_file_job(o,&q);if(e){static unsigned reports;if(reports++<32)fprintf(stderr,"CC370_CLOSE_FAILURE stage=archive error=%d world=%d sound_borrowed=%u\n",e,g->world!=NULL,o->sound_borrowed);}
  if(e&&*o->archive_ref)return e;if(e&&!o->cleanup_error)o->cleanup_error=e;}
 if(o->sound_borrowed&&prefix&&prefix->deferred_property_caches){if(prefix->deferred_sound_world||prefix->sound!=o->sound)return EBUSY;prefix->deferred_sound_world=1;o->sound_borrowed=0;}
 if(o->sound_borrowed){int committed=0;e=ssx3_native_sound_process_release_world_resource_attempt(o->sound,&committed);if(e){static unsigned reports;if(reports++<32)fprintf(stderr,"CC370_CLOSE_FAILURE stage=sound_world error=%d world=%d sound_borrowed=%u\n",e,g->world!=NULL,o->sound_borrowed);}
  if(committed){o->sound_borrowed=0;if(e&&!o->cleanup_error)o->cleanup_error=e;}else if(e)return e;}
 out->operation_error=o->error;out->cleanup_error=o->cleanup_error;out->completed=1;memset(o,0,sizeof *o);return out->cleanup_error;
}

int ssx3_gameplay_cc370_close_continue(struct ssx3_gameplay_cc370 *o,struct ssx3_grid_retirement_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_grid_retirement_outcome){0};int error=close_cc370(o,out);
 if(!out->completed&&o){out->operation_error=o->error;out->cleanup_error=o->cleanup_error;}return error;
}
int ssx3_gameplay_cc370_close(struct ssx3_gameplay_cc370 *o)
{
 struct ssx3_grid_retirement_outcome out={0};int error=ssx3_gameplay_cc370_close_continue(o,&out);return out.operation_error?out.operation_error:error;
}

/* CC990's serialized prefix. The outer worker must rendezvous with the
 * designated Source/file actors; this component never starts another worker. */
int ssx3_gameplay_cc990_prefix_begin(struct ssx3_gameplay_cc990_prefix *o,
 struct ssx3_native_gameplay_state *g,struct ssx3_gameplay_world *world,
 struct ssx3_scene_setting_world *settings,struct ssx3_native_sound_process *sound,
 struct ssx3_native_script_runtime *scripts,const uint32_t counts[3],const uint32_t sizes[3])
{
 if(!o||!g||!g->constructed||!g->published||!g->process||!g->process->frontend||
    !world||!settings||!sound||!scripts||!counts||!sizes)return EINVAL;
 struct ssx3_native_first_state_process *p=g->process->frontend;
 if(!p->game_loop||!p->services||!p->renderer||!p->files||!p->file_priority||!p->locale||!p->light_palette||
    !sound->published||!sound->world||sound->world!=p->shared_render_world||sound->services!=p->services||
    sound->callbacks!=g->process->callbacks||g->process->gameplay!=g)return ENODATA;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks)||!ssx3_native_file_is_designated_actor(p->files))return EPERM;
 if(o->game||g->loading_prefix||g->world||g->script_channels||g->debug_font||g->process_registry_owned||g->course_archive||
    g->stream_pause||g->occlusion||g->player_world||g->roster||g->wscript_queue||g->crowd2d||g->crowd3d||g->effect_groups||
    g->dynamic_objects||g->timer||world->constructing||world->render||sound->world->scene_spatial||
    p->light_palette->asset.opened||p->light_palette->source.bytes||p->light_palette->source.file||
    g->process->ai_paths.initialized||g->process->ai_paths.manager||g->process->ai_paths.replacing||g->process->ai_paths.retiring)return EBUSY;
 o->game=g;g->loading_prefix=o;o->world_storage=world;o->settings=settings;o->sound=sound;o->scripts=scripts;
 memcpy(o->counts,counts,sizeof o->counts);memcpy(o->sizes,sizes,sizeof o->sizes);o->stage=1;
 return 0;
}
int ssx3_gameplay_cc990_prefix_bind_worker(struct ssx3_gameplay_cc990_prefix *o,struct ssx3_native_execution_task *task)
{
 if(!o||!o->game||!task||!task->run||!o->game->process||!o->game->process->frontend||
    !o->game->process->frontend->game_loop||!o->game->process->frontend->game_loop->execution)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(o->game->process->callbacks))return EPERM;
 if(o->worker_task||o->stage!=1||o->closing)return EBUSY;
 struct ssx3_native_execution_manager *manager=o->game->process->frontend->game_loop->execution;
 if(ssx3_native_execution_manager_pending(manager))return EBUSY;
 o->worker_manager=manager;o->worker_task=task;return 0;
}
int ssx3_gameplay_cc990_prefix_join_worker(struct ssx3_gameplay_cc990_prefix *o)
{
 if(!o||!o->game||!o->worker_task||!o->worker_manager)return EINVAL;
 struct ssx3_native_game_process_context *p=o->game->process;
 if(!p||!p->frontend||!p->frontend->game_loop||!ssx3_process_callbacks_is_actor(p->callbacks))return EPERM;
 if(p->frontend->game_loop->execution!=o->worker_manager||
    ssx3_native_execution_manager_pending(o->worker_manager)==o->worker_task)return EBUSY;
 if(o->error)return o->error;
 if(o->worker_task->native_error)return o->worker_task->native_error;
 if(o->stage!=26||o->course.stage!=19||o->closing)return EBUSY;
 o->worker_task=NULL;o->worker_manager=NULL;return 0;
}
int ssx3_gameplay_prefix_is_worker(const struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->loading_prefix||g->loading_prefix->game!=g||!g->loading_prefix->worker_task||
    g->loading_prefix->closing||!g->process||!g->process->frontend||!g->process->frontend->game_loop)return 0;
 struct ssx3_native_execution_manager *m=g->loading_prefix->worker_manager;
 return m&&g->process->frontend->game_loop->execution==m&&
  ssx3_native_execution_manager_is_running_task(m,g->loading_prefix->worker_task);
}
static int cc990_prefix_fail(struct ssx3_gameplay_cc990_prefix *o,int error)
{if(error&&!o->error)o->error=error;return error;}
int ssx3_gameplay_cc990_prefix_step(struct ssx3_gameplay_cc990_prefix *o,int *ready)
{
 if(!o||!o->game||!ready||o->closing)return EINVAL;*ready=0;
 if(o->error)return o->error;
 struct ssx3_native_gameplay_state *g=o->game;struct ssx3_native_first_state_process *p=g->process->frontend;
 if(o->worker_task){if(!ssx3_gameplay_prefix_is_worker(g))return EPERM;}
 else if(!ssx3_process_callbacks_is_actor(g->process->callbacks)||!ssx3_native_file_is_designated_actor(p->files))return EPERM;
 int e=0,native=0,present=0;
 if(o->stage==1){ssx3_native_game_transition_begin(&p->game_loop->transition,13.2f);
  ssx3_native_game_transition_set_target(&p->game_loop->transition,43.5f,&p->game_loop->game_updates);o->stage=2;}
 if(o->stage==2){if(!ssx3_ui_locale_enter_gameplay(p->locale,p->files,p->file_priority,&native))return cc990_prefix_fail(o,native?native:EIO);o->stage=3;}
 if(o->stage==3){e=ssx3_renderer_texture_marks_reset(p->renderer);if(e)return cc990_prefix_fail(o,e);o->stage=4;}
 if(o->stage==4){g->field_9c=g->field_9d=0;o->stage=5;}
 if(o->stage==5){e=ssx3_native_gameplay_open_script_module(g,o->scripts);if(e)return cc990_prefix_fail(o,e);o->stage=6;}
 /* CCA4F publishes the real empty Nash +20 owner before kind0. */
 if(o->stage==6){e=ssx3_native_gameplay_construct_player_world(g);if(e)return cc990_prefix_fail(o,e);o->stage=7;}
 if(o->stage==7){e=ssx3_game_services_kind_access(p->services,0,&present);if(e)return cc990_prefix_fail(o,e);if(!present)return cc990_prefix_fail(o,ENODATA);o->stage=8;}
 if(o->stage==8){e=ssx3_native_gameplay_open_debug_font(g);if(e)return cc990_prefix_fail(o,e);o->stage=9;}
 if(o->stage==9){if(!ssx3_game_services_prepare_game_equipment(p->services,&native))return cc990_prefix_fail(o,native?native:EIO);o->stage=10;return 0;}
 if(o->stage==10){e=ssx3_native_gameplay_open_process_registry(g);if(e)return cc990_prefix_fail(o,e);o->stage=11;}
 if(o->stage==11){e=ssx3_native_gameplay_open_course_triggers(g);if(e)return cc990_prefix_fail(o,e);o->stage=12;}
 if(o->stage==12){e=ssx3_native_gameplay_open_stream_pause(g);if(e)return cc990_prefix_fail(o,e);o->stage=13;}
 if(o->stage==13){e=ssx3_native_gameplay_open_occlusion(g);if(e)return cc990_prefix_fail(o,e);o->stage=14;}
 if(o->stage==14){g->world=o->world_storage;o->world_owned=1;
  e=ssx3_gameplay_world_construct_parent(g->world,o->sound->world,p->files,*p->file_priority,o->counts,o->sizes,o->settings);if(e)return cc990_prefix_fail(o,e);
  if(o->live_pool_counts||o->live_pool_sizes){
   if(!o->live_pool_counts||!o->live_pool_sizes)return cc990_prefix_fail(o,EINVAL);
   g->world->parent.grid.process_pool_counts=o->live_pool_counts;
   g->world->parent.grid.process_pool_sizes=o->live_pool_sizes;
  }
  e=ssx3_native_grid_actor_bind_stream_clock(&g->world->parent.grid,g->process);if(e)return cc990_prefix_fail(o,e);o->stage=15;}
 if(o->stage==15){e=ssx3_gameplay_world_construct_lights_for_nash(g->world,o->settings,g->player_world);if(e)return cc990_prefix_fail(o,e);o->stage=16;}
 if(o->stage==16){e=ssx3_native_gameplay_open_wscript(g);if(e)return cc990_prefix_fail(o,e);o->stage=17;}
 if(o->stage==17){e=ssx3_native_gameplay_open_crowd2d_sound(g,o->sound);if(e)return cc990_prefix_fail(o,e);o->stage=18;}
 if(o->stage==18){e=ssx3_native_gameplay_open_crowd3d(g);if(e)return cc990_prefix_fail(o,e);o->stage=19;}
 if(o->stage==19){e=ssx3_native_gameplay_open_effect_groups(g);if(e)return cc990_prefix_fail(o,e);o->stage=20;}
 if(o->stage==20){e=ssx3_native_gameplay_open_dynamic_objects(g);if(e)return cc990_prefix_fail(o,e);o->stage=21;}
 if(o->stage==21){
  /* 1B5050's global palette precedes Timer and the archive wrapper. */
  o->palette_owned=1;
  if(!ssx3_scene_light_palette_file_open(p->light_palette,p->files,*p->file_priority))
   return cc990_prefix_fail(o,p->light_palette->source.result.native_error?p->light_palette->source.result.native_error:EIO);
  o->stage=22;}
 if(o->stage==22){e=ssx3_native_gameplay_open_timer(g);if(e)return cc990_prefix_fail(o,e);o->stage=23;}
 if(o->stage==23){g->course_archive=calloc(1,sizeof *g->course_archive);if(!g->course_archive)return cc990_prefix_fail(o,ENOMEM);o->stage=24;}
 if(o->stage==24){e=ssx3_gameplay_cc370_begin(&o->course,g,o->sound,o->scripts,NULL,0);if(e)return cc990_prefix_fail(o,e);o->stage=25;}
 if(o->stage==25){e=ssx3_gameplay_cc370_step(&o->course,ready);if(e)return cc990_prefix_fail(o,e);if(!*ready)return 0;o->stage=26;}
 if(o->stage==26){*ready=1;return 0;}
 return cc990_prefix_fail(o,EINVAL);
}
/* Retire CC990 children in CC650 order, retaining each native continuation.
 * Incomplete active frames still refuse; a real pending stream is cancelled
 * and joined before destroying any process service it can use. */
struct activation_marks_close {struct ssx3_renderer *renderer;int error;};
static void close_activation_marks(void *context)
{
 struct activation_marks_close *c=context;
 if(!ssx3_renderer_texture_cleanup_snapshot(c->renderer))
  c->error=c->renderer->native_error?c->renderer->native_error:EBUSY;
}
static void prefix_bucket_failure(struct ssx3_gameplay_cc990_prefix *o,const char *where,int error)
{
 static unsigned reports;if(reports++>=16)return;
 struct ssx3_native_gameplay_state *g=o->game;struct ssx3_game_effect_buckets *b=&g->process->effect_buckets;
 struct ssx3_game_effect_node *node=b->retiring;int32_t index=-1;
 for(int32_t i=0;i<b->count;i++){
  struct ssx3_game_effect_bucket *q=&b->buckets[i];
  for(struct ssx3_game_effect_node *n=q->active.next;n!=&q->active;n=n->next)if(n==node)index=i;
  for(struct ssx3_game_effect_node *n=q->pending.next;n!=&q->pending;n=n->next)if(n==node)index=i;
 }
 fprintf(stderr,"PREFIX_BUCKET_FAILURE where=%s error=%d stage=%u node=%p bucket=%d merging=%p merge_active=%u merge_bucket=%d\n",where,error,o->bucket_retirement_stage,(void *)node,index,(void *)b->merging,b->merge_active,b->merging_bucket);
 if(node&&ssx3_grid_actor_registry_admit(node)){
  const struct ssx3_grid_actor *a=(const void *)((const char *)node - offsetof(struct ssx3_grid_actor,registry_node));
  fprintf(stderr,"PREFIX_BUCKET_ACTOR class=%u kind=%u id=%u bucket=%u pending=%u object=%p\n",(unsigned)a->source_class,(unsigned)a->kind,a->source_id,(unsigned)a->bucket,a->pending,(void *)a->object);
 }
 if(g->actor_registry){struct ssx3_grid_actor_process *a=&g->actor_registry->actors;
  for(unsigned i=1;i<=8;i+=7){struct ssx3_grid_actor_bucket *q=&a->buckets[i];
   fprintf(stderr,"PREFIX_BUCKET_ACTORS bucket=%u active=%p pending=%p retiring=%p merge_next=%p merge_active=%u merge_running=%u danger=%u\n",i,(void *)q->active.first,(void *)q->pending.first,(void *)q->retiring,(void *)q->merge_next,q->merge_active,q->merge_running,a->danger_frame_borrowers);
  }
 }
 if(g->surface_effects){struct ssx3_surface_effect_manager *m=g->surface_effects;size_t objects=0;unsigned unrestored=0;
  for(unsigned i=0;i<15;i++){objects+=m->entries[i].object_count;if(m->entries[i].object_count&&!m->entries[i].snapshot_restored)++unrestored;}
  fprintf(stderr,"PREFIX_BUCKET_SURFACE node=%p borrowers=%zu objects=%zu unrestored=%u pending_add=%p pending_release=%p snapshot=%u retiring=%u\n",(void *)&m->node,m->actor_borrowers,objects,unrestored,(void *)m->pending_add,(void *)m->pending_release,m->snapshot_active,m->retiring);
 }
}
static int prefix_player_quiesce(struct ssx3_gameplay_cc990_prefix *o,struct ssx3_player *p)
{
 if(!o||!p)return EINVAL;
 struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_quiesce_gameplay_continue(p,&child);
 if(child.operation_error&&!o->error)o->error=child.operation_error;
 if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
 return child.completed?0:e?e:EBUSY;
}
static int close_prefix(struct ssx3_gameplay_cc990_prefix *o,struct ssx3_grid_retirement_outcome *out)
{
 if(!o)return EINVAL;if(!o->game){out->completed=1;return 0;}
 struct ssx3_native_gameplay_state *g=o->game;struct ssx3_native_first_state_process *p=g->process?g->process->frontend:NULL;
 if(!p||!g->process->callbacks||!p->files)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks)||!ssx3_native_file_is_designated_actor(p->files))return EPERM;
 if(o->worker_task&&(!o->worker_manager||!p->game_loop||p->game_loop->execution!=o->worker_manager))return EBUSY;
 if(o->worker_task&&ssx3_native_execution_manager_pending(o->worker_manager)==o->worker_task)return EBUSY;
 struct ssx3_game_effect_buckets *b=&g->process->effect_buckets;
 /* A merge already owned by this close is the only one it may resume. */
 if((b->merge_active||b->merging)&&!(o->close_stage==2&&o->registry_merging&&b->merging_bucket==1))return EBUSY;
 int e=0;
 if(g->loading_prefix!=o)return EINVAL;
 if(g->players&&g->players->domain_timing.owner){struct ssx3_sound_cancel_outcome child={0};
  if(g->players->frame.active)return EBUSY;
  e=ssx3_player_manager_domain_end90(g->players,g->players->domain_timing.owner,&child);
  if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
  if(!child.completed)return e?e:EBUSY;
 }
 if(g->roster){if(g->roster->error&&!o->error)o->error=g->roster->error;
  if(g->roster->cleanup_error&&!o->cleanup_error)o->cleanup_error=g->roster->cleanup_error;}
 /* Player observer leaves may run a real reset that calls WScript. The
  * upstream Script/worker must join those scopes before CC742. */
 if(!o->close_stage){
  if(g&&(g->replay_restore_active||g->state_service.module_snapshot_active))return EBUSY;
 if(ssx3_gameplay_pause_transition_retained(g))return EBUSY;
  if(g->state_two.active||g->state_three.stage||g->state_three_update.stage||g->state_service.state_four_stage||
     g->state_service.state_one_stage||g->state_service.state_one_update_stage||g->state_service.course_transition_stage||
     g->state_service.course_entry_stage||g->state_service.course_caller_stage)return EBUSY;
  o->closing=1;if(o->course.game)o->course.closing=1;o->close_stage=1;
 }
 if(o->close_stage==1){
  if(o->sound&&o->sound->published){struct ssx3_sound_cancel_outcome child={0};
   e=ssx3_sound_gameplay_events_cancel_continue(o->sound->published,&child);
   if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
   if(!child.completed)return e?e:EBUSY;
   e=ssx3_sound_finish_dispatch_cancel_continue(o->sound->published,&child);
   if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
   if(!child.completed)return e?e:EBUSY;
   e=ssx3_sound_finish_rank_speech_cancel_continue(o->sound->published,&child);
   if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
   if(!child.completed)return e?e:EBUSY;
   e=ssx3_sound_gameplay_pending_music_abort_continue(o->sound->published,&child);
   if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
   if(!child.completed)return e?e:EBUSY;
  }
  if(o->course.game&&g->world&&g->world->parent.grid.world.stream_request){
   e=ssx3_grid_world_stream_cancel(&g->world->parent.grid.world);if(e)return e;
  }
  if(g->activation.stage){e=ssx3_native_gameplay_abort_activation(g);if(e&&g->activation.stage)return e;if(e&&!o->cleanup_error)o->cleanup_error=e;}
  if(o->early_stage==0){
   if(g->post_menu){e=ssx3_gameplay_post_menu_retire_ui(g->post_menu);if(e)return e;}
   o->early_stage=1;
  }
  if(o->early_stage==1){
   unsigned loans=0;struct ssx3_player_manager *m=g->players;
   if(m){
    if(m->course_reset_stage||m->transition_reset_stage){
     struct ssx3_sound_cancel_outcome child={0};e=ssx3_player_manager_cancel_course_reset_continue(m,&child);
     if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
     if(!child.completed)return e?e:EBUSY;
    }
    if(m->phase_construct.kind||m->phase_rebuild_stage||m->phase_append_stage){struct ssx3_sound_cancel_outcome child={0};e=m->phase_rebuild_owner==o?ssx3_player_manager_cancel_phase_construction_owned_continue(m,o,&child):ssx3_player_manager_cancel_phase_construction_continue(m,&child);
     if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
     if(!child.completed)return e?e:EBUSY;}
    if(m->sound_start_borrowers||m->phase_retire_kind||m->phase_rebuild_stage||m->phase_append_stage||
       m->state3_prefix_stage||m->state3_preframe.stage||m->state3_input.stage||m->state3_control.stage||
       m->state3_animation.stage||m->state3_pose_frame.stage||m->state3_course_progress.stage||
       m->state3_effect_frame.stage||m->state3_post_effects.stage||m->state3_wake_frame.stage||m->state3_spark_frame.stage||m->mission_construct.stage||m->frame.active||m->state3_physics_effects.active||m->state3_through_physics_effects.stage){
     static unsigned reports;if(reports++<8)fprintf(stderr,"PLAYER_RETIRE_MANAGER_BUSY sound=%u retire=%u rebuild=%u append=%u prefix=%u pre=%u input=%u control=%u animation=%u pose=%u course=%u effects=%u post=%u wake=%u spark=%u mission=%u frame=%u physics=%u through=%u\n",
      m->sound_start_borrowers,m->phase_retire_kind,m->phase_rebuild_stage,m->phase_append_stage,m->state3_prefix_stage,m->state3_preframe.stage,m->state3_input.stage,m->state3_control.stage,m->state3_animation.stage,m->state3_pose_frame.stage,m->state3_course_progress.stage,m->state3_effect_frame.stage,m->state3_post_effects.stage,m->state3_wake_frame.stage,m->state3_spark_frame.stage,m->mission_construct.stage,m->frame.active,m->state3_physics_effects.active,m->state3_through_physics_effects.stage);
     return EBUSY;
    }
    for(unsigned i=0;i<2;i++)if(m->owned_humans[i]){struct ssx3_player *v=&m->owned_humans[i]->player;
     loans+=(unsigned)ssx3_player_gameplay_loan(v);}
    for(unsigned i=0;i<5;i++){
     if(m->owned_computers[i]){struct ssx3_player *v=ssx3_player_computer_player(m->owned_computers[i]);
      loans+=(unsigned)ssx3_player_gameplay_loan(v);}
     if(m->owned_computer_actors[i]){struct ssx3_player *v=ssx3_player_computer_player(m->owned_computer_actors[i]);
      loans+=(unsigned)ssx3_player_gameplay_loan(v);}
    }
    if(m->mission_riders[0]){struct ssx3_player *v=ssx3_player_mission_player(m->mission_riders[0]);
     loans+=(unsigned)ssx3_player_gameplay_loan(v);}
   }
   if(loans!=g->player_borrowers){static unsigned reports;if(reports++<8)fprintf(stderr,"PLAYER_RETIRE_LOANS owned=%u borrowers=%u\n",loans,g->player_borrowers);return EBUSY;}
   if(m){
    for(unsigned i=0;i<2;i++)if(m->owned_humans[i]){e=prefix_player_quiesce(o,&m->owned_humans[i]->player);if(e)return e;}
    for(unsigned i=0;i<5;i++){
     if(m->owned_computers[i]){e=prefix_player_quiesce(o,ssx3_player_computer_player(m->owned_computers[i]));if(e)return e;}
     if(m->owned_computer_actors[i]){e=prefix_player_quiesce(o,ssx3_player_computer_player(m->owned_computer_actors[i]));if(e)return e;}
    }
    if(m->mission_riders[0]){e=prefix_player_quiesce(o,ssx3_player_mission_player(m->mission_riders[0]));if(e)return e;}
   }
   g->retirement_quiesced=1;o->early_stage=2;
  }
  if(o->early_stage==2){e=ssx3_native_gameplay_close_surfaces(g);if(e)return e;o->early_stage=3;}
  if(o->early_stage==3){e=ssx3_native_gameplay_close_sky(g);if(e)return e;o->early_stage=4;}
  if(o->early_stage==4){e=ssx3_native_gameplay_close_fog(g);if(e)return e;o->early_stage=5;}
  if(o->early_stage==5){e=ssx3_native_gameplay_close_lens(g);if(e&&g->lens)return e;if(e&&!o->cleanup_error)o->cleanup_error=e;o->early_stage=6;}
  if(o->early_stage==6){
   if(g->world&&g->world->parent.grid.world.track_pending)return EBUSY;
   e=ssx3_ai_paths_begin_retire(&g->process->ai_paths);if(e)return e;o->early_stage=7;
  }
  if(o->early_stage==7){e=ssx3_native_gameplay_stop_player_world(g);if(e)return e;o->early_stage=8;}
  if(g->post_menu){e=ssx3_gameplay_post_menu_retire_ui(g->post_menu);if(e)return e;}
  if(g->menu){e=ssx3_native_gameplay_close_menu_sys(g);if(e)return e;}
  if(g->roster&&g->roster->course)g->roster->closing=1;
  o->close_stage=2;
 }
 if(o->close_stage==2){
  if((g->crowd2d&&g->crowd2d->snapshot_active)||ssx3_grid_crowd3d_snapshot_active(g->crowd3d)||ssx3_grid_effect_groups_snapshot_active(g->effect_groups))return EBUSY;
  if(!(o->borrowers_retired&1u)){if(g->crowd2d&&g->crowd2d->initialized){e=ssx3_grid_crowd2d_snapshot_clear(g->crowd2d);if(e)return e;}o->borrowers_retired|=1u;}
  if(!(o->borrowers_retired&2u)){if(g->crowd3d){e=ssx3_grid_crowd3d_snapshot_abort(g->crowd3d);if(e&&!o->cleanup_error)o->cleanup_error=e;}o->borrowers_retired|=2u;}
  if(!(o->borrowers_retired&4u)){if(g->effect_groups){e=ssx3_grid_effect_groups_snapshot_abort(g->effect_groups);if(e&&!o->cleanup_error)o->cleanup_error=e;}o->borrowers_retired|=4u;}
  if(g->surface_effects){int ready=0;e=ssx3_surface_effect_snapshot_retire_members(g->surface_effects,&o->surface_retire_cursor,&ready);
   if(e)return e;if(!ready)return EBUSY;}
  if(g->process_registry_owned){
   if(g->actor_registry&&g->actor_registry->queue_bound){
    struct ssx3_grid_actor_change_queue *q=&g->actor_registry->changes;
    if(!g->retirement_quiesced||!g->players||q->focus!=g->players->focus)return EBUSY;
    if(q->focus->state){
     size_t dynamic=0;for(uint32_t i=0;i<q->focus->state;i++)if((uint8_t)q->objects[i]->draw.lighting_subject.handle==0x80u)++dynamic;
     fprintf(stderr,"MODULE_RETIRE_QUERY_RELEASE count=%u dynamic=%zu\n",q->focus->state,dynamic);
     ssx3_grid_actor_change_reset(q);
    }
   }
   if(!o->bucket_retirement_stage){
    struct ssx3_sound_cancel_outcome child={0};e=ssx3_game_effect_bucket_merge_continue(b,1,&child);
    if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
    if(e||!child.completed){if(!b->actor_owner[1]){if(b->merge_active&&b->merging_bucket==1)o->registry_merging=1;prefix_bucket_failure(o,"merge",e?e:EBUSY);return e?e:EBUSY;}
     if(e&&e!=EBUSY&&e!=EAGAIN&&!b->first_error)b->first_error=e;}
    o->registry_merging=0;o->bucket_retirement_stage=1;
   }
   if(o->bucket_retirement_stage==1){
    e=ssx3_game_effect_buckets_retire_nodes(b);
    if(b->retire_operation_error&&!o->error)o->error=b->retire_operation_error;
    if(b->retire_cleanup_error&&!o->cleanup_error)o->cleanup_error=b->retire_cleanup_error;
    if(e){
     int live=b->retiring!=NULL||b->merging!=NULL;
     for(int32_t i=0;i<b->count;i++)if(b->buckets[i].active.next!=&b->buckets[i].active||b->buckets[i].pending.next!=&b->buckets[i].pending)live=1;
     if(live){prefix_bucket_failure(o,"retire",e);return e;}
     if(!o->cleanup_error)o->cleanup_error=e;
    }
    o->bucket_retirement_stage=2;
   }
  }
  if(g->post_menu){struct ssx3_gameplay_post_menu *post=g->post_menu;
   struct ssx3_grid_retirement_outcome child={0};e=ssx3_gameplay_post_menu_retire_continue(post,&child);
   if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
   if(post->retire_stage<SSX3_POST_MENU_CHILDREN_RETIRED){prefix_bucket_failure(o,"post",e?e:EBUSY);return e?e:EBUSY;}
  }
  if(g->actor_registry){struct ssx3_sound_cancel_outcome child={0};e=ssx3_native_gameplay_close_actor_registry_continue(g,&child);
   if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
   if(!child.completed){if(b->merge_active&&b->merging_bucket==1)o->registry_merging=1;prefix_bucket_failure(o,"actor_registry",e?e:EBUSY);return e?e:EBUSY;}
   if(e&&!child.operation_error&&!child.cleanup_error&&!o->cleanup_error)o->cleanup_error=e;}
  if(g->process_registry_owned){e=ssx3_native_gameplay_close_process_registry(g);
   if(e&&g->process_registry_owned){if(b->merge_active&&b->merging_bucket==1)o->registry_merging=1;return e;}
   if(e&&!o->cleanup_error)o->cleanup_error=e;}
  o->registry_merging=0;o->close_stage=3;
 }
 if(o->close_stage==3){e=ssx3_native_gameplay_close_wscript(g);if(e)return e;o->close_stage=4;}
 if(o->close_stage==4){e=ssx3_native_gameplay_close_crowd2d(g);if(e)return e;o->close_stage=5;}
 if(o->close_stage==5){e=ssx3_native_gameplay_close_crowd3d(g);if(e)return e;o->close_stage=6;}
 if(o->close_stage==6){e=ssx3_native_gameplay_close_effect_groups(g);if(e)return e;o->close_stage=7;}
 if(o->close_stage==7){struct ssx3_sound_cancel_outcome child={0};e=ssx3_native_gameplay_close_course_input_continue(g,&child);
  if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
  if(!child.completed)return e?e:EBUSY;o->close_stage=8;}
 if(o->close_stage==8){e=ssx3_native_gameplay_close_dynamic_objects(g);if(e)return e;o->close_stage=9;}
 if(o->close_stage==9){e=ssx3_native_gameplay_close_course_triggers(g);if(e)return e;o->close_stage=10;}
 if(o->close_stage==10){
  if(g->menu)e=ssx3_native_gameplay_close_menu_component(g);
  else e=ssx3_native_gameplay_close_views(g);
  if(e)return e;o->close_stage=11;
 }
 if(o->close_stage==11){
  if(g->roster){struct ssx3_gameplay_cc990_roster *r=g->roster;
   e=ssx3_gameplay_cc990_roster_retire_children(r);
   if(r->error&&!o->error)o->error=r->error;if(r->cleanup_error&&!o->cleanup_error)o->cleanup_error=r->cleanup_error;
   if(!r->children_retired)return e?e:EBUSY;
   if(e&&!o->cleanup_error)o->cleanup_error=e;
  }else {e=ssx3_native_gameplay_close_players(g);if(e)return e;
   e=ssx3_native_gameplay_close_replay(g);if(e)return e;}
  o->close_stage=12;
 }
 if(o->close_stage==12){e=ssx3_native_gameplay_close_stream_pause(g);if(e)return e;o->close_stage=13;}
 if(o->close_stage==13){
  if(o->course.game){struct ssx3_grid_retirement_outcome child={0};e=ssx3_gameplay_cc370_close_continue(&o->course,&child);
   if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
   if(!child.completed)return e?e:EBUSY;}
  else if(o->world_owned&&g->world){struct ssx3_grid_retirement_outcome child={0};e=ssx3_gameplay_world_close_continue(g->world,&child);
   if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
   if(!child.completed)return e?e:EBUSY;g->world=NULL;}
  o->world_owned=0;o->close_stage=14;
 }
 if(o->close_stage==14){
  e=ssx3_ai_paths_close(&g->process->ai_paths);if(e)return e;
  if(g->roster){e=ssx3_gameplay_cc990_roster_release_effects(g->roster);if(e)return e;}
  o->close_stage=15;
 }
 if(o->close_stage==15){e=ssx3_native_gameplay_close_occlusion(g);if(e)return e;o->close_stage=16;}
 if(o->close_stage==16){
  if(g->course_archive){
   if(g->course_archive->provider){struct ssx3_gameplay_cc370 temp={.files=p->files,.archive_ref=&g->course_archive->provider};
    struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={g->course_archive->provider}};
    e=cc370_file_job(&temp,&q);if(g->course_archive->provider)return e?e:EBUSY;if(e&&!o->cleanup_error)o->cleanup_error=e;
   }
   free(g->course_archive);g->course_archive=NULL;
  }o->close_stage=17;
 }
 if(o->close_stage==17){e=ssx3_native_gameplay_close_timer(g);if(e)return e;o->close_stage=18;}
 if(o->close_stage==18){e=ssx3_native_gameplay_close_debug_font(g);if(e)return e;o->close_stage=19;}
 if(o->close_stage==19){e=ssx3_native_gameplay_destroy_player_world(g);if(e)return e;
  e=ssx3_native_gameplay_close_menu_texture(g);if(e)return e;o->close_stage=20;}
 if(o->close_stage==20&&g->activation_texture_marks){
  struct activation_marks_close call={.renderer=p->renderer};int native=0;
  if(!ssx3_renderer_source_call(p->renderer,close_activation_marks,&call,&native))return native?native:EIO;
  if(call.error)return call.error;g->activation_texture_marks=0;
 }
 if(o->close_stage==20){
  if(o->palette_owned){if(!ssx3_scene_light_palette_file_close(p->light_palette,p->files))
   return p->light_palette->source.result.native_error?p->light_palette->source.result.native_error:EBUSY;o->palette_owned=0;}
  if(g->module_stop_active){e=ssx3_native_gameplay_unpublish_runtime(g);if(e)return e;}
  o->close_stage=21;
 }
 if(o->close_stage==21){
  if(g->post_menu){struct ssx3_grid_retirement_outcome child={0};e=ssx3_gameplay_post_menu_retire_continue(g->post_menu,&child);
   if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
   if(!child.completed)return e?e:EBUSY;}
  if(g->roster){e=ssx3_gameplay_cc990_roster_retire_effects(g->roster);if(g->roster)return e?e:EBUSY;if(e&&!o->cleanup_error)o->cleanup_error=e;}
  o->close_stage=22;
 }
 if(o->close_stage==22){
  if(o->deferred_property_caches){if(g->property_caches!=o->deferred_property_caches)return EINVAL;
   e=ssx3_native_gameplay_close_property_caches(g);if(e)return e;o->deferred_property_caches=NULL;}
  if(o->deferred_sound_world){int committed=0;e=ssx3_native_sound_process_release_world_resource_attempt(o->sound,&committed);
   if(committed)o->deferred_sound_world=0;if(e){if(!committed)return e;if(!o->cleanup_error)o->cleanup_error=e;}}
  struct ssx3_script_close_outcome closed={0};e=ssx3_native_gameplay_close_script_channels_continue(g,&closed);
  if(closed.operation_error&&!o->error)o->error=closed.operation_error;
  if(closed.cleanup_error&&!o->cleanup_error)o->cleanup_error=closed.cleanup_error;
  if(!closed.completed)return e?e:EBUSY;o->close_stage=23;}
 out->operation_error=o->error;out->cleanup_error=o->cleanup_error;out->completed=1;g->loading_prefix=NULL;memset(o,0,sizeof *o);return out->cleanup_error;
}
int ssx3_gameplay_cc990_prefix_close_continue(struct ssx3_gameplay_cc990_prefix *o,struct ssx3_grid_retirement_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_grid_retirement_outcome){0};int error=close_prefix(o,out);
 if(!out->completed&&o){out->operation_error=o->error;out->cleanup_error=o->cleanup_error;}return error;
}
int ssx3_gameplay_cc990_prefix_close(struct ssx3_gameplay_cc990_prefix *o)
{
 struct ssx3_grid_retirement_outcome out={0};return ssx3_gameplay_cc990_prefix_close_continue(o,&out);
}

/* CCC84..CCD60. The original +2C effect owner writes the renderer-global
 * selectors. Admission rejects an existing effect owner: overwriting those
 * IDs would lose its real texture lifetimes, including a prior Fog capture.
 * FE-to-gameplay admission remains separate. The enclosing real loader task
 * can own this continuation through the completed normal-input roster. */
int ssx3_gameplay_cc990_roster_begin(struct ssx3_gameplay_cc990_roster *o,
 struct ssx3_gameplay_cc370 *course,const struct ssx3_player_reset_services *reset,
 const struct ssx3_player_lifecycle_inputs *parents,struct ssx3_native_game_action_owner *actions,
 struct ssx3_animation_runtime *animation,const int *priority)
{
 if(!o||!course||!reset||!parents||!actions||!animation||!priority)return EINVAL;
 struct ssx3_native_gameplay_state *g=course->game;
 if(!g||!g->process||!g->process->callbacks||!course->files)return EINVAL;
 if(g->loading_prefix&&g->loading_prefix->worker_task){
  if(!ssx3_gameplay_prefix_is_worker(g))return EPERM;
 }else if(!ssx3_process_callbacks_is_actor(g->process->callbacks)||!ssx3_native_file_is_designated_actor(course->files))return EPERM;
 if(o->game||course->roster)return EBUSY;
 if(!g||course->closing||course->stage!=19||course->error||!g->world||g->world->cc370_owner!=course||
    !g->process||!g->process->frontend||!g->process->frontend->game_loop||
    !g->world->render||!g->world->render->renderer||!g->world->render->renderer->owner||
    g->world->render->renderer->owner->world!=g->world->render||
    !course->files||parents->gameplay!=g||reset->module!=g||!g->wscript_queue||
    reset->scripts!=g->wscript_queue||!g->wscript_queue->frame_constructed)return EINVAL;
 if(g->process->game_mode.replay_active)return ENOTSUP;
 if(g->roster||g->players||g->replay||g->course_input)return EBUSY;
 if(!g->process->ai_paths.initialized||g->process->ai_paths.replacing)return ENODATA;
 struct ssx3_renderer *r=g->world->render->renderer;
 if(!r->effect_assets)return ENODATA;
 if(r->owner->effect_frontend||r->owner->effect_gameplay)return EBUSY;
 for(unsigned i=0;i<SSX3_EFFECT_ASSET_COUNT;i++)if(r->effect_assets->selectors[i]!=-1)return EBUSY;
 o->course=course;o->game=g;o->parents=parents;o->actions=actions;o->animation=animation;
 o->reset=*reset;o->reset.players=NULL;o->renderer=r;o->files=course->files;o->priority=priority;
 course->roster=o;g->roster=o;o->stage=1;return 0;
}
static int cc990_roster_fail(struct ssx3_gameplay_cc990_roster *o,int e)
{o->error=e?e:EIO;return o->error;}
struct roster_source_call {struct ssx3_gameplay_cc990_roster *roster;int error;void (*operation)(void *);unsigned entered;};
static void roster_effects_claim(void *context)
{
 struct roster_source_call *c=context;struct ssx3_gameplay_cc990_roster *o=c->roster;
 if(o->renderer->owner->effect_frontend||o->renderer->owner->effect_gameplay){c->error=EBUSY;return;}
 o->renderer->owner->effect_gameplay=o;o->effects_owned=1;
}
static void roster_random_seed(void *context)
{
 struct roster_source_call *c=context;struct ssx3_gameplay_cc990_roster *o=c->roster;
 ssx3_game_mode_random_seed(&o->game->process->game_mode,ssx3_game_random_next(&o->renderer->owner->world->random));
}
static void roster_track_manager_attach(void *context)
{
 struct roster_source_call *c=context;struct ssx3_native_gameplay_state *g=c->roster->game;
 c->error=ssx3_grid_world_attach_track_manager(&g->world->parent.grid.world,g->players);
}
static void roster_source_dispatch(void *context)
{struct roster_source_call *c=context;c->entered=1;c->operation(c);}
static int roster_source_status(struct ssx3_gameplay_cc990_roster *o,void (*operation)(void *),unsigned *entered)
{
 struct roster_source_call c={.roster=o,.operation=operation};int native=0;
 int delivered=ssx3_renderer_source_call(o->renderer,roster_source_dispatch,&c,&native);
 if(entered)*entered=c.entered;if(!delivered)return native?native:EIO;return c.error;
}
static int roster_source(struct ssx3_gameplay_cc990_roster *o,void (*operation)(void *))
{return roster_source_status(o,operation,NULL);}
static int roster_wait(int error)
{return error==EBUSY||error==EAGAIN;}
static void roster_playback_rebuild(void *context)
{
 struct roster_source_call *c=context;struct ssx3_native_gameplay_state *g=c->roster->game;
 int retained=0;struct ssx3_sound_cancel_outcome child={0};c->error=ssx3_player_manager_rebuild_computers_owned_continue(g->players,g->process->frontend->services,c->roster,&retained,&child);
 c->roster->rebuild_pending=child.pending;if(child.operation_error&&!c->roster->error)c->roster->error=child.operation_error;
 if(child.cleanup_error&&!c->roster->cleanup_error)c->roster->cleanup_error=child.cleanup_error;
 if(!c->error&&!child.completed)c->error=EBUSY;
}
static int roster_rebuild_attempt(struct ssx3_gameplay_cc990_roster *o)
{
 struct roster_source_call c={.roster=o,.operation=roster_playback_rebuild};int native=0;o->rebuild_pending=0;
 if(!ssx3_renderer_source_call(o->renderer,roster_source_dispatch,&c,&native)){int e=native?native:EIO;o->rebuild_pending=0;if(c.entered&&!o->cleanup_error)o->cleanup_error=e;return e;}
 return c.error;
}
static void roster_playback_select_event(void *context)
{
 struct roster_source_call *c=context;struct ssx3_native_gameplay_state *g=c->roster->game;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 c->error=ssx3_game_services_player_state_borrow(g->process->frontend->services,&characters,&data);if(c->error)return;
 int retained=0;struct ssx3_sound_cancel_outcome child={0};c->entered=2;c->error=ssx3_game_mode_select_event_owned_continue(&g->process->game_mode,g->process->game_mode.selection.event,g->players,g->process->frontend->services,characters,data,c->roster,&retained,&child);
 c->roster->mode_start_owned=retained;if(!c->error)c->error=child.operation_error?child.operation_error:child.cleanup_error;
}
static void roster_mode_start_abort(void *context)
{
 struct roster_source_call *c=context;struct ssx3_sound_cancel_outcome child={0};
 c->error=ssx3_game_mode_start_selected_owned_abort_continue(&c->roster->game->process->game_mode,c->roster,&child);
 if(child.operation_error&&!c->roster->error)c->roster->error=child.operation_error;if(child.cleanup_error&&!c->roster->cleanup_error)c->roster->cleanup_error=child.cleanup_error;
 if(child.completed)c->roster->mode_start_owned=0;else if(!c->error)c->error=EBUSY;
}
static void roster_playback_admit(void *context)
{
 struct roster_source_call *c=context;struct ssx3_gameplay_cc990_roster *o=c->roster;
 if(o->playback_stream_held){o->playback=1;return;}
 c->error=ssx3_game_services_gameplay_playback(o->game->process->frontend->services,&o->playback);if(c->error||!o->playback)return;
 c->error=ssx3_game_services_state_buffer_view(o->game->process->frontend->services,o,&o->playback_bytes,&o->playback_size);if(!c->error)o->playback_stream_held=1;
}
static void roster_playback_participants(void *context)
{
 struct roster_source_call *c=context;struct ssx3_gameplay_cc990_roster *o=c->roster;
 if(!o->playback_stream_held||!o->playback_bytes){c->error=ENODATA;return;}struct ssx3_replay_file_header header;
 c->error=ssx3_native_replay_file_peek(o->playback_bytes,o->playback_size,&header);if(c->error)return;
 if(header.humans<1||header.humans>2||header.humans!=o->game->players->human_count){c->error=EILSEQ;return;}
 o->playback_humans=header.humans;memcpy(o->playback_participants,header.participants,sizeof o->playback_participants);
 o->game->players->source_20=header.participants[0];o->game->players->source_24=header.participants[1];
}
static void roster_playback_append(void *context)
{
 struct roster_source_call *c=context;struct ssx3_native_gameplay_state *g=c->roster->game;
 struct ssx3_game_mode_selection *mode=&g->process->game_mode.selection;int32_t category=mode->category,event=mode->event;
 if(category==4||(category==5&&event!=4)||(category==6&&event!=5)||g->players->computer_count)return;
 c->error=ssx3_player_manager_append_actors(g->players,g->process->frontend->services,category?2:0);
 if(!c->error)g->players->state_flag_8c=0;
}
static void roster_playback_publish(void *context)
{
 struct roster_source_call *c=context;struct ssx3_gameplay_cc990_roster *o=c->roster;int accepted=0;
 c->error=ssx3_native_replay_file_publish(o->game->replay,o->game,o->playback_bytes,o->playback_size,&accepted);
 if(!c->error&&!accepted)c->error=EIO;
}
static void roster_playback_release(void *context)
{
 struct roster_source_call *c=context;struct ssx3_gameplay_cc990_roster *o=c->roster;
 if(!o->playback_stream_held)return;
 c->error=ssx3_game_services_replay_file_release(o->game->process->frontend->services,o);
 if(!c->error){o->playback_stream_held=0;o->playback_bytes=NULL;o->playback_size=0;}
}
int ssx3_gameplay_cc990_roster_step(struct ssx3_gameplay_cc990_roster *o,int *ready)
{
 if(!o||!ready||!o->game||!o->game->process||!o->game->process->callbacks||!o->files)return EINVAL;
 if(o->game->loading_prefix&&o->game->loading_prefix->worker_task){
  if(!ssx3_gameplay_prefix_is_worker(o->game))return EPERM;
 }else if(!ssx3_process_callbacks_is_actor(o->game->process->callbacks)||!ssx3_native_file_is_designated_actor(o->files))return EPERM;
 *ready=0;
 if(!o->course||o->course->roster!=o)return EINVAL;
 if(o->error)return o->error;if(o->closing)return ECANCELED;
 struct ssx3_native_gameplay_state *g=o->game;int e=0,present=0;
 if(g->process->game_mode.replay_active)return cc990_roster_fail(o,ENOTSUP);
 if(o->stage==1){e=ssx3_native_gameplay_open_replay(g);if(e)return cc990_roster_fail(o,e);o->stage=2;}
 if(o->stage==2){
  e=roster_source(o,roster_effects_claim);if(e)return cc990_roster_fail(o,e);
  if(!ssx3_native_effect_assets_load(o->renderer,o->files,*o->priority,0,&o->effects))
   return cc990_roster_fail(o,o->effects.file.native_error?o->effects.file.native_error:
    o->effects.texture.service.native_error?o->effects.texture.service.native_error:EIO);
  o->stage=3;
 }
 if(o->stage==3){
  e=ssx3_game_services_kind_access(g->process->frontend->services,7,&present);if(e)return cc990_roster_fail(o,e);
  /* CCCE6 obtains 202C60's renderer stream and seeds the separate 33A608
   * mode stream only for non-playback. */
  e=roster_source(o,roster_random_seed);if(e)return cc990_roster_fail(o,e);
  o->stage=4;
 }
 if(o->stage==4){e=ssx3_native_gameplay_open_players(g);if(e)return cc990_roster_fail(o,e);
  o->reset.players=g->players;o->stage=5;}
 if(o->stage==5){e=roster_source(o,roster_track_manager_attach);
  if(e)return cc990_roster_fail(o,e);o->stage=51;}
 if(o->stage==51){e=ssx3_player_manager_begin_populated(g->players,&o->reset,o->parents,
    o->actions,o->animation,o->files,o->priority);if(e)return cc990_roster_fail(o,e);o->stage=6;}
 if(o->stage==6){int loaded=0;e=ssx3_player_manager_step_populated(g->players,&loaded);
  if(e)return cc990_roster_fail(o,e);if(!loaded)return 0;o->stage=7;}
 if(o->stage==7){struct ssx3_native_game_loop *loop=g->process->frontend->game_loop;
  ssx3_native_game_transition_set_target(&loop->transition,55.0f,&loop->game_updates);o->stage=8;}
 if(o->stage==8){e=ssx3_native_gameplay_open_course_input(g);if(e)return cc990_roster_fail(o,e);o->stage=9;}
 if(o->stage==9){e=ssx3_native_gameplay_initialize_replay_recording(g);if(e)return cc990_roster_fail(o,e);o->stage=90;}
 if(o->stage==90){
  e=roster_source(o,roster_playback_admit);if(e){if(roster_wait(e))return 0;return cc990_roster_fail(o,e);}
  o->stage=o->playback?91:10;
 }
 if(o->stage==91){o->initial_phase_started=1;e=roster_rebuild_attempt(o);
  if(e){if(o->rebuild_pending&&!o->error&&!o->cleanup_error)return 0;if(o->cleanup_error&&!o->error)return e;return cc990_roster_fail(o,e);}o->stage=92;}
 if(o->stage==92){unsigned entered=0;e=roster_source_status(o,roster_playback_select_event,&entered);
  if(e){if(roster_wait(e)&&entered<2)return 0;return cc990_roster_fail(o,e);}o->stage=93;}
 if(o->stage==93){e=roster_source(o,roster_playback_participants);if(e){if(roster_wait(e))return 0;return cc990_roster_fail(o,e);}o->stage=94;}
 if(o->stage==94){e=roster_source(o,roster_playback_append);
  if(e){if(roster_wait(e)&&!g->players->phase_construct.failure)return 0;return cc990_roster_fail(o,e);}o->stage=95;}
 if(o->stage==95){int loaded=0;e=ssx3_player_manager_players_loaded(g->players,&loaded);if(e)return cc990_roster_fail(o,e);
  if(!loaded){e=ssx3_player_manager_load_first_pending(g->players);if(e){int healthy=1;
    for(int32_t i=0;i<g->players->player_count;i++){struct ssx3_player *player=g->players->players[i];if(!player||player->load_error||player->reset.failure){healthy=0;break;}}
    if(roster_wait(e)&&healthy)return 0;return cc990_roster_fail(o,e);}return 0;}o->stage=96;}
 if(o->stage==96){unsigned entered=0;e=roster_source_status(o,roster_playback_publish,&entered);
  if(e){if((!entered&&roster_wait(e))||ssx3_native_replay_file_publish_pending(g->replay,e))return 0;return cc990_roster_fail(o,e);}o->stage=97;}
 if(o->stage==97){e=roster_source(o,roster_playback_release);if(e){if(roster_wait(e))return 0;return cc990_roster_fail(o,e);}o->stage=10;}
 if(o->stage==10){*ready=1;return 0;}
 return cc990_roster_fail(o,EINVAL);
}
/* Called on the actual serialized loader actor. EBUSY retains the operation
 * and its real asynchronous Human resources for the caller to pump/retry. */
int ssx3_gameplay_cc990_roster_retire_children(struct ssx3_gameplay_cc990_roster *o)
{
 if(!o)return EINVAL;if(!o->game)return 0;
 if(!o->game->process||!o->game->process->callbacks||!o->files)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(o->game->process->callbacks)||!ssx3_native_file_is_designated_actor(o->files))return EPERM;
 if(o->children_retired)return 0;
 if((o->game->post_menu&&o->game->post_menu->retire_stage<SSX3_POST_MENU_CHILDREN_RETIRED)||!ssx3_native_gameplay_menu_children_retired(o->game))return EBUSY;
 o->closing=1;
 struct ssx3_native_gameplay_state *g=o->game;int e;
 if(g->players&&g->players->domain_timing.owner){struct ssx3_sound_cancel_outcome child={0};
  if(g->players->frame.active)e=ssx3_player_manager_frame_abort_continue(g->players,&child);
  else e=ssx3_player_manager_domain_end90(g->players,g->players->domain_timing.owner,&child);
  if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
  if(!child.completed)return e?e:EBUSY;
 }
 if(o->mode_start_owned){e=roster_source(o,roster_mode_start_abort);if(e)return e;}
 if(o->parents&&o->parents->sound){struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_sound_gameplay_pending_music_abort_continue(o->parents->sound,&child);
  if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
  if(!child.completed)return e?e:EBUSY;
 }
 if(g->course_input){struct ssx3_sound_cancel_outcome child={0};e=ssx3_native_gameplay_close_course_input_continue(g,&child);
  if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
  if(!child.completed)return e?e:EBUSY;}
 if(g->players){struct ssx3_player_manager *m=g->players;
  if(m->populated_init.stage||m->cancellations.populated.active){struct ssx3_sound_cancel_outcome child={0};
   e=ssx3_player_manager_cancel_populated_continue(m,&child);
   if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
   if(!child.completed)return e?e:EBUSY;}
  if(m->phase_construct.kind||m->phase_rebuild_stage||m->phase_append_stage||m->cancellations.construction.active){struct ssx3_sound_cancel_outcome child={0};
   e=m->phase_rebuild_owner==o?ssx3_player_manager_cancel_phase_construction_owned_continue(m,o,&child):ssx3_player_manager_cancel_phase_construction_continue(m,&child);
   if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
   if(!child.completed)return e?e:EBUSY;}
  if(o->initial_phase_started){struct ssx3_sound_cancel_outcome child={0};
   e=ssx3_player_manager_shutdown_roster_continue(m,g->process->frontend->services,o->files,&child);
   if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
   if(!child.completed)return e?e:EBUSY;
   o->initial_phase_started=0;
  }else for(unsigned i=2;i-->0;)if(m->owned_humans[i]){struct ssx3_sound_cancel_outcome child={0};
   e=ssx3_player_manager_retire_human_continue(m,i,&child);
   if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
   if(!child.completed)return e?e:EBUSY;
  }
  {struct ssx3_sound_cancel_outcome child={0};e=ssx3_player_manager_close_initialization_continue(m,o->files,&child);
   if(child.operation_error&&!o->error)o->error=child.operation_error;if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
   if(!child.completed)return e?e:EBUSY;}
  if(g->world&&g->world->parent.grid.world.track_manager==m){
   e=ssx3_grid_world_detach_track_manager(&g->world->parent.grid.world,m);if(e)return e;}
  e=ssx3_native_gameplay_close_players(g);if(e)return e;
 }
 if(g->replay){e=ssx3_native_gameplay_close_replay(g);if(e)return e;}
 if(o->playback_stream_held){e=roster_source(o,roster_playback_release);if(e)return e;}
 o->children_retired=1;return 0;
}
/* CCCB4's real FX load as a bounded owner, usable independently of the
 * Player roster for another GameModule with its own lifetime. */
int ssx3_gameplay_cc990_effects_open(struct ssx3_gameplay_cc990_roster *o,
 struct ssx3_native_gameplay_state *g,struct ssx3_renderer *r,
 struct ssx3_native_file_channel *files,const int *priority)
{
 if(!o||!g||!g->constructed||!g->process||!r||!r->owner||!files||!priority)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks)||!ssx3_native_file_is_designated_actor(files))return EPERM;
 if(o->game||g->roster||r->owner->effect_frontend||r->owner->effect_gameplay)return EBUSY;
 if(!r->effect_assets)return ENODATA;
 for(unsigned i=0;i<SSX3_EFFECT_ASSET_COUNT;i++)if(r->effect_assets->selectors[i]!=-1)return EBUSY;
 o->game=g;o->renderer=r;o->files=files;o->priority=priority;o->children_retired=1;
 g->roster=o;r->owner->effect_gameplay=o;o->effects_owned=1;
 if(!ssx3_native_effect_assets_load(r,files,*priority,0,&o->effects))
  return o->effects.file.native_error?o->effects.file.native_error:
   o->effects.texture.service.native_error?o->effects.texture.service.native_error:EIO;
 return 0;
}
/* CC839 follows the real World teardown. Never remove texture IDs while its
 * Fog or any other World consumer can still reference the global table. */
int ssx3_gameplay_cc990_roster_release_effects(struct ssx3_gameplay_cc990_roster *o)
{
 if(!o)return EINVAL;if(!o->game)return 0;
 struct ssx3_native_gameplay_state *g=o->game;
 if(!g->process||!g->process->callbacks||!o->files)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks)||!ssx3_native_file_is_designated_actor(o->files))return EPERM;
 if((g->post_menu&&!g->post_menu->closing)||!o->children_retired||g->world||
    (o->course&&o->course->game)||g->players||g->replay||g->course_input||g->player_borrowers)return EBUSY;
 if(g->roster!=o)return EINVAL;
 if(o->effects_owned){
  if(!o->renderer->owner||o->renderer->owner->effect_gameplay!=o||o->renderer->owner->effect_frontend)return EBUSY;
  if(!ssx3_native_effect_assets_close_file(o->files,*o->priority,&o->effects))
   return o->effects.file.native_error?o->effects.file.native_error:EIO;
  if(!ssx3_native_effect_assets_unload(o->renderer))return EBUSY;
  o->renderer->owner->effect_gameplay=NULL;o->effects_owned=0;
 }
 return 0;
}
int ssx3_gameplay_cc990_roster_retire_effects(struct ssx3_gameplay_cc990_roster *o)
{
 if(!o)return EINVAL;if(!o->game)return 0;
 if(o->game->post_menu)return EBUSY; /* post-menu still borrows this cursor/files */
 int e=ssx3_gameplay_cc990_roster_release_effects(o);if(e)return e;
 o->game->roster=NULL;e=o->cleanup_error;memset(o,0,sizeof *o);return e;
}

int ssx3_native_gameplay_preload_transition_course_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!g->course)return EINVAL;
 struct ssx3_course_requests *r=&g->course->requests;
 int e=ssx3_course_requests_cancel_selection_continue(r,(unsigned)g->state_fourteen.target,0,7,out);
 if(out->completed)r->transition_caller_active=0;return e;
}
