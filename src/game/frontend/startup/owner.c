#include "frontend/mountain/mountain.h"
#include "frontend/mountain/peak.h"
#include "frontend/lodge/trophy.h"
#include "frontend/lodge/lodge.h"
#include "frontend/lodge/lodge_rider.h"
#include "frontend/lodge/attributes_screen.h"
#include "frontend/lodge/stats_screen.h"
#include "frontend/riders/character_select.h"
#include "frontend/menus/main_menu.h"
#include "rendering/display/fe_video_settings.h"
#include "frontend/menus/bonus.h"
#include "frontend/menus/help.h"
#include "frontend/options/game_options.h"
#include "frontend/options/hud_options.h"
#include "frontend/options/sound_options.h"
#include "frontend/options/controller_options.h"
#include "frontend/menus/credits.h"
#include "frontend/riders/rider_bio.h"
#include "frontend/riders/rider_uber.h"
#include "frontend/options/audio_menus.h"
#include "services/saves/save_settings_context.h"
#include "frontend/menus/save_load.h"
#include "frontend/menus/profile_context.h"
#include "services/saves/autoload_context.h"
#include "frontend/startup/owner.h"
#include "frontend/menus/event_select.h"
#include "frontend/menus/rule_select.h"
#include "frontend/lodge/bragging.h"
#include "frontend/lodge/rewards_room.h"
#include "frontend/menus/gallery.h"
#include "frontend/riders/character_setup.h"
#include "frontend/equipment/equipment.h"
#include "frontend/ui/text.h"
#include "frontend/ui/context_registration.h"
#include "frontend/startup/sound.h"
#include "rendering/renderer/owner.h"
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <stdio.h>
#include <stddef.h>
static struct ssx3_native_first_state *context_actor(struct ssx3_ui_context_owner *owner)
{return (struct ssx3_native_first_state *)((char *)owner - offsetof(struct ssx3_native_first_state,context_owner));}
static int destroy_transition(struct ssx3_ui_context_owner *link,struct ssx3_ui_context *context)
{
 struct ssx3_native_first_state *s=context_actor(link);
 struct ssx3_fe_transition_context *owner=(struct ssx3_fe_transition_context *)context;
 ssx3_ui_context_close(context);if(s->fe_transition==owner)s->fe_transition=NULL;free(owner);return 1;
}
static int destroy_fe(struct ssx3_ui_context_owner *link,struct ssx3_ui_context *context)
{
 struct ssx3_native_first_state *s=context_actor(link);struct ssx3_fe_ui_context *owner=(struct ssx3_fe_ui_context *)context;
 ssx3_ui_context_close(context);if(s->fe_context==owner)s->fe_context=NULL;free(owner);return 1;
}
static int destroy_title(struct ssx3_ui_context_owner *link,struct ssx3_ui_context *context)
{
 struct ssx3_native_first_state *s=context_actor(link);struct ssx3_ui_title_context *owner=(struct ssx3_ui_title_context *)context;
 ssx3_ui_context_close(context);if(s->title_context==owner)s->title_context=NULL;free(owner);return 1;
}
int ssx3_native_first_state_process_shared_construct(struct ssx3_native_first_state_process *p,
 struct ssx3_render_world *world)
{
 if(!p||!world)return EINVAL;
 if(p->shared_state_initialized&&p->shared_render_world!=world)return EBUSY;
 /* These are process globals in the original image, not state allocations. */
 if(!p->shared_state_initialized){
  p->shared_render_world=world;
  p->startup_flag_storage=1;
  p->movie_requests_storage=7;
  p->title_transition_delay_storage=300;
  p->selected_cursor_storage=-1;
  p->screen_tint_enabled=p->light_glow_enabled=1;
  p->profile_reset_pending=p->special_frontend=0;
  p->multiplayer_mode=0;
  p->autoload_first_use=1;
  memset(p->settings_dirty,0,sizeof p->settings_dirty);
  p->profile_menu_mode=0;
  p->settings_controller=0;
  p->save_menu_accept_pending=p->save_menu_cancel_pending=0;
  p->frontend_selection=0;p->movie_current=0;
  memset(p->equipment_camera_inputs,0,sizeof p->equipment_camera_inputs);
  ssx3_frontend_rules_clear(&p->frontend_rules);
  p->shared_state_initialized=1;
 }
 p->startup_flag=&p->startup_flag_storage;
 p->movie_requests=&p->movie_requests_storage;
 p->title_transition_delay=&p->title_transition_delay_storage;
 p->selected_cursor=&p->selected_cursor_storage;
 p->ui_object_initial=world->zero_vector;
 return 0;
}
int ssx3_native_first_state_storage_open(struct ssx3_native_first_state **out,struct ssx3_native_first_state_process *process,int *error)
{
 if(!out||!error)return 0;*error=0;if(*out||!process||!process->renderer||!process->files||!process->file_priority||!process->movie_requests){*error=EINVAL;return 0;}
 struct ssx3_native_first_state *s=calloc(1,sizeof *s);if(!s){*error=ENOMEM;return 0;}
 if(!process->text_globals)process->text_globals=&ssx3_native_process_ui_text;
 s->process=process;s->context_owner.destroy_fe=destroy_fe;s->context_owner.destroy_transition=destroy_transition;s->context_owner.destroy_title=destroy_title;ssx3_native_game_state_fade_construct(&s->fade);*out=s;return 1;
}
enum ssx3_native_scene_lookup_status ssx3_native_first_state_scene_construct(struct ssx3_native_first_state *s)
{
 if(!s)return SSX3_SCENE_LOOKUP_INVALID;
 if(s->scene_constructed){if(!s->process->lookup)return ssx3_native_scene_lookup_create(&s->process->lookup);return SSX3_SCENE_LOOKUP_INVALID;}
 /* 72E00 publishes this embedded scene manager; 72580 resets its entries,
  * then creates the separate process lookup only if it does not exist. */
 s->process->published_scene_manager=&s->scene_assets;s->scene_member_constructed=1;
 ssx3_scene_asset_manager_initialize(&s->scene_assets);s->scene_assets.channel=s->process->files;s->scene_close_group=s->scene_close_index=0;s->scene_constructed=1;
 if(!s->process->lookup)return ssx3_native_scene_lookup_create(&s->process->lookup);
 return SSX3_SCENE_LOOKUP_OK;
}
enum ssx3_native_scene_lookup_status ssx3_native_first_state_scene_reset_worker(struct ssx3_native_first_state *s)
{
 if(!s||!s->scene_constructed)return SSX3_SCENE_LOOKUP_INVALID;
 /* Admission of72580's second reset must not erase real native backing or
  * active operations. The worker owns this manager exclusively here. */
 for(unsigned group=0;group<10;group++)for(unsigned i=0;i<256;i++){
  const struct ssx3_scene_asset_entry *entry=&s->scene_assets.groups[group][i];
  if(entry->backing||entry->bytes||entry->operation||entry->sync_file)
   return SSX3_SCENE_LOOKUP_INVALID;
 }
 ssx3_scene_asset_manager_initialize(&s->scene_assets);s->scene_assets.channel=s->process->files;
 if(!s->process->lookup)return ssx3_native_scene_lookup_create(&s->process->lookup);
 return SSX3_SCENE_LOOKUP_OK;
}
int ssx3_native_first_state_scene_destroy(struct ssx3_native_first_state *s)
{
 if(!s)return 0;if(!s->scene_constructed)return 1;
 while(s->scene_close_group<10){
  while(s->scene_close_index<256){
   if(!ssx3_scene_asset_evict(&s->scene_assets,s->scene_close_group,s->scene_close_index))return 0;
   ++s->scene_close_index;
  }
  s->scene_close_index=0;++s->scene_close_group;
 }
 /* Source reloads the live global lookup after all entry destructions. */
 ssx3_native_scene_lookup_destroy(&s->process->lookup);s->scene_constructed=0;return 1;
}
int ssx3_native_first_state_scene_destruct(struct ssx3_native_first_state *s)
{
 if(!s||!s->process)return 0;
 if(!s->scene_member_constructed)return 1;
 /*72E20 clears the actual process slot before tail-calling72640. Do not
  * move this into80D60 or condition it on pointer identity. */
 s->process->published_scene_manager=NULL;
 if(!ssx3_native_first_state_scene_destroy(s))return 0;
 s->scene_member_constructed=0;return 1;
}
int ssx3_native_first_state_effect_construct(struct ssx3_native_first_state *s)
{
 if(!s||s->effect_constructed||s->effect_result||!s->process||!s->process->renderer||
    !s->process->renderer->owner||!s->process->renderer->effect_assets)return 0;
 struct ssx3_renderer_owner *renderer_owner=s->process->renderer->owner;
 if(renderer_owner->effect_frontend||renderer_owner->effect_gameplay)return 0;
 for(unsigned i=0;i<SSX3_EFFECT_ASSET_COUNT;i++)if(renderer_owner->effect_assets.selectors[i]!=-1)return 0;
 /*711D0's second separate allocation may fail without invoking146570.
  * The native owner holds real partial resources/results, not guest bytes. */
 s->effect_result=calloc(1,sizeof *s->effect_result);
 if(!s->effect_result)return 1;
 /* A real load failure may own textures; retain that owner for cleanup. */
 s->effect_constructed=1;renderer_owner->effect_frontend=s;
 return ssx3_native_effect_assets_load(s->process->renderer,s->process->files,*s->process->file_priority,1,s->effect_result);
}
int ssx3_native_first_state_effect_destroy(struct ssx3_native_first_state *s,int *error)
{
 if(!s||!error){if(error)*error=EINVAL;return 0;}*error=0;
 if(s->effect_result&&!ssx3_native_effect_assets_close_file(s->process->files,
     *s->process->file_priority,s->effect_result)){
  *error=s->effect_result->file.native_error?s->effect_result->file.native_error:EIO;return 0;
 }
 if(s->effect_constructed&&(!s->process->renderer||!s->process->renderer->owner||
    s->process->renderer->owner->effect_frontend!=s||s->process->renderer->owner->effect_gameplay)){
  *error=EBUSY;return 0;
 }
 if(s->effect_constructed&&!ssx3_native_effect_assets_unload(s->process->renderer)){
  *error=EIO;return 0;
 }
 if(s->effect_constructed)s->process->renderer->owner->effect_frontend=NULL;
 s->effect_constructed=0;
 free(s->effect_result);s->effect_result=NULL;return 1;
}
int ssx3_native_first_state_preferences_open(struct ssx3_native_first_state *s,int *error)
{
 if(!s||!s->process||!error){if(error)*error=EINVAL;return 0;}
 return ssx3_ui_preferences_open(&s->process->menu_preferences,error);
}
int ssx3_native_first_state_preferences_close(struct ssx3_native_first_state *s)
{
 if(!s||!s->process)return 0;
 /* Caller must establish the actual stop/teardown actor ordering. */
 ssx3_ui_preferences_close(&s->process->menu_preferences);return 1;
}
int ssx3_native_first_state_locale_frontend(struct ssx3_native_first_state *s,int *error)
{
 if(!s||!s->process||!s->process->locale||!error){if(error)*error=EINVAL;return 0;}
 return ssx3_ui_locale_enter_frontend(s->process->locale,s->process->files,s->process->file_priority,error);
}
int ssx3_native_first_state_bind_locale(struct ssx3_native_first_state *s)
{if(!s||!s->ui_engine||!s->process)return 0;s->ui_engine->locale=s->process->locale;return 1;}
int ssx3_native_first_state_bind_fonts(struct ssx3_native_first_state *s)
{if(!s||!s->ui_engine||!s->process)return 0;s->ui_engine->fonts=s->process->fonts;return 1;}
/* 80B00 calls this after renderer preparation and transition target 50.
 * The UI owner is constructed earlier by 7E470/1A8110; its remaining
 * non-texture subowners must be constructed before this operation is used. */
