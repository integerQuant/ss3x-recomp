#include "gameplay/session/final_managers.h"
#include "gameplay/course/course.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "frontend/scenes/particles.h"
#include "gameplay/world/world.h"
#include "frontend/startup/owner.h"
#include "audio/process/sound_process.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "player/spray/game_splash.h"
#include "replay/replay_owner.h"
#include "frontend/scenes/game_derived_particle.h"
#include "rendering/commands/strip_producer.h"
#include "scene/weather/weather_producer.h"
#include "scene/spatial/view_matrix_stack.h"
#include "rendering/scene/camera.h"
#include "rendering/startup/graphics_owner.h"
#include "gameplay/views/layout.h"
#include "services/game/game_camera.h"
#include "rendering/renderer/internal.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(struct ssx3_final_effect_record)==0x30,"Source effect record width");

/* Source children have distinct methods even where their constructors only
 * install a vtable. Native types preserve that distinction; active methods
 * are deliberately unavailable until their real effects are translated. */
#define EMPTY_CHILD(name) struct name { unsigned char allocation; }
EMPTY_CHILD(ssx3_final_render_toggles);
EMPTY_CHILD(ssx3_final_visual_test);
EMPTY_CHILD(ssx3_final_light_glow);
EMPTY_CHILD(ssx3_final_plants);
EMPTY_CHILD(ssx3_final_depth_fog);
EMPTY_CHILD(ssx3_final_height_fog);
EMPTY_CHILD(ssx3_final_snow_surface);
EMPTY_CHILD(ssx3_final_board_trail);
EMPTY_CHILD(ssx3_final_powerup_fx);
EMPTY_CHILD(ssx3_final_snowfall_toggles);
EMPTY_CHILD(ssx3_final_splash_toggles);
EMPTY_CHILD(ssx3_final_tube);
EMPTY_CHILD(ssx3_final_path_arrow);
EMPTY_CHILD(ssx3_final_screen_tint);
struct ssx3_final_detail_system {struct ssx3_native_weather *collection;};
EMPTY_CHILD(ssx3_final_shadow);
EMPTY_CHILD(ssx3_final_flags);
EMPTY_CHILD(ssx3_final_avalanche_child);
struct ssx3_final_ai_child { struct ssx3_final_avalanche_child *avalanche; };
struct ssx3_final_stats { unsigned char allocation; };
struct ssx3_final_visual_child {
 struct ssx3_final_render_toggles *render_toggles; /* +04 */
 struct ssx3_final_visual_test *visual_test; /* +08 */
 struct ssx3_final_light_glow *light_glow; /* +0C */
 struct ssx3_final_plants *plants; /* +10 */
 struct ssx3_final_depth_fog *depth_fog; /* +14 */
 struct ssx3_final_height_fog *height_fog; /* +18 */
 struct ssx3_final_detail_system *detail; /* +1C */
 struct ssx3_final_screen_tint *screen_tint; /* +20 */
 struct ssx3_final_shadow *shadow; /* +24 */
 struct ssx3_final_snow_surface *snow_surface; /* +28 */
 struct ssx3_final_board_trail *board_trail; /* +2C */
 struct ssx3_final_flags *flags; /* +30 */
 struct ssx3_final_powerup_fx *powerup_fx; /* +34 */
 struct ssx3_final_snowfall_toggles *snowfall; /* +38 */
 struct ssx3_final_splash_toggles *splash; /* +3C */
 struct ssx3_final_tube *tube; /* +40 */
 struct ssx3_final_path_arrow *path_arrow; /* +44 */
};
struct ssx3_final_ai_wrapper {struct ssx3_game_effect_node node;struct ssx3_gameplay_post_menu *owner;struct ssx3_final_ai_child *child;unsigned frame_stage,frame_index,avalanche_cleared;int frame_error,retire_error;};
struct ssx3_final_visual_wrapper {struct ssx3_game_effect_node node;struct ssx3_gameplay_post_menu *owner;struct ssx3_final_visual_child *child;};
struct ssx3_final_stats_wrapper {struct ssx3_game_effect_node node;struct ssx3_gameplay_post_menu *owner;struct ssx3_final_stats *child;};

