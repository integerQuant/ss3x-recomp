#include "native_game_view_snapshot.h"
#include "native_game_view.h"
#include "native_game_view_layout.h"
#include "native_gameplay_owner.h"
#include "native_gameplay_world.h"
#include "native_player_effect_process.h"
#include "native_renderer_owner.h"
#include "native_renderer_numeric.h"
#include "native_camera.h"
#include "native_replay_owner.h"
#include "native_player_manager.h"
#include <errno.h>
#include <string.h>

static int le(float a,float b)
{enum ssx3_numeric_order c=ssx3_native_original_compare_f32(a,b);return c==SSX3_NUM_LESS||c==SSX3_NUM_EQUAL;}
static int lt(float a,float b)
{return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_LESS;}
int ssx3_game_view_select_controller(struct ssx3_game_view *o,int32_t selection)
{
 if(!o||!o->constructed)return EINVAL;
 if(selection>=1&&selection<=3)o->selected_controller=selection;
 return 0;
}
static int commit_frame(struct ssx3_game_view *o,struct ssx3_game_view_algorithm_list *algorithms,
 const struct ssx3_game_view_algorithm_sample *sample)
{
 struct ssx3_native_gameplay_state *game=o->game;
 struct ssx3_render_world *world=game->world->render;
 struct ssx3_native_game_camera *c=&o->camera;
 memcpy(c->position,sample->position,sizeof c->position);memcpy(c->orientation,sample->orientation,sizeof c->orientation);
 ssx3_native_game_camera_update_view(c,world->game_camera_basis);
 c->reference_vector[0]=c->view[2];c->reference_vector[1]=c->view[6];c->reference_vector[2]=c->view[10];c->reference_vector[3]=0.0f;
 int error=ssx3_game_view_algorithms_projection(algorithms,c->projection);if(error)return error;
 float maximum;
 error=ssx3_player_effect_camera_settings(game->effect_settings,(unsigned)o->view_index,c->position[0],c->position[1],&maximum);if(error)return error;
 float far=c->target_projection[1];
 if(le(far,c->projection[2])){far=maximum;if(le(c->projection[2],maximum))far=c->projection[2];}
 c->projection[2]=far;
 float field=0.0f;
 if(le(0.0f,c->projection[0])){field=c->target_projection[0];if(le(c->projection[0],field))field=c->projection[0];}
 c->projection[0]=field;
 float near=c->target_projection[1];
 if(le(near,c->projection[1])){near=c->target_projection[2];if(le(c->projection[1],near))near=c->projection[1];}
 c->projection[1]=near;
 if(lt(c->projection[2],c->target_projection[1]))c->projection[2]=c->target_projection[1];
 else if(lt(c->target_projection[2],c->projection[2]))c->projection[2]=c->target_projection[2];
 o->frame_ready=1;return 0;
}
int ssx3_game_view_script_commit(struct ssx3_game_view *o)
{
 if(!o||!o->constructed||!o->game||!o->game->world||!o->game->world->render||!o->game->views)return EINVAL;
 o->frame_ready=0;
 if(o->game->views->closing)return EBUSY;
 if(o->game->views->construction_error)return o->game->views->construction_error;
 if(o->selected_controller!=3||!o->script||!o->script->active||!o->script->algorithms||!o->game->players)return ENOTSUP;
 if(!o->game->effect_settings||!o->game->effect_settings->constructed)return ENODATA;
 struct ssx3_game_view_algorithm_list *algorithms=o->script->algorithms;
 struct ssx3_game_view_algorithm_sample sample;
 int error=ssx3_game_view_algorithms_pose(algorithms,o->game->world->render,&sample);if(error)return error;
 if(sample.blended){
  memcpy(o->chase.calculation.camera_position,sample.position,sizeof sample.position);
  memcpy(o->chase.calculation.target_position,sample.target,sizeof sample.target);
  error=ssx3_game_view_commit_raw_pose(&o->chase.pose,&o->chase.calculation,&o->chase.camera,o->game->world->render);if(error)return error;
  memcpy(sample.position,o->chase.camera.position,sizeof sample.position);
  memcpy(sample.orientation,o->chase.camera.orientation,sizeof sample.orientation);
 }
 return commit_frame(o,algorithms,&sample);
}
int ssx3_game_view_update(struct ssx3_game_view *o)
{
 if(!o||!o->constructed||!o->game||!o->game->world||!o->game->views)return EINVAL;
 o->frame_ready=0;
 struct ssx3_native_gameplay_state *game=o->game;
 if(game->views->closing)return EBUSY;
 if(game->views->construction_error)return game->views->construction_error;
 if(o->selected_controller!=1&&o->selected_controller!=2&&o->selected_controller!=3)return ENOTSUP;
 if(!o->manual||!o->manual->algorithms)return ENODATA;
 if(!game->effect_settings||!game->effect_settings->constructed)return ENODATA;
 struct ssx3_render_world *world=game->world->render;if(!world)return ENODATA;
 struct ssx3_game_view_algorithm_sample sample;
 struct ssx3_game_view_algorithm_list *algorithms;
 /* Manual's controller +4 (5EA50) only reads the selected ID. Its input
  * virtual5C900 is genuinely empty;5CF10 produces the actual frame pose. */
 int error;
 if(o->selected_controller==2){
  if(!o->controller||!game->replay||!game->players||!game->player_world)return ENODATA;
  error=ssx3_game_view_controller_frame(o->controller,ssx3_player_manager_tick(game->players),game->replay);if(error)return error;
  algorithms=o->controller->algorithms;
  error=ssx3_game_view_algorithms_pose(algorithms,world,&sample);if(error)return error;
  memcpy(o->chase.calculation.camera_position,sample.position,sizeof sample.position);
  memcpy(o->chase.calculation.target_position,sample.target,sizeof sample.target);
  if(sample.blended){
   /*5C19B..5C1D1 executes the embedded pose operation BEFORE avoidance,
    * even though5C26A later produces its final pose after collision/shake. */
   error=ssx3_game_view_commit_raw_pose(&o->chase.pose,&o->chase.calculation,&o->chase.camera,world);if(error)return error;
  }
  error=ssx3_game_view_avoid_collision(o);if(error)return error;
  error=ssx3_game_view_update_shake(o);if(error)return error;
  error=ssx3_game_view_commit_raw_pose(&o->chase.pose,&o->chase.calculation,&o->chase.camera,world);if(error)return error;
  memcpy(sample.position,o->chase.camera.position,sizeof sample.position);memcpy(sample.orientation,o->chase.camera.orientation,sizeof sample.orientation);
 }else if(o->selected_controller==3){
  if(!o->script||!o->script->active||!o->script->algorithms||!game->players)return ENOTSUP;
  algorithms=o->script->algorithms;
  error=ssx3_game_view_script_algorithms_frame(algorithms,ssx3_player_manager_tick(game->players));if(error)return error;
  return ssx3_game_view_script_commit(o);
 }else {algorithms=o->manual->algorithms;error=ssx3_game_view_algorithms_pose(algorithms,world,&sample);if(error)return error;}
 return commit_frame(o,algorithms,&sample);
}