int ssx3_native_first_state_ui_load(struct ssx3_native_first_state *s)
{
 if(!s||!s->ui_engine||!s->process||!s->process->text_globals)return 0;
 s->ui_engine->text_globals=s->process->text_globals;
 return ssx3_ui_assets_load(&s->ui_textures,s->ui_engine,s->process->renderer,s->process->files,
                            "data/ui/fe",s->process->file_priority);
}
int ssx3_native_first_state_ui_release_lui(struct ssx3_native_first_state *s)
{
 if(!s||!s->ui_engine||!s->process)return 0;
 return ssx3_ui_assets_release_lui(&s->ui_textures,s->ui_engine,s->process->files,*s->process->file_priority);
}
int ssx3_native_first_state_ui_release_textures(struct ssx3_native_first_state *s)
{
 if(!s||!s->process)return 0;
 return ssx3_ui_textures_close(&s->ui_textures,s->process->renderer,s->process->files,*s->process->file_priority);
}

/* 80CA8 constructs the UIEngine input object separately from the
 * process's controller/action owner. 7EB20 releases that allocation. */
int ssx3_native_first_state_ui_input_install(struct ssx3_native_first_state *s)
{
 if(!s||!s->process||!s->process->actions||s->ui_input)return 0;
 struct ssx3_native_ui_input *input=calloc(1,sizeof *input);
 if(!input)return 1;
 input->controllers=s->process->actions->controller_slots;
 input->desktop=ssx3_native_process_input_menu_input(s->process->actions->input);
 s->ui_input=input;return 1;
}
void ssx3_native_first_state_ui_input_release(struct ssx3_native_first_state *s)
{if(s){free(s->ui_input);s->ui_input=NULL;}}