void ssx3_final_effect_process_init(struct ssx3_final_effect_process *p)
{
 /* BSS is established by the process context's zero initialization; these
  * are mutable .data values at 30AA48 and 30AA4C. */
 p->path_color_0=255;p->path_color_1=255;
 for(unsigned i=0;i<3;i++){p->tube_color[i]=96;p->tube_last[i]=-1.0f;}
}
static void ai_initialize(struct ssx3_native_game_process_context *p)
{
 struct ssx3_final_effect_process *f=&p->final_effects;
 for(unsigned i=0;i<2080;i++){
  struct ssx3_final_effect_record *r=&f->ai_records[i];
  r->field_00=r->field_04=r->field_0c=0;r->field_08=1.0f;
  if(i<2048){uint32_t color=(i&1u)?255u:0u;r->field_10=r->field_14=r->field_18=color;}
  else {r->field_10=r->field_14=255;r->field_18=0;}
  r->field_1c=255;
 }
 memset(p->avalanche.definition_lookup,0,sizeof p->avalanche.definition_lookup);
 p->avalanche.definition_count=0;
}
static void path_initialize(struct ssx3_final_effect_process *p)
{
 if(p->path_initialized)return;
 for(unsigned i=0;i<8;i++){
  struct ssx3_final_effect_record *r=&p->path_records[i];
  r->field_00=r->field_04=r->field_0c=0;r->field_08=1.0f;
  r->field_10=p->path_source_0;r->field_14=p->path_source_1;
  r->field_18=p->path_color_0;r->field_1c=p->path_color_1;
 }
 p->path_initialized=1;
}
static struct ssx3_game_effect_result before(struct ssx3_game_effect_node *a,const struct ssx3_game_effect_node *b)
{(void)a;(void)b;return (struct ssx3_game_effect_result){.consumed=1};}
static struct ssx3_game_effect_result replace(struct ssx3_game_effect_node *a,struct ssx3_game_effect_node *b)
{return before(a,b);}
int32_t ssx3_final_ai_debug_draw;
int32_t ssx3_final_ai_debug_count;
int32_t ssx3_final_ai_particle_draw=1;
int32_t ssx3_final_visual_test_draw;
static int ai_draw(struct ssx3_game_effect_node *n,const struct ssx3_game_effect_draw_context *c)
{
 struct ssx3_final_ai_wrapper *w=(void *)n;
 if(!w||!w->child||!w->child->avalanche||!w->owner||!w->owner->game||!c||c->gameplay!=w->owner->game||!c->renderer||!c->banks)return EINVAL;
 struct ssx3_native_gameplay_state *g=w->owner->game;
 if(!g->process)return ENODATA;
 struct ssx3_avalanche_owner *a=&g->process->avalanche;
 if(!(ssx3_avalanche_process_tuning()->playback_enabled&&a->resource_bound)&&!ssx3_final_ai_debug_draw)return 0;
 if(ssx3_final_ai_debug_count&&ssx3_avalanche_process_tuning()->playback_enabled)return ENOTSUP;
 struct ssx3_renderer *r=c->renderer;
 if(!g->world||!g->world->render||g->world->render->renderer!=r||!g->views||!c->view||!r->globals||!r->camera||
    !ssx3_renderer_state_scope_available(r)||g->views->current_view>=g->views->camera_count||g->views->current_view>=2)return ENODATA;
 unsigned index=g->views->current_view;
 const struct ssx3_native_game_camera *camera=c->sample_camera?c->sample_camera:g->views->cameras[index];
 if(!camera||r->current_view!=index)return ENODATA;
 struct ssx3_render_state *previous=r->current_draw_state,*state=previous+1;*state=r->globals->default_state;r->current_draw_state=state;
 state->sort_mode=(state->sort_mode&0x03ffffffu)|0x1c000000u;state->texture_id[0]=-1;
 int error=0;
 if(!ssx3_renderer_set_camera_viewport(r,g->views->viewport[index],1)||
    !ssx3_renderer_set_perspective(r,camera->projection[0],camera->projection[1],camera->projection[2])||
    !ssx3_renderer_view_stack_set(r,c->view,camera->view))error=r->native_error?r->native_error:EIO;
 static const uint32_t values[7]={7,5,9,1,1,1,UINT32_MAX};
 const struct ssx3_menu_particle_modes modes={values,7};
 if(!error&&ssx3_avalanche_process_tuning()->playback_enabled)for(unsigned i=0;i<16&&!error;i++){
  struct ssx3_avalanche_active_instance *instance=a->active_instances[i];if(!instance||!instance->definition)continue;
  for(struct ssx3_avalanche_node *node=instance->nodes;node;node=node->next_active){
   if(node->definition&&node->definition->particle_present&&ssx3_final_ai_particle_draw){
    error=ssx3_game_derived_particle_draw(&node->effect,7,r,c->banks,&modes);if(error)break;
   }
  }
 }
 r->current_draw_state=previous;return error;
}
static void visual_normalize(float v[3]);
static int32_t tint_component(double value)
{uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_extended(value,255.0f));int32_t out;memcpy(&out,&bits,4);return out;}
static int tint_draw(struct ssx3_gameplay_post_menu *o,const struct ssx3_game_effect_draw_context *c)
{
 if(!o||!o->game||!o->game->world||!o->game->world->render||!c||!c->renderer||!c->banks||!c->view)return EINVAL;
 struct ssx3_render_world *world=o->game->world->render;struct ssx3_renderer *r=c->renderer;
 if(world->renderer!=r||!r->owner||r->current_view>=r->view_count||r->current_view>=2)return ENODATA;
 struct ssx3_renderer_view *v=&r->views[r->current_view];struct ssx3_render_flash *flash=&world->flash;
 float first[3],second[3];memcpy(first,v->flash_color,sizeof first);memcpy(second,v->secondary_color,sizeof second);
 visual_normalize(first);visual_normalize(second);
 int flash_active=flash->enabled&&!ssx3_native_float_equal(flash->output_strength,0.0f);
 int first_active=0,second_active=0;
 for(unsigned i=0;i<3;i++){uint32_t bits;memcpy(&bits,&first[i],4);if(bits!=0x3f800000u)first_active=1;
  if(!ssx3_native_float_equal(second[i],0.0f))second_active=1;}
 if(!flash_active&&!first_active&&!second_active)return 0;
 if(!r->camera||r->camera<r->owner->cameras||r->camera>=r->owner->cameras+3||!ssx3_renderer_state_scope_available(r)||
    !c->view->matrices||c->view->current>=c->view->capacity||c->view->capacity-c->view->current<=1||r->camera_matrix!=c->view->matrices[c->view->current])return EBUSY;
 struct ssx3_render_state *previous=r->current_draw_state,*state=previous+1;*state=*previous;r->current_draw_state=state;
 if(!ssx3_renderer_view_stack_push(r,c->view)){r->current_draw_state=previous;return EBUSY;}
 struct ssx3_camera_state *camera=r->camera;memcpy(camera+1,camera,sizeof *camera);r->camera=camera+1;r->matrix_dirty=1;
 float left=(r->view_count==1||!r->current_view)?0.0f:320.0f,width=r->view_count==1?640.0f:320.0f;
 ssx3_renderer_set_orthographic(r,left,0.0f,width,480.0f,0.0f,1.0f,0,0);ssx3_renderer_view_stack_identity(r,c->view);
 int projection_error=0;
 if(r->graphics&&r->graphics->color_target&&r->graphics->color_target==r->default_color_target&&r->graphics->default_width&&r->graphics->default_height&&
    (uint64_t)r->graphics->default_width*3u!=(uint64_t)r->graphics->default_height*4u&&!ssx3_renderer_set_full_frame_orthographic(r))projection_error=EIO;
 *state=r->globals->default_state;state->sort_mode=(state->sort_mode&0x03ffffffu)|0x18000000u;
 state->raster|=0x20000u;state->raster=(state->raster&0xfff3ffffu)|0x100000u;state->raster&=0xfffe7fffu;
 state->raster=(state->raster&0xffff8a7fu)|0xa00u;state->texture_id[0]=-1;
 struct ssx3_native_strip_vertex q[4]={0};float x[4]={left,left+width,left,left+width},y[4]={0,0,480,480};
 for(unsigned i=0;i<4;i++){q[i].position[0]=x[i];q[i].position[1]=y[i];}
 if(!projection_error&&flash_active){state->raster=(state->raster&~0x7cu)|((flash->output_mode<<2)&0x7cu);
  int32_t red=tint_component(ssx3_native_pc24_mul_pair_extended(flash->output_color[0],flash->output_strength));
  int32_t green=tint_component(ssx3_native_pc24_mul_pair_extended(flash->output_color[1],flash->output_strength));
  int32_t blue=tint_component(ssx3_native_pc24_mul_pair_extended(flash->output_color[2],flash->output_strength));
  int32_t alpha=tint_component(ssx3_native_pc24_load_extended(flash->output_strength));
  for(unsigned i=0;i<4;i++){q[i].red=red;q[i].green=green;q[i].blue=blue;q[i].alpha=alpha;}
  ssx3_native_produce_strip(r,c->banks,4,q);
 }
 if(!projection_error&&(first_active||second_active)){int32_t red=tint_component(ssx3_native_pc24_load_extended(second[0]));
  int32_t green=tint_component(ssx3_native_pc24_load_extended(second[1]));int32_t blue=tint_component(ssx3_native_pc24_load_extended(second[2]));
  for(unsigned i=0;i<4;i++){q[i].red=red;q[i].green=green;q[i].blue=blue;q[i].alpha=255;}
  state->raster=(state->raster&0xffffffdfu)|0x5cu;state->sort_mode=(state->sort_mode&0x03ffffffu)|0x24000000u;
  state->sort_mode=(state->sort_mode&0xfeffffffu)|0x02000000u;state->sort_mode|=0x00ffffe0u;
  float blend[4]={1.0f,first[0],first[1],first[2]};
  ssx3_renderer_set_blend_color(r,r->current_view?1u:0u,blend);
  ssx3_native_produce_strip(r,c->banks,4,q);
 }
 ssx3_renderer_pop_camera(r);int popped=ssx3_renderer_view_stack_pop(r,c->view);r->current_draw_state=previous;
 if(!popped||projection_error)return EIO;return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}
