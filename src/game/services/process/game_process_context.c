#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/process/game_process_input.h"
#include "services/process/process_startup.h"
#include "services/process/process_callbacks.h"
#include "services/process/system_manager.h"
#include "rendering/textures/map_textures.h"
#include "services/process/system_timezone.h"
#include "scripts/runtime/script_runtime.h"
#include "gameplay/session/owner.h"
#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* Source serializes publication, state transfers, calls and destruction.
 * Numeric source addresses remain offline evidence, never runtime keys. */
#include "gameplay/hud/message_center_items.inc"
static const struct ssx3_message_center_family message_center_initial[61]={
 {1,0,0,0,0},
 {2,0,0,1,0},
 {2,0,0,1,0},
 {2,0,0,1,0},
 {2,0,0,1,0},
 {2,0,0,1,0},
 {2,0,0,1,0},
 {4,0,0,2,1},
 {4,0,0,2,1},
 {4,0,0,2,1},
 {4,0,0,2,1},
 {4,0,0,2,1},
 {1,0,0,5,0},
 {1,0,0,5,0},
 {1,0,0,5,0},
 {1,0,0,5,0},
 {1,0,0,5,0},
 {1,0,0,5,0},
 {1,0,0,5,0},
 {1,0,0,5,0},
 {1,0,0,5,0},
 {1,0,0,5,0},
 {2,0,0,3,0},
 {2,0,0,3,0},
 {2,0,0,3,0},
 {2,0,0,3,0},
 {2,0,0,3,0},
 {2,0,0,3,0},
 {2,0,0,4,0},
 {2,0,0,4,0},
 {2,0,0,4,0},
 {2,0,0,4,0},
 {2,0,0,4,0},
 {2,0,0,4,0},
 {2,0,0,6,0},
 {2,0,0,6,0},
 {2,0,0,6,0},
 {2,0,0,6,0},
 {2,0,0,6,0},
 {2,0,0,6,0},
 {3,0,0,7,0},
 {3,0,0,7,0},
 {3,0,0,7,0},
 {3,0,0,7,0},
 {3,0,0,7,0},
 {3,0,0,7,0},
 {3,0,0,7,0},
 {3,0,0,7,0},
 {3,0,0,7,0},
 {3,0,0,7,0},
 {3,0,0,7,0},
 {3,0,0,7,0},
 {1,0,0,8,0},
 {1,0,0,8,0},
 {1,0,0,8,0},
 {1,0,0,8,0},
 {2,0,0,8,0},
 {2,0,0,8,0},
 {2,0,0,8,0},
 {2,0,0,8,0},
 {2,0,0,8,0},
};

static struct ssx3_native_game_process_context *current_process;

int ssx3_native_game_process_frequency(const struct ssx3_native_game_process_context *p,int32_t *out)
{
 if(!p||!out)return EINVAL;
 if(!p->bound||!p->frontend||!p->frontend->game_loop)return ENODATA;
 *out=p->frontend->game_loop->frequency;return 0;
}
int ssx3_native_game_process_step(const struct ssx3_native_game_process_context *p,float *out)
{
 if(!p||!out)return EINVAL;
 if(!p->bound||!p->frontend||!p->frontend->game_loop)return ENODATA;
 *out=atomic_load_explicit(&p->frontend->game_loop->tick_interval,memory_order_relaxed);return 0;
}

void ssx3_native_game_process_context_reset_overlay_request(struct ssx3_native_game_process_context *p)
{if(p)p->message_center_request=-1;}