int ssx3_native_first_state_ui_sound_install(struct ssx3_native_first_state *s,int *error)
{
 if(!s||!s->ui_engine||!s->process||!error){if(error)*error=EINVAL;return 0;}
 return ssx3_native_first_state_sound_install(s->ui_engine,&s->ui_sound,&s->process->audio,error);
}

enum ssx3_ui_engine_status ssx3_native_first_state_fe_input_construct(struct ssx3_native_first_state *s,const float initial[3])
{
 if(!s||!s->ui_engine||s->fe_delegate||!initial)return SSX3_UI_ENGINE_INVALID;
 s->fe_delegate=malloc(sizeof *s->fe_delegate);if(!s->fe_delegate)return SSX3_UI_ENGINE_NOMEM;
 enum ssx3_ui_engine_status status=ssx3_fe_ui_delegate_start(s->fe_delegate,s->ui_engine,&s->context_owner,&s->fe_transition,initial);
 if(status!=SSX3_UI_ENGINE_OK)return status;
 ssx3_fe_ui_delegate_publish(s->fe_delegate,s->ui_engine);return SSX3_UI_ENGINE_OK;
}
enum ssx3_ui_engine_status ssx3_native_first_state_fe_context_start(struct ssx3_native_first_state *s,const float initial[3])
{
 if(!s||!s->ui_engine||s->fe_context||!initial)return SSX3_UI_ENGINE_INVALID;
 s->fe_context=malloc(sizeof *s->fe_context);if(!s->fe_context)return SSX3_UI_ENGINE_NOMEM;
 ssx3_fe_ui_context_construct(s->fe_context,s->ui_engine);s->fe_context->base.allocation_owner=&s->context_owner;s->fe_context->base.destroy_allocation=s->context_owner.destroy_fe;
 return ssx3_fe_ui_context_start(s->fe_context,initial);
}
void ssx3_native_first_state_fe_input_release(struct ssx3_native_first_state *s)
{
 if(!s||!s->fe_delegate)return;
 /* 7EC20 frees FEUIInput; transition context is separately list-owned. */
 if(s->ui_engine->delegate==&s->fe_delegate->base)s->ui_engine->delegate=NULL;
 free(s->fe_delegate);s->fe_delegate=NULL;
}
int ssx3_native_first_state_destroy_context(struct ssx3_native_first_state *s,struct ssx3_ui_context *context)
{
 /* Each admitted native context supplies its actual allocation owner. The
  * same live UI engine is the process ownership boundary; concrete owners
  * verify their receiver and retain any unconsumed child on failure. */
 if(!s||!s->ui_engine||!context||context->engine!=s->ui_engine||!context->allocation_owner||!context->destroy_allocation)return 0;
 if(ssx3_fe_video_settings_is_context(context)&&ssx3_fe_video_settings_prepare_retire(context))return 0;
 struct ssx3_ui_engine *engine=s->ui_engine;
 if(engine->pending_primary&&engine->pending_primary!=context)return 0;
 /* Root cleanup consumes the real allocation without replaying a failed
  * gameplay notification. Keep it owned even if unlink precedes a failure. */
 engine->pending_primary=context;
 if(!ssx3_ui_context_retire(context))return 0;
 engine->pending_primary=NULL;
 return 1;
}
int ssx3_native_first_state_fe_contexts_release(struct ssx3_native_first_state *s)
{
 if(!s||!s->ui_engine)return 0;
 if(s->ui_engine->pending_primary&&
    !ssx3_native_first_state_destroy_context(s,s->ui_engine->pending_primary))return 0;
 /* 1A8760 destroys registered contexts in their real list order. Do not
  * bypass a different context whose concrete owner is not converted. */
 struct ssx3_ui_context *context=s->ui_engine->first_context;
 while(context){
  struct ssx3_ui_context *next=context->next;
  if(!ssx3_native_first_state_destroy_context(s,context))return 0;
  context=next;
 }
 /* Native construction failures can retain contexts before 1AAA30 has
  * transferred them into the list; their real screens still need release. */
 if(s->fe_transition){ssx3_ui_context_close(&s->fe_transition->base);free(s->fe_transition);s->fe_transition=NULL;}
 if(s->fe_context){ssx3_ui_context_close(&s->fe_context->base);free(s->fe_context);s->fe_context=NULL;}
 return 1;
}

