#include "native_first_state_owner.h"
#include "native_gameplay_overlay.h"
#include "native_fixed_clock.h"
#include "host_video_settings.h"
#include "host_frame_profile.h"
#include "native_movie_owner.h"
#include "native_sound_process.h"
#include "native_frontend_sequence.h"
#include "native_game_configuration.h"
#include "native_game_services.h"
#include "native_game_process_context.h"
#include "native_game_process_input.h"
#include "native_process_startup.h"
#include "native_renderer_process.h"
#include "native_renderer_drain.h"
#include "native_renderer_frame.h"
#include "native_game_state_fade_draw.h"
#include "native_scene_asset_poll.h"
#include "native_menu_actor_update.h"
#include "native_animation_runtime.h"
#include "native_action_map.h"
#include "native_controller.h"
#include "native_map_textures.h"
#include "native_strip_producer.h"
#include "native_renderer_numeric.h"
#include "native_camera.h"
#include "native_view_matrix_stack.h"
#include "native_ui_render.h"
#include "native_scene_light_palette_file.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

/* 104650/104660 operate on the currently published sequence, if any. */
static int movie_music(struct ssx3_native_first_state_process *p,uint8_t pause)
{
 if(!p->audio||!p->audio->owner)return EINVAL;
 struct ssx3_sound_sequence *sequence=p->audio->owner->music.current_sequence;
 int error=0;
 if(sequence&&!ssx3_frontend_sequence_pause(sequence,pause,&error))return error?error:EIO;
 return 0;
}
static int open_movie(struct ssx3_native_first_state *s)
{
 struct ssx3_native_first_state_process *p=s->process;
 struct ssx3_native_sound_context *sound=p->audio?p->audio->owner:NULL;
 if(!sound||!sound->process||!sound->process->scheduler||!p->movie_requests)return EINVAL;
 int error=0;
 if(!s->movie_open_phase){
  error=ssx3_native_movie_allocate(&s->movie,sound->process->scheduler,p->files,p->renderer);
  if(error)return error;s->movie_open_phase=1;
 }
 if(s->movie_open_phase==1){error=movie_music(p,1);if(error)return error;s->movie_open_phase=2;}
 if(s->movie_open_phase==2){
  uint32_t requests=*p->movie_requests;uint32_t selected=0;s->movie_pending=0;
  if(requests&1u){selected=1;s->movie_path="data\\movies\\eabig.mad";}
  else if(requests&2u){selected=2;s->movie_path="data\\movies\\thx.mad";}
  else if(requests&4u){
   struct ssx3_game_configuration *configuration=NULL;
   if(!ssx3_game_services_configuration(p->services,&configuration,&error))return error?error:EIO;
   if(!configuration)return EINVAL;
   int intro_dj=0;
   if(!((configuration->current.flags>>22)&7u)){
    intro_dj=sound->intro_voice_available!=0;sound->intro_voice_available=0;
   }
   selected=4;s->movie_pending=1;
   s->movie_path=intro_dj?"data\\movies\\intro_dj.mad":"data\\movies\\intro.mad";
  }
  if(!selected)return ENOTSUP;
  *p->movie_requests=requests&~selected;p->movie_current=selected;s->movie_open_phase=3;
 }
 if(s->movie_open_phase==3){
  error=ssx3_native_movie_open(s->movie,sound->process->scheduler,sound->process->device.stream_registry,
   p->files,p->renderer,s->movie_path,NULL,0,32);
  if(error)return error;s->movie_open_phase=4;
 }
 return 0;
}
static int skip_movie(struct ssx3_native_first_state_process *p,int *skip)
{
 *skip=0;if(!p->actions||!p->actions->attached)return EINVAL;
 for(unsigned i=0;i<4;i++){
  const struct ssx3_native_ui_controller *c=p->actions->controller_slots[i];
  if(!c)return EINVAL;
  if(!ssx3_native_controller_has_handle(c->device))continue;
  if(!c->actions||!c->controls)return EINVAL;
  int active=0;
  if(!ssx3_native_action_test(c->actions,c->controls,0x70,&active))return EIO;
  if(active){*skip=1;return 0;}
  if(!ssx3_native_action_test(c->actions,c->controls,0x7a,&active))return EIO;
  if(active){*skip=1;return 0;}
 }
 return 0;
}
/* Borrow the real process metadata for this Source operation. Initial inactive
 * actors do not perform the original character-service getter. All equipment
 * views point into the same live owners used by UI/profile mutation. */