int ssx3_game_view_apply(struct ssx3_game_view *o,struct ssx3_native_view_matrix_stack *view)
{
 if(!o||!o->constructed||!o->frame_ready||!view||!o->game||!o->game->world||!o->game->world->render)return EINVAL;
 if(!o->game->views||o->game->views->closing)return EBUSY;
 struct ssx3_renderer *renderer=o->game->world->render->renderer;
 if(!renderer)return ENODATA;
 if(!ssx3_native_game_camera_apply(&o->camera,renderer,view))return renderer->native_error?renderer->native_error:EIO;
 return 0;
}
int ssx3_game_view_snapshot_capture(const struct ssx3_native_game_view_layout *layout,struct ssx3_game_view_snapshot *out)
{
 if(!layout||!out)return EINVAL;
 if(layout->closing)return EBUSY;
 if(layout->construction_error)return layout->construction_error;
 if(layout->camera_count>2||layout->active_count>layout->camera_count)return ERANGE;
 struct ssx3_game_view_snapshot next={.count=layout->active_count};
 for(unsigned i=0;i<next.count;i++){
  const struct ssx3_game_view *v=layout->owned_views[i];
  if(!v||!v->constructed||!v->frame_ready||layout->cameras[i]!=&v->camera)return ENODATA;
  if(v->game!=layout->game)return ESTALE;
  next.camera[i]=v->camera;next.controller[i]=v->selected_controller;
  memcpy(next.viewport[i],layout->viewport[i],sizeof next.viewport[i]);
 }
 *out=next;return 0;
}