static int detail_draw(struct ssx3_final_detail_system *detail,const struct ssx3_game_effect_draw_context *c)
{
 if(!detail||!detail->collection||!c||!c->renderer||!c->banks)return EINVAL;
 struct ssx3_renderer *r=c->renderer;struct ssx3_native_weather *w=detail->collection;
 if(!r->globals||!r->owner||!r->owner->world||w!=&r->owner->world->weather)return ENODATA;
 w->suppressed=r->globals->geometry_chain_disabled;
 if(w->suppressed||!w->enabled)return 0;
 if(!r->effect_assets||r->current_view>=r->view_count||r->current_view>=8||!ssx3_renderer_state_scope_available(r))return ENODATA;
 struct ssx3_renderer_view *view=&r->views[r->current_view];
 int32_t index=view->detail_selector_index;if(index<0||index>=SSX3_EFFECT_ASSET_COUNT)return ERANGE;
 int32_t texture=r->effect_assets->selectors[index];if(texture<INT16_MIN||texture>INT16_MAX)return ERANGE;
 struct ssx3_render_state *previous=r->current_draw_state,*state=previous+1;
 *state=r->globals->default_state;r->current_draw_state=state;
 state->raster|=0x20000u;state->sort_mode=(state->sort_mode&0x03ffffffu)|0x1c000000u;
 state->raster=(state->raster&0xffffff9fu)|0x1cu;
 state->sort_mode=(state->sort_mode&0xfeffffffu)|0x02000000u;state->sort_mode&=0xff00001fu;
 state->texture_id[0]=(int16_t)texture;ssx3_native_produce_weather(r,c->banks);
 r->current_draw_state=previous;
 return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}