static int actor_inputs(struct ssx3_native_first_state *s,struct ssx3_menu_actor_update_inputs *in,
 struct ssx3_particle_equipment equipment[30],struct ssx3_particle_action_game_data *particles)
{
 struct ssx3_native_first_state_process *p=s->process;struct ssx3_renderer *r=p->renderer;int error=0;
  if(!p->services||!p->animation||!p->animation->selection||!p->animation->mapping||
     !r->effect_assets||!r->owner||!r->owner->world)return EINVAL;
  struct ssx3_character_process *characters=NULL;
  if(!ssx3_game_services_characters(p->services,&characters,&error))return error?error:EIO;
  if(!characters||!characters->catalog)return EINVAL;
  for(unsigned category=0;category<3;category++)for(unsigned group=0;group<10;group++){
   const struct ssx3_bolt_equipment *owner=&characters->profiles[category][group].equipment;
   equipment[category*10+group]=(struct ssx3_particle_equipment){
    .index=owner->reverse,.index_count=owner->reverse_count,
    .entries=owner->entries,.entry_count=owner->count};
  }
  *particles=(struct ssx3_particle_action_game_data){.modes=characters->catalog->action_modes,
   .mode_count=SSX3_BOLT_MODES,.equipment=equipment,.category_count=3,.equipment_count=30,.ui=s->ui_engine};
  in->characters=characters;in->lookup_owner=&p->lookup;in->assets=&s->scene_assets;
  in->files=p->files;in->file_worker=NULL;in->file_priority=p->file_priority;
  in->textures=&r->owner->texture_registry;
  in->environment=r->effect_assets->environment_selectors;in->zero_vector=r->owner->world->zero_vector;
  in->animation_catalog=&p->animation->selection->catalog;in->animation_process=p->animation->mapping;
  in->random=&r->owner->world->random;in->particles=particles;
 return 0;
}
int ssx3_native_first_state_update_actors(struct ssx3_native_first_state *s)
{
 struct ssx3_native_first_state_process *p=s->process;
 struct ssx3_renderer *r=p->renderer;
 struct ssx3_menu_actor_update_inputs in={.renderer=r,.frame_number=r->source_frame_number};
 int need=0,error=0;
 for(unsigned i=0;i<2;i++){
  const struct ssx3_menu_actor *actor=&s->actors[i];
  if(actor->draw_flags>=0){
   if(r->source_frame_number>actor->draw_flags||actor->effects_visible)need=1;
  }else if(actor->asset_group>=0&&actor->asset_group<10)need=1;
 }
 struct ssx3_particle_equipment equipment[30];struct ssx3_particle_action_game_data particles={0};
 if(need){error=actor_inputs(s,&in,equipment,&particles);if(error)return error;}
 if(!ssx3_menu_actor_pair_update(s->actors,&in,&error))return error?error:EIO;
 return 0;
}
/*90CF0..90D3B: actor0 stop/begin(0,4,0), then actor1 stop/begin(1,0,0).
 * Real asset/file/texture ownership and the initial load attempt are shared
 * with the normal actor update, without advancing its frame clock. */
int ssx3_native_first_state_reset_menu_models(struct ssx3_native_first_state *s)
{
 if(!s||!s->process||!s->process->renderer)return EINVAL;
 struct ssx3_renderer *r=s->process->renderer;
 struct ssx3_menu_actor_update_inputs in={.renderer=r,.frame_number=r->source_frame_number};
 struct ssx3_particle_equipment equipment[30];struct ssx3_particle_action_game_data particles={0};
 int error=actor_inputs(s,&in,equipment,&particles);if(error)return error;
 for(unsigned player=0;player<2;player++){
  if(!ssx3_menu_actor_stop(&s->actors[player],r))return EIO;
  if(!ssx3_menu_actor_begin_after_stop(&s->actors[player],(int32_t)player,player?0:4,0,&in,&error))return error?error:EIO;
 }
 return 0;
}
/* Actual 85CE0 caller: construct the same process-owned Source inputs as
 * the frame path and immediately refresh the selected actor. */