int ssx3_native_game_process_context_bind(struct ssx3_native_game_process_context *p,
 struct ssx3_native_first_state_process *frontend,struct ssx3_native_game_process_input *engine,
 struct ssx3_native_process_startup *startup,struct ssx3_process_callbacks *callbacks)
{
 if(!p||!frontend||!engine||!startup||!startup->constructed||!callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(callbacks))return EPERM;
 if(p->bound||frontend->process_context||startup->process_context||startup->open_attempted)return EBUSY;
 if(frontend->published_frontend||frontend->published_next_frontend||frontend->constructing_frontend||
    engine->loop.current||engine->loop.next)return EBUSY;
 if(frontend->game_loop&&frontend->game_loop!=&engine->loop)return EINVAL;
 if(engine->loop.callbacks&&engine->loop.callbacks!=callbacks)return EINVAL;
 /* 224830 static startup runs after the actual thread FP policy, before
  * process publication or fallible child-owner construction. */
 int sine_error=ssx3_player_process_initialize_sine(&p->player);if(sine_error)return sine_error;
 ssx3_player_rail_process_initialize(&p->rail);
 ssx3_surface_effect_tuning_initialize(&p->surface_effect_tuning);
 /* Fresh process BSS, retained across individual World lifetimes. */
 p->finishov_platinum=0;
 p->movie_overlay=(struct ssx3_movie_overlay){0};
 p->scene_settings=(struct ssx3_scene_setting_world){0};
 /* 1A3F30 reads these writable .data cells when 1A46A0 loads a world. */
 p->grid_pool_counts[0]=0;p->grid_pool_counts[1]=2;p->grid_pool_counts[2]=53;
 p->grid_pool_sizes[0]=0x4000;p->grid_pool_sizes[1]=0x8000;p->grid_pool_sizes[2]=0x20000;
 p->icon_scale_300300=1.0f;
 ssx3_final_effect_process_init(&p->final_effects);
 p->debug_enable_30a5c4=p->debug_enable_30a5ec=p->debug_enable_30a674=1;
 int lock_error=pthread_mutex_init(&p->script_lock,NULL);if(lock_error)return lock_error;
 p->script_runtime=NULL;p->script_retiring=0;
 p->game_mode.event_selected=1;p->game_mode.selected_event=-1;
 p->game_mode.map_time_text[0]=0;
 ssx3_game_mode_random_construct(&p->game_mode);
 p->frontend=frontend;p->engine=engine;p->startup=startup;p->callbacks=callbacks;
 /* 224FF0 initializes the second stream with202980's default state. The
  * calendar seed202C50 targets only the separate first stream. Replays may
  * later transfer this real six-word state through their native owner. */
 ssx3_game_random_seed(&p->gameplay_random,0);
 ssx3_surface_properties_tuning_initialize(&p->surface_tuning);
 ssx3_course_progress_construct(&p->course_progress);
 {int e=ssx3_avalanche_construct_initial(&p->avalanche);if(e)return e;}
  ssx3_player_process_construct(&p->player);ssx3_hud_notice_process_construct(&p->hud);p->message_center_request=-1;p->message_center=(struct ssx3_message_center_data){0};memcpy(p->message_center.families,message_center_initial,sizeof message_center_initial);memcpy(p->message_center.items,message_center_items,sizeof message_center_items);p->message_center.last_tick=0;p->message_center.initialized=p->message_center.visible=0;p->replay_grab_seconds=5.0f;
  ssx3_rider_award_results_reset(&p->rider_awards);
  p->rider_award_next_threshold=0;
  ssx3_game_view_process_construct(&p->camera);
  ssx3_transition_shape_pool_initialize(&p->transition_shapes);
 engine->loop.frontend=frontend;frontend->game_loop=&engine->loop;frontend->process_context=p;startup->process_context=p;
 p->bound=1;return 0;
}

int ssx3_native_game_process_context_publish(struct ssx3_native_game_process_context *p)
{
 if(!p||!p->bound)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(p->callbacks))return EPERM;
 if(p->published||current_process)return EBUSY;
 current_process=p;p->published=1;return 0;
}

int ssx3_native_game_process_context_initialize_states(struct ssx3_native_game_process_context *p)
{
 if(!p||!p->bound||!p->published||current_process!=p)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(p->callbacks))return EPERM;
 if(p->state_slots_initialized||!p->startup->open_attempted||!p->engine->controls_prepared)return EBUSY;
 struct ssx3_native_first_state_process *frontend=p->frontend;
 if(frontend->published_frontend||frontend->published_next_frontend||frontend->constructing_frontend||p->module_owner||p->gameplay)return EBUSY;
 /* Preserve original write order. These are the genuine initial empty
  * state slots, not a policy that forces later gameplay to stay empty. */
 p->gameplay=NULL;frontend->published_next_frontend=NULL;frontend->published_frontend=NULL;
 p->state_slots_initialized=1;return 0;
}

struct ssx3_native_game_process_context *ssx3_native_game_process_current(void)
{return current_process;}

