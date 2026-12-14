#include "services/numeric/renderer_numeric.h"
#include "frontend/ui/fonts.h"
#include "frontend/ui/file.h"
#include "rendering/textures/texture_registry.h"
#include "rendering/textures/texture_table.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/startup/owner.h"
#include "services/process/process_callbacks.h"
#include "gameplay/course/course.h"
#include "services/process/game_process_input.h"
#include "scripts/runtime/script_runtime.h"
#include "scripts/runtime/script_embedded.h"
#include "scripts/runtime/script_archive_slots.h"
#include "audio/process/sound_cancel_outcome.h"
#include "gameplay/session/owner.h"
#include "gameplay/views/view.h"
#include "gameplay/views/layout.h"
#include "gameplay/world/world.h"
#include "player/manager/manager.h"
#include "services/process/game_process_context.h"
#include "rendering/renderer/owner.h"
#include "rendering/frames/source.h"
#include "services/game/game_action_owner.h"
#include "gameplay/states/transition_manager.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <stdio.h>

static int gameplay_menu_blocks_views(const struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_open_views(struct ssx3_native_gameplay_state *game,
 struct ssx3_native_script_observer_registry *registry,struct ssx3_native_game_action_owner *actions,unsigned count)
{
 if(!game||!game->constructed||!game->process||!game->world||!game->players||!registry||!actions||count<1||count>2)return EINVAL;
 if(game->views||game->players->populated_init.stage)return EBUSY;
 struct ssx3_gameplay_world *world=game->world;
 if(!world->constructing||world->closing||!world->render||!world->render->renderer||!actions->attached)return ENODATA;
 if(game->players->human_count<(int32_t)count)return ENODATA;
 for(unsigned i=0;i<count;i++)if(!game->players->humans[i])return ENODATA;
 if(world->view_borrowers==UINT_MAX)return EOVERFLOW;
 struct ssx3_native_game_view_layout *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 game->views=o;o->game=game;o->world=world;++world->view_borrowers;
 int error=0;
 for(unsigned i=0;i<count;i++){
  o->owned_views[i]=calloc(1,sizeof *o->owned_views[i]);if(!o->owned_views[i]){error=ENOMEM;break;}
  error=ssx3_game_view_construct(o->owned_views[i],game,registry,actions,i,count==1?30000.0f:20000.0f);
  if(error)break;
  o->cameras[i]=&o->owned_views[i]->camera;o->controllers[i]=o->owned_views[i]->controller;
  game->splash.views[i]=o->owned_views[i];game->splash.camera_positions[i]=o->cameras[i]->position;
 }
 if(!error)error=ssx3_native_game_view_layout_initialize(o,world->render->renderer,o->cameras[0],o->cameras[1],count);
 o->construction_error=error;if(!error){game->splash.count=count;game->splash.current_view=0;}
 return error;
}
static int views_close_report(const char *where,int error)
{
 static unsigned reports;
 if(reports++<16)fprintf(stderr,"HUD47_VIEWS_CLOSE where=%s error=%d\n",where,error);
 return error;
}
int ssx3_native_gameplay_close_views(struct ssx3_native_gameplay_state *game)
{
 if(game&&ssx3_gameplay_pause_transition_retained(game))return views_close_report("pause_transition",EBUSY);
 if(game&&(game->replay_restore_active||game->state_service.module_snapshot_active))return views_close_report("module_snapshot",EBUSY);
 if(game&&game->simulation_frame.stage)return views_close_report("simulation_frame",EBUSY);
 if(game&&game->stream_frame.stage)return views_close_report("stream_frame",EBUSY);
 if(game&&game->ui_frame.stage)return views_close_report("ui_frame",EBUSY);
 if(game&&game->message_sound.stage)return views_close_report("message_sound",EBUSY);
 if(game&&game->players&&game->players->sound_start_borrowers)return views_close_report("player_sound_start_borrowers",EBUSY);
 if(game&&game->players&&game->players->mission_construct.stage)return views_close_report("player_mission_construct",EBUSY);
 if(game&&game->players&&game->players->frame.active)return views_close_report("player_frame",EBUSY);
 if(game&&game->players&&game->players->state3_physics_effects.active)return views_close_report("player_state3_physics",EBUSY);
 if(game&&game->players&&game->players->state3_through_physics_effects.stage)return views_close_report("player_state3_through_physics",EBUSY);
 if(!game||!game->constructed)return EINVAL;
 if(game->state_two.active)return views_close_report("state_two",EBUSY);
 if(game->state_three.stage)return views_close_report("state_three",EBUSY);
 if(game->state_three_update.stage)return views_close_report("state_three_update",EBUSY);
 if(game->state_service.state_four_stage)return views_close_report("state_four",EBUSY);
 if(game->state_service.course_transition_stage)return views_close_report("course_transition",EBUSY);
 if(game->state_service.course_entry_stage)return views_close_report("course_entry",EBUSY);
 if(game->course_phase.script)return views_close_report("course_phase_script",EBUSY);
 if(game->post_menu&&game->post_menu->retire_stage<SSX3_POST_MENU_CHILDREN_RETIRED)return views_close_report("post_menu",EBUSY);
 if(gameplay_menu_blocks_views(game))return views_close_report("menu",EBUSY);
 struct ssx3_native_game_view_layout *o=game->views;if(!o)return 0;
 if(o->game!=game||!o->world)return EINVAL;
 o->closing=1;
 /* C9AC0 destroys in view order before PlayerMan and Replay. Keep the
  * failed child's allocation and borrows if any concrete destructor refuses. */
 for(unsigned i=0;i<2;i++)if(o->owned_views[i]){
  int e=ssx3_game_view_close(o->owned_views[i]);if(e){char where[32];snprintf(where,sizeof where,"view_%u",i);return views_close_report(where,e);}
  game->splash.views[i]=NULL;game->splash.camera_positions[i]=NULL;
  o->controllers[i]=NULL;o->cameras[i]=NULL;
  free(o->owned_views[i]);o->owned_views[i]=NULL;
 }
 game->splash.count=0;game->splash.current_view=0;
 --o->world->view_borrowers;game->views=NULL;free(o);return 0;
}
static int script_descriptors_open(struct ssx3_native_script_runtime *r)
{
 if(r->descriptors)return EBUSY;
 struct ssx3_native_script_descriptor *d=calloc(10,sizeof *d);if(!d)return ENOMEM;
 r->descriptors=r->free_descriptors=d;
 for(unsigned i=0;i<10;i++){
  for(unsigned j=0;j<3;j++)d[i].roles[j]=-1;
  d[i].view=-1;d[i].next=i<9?&d[i+1]:NULL;
 }
 return 0;
}
/* CC9F7/F9DE0's typed composite-registration portion. The enclosing
 * GameModule loader has further operations and remains separately guarded. */
int ssx3_native_gameplay_open_script_observers(struct ssx3_native_gameplay_state *game,
 struct ssx3_native_script_observer_registry *registry)
{
 if(!game||!game->constructed||!game->process||!registry||!registry->embedded)return EINVAL;
 struct ssx3_native_script_runtime *runtime=registry->embedded->composite[0].runtime;
 if(!runtime||&runtime->observers!=registry)return ENODATA;
 if(game->script_channels&&game->script_channels!=runtime)return EBUSY;
 if(runtime->course.channels_constructed&&runtime->channel_owner!=game)return EBUSY;
 if(runtime->channel_owner&&runtime->channel_owner!=game)return EBUSY;
 if(!runtime->descriptors){int e=script_descriptors_open(runtime);if(e)return e;}
 /* The partial descriptor allocation already belongs to this module. */
 game->script_channels=runtime;runtime->channel_owner=game;
 if(!runtime->course.channels_constructed){
  int e=ssx3_script_course_construct_channels(runtime);if(e)return e;
 }
 int native=0;if(!ssx3_native_script_embedded_register(registry->embedded,runtime,&native))return native?native:EIO;
 return 0;
}
/* CC9F7 -> F9DE0. Partial ownership stays on the runtime for FB530. */
int ssx3_native_gameplay_open_script_module(struct ssx3_native_gameplay_state *game,
 struct ssx3_native_script_runtime *r)
{
 if(!game||!game->constructed||!game->process||!r||!r->initialized||!r->archives||
    !r->archives->channel||!r->observers.embedded||!r->course.animations||
    !r->course.sounds||!r->course.source_key)return EINVAL;
 if(game->process->script_runtime!=r)return ENODATA;
 if((!ssx3_process_callbacks_is_actor(game->process->callbacks)||
     !ssx3_native_file_is_designated_actor(r->archives->channel))&&!ssx3_gameplay_prefix_is_worker(game))return EPERM;
 if(game->script_channels||r->channel_owner||r->module_stage||r->descriptors||r->course.channels_constructed)return EBUSY;
 for(unsigned i=0;i<20;i++)if(r->observers.modules[i])return EBUSY;
 int allocation=script_descriptors_open(r);if(allocation)return allocation;
 r->module_stage=1;r->channel_owner=game;game->script_channels=r;
 struct ssx3_native_file_result result={0};int error=0;
 if(!ssx3_native_script_archive_begin_main(r->archives,&result))return result.native_error?result.native_error:EIO;
 r->module_stage=2;
 /* Retain F3D40's slot key through native partial publication. Its actual
  * return, or completed cancellation, owns the later sentinel store. */
 if(!ssx3_native_script_archive_join(r->archives,&r->archives->slots[0],&result,&error))return error?error:EIO;
 *r->course.source_key=0;r->module_key_active=1;
 int published=ssx3_native_script_archive_publish(r->archives,&r->archives->slots[0],
  r->course.animations,r->course.sounds,&r->index,r->course.source_key,&error);
 if(!published)return error?error:EIO;
 *r->course.source_key=10;r->module_key_active=0;
 r->module_stage=3;
 if(!ssx3_native_script_embedded_register(r->observers.embedded,r,&error))return error?error:EIO;
 r->module_stage=4;
 error=ssx3_script_course_construct_channels(r);if(error)return error;
 r->module_stage=5;return 0;
}
int ssx3_native_gameplay_open_view_effects(struct ssx3_native_gameplay_state *game,
 struct ssx3_native_script_observer_registry *registry)
{
 if(!game||!game->constructed||!game->process||!game->world||!registry)return EINVAL;
 struct ssx3_game_effect_buckets *buckets=&game->process->effect_buckets;
 if(!buckets->opened||!game->views||game->views->game!=game||game->views->closing||game->views->construction_error)return ENODATA;
 for(unsigned i=0;i<2;i++)if(game->transition[i]||game->splash.splash[i])return EBUSY;
 for(unsigned i=0;i<2;i++){
  int e=ssx3_transition_manager_create(&game->transition[i],buckets,registry,
   &game->process->transition_shapes,game->world->render->renderer,(int32_t)i);if(e)return e;
  e=ssx3_game_splash_create(&game->splash.splash[i],buckets,(int32_t)i);if(e)return e;
 }
 return 0;
}
int ssx3_native_gameplay_close_view_effects(struct ssx3_native_gameplay_state *game)
{
 if(game&&game->players&&(game->players->mission_construct.stage||game->players->frame.active||game->players->state3_physics_effects.active||game->players->state3_through_physics_effects.stage))return EBUSY;
 if(!game||!game->constructed)return EINVAL;
 if(game->post_menu&&!game->post_menu->closing)return EBUSY;
 if(game->state_two.active||game->state_three.stage||game->state_three_update.stage||game->state_service.state_four_stage||game->state_service.state_one_stage||
    game->state_service.state_one_update_stage||(game->players&&(game->players->course_reset_stage||game->players->transition_reset_stage)))return EBUSY;
 /* CC742 retires bucket2 before bucket3, before C9AC0 retires cameras.
  * Real bucket destruction also clears these same owning slots. */
 for(unsigned i=0;i<2;i++)ssx3_game_splash_close(&game->splash.splash[i]);
 for(unsigned i=0;i<2;i++){int e=ssx3_transition_manager_close(&game->transition[i]);if(e)return e;}
 return 0;
}
int ssx3_native_gameplay_open_effect_settings(struct ssx3_native_gameplay_state *game)
{
 if(!game||!game->constructed||!game->world||!game->world->constructing||
    game->world->closing||!game->world->render||!game->world->light_settings)return EINVAL;
 if(game->effect_settings)return EBUSY;
 struct ssx3_player_effect_process *p=&game->world->render->player_effects;
 if(p->constructed||p->world)return EBUSY;
 if(game->world->effect_setting_borrowers==UINT_MAX)return EOVERFLOW;
 ++game->world->effect_setting_borrowers;game->effect_settings=p;
 return ssx3_player_effect_process_construct(p,game->world->light_settings);
}
int ssx3_native_gameplay_close_effect_settings(struct ssx3_native_gameplay_state *game)
{
 if(!game||!game->constructed)return EINVAL;if(!game->effect_settings)return 0;
 if(game->avalanche_borrowers||(game->state_service.state_one_mode==1&&ssx3_gameplay_state_one_needs_script(game)))return EBUSY;
 if(game->players&&(game->players->state3_effect_frame.stage||game->players->state3_post_effects.stage||game->players->state3_wake_frame.stage||game->players->state3_spark_frame.stage||game->players->mission_construct.stage||game->players->frame.active||game->players->state3_physics_effects.active||game->players->state3_through_physics_effects.stage))return EBUSY;
 if(!game->world||!game->world->effect_setting_borrowers)return EINVAL;
 ssx3_player_effect_process_close(game->effect_settings);game->effect_settings=NULL;
 --game->world->effect_setting_borrowers;return 0;
}

/* CC96D reaches FB530 after the World/Player teardown. This is its actual
 * idle channel/queue destruction component; other FB530 effects retain their
 * own callers and native owners. The Script process remains alive afterward. */
static int close_script_channels(struct ssx3_native_gameplay_state *game,struct ssx3_script_close_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_script_close_outcome){0};
 if(game&&(game->simulation_frame.stage||game->stream_frame.stage||game->ui_frame.stage||game->message_sound.stage))return EBUSY;
 if(!game||!game->constructed)return EINVAL;
 struct ssx3_native_script_runtime *r=game->script_channels;if(!r){out->completed=1;return 0;}
 out->operation_error=r->channel_close_operation_error;out->cleanup_error=r->channel_close_error;
 if(game->activation.stage||ssx3_gameplay_state_one_needs_script(game))return EBUSY;
 if(r->channel_owner!=game)return EINVAL;
 if(r->module_stage&&(r->phase_borrowers||r->world_marker_borrowers))return EBUSY;
 int e=0;
 if(r->module_stage){
  if(r->course.channels_constructed)for(unsigned i=0;i<4;i++){struct ssx3_sound_cancel_outcome child={0};
   e=ssx3_script_course_cancel_channel_continue(r,i,&child);
   struct ssx3_script_close_outcome closed={child.completed,child.operation_error,child.cleanup_error};ssx3_native_script_retain_close_result(r,&closed);
   if(!child.completed)return e?e:EBUSY;
  }
 }else {e=ssx3_script_course_retire_channels(r);if(e)return e;}
 if(r->module_stage){
  int native=0;
  /* F3920 visits the actual contexts in ordinal order. Preserve the
   * partially retired context and its loans if a real leave fails. */
  for(unsigned i=0;i<16;i++){
   struct ssx3_native_script_context *c=&r->contexts[i];
   if(c->active){struct ssx3_script_close_outcome child={0};native=ssx3_native_script_stop_loaded_continue(r,c,&child);
    out->operation_error=r->channel_close_operation_error;out->cleanup_error=r->channel_close_error;
    if(!child.completed)return native?native:EBUSY;}
   else if(c->cleanup_pending||c->task||c->descriptor)return EBUSY;
  }
  struct ssx3_native_script_embedded *embedded=r->observers.embedded;
  if(embedded){
   struct ssx3_sound_cancel_outcome child={0};native=ssx3_native_script_embedded_remove_continue(embedded,r,&child);
   struct ssx3_script_close_outcome closed={child.completed,child.operation_error,child.cleanup_error};ssx3_native_script_retain_close_result(r,&closed);
   if(!child.completed)return native?native:EBUSY;
   r->observers.embedded=embedded;
  }
  struct ssx3_native_file_result result={0};
  struct ssx3_script_close_outcome course={0};native=ssx3_script_course_close_continue(r,&result,&course);
  out->operation_error=r->channel_close_operation_error;out->cleanup_error=r->channel_close_error;
  if(!course.completed)return native?native:EBUSY;
  for(unsigned i=0;i<10;i++){
   struct ssx3_script_close_outcome child={0};native=ssx3_native_script_archive_close_continue(r->archives,&r->archives->slots[i],&result,&child);
   ssx3_native_script_retain_close_result(r,&child);out->operation_error=r->channel_close_operation_error;out->cleanup_error=r->channel_close_error;
   if(!child.completed)return native?native:EBUSY;
   if(i==0&&r->module_key_active){*r->course.source_key=10;r->module_key_active=0;}
   if(r->course.archive_finishing&(1u<<i)){
    *r->course.source_key=10;r->course.archive_finishing&=(uint16_t)~(1u<<i);
   }
  }
  e=ssx3_script_course_retire_channels(r);if(e)return e;
  free(r->descriptors);r->descriptors=r->free_descriptors=NULL;r->module_stage=0;
 }else if(r->descriptors){
  for(unsigned i=0;i<16;i++)if(r->contexts[i].descriptor)return EBUSY;
  free(r->descriptors);r->descriptors=r->free_descriptors=NULL;
 }
 out->operation_error=r->channel_close_operation_error;out->cleanup_error=r->channel_close_error;out->completed=1;
 r->channel_close_operation_error=r->channel_close_error=0;r->channel_owner=NULL;game->script_channels=NULL;return out->cleanup_error;
}