/* 806D0 calls this operation at 80914 only when there is no live movie and
 * the process has not selected its alternate early-return path. */
enum ssx3_native_ui_update_status ssx3_native_first_state_update_ui(struct ssx3_native_first_state *s,int *error)
{
 if(!s||!s->ui_engine||!error||!s->process||!s->process->actions||!s->process->actions->attached||!s->ui_input)
  return SSX3_NATIVE_UI_UPDATE_INVALID;
 enum ssx3_native_ui_update_status status=ssx3_native_ui_engine_update(s->ui_engine,s->ui_input,error);
 if(status!=SSX3_NATIVE_UI_UPDATE_OK){
  const struct ssx3_ui_context *primary=s->ui_engine->first_primary_context;
  fprintf(stderr,"native UI update stopped: status=%u error=%d primary=%d phase=%u\n",
   (unsigned)status,*error,primary?(int)primary->identity:-1,primary?(unsigned)((primary->state_flags>>8)&63u):0);
 }
 return status;
}

/* Default80A10 constructs9C620, then1AAAB0 transfers it into the actual
 * primary list. Activation stays at the later1AAF80 phase2 operation. */
enum ssx3_ui_engine_status ssx3_native_first_state_title_context_construct(struct ssx3_native_first_state *s,const float initial[3],struct ssx3_ui_title_context **out)
{
 if(!out||!s||!s->ui_engine||!s->process||!initial||!s->process->audio||
    !s->process->movie_requests||!s->process->title_transition_delay||!s->process->selected_cursor)
  return SSX3_UI_ENGINE_INVALID;
 /* A failed native construction remains a real pending allocation. A
  * registered predecessor is owned by its list until actual retirement. */
 if(s->title_context&&!s->title_context->base.registered)return SSX3_UI_ENGINE_INVALID;
 uint8_t *preference=NULL;
 if(!ssx3_ui_preferences_bind(&s->process->menu_preferences,0,&preference))return SSX3_UI_ENGINE_INVALID;
 struct ssx3_ui_title_context *title=malloc(sizeof *title);
 if(!title)return SSX3_UI_ENGINE_NOMEM;
 ssx3_ui_title_context_construct(title,s->ui_engine,s->process->audio,
  s->process->movie_requests,s->process->title_transition_delay,s->process->selected_cursor,initial);
 title->frontend=s;title->base.allocation_owner=&s->context_owner;title->base.destroy_allocation=s->context_owner.destroy_title;title->menu_preferences=&s->process->menu_preferences;s->title_context=title;
 *out=title;return SSX3_UI_ENGINE_OK;
}
enum ssx3_ui_engine_status ssx3_native_first_state_title_context_start(struct ssx3_native_first_state *s,const float initial[3])
{
 struct ssx3_ui_title_context *title=NULL;
 enum ssx3_ui_engine_status result=ssx3_native_first_state_title_context_construct(s,initial,&title);
 if(result!=SSX3_UI_ENGINE_OK)return result;
 return ssx3_ui_engine_register_primary(s->ui_engine,&title->base);
}
/* Source 1AAF20 destroys the secondary list before the primary list. */
int ssx3_native_first_state_title_context_release(struct ssx3_native_first_state *s)
{
 if(!s||!s->ui_engine||s->ui_engine->first_context)return 0;
 if(s->ui_engine->pending_primary&&
    !ssx3_native_first_state_destroy_context(s,s->ui_engine->pending_primary))return 0;
 struct ssx3_ui_context *context=s->ui_engine->first_primary_context;
 while(context){
  struct ssx3_ui_context *next=context->next;
  if(!ssx3_native_first_state_destroy_context(s,context))return 0;
  context=next;
 }
 /* A native registration refusal leaves its actual allocation outside the
  * list; release that pending owner after every registered predecessor. */
 if(s->title_context&&!ssx3_native_first_state_destroy_context(s,&s->title_context->base))return 0;
 if(s->main_menu&&!ssx3_native_first_state_destroy_context(s,&s->main_menu->context.base))return 0;
 if(s->video_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_video_ui(s->video_context)))return 0;
 if(s->bonus_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_bonus_ui(s->bonus_context)))return 0;
 if(s->character_select&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_character_select_context(s->character_select)))return 0;
 if(s->character_setup&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_character_setup_context(s->character_setup)))return 0;
 if(s->equipment_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_equipment_ui(s->equipment_context)))return 0;
 if(s->event_select_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_event_select_context(s->event_select_context)))return 0;
 if(s->rule_select_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_rule_select_context(s->rule_select_context)))return 0;
 if(s->bragging_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_bragging_context(s->bragging_context)))return 0;
 if(s->lodge_stats_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_lodge_stats_ui(s->lodge_stats_context)))return 0;
 if(s->lodge_attributes_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_lodge_attributes_ui(s->lodge_attributes_context)))return 0;
 if(s->lodge_rider_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_lodge_rider_ui(s->lodge_rider_context)))return 0;
 if(s->trophy_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_trophy_ui(s->trophy_context)))return 0;
 if(s->peak_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_peak_ui(s->peak_context)))return 0;
 if(s->mountain_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_mountain_ui(s->mountain_context)))return 0;
 if(s->lodge_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_lodge_ui(s->lodge_context)))return 0;
 if(s->rewards_room_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_rewards_room_ui(s->rewards_room_context)))return 0;
 if(s->gallery_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_gallery_ui(s->gallery_context)))return 0;
 if(s->rider_bio_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_rider_bio_ui(s->rider_bio_context)))return 0;
 if(s->rider_uber_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_rider_uber_ui(s->rider_uber_context)))return 0;
 if(s->game_options_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_game_options_ui(s->game_options_context)))return 0;
 if(s->controller_options_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_controller_options_ui(s->controller_options_context)))return 0;
 if(s->credits_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_credits_ui(s->credits_context)))return 0;
 if(s->sound_options_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_sound_options_ui(s->sound_options_context)))return 0;
 if(s->hud_options_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_hud_options_ui(s->hud_options_context)))return 0;
 if(s->request_line_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_audio_menu_ui(s->request_line_context)))return 0;
 if(s->audio_menu_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_audio_menu_ui(s->audio_menu_context)))return 0;
 if(s->help_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_help_context(s->help_context)))return 0;
 if(s->save_load_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_save_load_ui(s->save_load_context)))return 0;
 if(s->save_settings_context&&!ssx3_native_first_state_destroy_context(s,ssx3_save_settings_context_ui(s->save_settings_context)))return 0;
 if(s->profile_context&&!ssx3_native_first_state_destroy_context(s,ssx3_fe_profile_context_ui(s->profile_context)))return 0;
 if(s->autoload_context&&!ssx3_native_first_state_destroy_context(s,ssx3_autoload_context_ui(s->autoload_context)))return 0;
 return 1;
}