int ssx3_native_game_process_context_unpublish(struct ssx3_native_game_process_context *p)
{
 if(p&&(p->movie_overlay.movie||p->movie_overlay.active||p->movie_overlay.start_stage||p->movie_overlay.close_stage||p->movie_overlay.abort_stage))return EBUSY;
 if(p&&(p->hidden_paths||p->stream_clock_borrowers||p->scene_settings.layers||
    p->scene_settings.queries||p->scene_settings.palette))return EBUSY;
 if(!p||!p->bound||!p->published||current_process!=p)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(p->callbacks))return EPERM;
 int lock_error=pthread_mutex_lock(&p->script_lock);if(lock_error)return lock_error;
 int script_live=p->script_runtime!=NULL||p->script_retiring;
 lock_error=pthread_mutex_unlock(&p->script_lock);if(lock_error)return lock_error;
 if(script_live)return EBUSY;
 if(p->hud.course.instances||p->course_progress.geometry||p->effect_buckets.opened||p->map_textures||p->constructing_map_textures||p->game_mode.manager||p->game_mode.partial||p->game_mode.service_borrowers||p->system_manager||p->constructing_system_manager||p->system_manager_constructing||p->system_manager_borrowers||p->module_owner||p->gameplay||p->published_game_module||p->frontend->published_frontend||p->frontend->published_next_frontend||
    p->frontend->constructing_frontend||p->engine->loop.current||p->engine->loop.next)return EBUSY;
 current_process=NULL;p->published=0;return 0;
}

int ssx3_native_game_process_context_release(struct ssx3_native_game_process_context *p)
{
 if(p&&(p->movie_overlay.movie||p->movie_overlay.active||p->movie_overlay.start_stage||p->movie_overlay.close_stage||p->movie_overlay.abort_stage))return EBUSY;
 if(p&&(p->hidden_paths||p->stream_clock_borrowers||p->scene_settings.layers||
    p->scene_settings.queries||p->scene_settings.palette))return EBUSY;
 if(!p||!p->bound)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(p->callbacks))return EPERM;
 int lock_error=pthread_mutex_lock(&p->script_lock);if(lock_error)return lock_error;
 int script_live=p->script_runtime!=NULL||p->script_retiring;
 lock_error=pthread_mutex_unlock(&p->script_lock);if(lock_error)return lock_error;
 if(script_live)return EBUSY;
 if(p->hud.course.instances||p->course_progress.geometry||p->effect_buckets.opened||p->map_textures||p->constructing_map_textures||p->game_mode.manager||p->game_mode.partial||p->game_mode.service_borrowers||p->system_manager||p->constructing_system_manager||p->system_manager_constructing||p->system_manager_borrowers||p->published||current_process==p||p->startup->constructed||p->engine->input||
    p->engine->loop.current||p->engine->loop.next||p->module_owner||p->gameplay||p->published_game_module||
    p->frontend->published_frontend||p->frontend->published_next_frontend||
    p->frontend->constructing_frontend)return EBUSY;
 if(p->avalanche.constructed){int e=ssx3_avalanche_close_empty(&p->avalanche);if(e)return e;}
 {int e=ssx3_ai_paths_close(&p->ai_paths);if(e)return e;}
 lock_error=pthread_mutex_destroy(&p->script_lock);if(lock_error)return lock_error;
 p->engine->loop.frontend=NULL;p->frontend->process_context=NULL;p->frontend->game_loop=NULL;
 free(p->relationship_service);p->relationship_service=NULL;
 ssx3_game_mode_dispose_title(&p->game_mode);
 *p=(struct ssx3_native_game_process_context){0};return 0;
}

int ssx3_native_game_process_script_publish(struct ssx3_native_game_process_context *p,struct ssx3_native_script_runtime *r)
{
 if(!p||!p->bound||!r)return EINVAL;
 int e=pthread_mutex_lock(&p->script_lock);if(e)return e;
 if(p->script_retiring||p->script_runtime)e=EBUSY;else p->script_runtime=r;
 int unlock=pthread_mutex_unlock(&p->script_lock);return e?e:unlock;
}
int ssx3_native_game_process_script_begin_retire(struct ssx3_native_game_process_context *p,struct ssx3_native_script_runtime *r)
{
 if(!p||!p->bound||!r)return EINVAL;int e=pthread_mutex_lock(&p->script_lock);if(e)return e;
 if(p->script_runtime!=r)e=EINVAL;else if(p->module_owner||r->phase_borrowers||(p->gameplay&&ssx3_gameplay_state_one_needs_script(p->gameplay)))e=EBUSY;else p->script_retiring=1;
 int unlock=pthread_mutex_unlock(&p->script_lock);return e?e:unlock;
}
int ssx3_native_game_process_script_unpublish(struct ssx3_native_game_process_context *p,struct ssx3_native_script_runtime *r)
{
 if(!p||!p->bound||!r)return EINVAL;int e=pthread_mutex_lock(&p->script_lock);if(e)return e;
 if(!p->script_retiring||p->script_runtime!=r)e=EINVAL;
 else if(p->module_owner||r->phase_borrowers)e=EBUSY;
 else {p->script_runtime=NULL;p->script_retiring=0;}
 int unlock=pthread_mutex_unlock(&p->script_lock);return e?e:unlock;
}
int ssx3_native_game_process_script_phase(struct ssx3_native_game_process_context *p,int32_t *phase)
{
 if(!p||!p->bound||!phase)return EINVAL;int e=pthread_mutex_lock(&p->script_lock);if(e)return e;
 if(p->script_retiring)e=EBUSY;
 else if(!p->script_runtime)e=ENODATA;
 else *phase=atomic_load(&p->script_runtime->execution_phase);
 int unlock=pthread_mutex_unlock(&p->script_lock);return e?e:unlock;
}