int ssx3_native_gameplay_close_script_channels_continue(struct ssx3_native_gameplay_state *game,struct ssx3_script_close_outcome *out)
{
 if(!out)return EINVAL;int error=close_script_channels(game,out);
 if(!out->completed&&game&&game->script_channels){out->operation_error=game->script_channels->channel_close_operation_error;out->cleanup_error=game->script_channels->channel_close_error;}
 return error;
}
int ssx3_native_gameplay_close_script_channels(struct ssx3_native_gameplay_state *game)
{
 struct ssx3_script_close_outcome out={0};int error=ssx3_native_gameplay_close_script_channels_continue(game,&out);
 return out.operation_error?out.operation_error:error;
}

/* The GameModule's 1B1F10 font is a separate real owner, not the two process
 * UI fonts. ui_fonts retains real file/texture outcomes across partial load. */
struct ssx3_gameplay_debug_font {
 struct ssx3_ui_fonts font;
 struct ssx3_renderer *renderer;struct ssx3_native_file_channel *files;
 const int *priority;int error;
};
int ssx3_native_gameplay_debug_font_configure(struct ssx3_native_gameplay_state *g,int scale)
{
 if(!g||!g->debug_font||g->debug_font->error||!g->debug_font->font.entries[0].font)return ENODATA;
 struct ssx3_native_font_instance *font=&g->debug_font->font.entries[0].font->style;
 if(scale){font->scale_x=ssx3_native_original_mul_f32(font->base_scale_x,0x1.99999ap-1f);font->scale_y=ssx3_native_original_mul_f32(font->base_scale_y,0x1.99999ap-1f);}
 font->shadow_x=font->shadow_y=2.0f;font->color[0]=1.0f;font->color[1]=font->color[2]=0x1.99999ap-1f;font->color[3]=0.0f;return 0;
}
int ssx3_native_gameplay_debug_font_clear_shadow(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->debug_font||g->debug_font->error||!g->debug_font->font.entries[0].font)return ENODATA;
 struct ssx3_native_font_instance *font=&g->debug_font->font.entries[0].font->style;font->shadow_x=font->shadow_y=0;return 0;
}
/* 125970 initializes the MenuSys stack and selector fields. Unimplemented
 * stack/frame domains are not dispatched by this bounded constructor. */