int ssx3_native_first_state_refresh_equipment(struct ssx3_native_first_state *s,unsigned player,const struct ssx3_bolt_equipment *equipment)
{
 if(!s||!s->process||player>=2)return EINVAL;
 struct ssx3_native_first_state_process *p=s->process;int error=0;
 if(!p->services||!p->renderer||!p->files||!p->file_priority||!p->lookup)return EINVAL;
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(p->services,&characters,&error))return error?error:EIO;
 struct ssx3_menu_actor_update_inputs in={.characters=characters,.lookup_owner=&p->lookup,
  .assets=&s->scene_assets,.files=p->files,.file_priority=p->file_priority,.renderer=p->renderer};
 if(!ssx3_menu_actor_refresh_equipment(&s->actors[player],equipment,&in,&error))return error?error:EIO;
 return 0;
}
struct ssx3_native_game_state_result ssx3_native_first_state_update(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result result={0};
 if(!base){result.native_error=EINVAL;return result;}
 struct ssx3_native_first_state *s=(struct ssx3_native_first_state *)base;
 struct ssx3_native_first_state_process *p=s->process;
 if(!p||!p->process_context||!p->process_context->callbacks||
    !ssx3_process_callbacks_is_actor(p->process_context->callbacks)||!p->movie_requests){result.native_error=EINVAL;return result;}
 ssx3_gameplay_overlay_release(&s->overlay);
 if(s->movie_error){result.native_error=s->movie_error;return result;}
 if(s->movie_update_suppressed)return result;
 ssx3_native_game_state_fade_update(&s->fade);
 int error=0;const char *stage="movie open";
 if(!s->movie&&*p->movie_requests){error=open_movie(s);if(error)goto fail;}
 if(s->movie){
  int finished=s->movie->complete;
  if(!finished){
   stage="movie update";int complete=0;error=ssx3_native_movie_update(s->movie,&complete);if(error)goto fail;
   if(s->movie_pending){stage="movie skip input";error=skip_movie(p,&finished);if(error)goto fail;}
  }
  if(finished){
   stage="movie retirement";
   if(!ssx3_native_movie_close(&s->movie,&error)){if(!error)error=EIO;goto fail;}
   if(error)goto fail;
   s->movie_open_phase=0;s->movie_path=NULL;s->movie_update_suppressed=1;s->movie_pending=0;
   if(!*p->movie_requests){stage="menu music resume";error=movie_music(p,0);if(error)goto fail;}
  }
  return result;
 }
 stage="frontend admission";
 if(!p->game_loop||!p->renderer||!p->renderer->owner||!p->renderer->owner->world||!p->files||!p->file_priority){error=EINVAL;goto fail;}
 if(!p->game_loop->next){
  stage="UI update";enum ssx3_native_ui_update_status status=ssx3_native_first_state_update_ui(s,&error);
  if(status!=SSX3_NATIVE_UI_UPDATE_OK){if(!error)error=status==SSX3_NATIVE_UI_UPDATE_PRIMARY_UNSUPPORTED?ENOTSUP:EIO;goto fail;}
 }else s->fade.stopping=1;
 ssx3_native_game_camera_update_view(&s->camera,p->renderer->owner->world->game_camera_basis);
 stage="scene asset polling";
 if(!ssx3_scene_asset_poll(&s->scene_assets,p->files,NULL,p->file_priority)){
  error=s->scene_assets.last_failure.native_error?s->scene_assets.last_failure.native_error:EIO;goto fail;
 }
 stage="character load/pose";error=ssx3_native_first_state_update_actors(s);if(error)goto fail;
 if(p->process_context->map_textures){stage="map textures";error=ssx3_map_textures_update(p->process_context->map_textures);if(error)goto fail;}
 return result;
fail:
 fprintf(stderr,"first-state update failed: stage=%s error=%d frame=%lld movie=%u actor0=%d actor1=%d renderer=%d asset=%d\n",stage,error,(long long)(p->renderer?p->renderer->frame_number:0),s->movie!=NULL,s->actors[0].asset_group,s->actors[1].asset_group,p->renderer?p->renderer->native_error:0,s->scene_assets.last_failure.native_error);
 s->movie_error=error;result.native_error=error;return result;
}
/* 8030F..80590: actual black transition rectangle while another movie is
 * queued, between the preceding movie's retirement and the next update. */