static int visual_draw(struct ssx3_game_effect_node *n,const struct ssx3_game_effect_draw_context *c)
{
 struct ssx3_final_visual_wrapper *v=(void *)n;
 if(!v||!v->owner||!v->owner->game||!v->child||!c||c->gameplay!=v->owner->game)return EINVAL;
 struct ssx3_final_visual_child *child=v->child;
 if(!child->render_toggles||!child->visual_test||!child->light_glow||!child->plants||!child->depth_fog||!child->height_fog||
    !child->detail||!child->screen_tint||!child->shadow||!child->snow_surface||!child->board_trail||!child->flags||
    !child->powerup_fx||!child->snowfall||!child->splash||!child->tube||!child->path_arrow)return ENODATA;
 if(ssx3_final_visual_test_draw)return ENOTSUP;
 int e=detail_draw(child->detail,c);return e?e:tint_draw(v->owner,c);
}
static int stats_draw(struct ssx3_game_effect_node *a,const struct ssx3_game_effect_draw_context *c)
{(void)a;(void)c;return 0;} /* 12BB50 RET */
static struct ssx3_game_effect_result ai_destroy(struct ssx3_game_effect_node *n)
{
 struct ssx3_final_ai_wrapper *w=(void *)n;
 if(w->child&&w->child->avalanche){
  struct ssx3_avalanche_owner *a=&w->owner->game->process->avalanche;
  if(!w->avalanche_cleared){int done=0,e=ssx3_avalanche_clear_definitions_continue(a,&done);
   if(a->clear_error&&!w->retire_error)w->retire_error=a->clear_error;
   if(!done)return (struct ssx3_game_effect_result){.native_error=e?e:EBUSY};
   w->avalanche_cleared=1;if(e&&!w->retire_error)w->retire_error=e;}
  a->loading=0; /* 138AEE clears the process loading byte. */
  for(unsigned i=0;i<64;i++){
   struct ssx3_menu_particle_effect *effect=a->nodes[i].effect.base;
   if(!effect)return (struct ssx3_game_effect_result){.native_error=ENODATA};
   ssx3_menu_particle_effect_release_tracks(effect);effect->track_count=-1;effect->tracks_active=0;
  }
  free(w->child->avalanche);w->child->avalanche=NULL;
 }
 free(w->child);w->child=NULL;ssx3_game_effect_node_detach(n);
 int error=w->retire_error;w->owner->final_ai=NULL;free(w);return (struct ssx3_game_effect_result){.native_error=error,.consumed=1};
}
static void visual_child_destroy(struct ssx3_final_visual_child *c)
{
 if(!c)return;
 /* 152DD0 destroys +1C and +20 first, then visits +04..+44. */
 if(c->detail)ssx3_native_weather_clear(c->detail->collection);
 free(c->detail);free(c->screen_tint);
 free(c->render_toggles);free(c->visual_test);free(c->light_glow);
 free(c->plants);free(c->depth_fog);free(c->height_fog);
 free(c->shadow);free(c->snow_surface);free(c->board_trail);free(c->flags);
 free(c->powerup_fx);free(c->snowfall);free(c->splash);free(c->tube);free(c->path_arrow);
 free(c);
}
static struct ssx3_game_effect_result visual_destroy(struct ssx3_game_effect_node *n)
{
 struct ssx3_final_visual_wrapper *w=(void *)n;
 if(w->child&&w->child->detail&&w->child->detail->collection){
  if(!w->owner||!w->owner->game||!w->owner->game->world||!w->owner->game->world->render)return (struct ssx3_game_effect_result){.native_error=ENODATA};
  if(!ssx3_renderer_weather_cancel(w->owner->game->world->render->renderer))return (struct ssx3_game_effect_result){.native_error=EBUSY};
 }
 visual_child_destroy(w->child);
 ssx3_game_effect_node_detach(n);w->owner->final_visual=NULL;free(w);
 return (struct ssx3_game_effect_result){.consumed=1};
}
static struct ssx3_game_effect_result stats_destroy(struct ssx3_game_effect_node *n)
{
 struct ssx3_final_stats_wrapper *w=(void *)n;free(w->child);
 ssx3_game_effect_node_detach(n);w->owner->final_stats=NULL;free(w);
 return (struct ssx3_game_effect_result){.consumed=1};
}
static int ai_update(struct ssx3_game_effect_node *n,const struct ssx3_game_effect_frame_context *c)
{
 struct ssx3_final_ai_wrapper *w=(void *)n;
 if(!w->child||!w->child->avalanche||!c||!c->process||!w->owner||!w->owner->game)return ENODATA;
 if(w->frame_error)return w->frame_error;
 struct ssx3_avalanche_tuning *t=ssx3_avalanche_process_tuning();
 struct ssx3_native_gameplay_state *g=w->owner->game;struct ssx3_avalanche_owner *a=&g->process->avalanche;int e=0;
 if(!w->frame_stage){if(!t->playback_enabled)return 0;w->frame_stage=1;}
 if(w->frame_stage==1){if(t->reset_requested){
  if(a->definitions)return ENOTSUP;
  for(unsigned i=0;i<16;i++)if(a->active_instances[i])return EBUSY;
  int32_t course=g->process->game_mode.selection.course;
  if(course<0||course>=22||!g->process->frontend||!g->process->frontend->files)return ENODATA;
  char path[24];int length=snprintf(path,sizeof path,"%s.xav",g->process->game_mode.map_catalog.course_section[course]);
  if(length<0||(size_t)length>=sizeof path)return ERANGE;
  e=ssx3_avalanche_load_file(a,g->process->frontend->files,path);if(e)goto failed;
  t->reset_requested=0;a->loading=0;
 }w->frame_stage=2;}
 if(w->frame_stage==2){e=ssx3_avalanche_bind_resource(a);if(e)goto failed;w->frame_stage=3;}
 if(w->frame_stage==3){if(t->start_requested){
  struct ssx3_native_sound_context *sound=g->process->frontend&&g->process->frontend->audio?g->process->frontend->audio->owner:NULL;
  struct ssx3_render_world *render=g->world?g->world->render:NULL;int32_t result=0;
  e=ssx3_avalanche_start_live(a,(uint32_t)t->start_key,g,render,sound,sound?&sound->avalanche:NULL,&result);if(e)goto failed;
  if(t->start_requested<0)t->start_requested=0;
 }w->frame_stage=4;w->frame_index=0;}
 if(w->frame_stage==4){if(t->playback_enabled&&a->resource_bound&&t->update_requested){
  while(w->frame_index<16){unsigned i=w->frame_index;
   if(a->active_instances[i]){e=ssx3_avalanche_instance_frame(a,i);if(e)goto failed;}
   ++w->frame_index;
  }
  if(t->update_requested<0)t->update_requested=0;
 }w->frame_stage=0;w->frame_index=0;return 0;}
 return EINVAL;
failed:w->frame_error=e?e:EIO;return w->frame_error;
}
static void visual_normalize(float v[3])
{
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(v[0],v[1]);
 float m=order==SSX3_NUM_GREATER?v[0]:v[1];
 order=ssx3_native_original_compare_f32(m,v[2]);
 if(order==SSX3_NUM_GREATER){order=ssx3_native_original_compare_f32(v[0],v[1]);m=order==SSX3_NUM_GREATER?v[0]:v[1];}else m=v[2];
 if(ssx3_native_original_compare_f32(m,1.0f)==SSX3_NUM_GREATER){float scale=ssx3_native_original_div_f32(1.0f,m);for(unsigned i=0;i<3;i++)v[i]=ssx3_native_original_mul_f32(v[i],scale);}
}
static float visual_flash_value(const float *v,unsigned i)
{return ssx3_splash_draw_globals.script_reset?(i<3?1.0f:0.0f):(i<3?v[i]:ssx3_native_original_mul_f32(v[i],0.2f));}
static int visual_update(struct ssx3_game_effect_node *n,const struct ssx3_game_effect_frame_context *c)
{
 struct ssx3_final_visual_wrapper *v=(void *)n;
 if(!v||!v->owner||!v->owner->game||!v->owner->game->process||!c||!c->render||!c->render->renderer||!c->render->renderer->owner||!c->render->renderer->owner->world)return EINVAL;
 struct ssx3_render_world *w=c->render->renderer->owner->world;struct ssx3_renderer *r=w->renderer;
 struct ssx3_player_effect_process *p=&w->player_effects;struct ssx3_final_effect_process *f=&v->owner->game->process->final_effects;
 if(!v->owner->game->world||!v->owner->game->replay||!v->child||c->process!=v->owner->game->process||c->render!=v->owner->game->world->render||!p->constructed||r->view_count>2)return ENODATA;
 for(unsigned i=0;i<r->view_count;i++)for(unsigned j=0;j<9;j++)if(!p->records[6+i].settings[j])return ENODATA;
 if(w->visual_display_request!=r->owner->visual_presentation_mode)return ENOTSUP;
 w->visual_display_pending=0;
 if(!ssx3_patch_warp_update(&w->warp,(uint32_t)r->source_frame_number,w->identity_matrix,w->unit_axes[2]))return EDOM;
 ssx3_render_flash_update(w);
 float first=ssx3_native_original_i32_f32(f->tube_color[0]);int changed=!ssx3_native_float_equal(first,f->tube_last[0]);
 if(!changed){float next=ssx3_native_original_i32_f32(f->tube_color[1]);changed=!ssx3_native_float_equal(next,f->tube_last[1]);}
 if(!changed){float next=ssx3_native_original_i32_f32(f->tube_color[2]);changed=!ssx3_native_float_equal(next,f->tube_last[2]);}
 if(changed){
  for(unsigned i=0;i<262;i++){f->tube_records[i].field_10=(uint32_t)f->tube_color[0];f->tube_records[i].field_14=(uint32_t)f->tube_color[1];f->tube_records[i].field_18=(uint32_t)f->tube_color[2];}
  f->tube_last[0]=first;f->tube_last[1]=ssx3_native_original_i32_f32(f->tube_color[1]);f->tube_last[2]=ssx3_native_original_i32_f32(f->tube_color[2]);
 }
 for(unsigned i=0;i<r->view_count;i++){
  struct ssx3_player_effect_process_record *q=&p->records[6+i];float *fog=q->settings[1]->current,*flash=q->settings[3]->current;
  if(!w->visual_fog_override){
   double d=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(fog[0]),2.0f);
   w->globals.environment.fog_mode=2;w->globals.environment.fog_density=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(d,2.0f));
   w->globals.environment.fog_start=fog[1];w->globals.environment.fog_end=fog[2];w->globals.fog_color[0]=1.0f;memcpy(w->globals.fog_color+1,fog+3,3*sizeof(float));
  }
  if(!w->visual_flash_override){
   for(unsigned j=0;j<3;j++)w->flash.idle_color[j]=visual_flash_value(flash,j);
   for(unsigned j=0;j<3;j++)w->visual_secondary_color[j]=visual_flash_value(flash,j+3);
   visual_normalize(w->flash.idle_color);visual_normalize(w->visual_secondary_color);w->flash.storm_intensity=q->settings[8]->current[10];
   int32_t replay=v->owner->game->replay->state;w->flash.enabled=(replay==0||replay==1);
  }
  if(!w->visual_material_override)memcpy(w->visual_material,q->settings[2]->current,sizeof w->visual_material);
  struct ssx3_renderer_view *view=&r->views[i];view->course_auto=p->course_auto;
  view->effect_density=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,q->blend),q->settings[6]->current[0]));
  view->far_depth=q->settings[0]->current[0];
  float density=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(fog[0]),2.0f));
  float snap[4]={density,fog[3],fog[4],fog[5]};memcpy(view->fog_snapshot,snap,sizeof snap);
  view->fog_start=fog[1];view->fog_end=fog[2];
  for(unsigned j=0;j<3;j++)view->flash_color[j]=visual_flash_value(flash,j);
  for(unsigned j=0;j<3;j++)view->secondary_color[j]=visual_flash_value(flash,j+3);
 }
 return 0;
}
static int stats_update(struct ssx3_game_effect_node *n,const struct ssx3_game_effect_frame_context *c)
{(void)n;(void)c;return 0;}
static int spatial_node(struct ssx3_game_effect_node *n){(void)n;return 0;}
static const struct ssx3_game_effect_ops ai_ops={ai_destroy,before,replace,ai_draw,ai_update,spatial_node};
static const struct ssx3_game_effect_ops visual_ops={visual_destroy,before,replace,visual_draw,visual_update,spatial_node};
static const struct ssx3_game_effect_ops stats_ops={stats_destroy,before,replace,stats_draw,stats_update,spatial_node};
int ssx3_final_ai_open(struct ssx3_gameplay_post_menu *o)
{
 if(!o||!o->game||!o->game->process)return EINVAL;if(o->final_ai)return EBUSY;
 if(o->stage!=12||o->closing)return EINVAL;
 if(!o->game->process->effect_buckets.opened||o->game->process->effect_buckets.count<=6)return ENODATA;
 if(o->game->process->effect_buckets.buckets[6].flags&1u)return ENOTSUP;
 /* E1BA0 process bind fully constructs all 64 static particles before it
  * publishes the process; failed partial construction is never published. */
 struct ssx3_avalanche_owner *avalanche=&o->game->process->avalanche;
 if(!avalanche->constructed)return ENODATA;
 for(unsigned i=0;i<64;i++)if(!avalanche->nodes[i].effect.base)return ENODATA;
 struct ssx3_final_ai_wrapper *w=calloc(1,sizeof *w);if(!w)return ENOMEM;
 w->node.ops=&ai_ops;w->owner=o;
 int e=ssx3_game_effect_bucket_insert(&o->game->process->effect_buckets,6,&w->node);
 if(e){free(w);return e;}o->final_ai=w;
 w->child=calloc(1,sizeof *w->child);if(!w->child)return ENOMEM;
 w->child->avalanche=malloc(sizeof *w->child->avalanche);if(!w->child->avalanche)return ENOMEM;
 ai_initialize(o->game->process);return 0;
}
int ssx3_final_visual_open(struct ssx3_gameplay_post_menu *o)
{
 if(!o||!o->game||!o->game->process)return EINVAL;if(o->final_visual)return EBUSY;
 if(o->stage!=13||o->closing)return EINVAL;
 if(!o->game->world||!o->game->world->render||!o->game->world->render->renderer)return ENODATA;
 if(o->game->world->render->weather.pending_commands)return EBUSY;
 o->game->world->render->renderer->warp_enabled=0;
 if(!o->game->world->render->renderer->effect_assets)return ENODATA;
 o->game->world->render->renderer->effect_assets->trail_selector_index=55;
 if(!o->game->process->effect_buckets.opened||o->game->process->effect_buckets.count<=3)return ENODATA;
 if(o->game->process->effect_buckets.buckets[3].flags&1u)return ENOTSUP;
 struct ssx3_final_visual_wrapper *w=calloc(1,sizeof *w);if(!w)return ENOMEM;
 w->node.ops=&visual_ops;w->owner=o;
 int e=ssx3_game_effect_bucket_insert(&o->game->process->effect_buckets,3,&w->node);
 if(e){free(w);return e;}o->final_visual=w;
 struct ssx3_final_visual_child *c=calloc(1,sizeof *c);if(!c)return ENOMEM;w->child=c;
 /* 153020 allocates the platform-specific DetailSystem and ScreenTint first. */
 c->detail=calloc(1,sizeof *c->detail);if(!c->detail)return ENOMEM;
 c->detail->collection=&o->game->world->render->weather;ssx3_native_weather_clear(c->detail->collection);
 o->game->world->render->renderer->views[0].detail_selector_index=68;
 c->screen_tint=malloc(sizeof *c->screen_tint);if(!c->screen_tint)return ENOMEM;
#define ALLOC(member) do { c->member=malloc(sizeof *c->member);if(!c->member)return ENOMEM; } while(0)
 ALLOC(render_toggles);ALLOC(visual_test);ALLOC(light_glow);ALLOC(plants);
 ALLOC(depth_fog);ALLOC(height_fog);ALLOC(shadow);ALLOC(snow_surface);
 ALLOC(board_trail);ALLOC(flags);ALLOC(powerup_fx);ALLOC(snowfall);ALLOC(splash);ALLOC(tube);
 ALLOC(path_arrow);
#undef ALLOC
 struct ssx3_final_effect_process *f=&o->game->process->final_effects;
 if(!f->tube_initialized){for(unsigned i=0;i<262;i++){struct ssx3_final_effect_record *r=&f->tube_records[i];r->field_00=0;r->field_04=(i&1u)?0x3f800000u:0;r->field_08=1.0f;r->field_0c=0;r->field_10=(uint32_t)f->tube_color[0];r->field_14=(uint32_t)f->tube_color[1];r->field_18=(uint32_t)f->tube_color[2];r->field_1c=255;}f->tube_initialized=1;}
 path_initialize(f);return 0;
}
int ssx3_final_visual_append_detail(struct ssx3_gameplay_post_menu *o,struct ssx3_renderer_grid_patch *patch)
{
 if(!o||!o->game||!o->game->world||!o->game->world->render||!o->final_visual||!o->final_visual->child||
    !o->final_visual->child->detail||o->closing)return ENODATA;
 struct ssx3_native_weather *w=o->final_visual->child->detail->collection;
 if(w!=&o->game->world->render->weather)return ENODATA;
 w->suppressed=o->game->world->render->globals.geometry_chain_disabled;
 if(w->enabled&&!w->suppressed&&w->count>=512)return EOVERFLOW;
 return ssx3_native_weather_append(w,patch)?0:EIO;
}
int ssx3_final_stats_open(struct ssx3_gameplay_post_menu *o)
{
 if(!o||!o->game||!o->game->process)return EINVAL;if(o->final_stats)return EBUSY;
 if(o->stage!=14||o->closing)return EINVAL;
 if(!o->game->process->effect_buckets.opened||o->game->process->effect_buckets.count<=4)return ENODATA;
 if(o->game->process->effect_buckets.buckets[4].flags&1u)return ENOTSUP;
 struct ssx3_final_stats_wrapper *w=calloc(1,sizeof *w);if(!w)return ENOMEM;
 w->node.ops=&stats_ops;w->owner=o;
 int e=ssx3_game_effect_bucket_insert(&o->game->process->effect_buckets,4,&w->node);
 if(e){free(w);return e;}o->final_stats=w;
 w->child=malloc(sizeof *w->child);if(!w->child)return ENOMEM;
 o->game->process->final_effects.stats_published=w->child;return 0;
}
static int close_node(struct ssx3_gameplay_post_menu *o,struct ssx3_game_effect_node *n,int bucket)
{
 if(!n)return 0;if(!o->closing)return EBUSY;
 struct ssx3_game_effect_buckets *b=&o->game->process->effect_buckets;
 if(b->retiring||b->merging||b->merge_active)return EBUSY;
 if(ssx3_game_effect_bucket_last(b,bucket)!=n)return EBUSY;
 struct ssx3_game_effect_result r=n->ops->destroy(n);
 return r.native_error?r.native_error:(r.consumed?0:EBUSY);
}
int ssx3_final_ai_close(struct ssx3_gameplay_post_menu *o)
{return !o||!o->game?EINVAL:close_node(o,o->final_ai?&o->final_ai->node:NULL,6);}
int ssx3_final_visual_close(struct ssx3_gameplay_post_menu *o)
{return !o||!o->game?EINVAL:close_node(o,o->final_visual?&o->final_visual->node:NULL,3);}
int ssx3_final_stats_close(struct ssx3_gameplay_post_menu *o)
{return !o||!o->game?EINVAL:close_node(o,o->final_stats?&o->final_stats->node:NULL,4);}
int ssx3_final_managers_owned(const struct ssx3_gameplay_post_menu *o)
{
 if(!o||!o->game||!o->game->process||!o->final_ai||!o->final_ai->child||
    !o->final_ai->child->avalanche||!o->final_visual||!o->final_visual->child||
    !o->final_stats||!o->final_stats->child)return 0;
 const struct ssx3_game_effect_buckets *b=&o->game->process->effect_buckets;
 if(!b->opened||b->count<=6||b->buckets[3].active.previous!=&o->final_visual->node||
    b->buckets[4].active.previous!=&o->final_stats->node||b->buckets[6].active.previous!=&o->final_ai->node)return 0;
 const struct ssx3_final_visual_child *c=o->final_visual->child;
 return c->render_toggles&&c->visual_test&&c->light_glow&&c->plants&&c->depth_fog&&
  c->height_fog&&c->snow_surface&&c->detail&&c->screen_tint&&c->shadow&&
  c->board_trail&&c->powerup_fx&&c->flags&&c->snowfall&&c->splash&&
  c->tube&&c->path_arrow&&
  o->game->process->final_effects.stats_published==o->final_stats->child;
}