struct gameplay_menu_sys {
 int32_t count,index,selection,previous;unsigned enabled; /* Source +0 count / +54 gate */
 struct ssx3_native_font_resource *font;
 struct ssx3_native_ui_controller *controller;
 int32_t texture;
};
struct ssx3_gameplay_menu {
 struct gameplay_menu_sys *sys;
 struct ssx3_native_game_action_owner *actions;
 struct ssx3_native_ui_controller *controller;
 struct ssx3_renderer *renderer;struct ssx3_native_file_channel *files;
 const int *priority;struct ssx3_ui_file image;
 struct ssx3_texture_load_outcome texture_outcome;
 int32_t texture;int error;unsigned views_attempted,closing,closed;
};
static int gameplay_menu_blocks_views(const struct ssx3_native_gameplay_state *g)
{return g->menu&&!g->menu->closing&&!g->menu->closed;}
static int menu_actor(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->process||!g->process->callbacks||!g->process->frontend||!g->process->frontend->files)return EINVAL;
 return ssx3_process_callbacks_is_actor(g->process->callbacks)&&
  ssx3_native_file_is_designated_actor(g->process->frontend->files)?0:EPERM;
}
int ssx3_native_gameplay_open_debug_font(struct ssx3_native_gameplay_state *g)
{
 int e=menu_actor(g);if(e&&!ssx3_gameplay_prefix_is_worker(g))return e;
 if(g->debug_font)return g->debug_font->error?g->debug_font->error:EBUSY;
 struct ssx3_native_first_state_process *p=g->process->frontend;
 if(!p->renderer||!p->file_priority)return ENODATA;
 struct ssx3_gameplay_debug_font *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 g->debug_font=o;o->renderer=p->renderer;o->files=p->files;o->priority=p->file_priority;
 o->font.count=1;o->font.entries[0].path="data/fonts/debugfnt.ffn";
 o->font.entries[0].name=ssx3_ui_name_id("DebugFont");
 if(!ssx3_ui_fonts_load(&o->font,o->renderer,o->files,o->priority,&e))o->error=e?e:EIO;
 else if(!o->font.entries[0].font)o->error=ENOMEM;
 return o->error;
}
int ssx3_native_gameplay_close_debug_font(struct ssx3_native_gameplay_state *g)
{
 int e=menu_actor(g);if(e)return e;if(!g->debug_font)return 0;
 if(g->world||(g->menu&&!g->menu->closed))return EBUSY;
 struct ssx3_gameplay_debug_font *o=g->debug_font;
 if(!ssx3_ui_fonts_close(&o->font,o->renderer,o->files,&e))return e?e:EIO;
 free(o);g->debug_font=NULL;return 0;
}
struct menu_input_call {struct ssx3_gameplay_menu *menu;int error;};
static void menu_input_on_source(void *context)
{
 struct menu_input_call *c=context;struct ssx3_gameplay_menu *o=c->menu;
 c->error=ssx3_native_game_actions_acquire_controller(o->actions,0,&o->controller);
 if(!c->error)o->sys->controller=o->controller;
}
struct menu_texture_call {struct ssx3_native_gameplay_state *game;struct ssx3_gameplay_menu *menu;int loaded,error;};
static void menu_texture_on_source(void *context)
{
 struct menu_texture_call *c=context;struct ssx3_gameplay_menu *o=c->menu;
 if(o->texture>=0&&!ssx3_renderer_texture_set_source_name(o->renderer,o->texture,"menu")){c->error=EIO;return;}
 if(!c->loaded){c->error=o->texture_outcome.service.native_error?o->texture_outcome.service.native_error:EIO;return;}
 c->game->menu_texture_210=o->texture;c->game->menu_texture_published=1;o->sys->texture=o->texture;
}
static int gameplay_open_menu(struct ssx3_native_gameplay_state *g,
 struct ssx3_native_script_observer_registry *scripts,struct ssx3_native_game_action_owner *actions,int borrowed_views)
{
 int e=menu_actor(g);
 if(e&&e!=EPERM)return e;
 if(g&&g->loading_prefix&&g->loading_prefix->worker_task){if(!ssx3_gameplay_prefix_is_worker(g))return EPERM;}
 else if(e)return e;
 if(!g->players||!g->debug_font||g->debug_font->error||!g->debug_font->font.entries[0].font||!scripts||!actions)return EINVAL;
 if(!borrowed_views&&(!g->roster||g->roster->stage!=10||g->roster->closing))return EINVAL;
 if(g->menu)return g->menu->error?g->menu->error:EBUSY;
 if(borrowed_views){if(!g->views||g->views->closing||g->views->construction_error||g->views->game!=g||
   g->views->world!=g->world||!g->views->owned_views[0]||!g->views->owned_views[0]->constructed||
   g->views->owned_views[0]->game!=g||!g->views->owned_views[0]->manual||
   g->views->owned_views[0]->manual->actions!=actions||!g->views->owned_views[0]->script||
   g->views->owned_views[0]->script->registry!=scripts)return ENODATA;}
 else if(g->views)return EBUSY;
 if(g->process->game_mode.replay_active)return ENOTSUP;
 if(!g->process->engine||g->process->frontend->actions!=actions||actions->input!=g->process->engine->input)return EINVAL;
 struct ssx3_gameplay_menu *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 g->menu=o;o->texture=-1;o->actions=actions;o->renderer=g->debug_font->renderer;
 o->files=g->debug_font->files;o->priority=g->debug_font->priority;o->views_attempted=!borrowed_views;
 if(!borrowed_views){e=ssx3_native_gameplay_open_views(g,scripts,actions,(unsigned)g->players->human_count);if(e)goto fail;}
 o->sys=calloc(1,sizeof *o->sys);if(!o->sys){e=ENOMEM;goto fail;}
 o->sys->index=11;o->sys->selection=o->sys->previous=-1;o->sys->texture=-1;
 o->sys->font=g->debug_font->font.entries[0].font;
 {struct menu_input_call call={o,0};int native=0;
  if(!ssx3_renderer_source_call(o->renderer,menu_input_on_source,&call,&native)){e=native?native:EIO;goto fail;}
  if(call.error){e=call.error;goto fail;}}
 if(!ssx3_ui_xsh_file_load(&o->image,o->files,"data/fonts/menu.xsh",*o->priority)){
  e=o->image.result.native_error?o->image.result.native_error:EIO;goto fail;}
 struct ssx3_owned_texture_collection images={0};
 enum ssx3_texture_collection_status status=ssx3_texture_collection_decode(&images,o->image.bytes,o->image.size);
 if(status!=SSX3_TEXTURE_COLLECTION_OK||!images.collection.count){ssx3_texture_collection_close(&images);e=status==SSX3_TEXTURE_COLLECTION_NOMEM?ENOMEM:EINVAL;goto fail;}
 const struct ssx3_named_texture_asset *first=&images.collection.assets[0];
 int okay=ssx3_renderer_texture_load_packed(o->renderer,-1,SSX3_TEXTURE_SOURCE_OWNED,
  first->packed_image,first->packed_bytes,&o->texture,&o->texture_outcome);
 ssx3_texture_collection_close(&images);
 {struct menu_texture_call call={g,o,okay,0};int native=0;
  if(!ssx3_renderer_source_call(o->renderer,menu_texture_on_source,&call,&native)){e=native?native:EIO;goto fail;}
  if(call.error){e=call.error;goto fail;}}
 if(!ssx3_ui_file_close(&o->image,o->files,*o->priority)){e=o->image.result.native_error?o->image.result.native_error:EIO;goto fail;}
 return 0;
fail:o->error=e?e:EIO;return o->error;
}
/* The full CCEF3 route owns its newly constructed views and retains the
 * original CC990 roster guard. The component entry borrows existing real
 * views; the same MenuSys/font/file/controller constructors run afterward. */