static int draw_waiting_movie(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 struct ssx3_native_view_matrix_stack *view)
{
 if(!r||!r->owner||!banks||!view||!ssx3_renderer_state_scope_available(r))return EINVAL;
 struct ssx3_camera_state *camera=r->camera;
 if(!camera||camera<r->owner->cameras||camera>=r->owner->cameras+3){fprintf(stderr,"first-state draw camera scope unavailable\n");return EBUSY;}
 float width=ssx3_native_original_u32_f32(ssx3_renderer_frame_width(r));
 float height=ssx3_native_original_u32_f32(ssx3_renderer_frame_height(r));
 memcpy(camera+1,camera,sizeof *camera);r->camera=camera+1;r->matrix_dirty=1;
 if(!ssx3_renderer_view_stack_push(r,view)){ssx3_renderer_pop_camera(r);return EBUSY;}
 struct ssx3_render_state *state=r->current_draw_state;
 state[1]=state[0];r->current_draw_state=state+1;
 ssx3_renderer_set_orthographic(r,0.0f,0.0f,width,height,0.0f,1.0f,0,0);
 ssx3_renderer_view_stack_identity(r,view);
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&0x03ffffffu)|0x28000000u;
 r->current_draw_state->texture_id[0]=-1;
 struct ssx3_native_strip_vertex vertices[4];
 for(unsigned i=0;i<4;i++){
  vertices[i].u=vertices[i].v=0.0f;
  vertices[i].red=vertices[i].green=vertices[i].blue=0;vertices[i].alpha=128;
  /* 803CA..80507 stores depth, horizontal, vertical in the original
   * +20/+24/+28 fields consumed directly by1CFBA0. */
  vertices[i].position[0]=0.0f;
  vertices[i].position[1]=(i&1u)?width:0.0f;
  vertices[i].position[2]=(i&2u)?height:0.0f;
 }
 ssx3_native_produce_strip(r,banks,4,vertices);
 ssx3_renderer_pop_camera(r);
 int popped=ssx3_renderer_view_stack_pop(r,view);
 r->current_draw_state=state;
 return popped&&!ssx3_renderer_has_error(r)?0:EIO;
}
/* 805AB..806A9: state-owned camera, actual pair and UI, then frame. */
static int draw_actors(struct ssx3_native_first_state *s,struct ssx3_renderer_process *render,int sample)
{
 struct ssx3_native_first_state_process *p=s->process;
 struct ssx3_renderer *r=p->renderer;struct ssx3_command_banks *banks=&p->renderer_owner->commands;
 struct ssx3_native_view_matrix_stack *view=&render->view;
 if(!s->ui_engine||!r->owner||!r->effect_assets||!ssx3_renderer_state_scope_available(r)){
  fprintf(stderr,"first-state draw admission: ui=%d owner=%d effects=%d scope=%d\n",s->ui_engine!=NULL,r->owner!=NULL,r->effect_assets!=NULL,ssx3_renderer_state_scope_available(r));return EINVAL;
 }
 struct ssx3_camera_state *camera=r->camera;
 if(!camera||camera<r->owner->cameras||camera>=r->owner->cameras+3){fprintf(stderr,"first-state frontend camera scope unavailable\n");return EBUSY;}
 memcpy(camera+1,camera,sizeof *camera);r->camera=camera+1;r->matrix_dirty=1;
 if(!ssx3_renderer_view_stack_push(r,view)){ssx3_renderer_pop_camera(r);return EBUSY;}
 int error=0;
 if(!ssx3_native_game_camera_apply(&s->camera,r,view)){error=EIO;goto restore_camera;}
 struct ssx3_render_state *state=r->current_draw_state;
 state[1]=state[0];r->current_draw_state=state+1;
 *r->current_draw_state=r->globals->default_state;
 struct ssx3_render_state *current=r->current_draw_state;
 current->raster&=0xfffdffffu;
 current->raster=(current->raster&~0x1c0000u)|0x40000u;
 current->raster=(current->raster&~0x18000u)|0x18000u;
 current->raster=(current->raster&~0x7f80u)|(13u<<7);
 current->sort_mode=(current->sort_mode&0x03ffffffu)|0x58000000u;
 current->raster=(current->raster&0xffffff97u)|0x14u;
 r->effect_assets->particle_selector_index=46;
 r->effect_assets->particle_next_index=47;
 r->effect_assets->particle_current_selector=r->effect_assets->selectors[46];
 static const uint32_t raster_modes[]={7,5,9,1,1,1,UINT32_MAX};
 const struct ssx3_menu_particle_modes modes={raster_modes,sizeof raster_modes/sizeof *raster_modes};
 const struct ssx3_scene_light_palette *palette=p->light_palette?&p->light_palette->asset.palette:NULL;
 for(unsigned i=0;i<2;i++)if(s->actors[i].effects_visible){
  ssx3_menu_actor_draw(&s->actors[i],r,banks,palette,&modes,sample);
  if(ssx3_renderer_has_error(r)){error=r->native_error?r->native_error:EIO;break;}
 }
 r->current_draw_state=state;
restore_camera:
 if(!ssx3_renderer_view_stack_pop(r,view)&&!error)error=EIO;
 ssx3_renderer_pop_camera(r);
 if(error){fprintf(stderr,"first-state draw camera/actors: error=%d\n",error);return error;}
 return 0;
}
int ssx3_native_first_state_draw_actors(struct ssx3_native_first_state *s,struct ssx3_renderer_process *render)
{return draw_actors(s,render,0);}
static int present_slot(uint32_t rate,uint64_t *slot,uint64_t *wake)
{
 uint64_t now;int e=ssx3_native_fixed_clock_now(&now);if(e)return e;
 *slot=(uint64_t)((__uint128_t)now*rate/1000000000u);
 __uint128_t next=((__uint128_t)(*slot+1)*1000000000u+rate-1)/rate;
 if(next>UINT64_MAX)return EOVERFLOW;
 *wake=(uint64_t)next;return 0;
}
int ssx3_native_first_state_present(struct ssx3_native_game_state *base,uint64_t *wake,int *submitted)
{
 if(!base||!wake||!submitted)return EINVAL;
 *wake=0;*submitted=0;
 struct ssx3_native_first_state *s=(void *)base;
 if(!s->overlay||s->present_rate<=60||s->fade.stopping||s->movie)return 0;
 struct ssx3_native_first_state_process *p=s->process;
 if(!p||!p->process_context||!p->process_context->startup||
    !ssx3_process_callbacks_is_actor(p->process_context->callbacks))return EPERM;
 struct ssx3_renderer *r=p->renderer;
 struct ssx3_renderer_process *render=p->process_context->startup->renderer_process;
 if(!render||render->renderer!=p->renderer_owner||!r||!p->movie_requests||*p->movie_requests)return 0;
 uint64_t slot;int e=present_slot(s->present_rate,&slot,wake);if(e)return e;
 if(slot<=s->present_slot)return 0;
 if(ssx3_gameplay_overlay_ready(s->overlay,r,s->overlay_row)){
  ssx3_gameplay_overlay_release(&s->overlay);*wake=0;return 0;
 }
 unsigned char ready=0;
 if(!ssx3_renderer_frame_ready(p->renderer_owner,&ready))return r->native_error?r->native_error:EIO;
 if(!ready)return 0;
 struct ssx3_command_banks *banks=&p->renderer_owner->commands;
 e=draw_actors(s,render,1);if(e)return e;
 enum ssx3_render_layer layer=r->command_layer;r->command_layer=SSX3_RENDER_LAYER_UI;
 e=ssx3_gameplay_overlay_submit(s->overlay,r,banks);r->command_layer=layer;if(e)return e;
 ssx3_native_renderer_sample_frame(r,banks);
 if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
 s->present_slot=slot;*submitted=1;return 0;
}
int ssx3_native_first_state_draw_frontend(struct ssx3_native_first_state *s,struct ssx3_renderer_process *render)
{
 int error=ssx3_native_first_state_draw_actors(s,render);
 if(error)return error;
 struct ssx3_native_first_state_process *p=s->process;
 struct ssx3_renderer *r=p->renderer;struct ssx3_command_banks *banks=&p->renderer_owner->commands;
 struct ssx3_native_view_matrix_stack *view=&render->view;
 ssx3_gameplay_overlay_release(&s->overlay);
 struct ssx3_host_video_snapshot video;
 int capture=!s->fade.stopping&&s->fade.phase<=0&&p->video_settings&&
  !ssx3_host_video_settings_snapshot(p->video_settings,&video)&&video.applied.frame_limit>60;
 unsigned bank=(unsigned)(r->frame_number%2);
 if(bank>1)return ERANGE;
 size_t begin=capture?banks->bank[bank].used:0;
 uint32_t first=r->quad_vertices_used;
 enum ssx3_render_layer layer=r->command_layer;
 if(capture)r->command_layer=SSX3_RENDER_LAYER_UI;
 int drawn=ssx3_ui_engine_draw(s->ui_engine,r,banks,view);r->command_layer=layer;
 if(!drawn){
  error=r->native_error?r->native_error:EIO;fprintf(stderr,"first-state UI draw: error=%d\n",error);return error;
 }
 if(capture){
  uint64_t wake;s->present_rate=video.applied.frame_limit;
  int e=present_slot(s->present_rate,&s->present_slot,&wake);
  if(!e)e=ssx3_gameplay_overlay_capture(&s->overlay,r,banks,begin,first,++s->overlay_row);
  if(ssx3_frame_profile_enabled())ssx3_frame_profile_log("NATIVE_MENU_FRAME row=%llu rate=%u capture=%d\n",
   (unsigned long long)s->overlay_row,s->present_rate,e);
 }
 ssx3_native_renderer_frame(r,banks);
 if(ssx3_renderer_has_error(r)){error=r->native_error?r->native_error:EIO;fprintf(stderr,"first-state renderer frame: error=%d\n",error);return error;}
 return 0;
}
struct ssx3_native_game_state_result ssx3_native_first_state_draw(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result result={0};
 if(!base){result.native_error=EINVAL;return result;}
 struct ssx3_native_first_state *s=(struct ssx3_native_first_state *)base;
 struct ssx3_native_first_state_process *p=s->process;
 if(!p||!p->process_context||!p->process_context->startup||!p->process_context->callbacks||
    !ssx3_process_callbacks_is_actor(p->process_context->callbacks)||!p->renderer_owner||!p->renderer||!p->movie_requests){fprintf(stderr,"first-state draw process admission failed\n");result.native_error=EINVAL;return result;}
 struct ssx3_renderer_process *render=p->process_context->startup->renderer_process;
 if(!render||render->renderer!=p->renderer_owner){fprintf(stderr,"first-state draw renderer owner mismatch\n");result.native_error=EINVAL;return result;}
 unsigned char ready=0;
 if(!ssx3_renderer_frame_ready(p->renderer_owner,&ready)){result.native_error=p->renderer->native_error?p->renderer->native_error:EIO;fprintf(stderr,"first-state frame readiness: error=%d\n",result.native_error);return result;}
 if(!ready)return result;
 if(s->movie_update_suppressed)--s->movie_update_suppressed;
 int opaque=0,error=0;
 if(!ssx3_native_game_state_fade_draw(&s->fade,p->renderer,&p->renderer_owner->commands,&render->view,&opaque,&error)){
  result.native_error=error?error:EIO;fprintf(stderr,"first-state fade draw: error=%d\n",result.native_error);return result;
 }
 if(!opaque){
  if(s->movie)error=ssx3_native_movie_draw(s->movie,&p->renderer_owner->commands,&render->view,0);
  else if(*p->movie_requests)error=draw_waiting_movie(p->renderer,&p->renderer_owner->commands,&render->view);
  else {
   error=ssx3_native_first_state_draw_frontend(s,render);
   if(error){result.native_error=error;return result;}
   if(!p->audio||!p->audio->owner){fprintf(stderr,"first-state sound update admission: owner absent\n");result.native_error=EINVAL;return result;}
   error=ssx3_native_sound_context_update_initial(p->audio->owner);
   if(error){fprintf(stderr,"first-state sound update: error=%d phase=%u flash=%u\n",error,p->audio->owner->source_update_phase,p->audio->owner->source_flash_state);result.native_error=error;return result;}
   result.value=1;return result;
  }
  if(error){result.native_error=error;fprintf(stderr,"first-state movie draw: error=%d\n",error);return result;}
 }
 ssx3_native_renderer_frame(p->renderer,&p->renderer_owner->commands);
 if(ssx3_renderer_has_error(p->renderer)){result.native_error=p->renderer->native_error?p->renderer->native_error:EIO;fprintf(stderr,"first-state movie renderer frame: error=%d\n",result.native_error);return result;}
 result.value=1;return result;
}