int ssx3_native_first_state_ui_destroy(struct ssx3_native_first_state *s,int *error)
{
 if(!s||!s->ui_engine||!error){if(error)*error=EINVAL;return 0;}
 *error=0;
 if(s->main_menu&&s->main_menu->video_settings_context){
  struct ssx3_ui_context *video=s->main_menu->video_settings_context;
  int e=ssx3_fe_video_settings_prepare_retire(video);if(e){*error=e;return 0;}
  if(!ssx3_native_first_state_destroy_context(s,video)){*error=EBUSY;return 0;}
 }
 /* 1A78A0 destroys FEUIInput before any transition-context allocation. */
 if(s->ui_teardown_phase==0){
  if(s->ui_engine->delegate&&(!s->fe_delegate||s->ui_engine->delegate!=&s->fe_delegate->base)){*error=ENOTSUP;return 0;}
  ssx3_native_first_state_fe_input_release(s);s->ui_teardown_phase=1;
 }
 if(s->ui_teardown_phase==1){
  if(!ssx3_native_first_state_ui_release_lui(s)){
   *error=s->ui_textures.lui.result.native_error?s->ui_textures.lui.result.native_error:EIO;return 0;
  }
  s->ui_teardown_phase=2;
 }
 if(s->ui_teardown_phase==2){ssx3_native_first_state_ui_input_release(s);s->ui_teardown_phase=3;}
 if(s->ui_teardown_phase==3){
  if(!ssx3_native_first_state_sound_close(s->ui_engine,&s->ui_sound,error)){if(!*error)*error=EBUSY;return 0;}
  s->ui_teardown_phase=4;
 }
 if(s->ui_teardown_phase==4){
  if(!ssx3_native_first_state_ui_release_textures(s)){
   *error=s->ui_textures.temporary_xsh.result.native_error?s->ui_textures.temporary_xsh.result.native_error:EIO;return 0;
  }
  s->ui_teardown_phase=5;
 }
 if(s->ui_teardown_phase==5){
  if(!ssx3_native_first_state_fe_contexts_release(s)){*error=ENOTSUP;return 0;}
  if(!ssx3_native_first_state_title_context_release(s)){*error=ENOTSUP;return 0;}
  if(!ssx3_ui_engine_retire_pending(s->ui_engine)){*error=EBUSY;return 0;}
  if(!ssx3_ui_engine_close_animations(s->ui_engine)){*error=EBUSY;return 0;}
  s->ui_teardown_phase=6;
 }
 return 1;
}