int ssx3_native_gameplay_open_menu_component(struct ssx3_native_gameplay_state *g,
 struct ssx3_native_script_observer_registry *scripts,struct ssx3_native_game_action_owner *actions)
{return gameplay_open_menu(g,scripts,actions,0);}
int ssx3_native_gameplay_open_menu_after_views(struct ssx3_native_gameplay_state *g,
 struct ssx3_native_script_observer_registry *scripts,struct ssx3_native_game_action_owner *actions)
{return gameplay_open_menu(g,scripts,actions,1);}
/* 127590/1275A0/1275B0/1275C0: real action reads of +A8, with no
 * invented input sample. Wider MenuSys stack, updates and rendering remain
 * unsupported and do not become admitted by this getter. */
int ssx3_native_gameplay_menu_input(struct ssx3_native_gameplay_state *g,unsigned action,float *value)
{
 int e=menu_actor(g);if(e)return e;
 if(!g->menu||g->menu->closed||!g->menu->sys||g->menu->error||!value)return EINVAL;
 if(action<62||action>65)return ENOTSUP;
 struct ssx3_native_ui_controller *c=g->menu->sys->controller;
 if(!c||!c->actions||!c->controls)return ENODATA;
 return ssx3_native_action_value(c->actions,c->controls,action,value)?0:EIO;
}
int ssx3_native_gameplay_menu_texture(const struct ssx3_native_gameplay_state *g,int32_t *texture)
{
 if(!g||!texture)return EINVAL;
 if(!g->menu||!g->menu_texture_published)return ENODATA;
 *texture=g->menu_texture_210;return 0;
}
int ssx3_native_gameplay_menu_ready(const struct ssx3_native_gameplay_state *g)
{return g&&g->menu&&g->menu->sys&&g->menu->controller&&!g->menu->closing&&!g->menu->closed&&
 !g->menu->error&&!g->menu->image.file&&!g->menu->image.bytes&&g->menu_texture_published;}