int ssx3_native_game_process_open_system(struct ssx3_native_game_process_context *p,
 const struct ssx3_system_preferences *preferences,const struct ssx3_system_calendar_service *calendar)
{
 if(!p||!p->bound||!p->published||current_process!=p||!preferences)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(p->callbacks))return EPERM;
 if(p->system_manager||p->constructing_system_manager||p->system_manager_constructing||p->system_manager_borrowers)return EBUSY;
 p->system_manager_constructing=1;
 int error=ssx3_system_manager_open(&p->constructing_system_manager,&p->engine->loop,preferences,calendar);
 p->system_manager_constructing=0;
 if(error)return error;
 p->system_manager=p->constructing_system_manager;p->constructing_system_manager=NULL;return 0;
}
int ssx3_native_game_process_close_system(struct ssx3_native_game_process_context *p)
{
 if(!p||!p->bound||!p->published||current_process!=p)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(p->callbacks))return EPERM;
 if(p->system_manager_borrowers||p->system_manager_constructing)return EBUSY;
 ssx3_system_manager_close(&p->constructing_system_manager);
 ssx3_system_manager_close(&p->system_manager);p->system_preferences=NULL;return 0;
}

int ssx3_native_game_process_open_system_preferences(struct ssx3_native_game_process_context *p,
 struct ssx3_native_system_preferences_owner *owner)
{
 if(!owner)return EINVAL;
 const struct ssx3_system_calendar_service service={&owner->timezone,ssx3_native_system_local_calendar};
 int error=ssx3_native_game_process_open_system(p,&owner->preferences,&service);
 if(!error)p->system_preferences=owner;return error;
}

int ssx3_native_game_process_open_game_modes(struct ssx3_native_game_process_context *p)
{
 if(!p||!p->bound||!p->published||current_process!=p)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(p->callbacks))return EPERM;
 struct ssx3_game_mode_manager *manager=NULL;
 return ssx3_game_mode_open(&p->game_mode,&manager);
}
int ssx3_native_game_process_close_game_modes(struct ssx3_native_game_process_context *p)
{
 if(!p||!p->bound||!p->published||current_process!=p)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(p->callbacks))return EPERM;
 return ssx3_game_mode_close(&p->game_mode);
}

int ssx3_native_game_process_open_map_textures(struct ssx3_native_game_process_context *p,
 struct ssx3_native_file_channel *files,struct ssx3_renderer *renderer,
 const struct ssx3_map_texture_catalog *catalog,const int32_t *priority)
{
 if(!p||!p->bound||!p->published||current_process!=p)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(p->callbacks))return EPERM;
 if(!p->startup->complete||!p->game_mode.manager||p->map_textures||p->constructing_map_textures)return EBUSY;
 int error=ssx3_map_textures_open(&p->constructing_map_textures,files,renderer,catalog,priority);
 if(error)return error;
 p->map_textures=p->constructing_map_textures;p->constructing_map_textures=NULL;return 0;
}
int ssx3_native_game_process_close_map_textures(struct ssx3_native_game_process_context *p)
{
 if(!p||!p->bound||!p->published||current_process!=p)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(p->callbacks))return EPERM;
 /* CC650 resets the service but retains this process parent. Source+74
  * may already be NULL while the real module still owns its late tail. */
 if(p->module_owner||p->gameplay)return EBUSY;
 if(p->constructing_map_textures){int error=ssx3_map_textures_close(&p->constructing_map_textures);if(error)return error;}
 if(p->map_textures)return ssx3_map_textures_close(&p->map_textures);
 return 0;
}