int ssx3_native_gameplay_menu_children_retired(const struct ssx3_native_gameplay_state *g)
{return g&&(!g->menu||g->menu->closed);}
/* CC712 frees MenuSys, C9AC0 later frees views. The +210 texture survives
 * both until CC908. No menu frame may be running while these owners retire. */
int ssx3_native_gameplay_close_menu_sys(struct ssx3_native_gameplay_state *g)
{
 if(g&&g->ui_frame.stage)return views_close_report("sys_ui_frame",EBUSY);
 if(g&&g->message_sound.stage)return views_close_report("sys_message_sound",EBUSY);
 int e=menu_actor(g);if(e)return e;if(!g->menu)return 0;
 struct ssx3_gameplay_menu *o=g->menu;if(o->closed)return 0;
 if(g->post_menu&&!g->post_menu->closing)return views_close_report("sys_post_menu",EBUSY);o->closing=1;
 if(o->image.file||o->image.bytes){if(!ssx3_ui_file_close(&o->image,o->files,*o->priority))return views_close_report("sys_image",o->image.result.native_error?o->image.result.native_error:EIO);}
 if(o->controller){e=ssx3_native_game_actions_release_controller(o->actions);if(e)return views_close_report("sys_controller",e);o->controller=NULL;}
 free(o->sys);o->sys=NULL;return 0;
}
int ssx3_native_gameplay_close_menu_component(struct ssx3_native_gameplay_state *g)
{
 if(g&&g->ui_frame.stage)return views_close_report("menu_ui_frame",EBUSY);
 if(g&&g->message_sound.stage)return views_close_report("menu_message_sound",EBUSY);
 int e=menu_actor(g);if(e)return e;if(!g->menu)return 0;
 if(g->post_menu&&g->post_menu->retire_stage<SSX3_POST_MENU_CHILDREN_RETIRED)return views_close_report("menu_post_children",EBUSY);
 struct ssx3_gameplay_menu *o=g->menu;if(o->closed)return 0;
 e=ssx3_native_gameplay_close_menu_sys(g);if(e)return views_close_report("menu_sys",e);
 if(o->views_attempted){e=ssx3_native_gameplay_close_views(g);if(e)return e;o->views_attempted=0;}
 o->closed=1;return 0;
}
int ssx3_native_gameplay_close_menu_texture(struct ssx3_native_gameplay_state *g)
{
 int e=menu_actor(g);if(e)return e;if(!g->menu)return 0;
 struct ssx3_gameplay_menu *o=g->menu;
 if(!o->closed||g->world||g->debug_font||g->views||g->players)return EBUSY;
 if(o->texture>=0){if(!ssx3_renderer_texture_remove(o->renderer,(unsigned)o->texture))return EBUSY;o->texture=-1;}
 g->menu_texture_published=0;g->menu_texture_210=-1;
 free(o);g->menu=NULL;return 0;
}

/* 125990 reads actual constructor-owned MenuSys +0/+54. Stack mutation and
 * frame domains remain guarded by their existing native owner. */
int ssx3_native_gameplay_menu_modal_active(const struct ssx3_native_gameplay_state *g,int *active)
{if(!g||!active||!g->menu||!g->menu->sys||g->menu->closed||g->menu->closing)return ENODATA;
 *active=g->menu->sys->count!=0&&g->menu->sys->enabled!=0;return 0;}
