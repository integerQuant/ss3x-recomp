#include "frontend/scenes/scene_pose.h"
#include <math.h>
#include "gameplay/views/snapshot.h"
#include "gameplay/views/view.h"
#include "gameplay/views/layout.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "player/effects/effect_process.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/scene/camera.h"
#include "replay/replay_owner.h"
#include "player/manager/manager.h"
#include "platform/common/frame_profile.h"
#include <errno.h>
#include <string.h>

static int le(float a,float b)
{enum ssx3_numeric_order c=ssx3_native_original_compare_f32(a,b);return c==SSX3_NUM_LESS||c==SSX3_NUM_EQUAL;}
static int lt(float a,float b)
{return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_LESS;}
int ssx3_game_view_select_controller(struct ssx3_game_view *o,int32_t selection)
{
 if(!o||!o->constructed)return EINVAL;
 if(selection>=1&&selection<=3&&o->selected_controller!=selection){
  if(o->game)ssx3_gameplay_camera_history_clear(&o->game->schedule,"controller_change");
  o->selected_controller=selection;
 }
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
 o->frame_ready=1;
 if((game->schedule.active||game->schedule.presentation_active)&&game->schedule.row_active&&o->view_index>=0&&o->view_index<2&&
    game->views->owned_views[o->view_index]==o)game->schedule.camera_mask|=1u<<o->view_index;
 return 0;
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
  float avoided[4];
  int trace=ssx3_frame_profile_enabled();
  if(trace)memcpy(avoided,o->chase.calculation.camera_position,sizeof avoided);
  error=ssx3_game_view_update_shake(o);if(error)return error;
  error=ssx3_game_view_commit_raw_pose(&o->chase.pose,&o->chase.calculation,&o->chase.camera,world);if(error)return error;
  if(trace){
   const float *eye=o->chase.camera.position;
   ssx3_frame_profile_log("NATIVE_CHASE_VIEW tick=%u step=%llu index=%d selection=%d occluded=%d lift=%.3f raw=%.3f,%.3f,%.3f avoided=%.3f,%.3f,%.3f eye=%.3f,%.3f,%.3f\n",
    game->players->tick,(unsigned long long)game->players->physics_steps,o->view_index,o->controller->active_selection,o->flag_480,o->field_44c,
    sample.position[0],sample.position[1],sample.position[2],avoided[0],avoided[1],avoided[2],eye[0],eye[1],eye[2]);
  }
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
int ssx3_game_view_history_publish(struct ssx3_game_view_history *history,const struct ssx3_game_view_snapshot *views,
 uint64_t elapsed,const float basis[16])
{
 if(!history||!views||!basis||!views->count||views->count>2||history->count>3)return EINVAL;
 struct ssx3_game_view_snapshot next=*views;
 unsigned n=history->count;
 if(n){
  const struct ssx3_game_view_snapshot *last=&history->frames[n-1];
  if(elapsed<history->elapsed[n-1])return ERANGE;
  if(last->count!=next.count||memcmp(basis,history->basis,sizeof history->basis))n=0;
  for(unsigned i=0;n&&i<next.count;i++){
   if(last->controller[i]!=next.controller[i]||memcmp(last->viewport[i],next.viewport[i],sizeof next.viewport[i])||
      memcmp(last->camera[i].target_projection,next.camera[i].target_projection,sizeof next.camera[i].target_projection))n=0;
  }
  if(n&&elapsed==history->elapsed[n-1])--n;
 }
 if(n==3){
  memmove(history->frames,history->frames+1,2*sizeof history->frames[0]);
  memmove(history->elapsed,history->elapsed+1,2*sizeof history->elapsed[0]);--n;
 }
 if(!n)memcpy(history->basis,basis,sizeof history->basis);
 history->frames[n]=next;history->elapsed[n]=elapsed;history->count=n+1;return 0;
}
int ssx3_game_view_history_publish_step(struct ssx3_game_view_history *history,const struct ssx3_game_view_snapshot *views,
 uint64_t step,uint32_t rate,const float basis[16])
{
 if(rate!=60&&rate!=90)return EINVAL;
 __uint128_t elapsed=((__uint128_t)step*1000000000u+rate-1)/rate;
 if(elapsed>UINT64_MAX)return EOVERFLOW;
 return ssx3_game_view_history_publish(history,views,(uint64_t)elapsed,basis);
}
static int sample_camera(const struct ssx3_native_game_camera *a,const struct ssx3_native_game_camera *b,
 const float basis[16],float alpha,struct ssx3_native_game_camera *c)
{
 if(alpha==0||alpha==1){*c=alpha==0?*a:*b;return 0;}
 *c=*b;
 for(unsigned i=0;i<3;i++){
  c->position[i]=(float)(a->position[i]+((double)b->position[i]-a->position[i])*alpha);
  c->projection[i]=(float)(a->projection[i]+((double)b->projection[i]-a->projection[i])*alpha);
  if(!isfinite(c->position[i])||!isfinite(c->projection[i]))return EDOM;
 }
 int e=ssx3_pose_sample_quaternion(a->orientation,b->orientation,alpha,c->orientation);if(e)return e;
 ssx3_native_game_camera_update_view(c,basis);
 for(unsigned i=0;i<3;i++)c->reference_vector[i]=c->view[4*i+2];
 c->reference_vector[3]=0;return 0;
}
int ssx3_game_view_snapshot_blend(const struct ssx3_game_view_snapshot *a,const struct ssx3_game_view_snapshot *b,
 const float basis[16],float alpha,struct ssx3_game_view_snapshot *out)
{
 if(!a||!b||!basis||!out||!a->count||a->count>2||!isfinite(alpha)||alpha<0||alpha>1)return EINVAL;
 if(a->count!=b->count)return ESTALE;
 struct ssx3_game_view_snapshot result=*b;
 for(unsigned i=0;i<b->count;i++){
  if(a->controller[i]!=b->controller[i]||memcmp(a->viewport[i],b->viewport[i],sizeof a->viewport[i])||
     memcmp(a->camera[i].target_projection,b->camera[i].target_projection,sizeof a->camera[i].target_projection))return ESTALE;
  int e=sample_camera(&a->camera[i],&b->camera[i],basis,alpha,&result.camera[i]);if(e)return e;
 }
 *out=result;return 0;
}
static int history_sample(const struct ssx3_game_view_history *history,uint64_t elapsed,int source,uint32_t rate,struct ssx3_game_view_presentation_time *out)
{
 if(!history||!out||history->count>3||(rate!=60&&rate!=90))return EINVAL;
 const uint64_t second=1000000000;
 __uint128_t time=(__uint128_t)elapsed*rate;
 uint64_t delay=rate==90?2*second:second;
 if(history->count<2||time<delay)return EAGAIN;
 time-=delay;
 __uint128_t latest=(__uint128_t)history->elapsed[history->count-1]*rate;
 if(time>latest){
  uint64_t tolerance=rate==90?rate:second;
  if(!source&&time-latest>tolerance)return EAGAIN;
  time=latest;
 }
 unsigned i=1;
 while(i<history->count&&time>(__uint128_t)history->elapsed[i]*rate)++i;
 if(i==history->count||time<(__uint128_t)history->elapsed[i-1]*rate)return EAGAIN;
 uint64_t span=history->elapsed[i]-history->elapsed[i-1];
 if(!span||history->elapsed[i]<history->elapsed[i-1])return EILSEQ;
 float alpha=(float)((double)(time-(__uint128_t)history->elapsed[i-1]*rate)/((double)span*rate));
 const struct ssx3_game_view_snapshot *a=&history->frames[i-1],*b=&history->frames[i];
 if(a->count!=b->count||!a->count||a->count>2)return EILSEQ;
 struct ssx3_game_view_presentation_time sample={.views=*b,.step=(uint64_t)(time/second),
  .alpha=(float)((double)(time%second)/(double)second)};
 sample.source_ns=history->elapsed[(time+rate-1)/rate>=history->elapsed[i]?i:i-1];
 for(unsigned j=0;j<b->count;j++){
  int e=sample_camera(&a->camera[j],&b->camera[j],history->basis,alpha,&sample.views.camera[j]);if(e)return e;
 }
 *out=sample;return 0;
}
int ssx3_game_view_history_sample(const struct ssx3_game_view_history *history,uint64_t elapsed,struct ssx3_game_view_presentation_time *out)
{
 return history_sample(history,elapsed,0,90,out);
}
uint64_t ssx3_game_view_chase_time(const struct ssx3_game_view_history *history,uint64_t elapsed,
 uint64_t completed,uint32_t rate,uint64_t planned,int uncapped)
{
 if(!history||history->count<2||history->count>3||rate<=90||completed<3)return elapsed;
 const uint64_t second=1000000000;
 uint64_t camera=history->elapsed[history->count-1];
 uint64_t step=(uint64_t)((__uint128_t)camera*90/second);
 if(step>completed||completed-step>2||((__uint128_t)step*second+89)/90!=camera)return elapsed;
 uint64_t lead=second*(rate-90)/(180ULL*rate);
 if(lead>second/2/rate)lead=second/2/rate;
 int scheduled=planned&&planned>=elapsed&&planned-elapsed<=second/rate;
 if(uncapped){
  if((__uint128_t)elapsed*90/second!=completed)return elapsed;
  lead=second/90;
 }else if(scheduled)lead=planned-elapsed+second/180;
 __uint128_t limit=((__uint128_t)(step+3)*second-1)/90;
 if(uncapped||scheduled||step==completed)limit=((__uint128_t)(completed+2)*second-1)/90;
 if(limit<=elapsed||elapsed>UINT64_MAX-lead)return elapsed;
 return elapsed+lead>limit?(uint64_t)limit:elapsed+lead;
}
int ssx3_game_view_history_chase(const struct ssx3_game_view_history *history,uint64_t elapsed,
 uint64_t completed,struct ssx3_game_view_presentation_time *out)
{
 if(!history||!out||history->count>3)return EINVAL;
 if(history->count<2)return EAGAIN;
 unsigned last=history->count-1;
 const struct ssx3_game_view_snapshot *views=&history->frames[last];
 uint64_t camera=history->elapsed[last];
 const uint64_t second=1000000000;
 __uint128_t now=(__uint128_t)elapsed*90;
 if(views->count!=1||views->controller[0]!=2||now<=2*second+(__uint128_t)camera*90+90)return EAGAIN;
 __uint128_t time=now-2*second;
 uint64_t step=(uint64_t)(time/second);
 uint64_t base=(uint64_t)((__uint128_t)camera*90/second);
 if(!step||step>=completed||base>step||completed-base>2||((__uint128_t)base*second+89)/90!=camera)return EAGAIN;
 *out=(struct ssx3_game_view_presentation_time){.views=*views,.step=step,.source_ns=camera,
  .alpha=(float)((double)(time%second)/(double)second)};
 return 0;
}
int ssx3_game_view_chase_move(struct ssx3_native_game_camera *camera,const float basis[16],
 const float origin[4],const float shown[4])
{
 if(!camera||!basis||!origin||!shown)return EINVAL;
 struct ssx3_native_game_camera next=*camera;
 for(unsigned i=0;i<3;i++){
  next.position[i]=(float)(camera->position[i]+((double)shown[i]-origin[i]));
  if(!isfinite(next.position[i]))return EDOM;
 }
 ssx3_native_game_camera_update_view(&next,basis);
 *camera=next;return 0;
}
int ssx3_game_view_chase_join(const struct ssx3_game_view_chase_draw *prior,struct ssx3_game_view_chase_draw *next,
 const float basis[16],const float position[4])
{
 if(!prior||!next||!basis||!position)return EINVAL;
 if(!prior->publication||prior->publication>next->publication||prior->step>next->step||next->step-prior->step>1||
    prior->cut!=next->cut||prior->player!=next->player||prior->scene!=next->scene||prior->selection!=next->selection||
    memcmp(prior->camera.target_projection,next->camera.target_projection,sizeof next->camera.target_projection))return 0;
 float elapsed=(float)(next->step-prior->step)+next->alpha-prior->alpha;
 float span=prior->carried&&prior->publication!=next->publication?1.0f:prior->remaining;
 if(elapsed<0||elapsed>=span)return 0;
 struct ssx3_native_game_camera from=prior->camera,result;
 int e=ssx3_game_view_chase_move(&from,basis,prior->position,position);if(e)return e;
 e=sample_camera(&from,&next->camera,basis,elapsed/span,&result);if(e)return e;
 next->camera=result;next->remaining=span-elapsed;return 0;
}
static int rejoin_frame(const struct ssx3_game_view_history *history,uint64_t elapsed,int source,
 uint64_t completed,uint64_t live,uint64_t camera_ns,struct ssx3_game_view_presentation_time *out)
{
 const uint64_t second=1000000000;
 __uint128_t origin=(__uint128_t)live*second;
 __uint128_t now=(__uint128_t)elapsed*90;
 if(now/second!=completed)return EAGAIN;
 unsigned i=0;
 while(i<history->count&&history->elapsed[i]<camera_ns)++i;
 if(i==history->count||history->elapsed[i]!=camera_ns)return EAGAIN;
 const struct ssx3_game_view_snapshot *a=&history->frames[i];
 if(!a->count||a->count>2)return EILSEQ;
 double fraction=(double)(now-origin)/(3.0*second);
 struct ssx3_game_view_presentation_time sample={.views=*a,.step=live,.source_ns=camera_ns,.alpha=(float)fraction};
 if(i+1<history->count){
  uint64_t next=history->elapsed[i+1];
  if(next<=camera_ns)return EILSEQ;
  uint64_t next_step=(uint64_t)((__uint128_t)next*90/second);
  if(next_step<=live||next_step>completed||((__uint128_t)next_step*second+89)/90!=next)return EAGAIN;
  uint64_t camera_step=(uint64_t)((__uint128_t)camera_ns*90/second);
  float blend=(float)((live-camera_step+fraction)/(next_step-camera_step));
  int e=ssx3_game_view_snapshot_blend(a,&history->frames[i+1],history->basis,blend,&sample.views);
  if(e)return e;
 }else if(source)return EAGAIN;
 *out=sample;return 0;
}
int ssx3_game_view_history_frame_rate(const struct ssx3_game_view_history *history,uint64_t elapsed,int source,
 uint32_t rate,uint64_t completed,uint64_t live_step,uint64_t live_camera_ns,struct ssx3_game_view_presentation_time *out)
{
 if(!history||!out||history->count>3)return EINVAL;
 if(rate==90&&live_step&&completed>live_step&&completed-live_step<=2&&live_camera_ns){
  uint64_t camera_step=(uint64_t)((__uint128_t)live_camera_ns*90/1000000000u);
  if(camera_step<=live_step&&live_step-camera_step<=1&&
     ((__uint128_t)camera_step*1000000000u+89)/90==live_camera_ns)
   return rejoin_frame(history,elapsed,source,completed,live_step,live_camera_ns,out);
 }
 struct ssx3_game_view_presentation_time sample;
 if(source&&live_step&&(rate==60||rate==90)){
  __uint128_t floor=((__uint128_t)live_step*1000000000u+rate-1)/rate;
  if(floor<live_camera_ns)floor=live_camera_ns;
  floor+=rate==90?22222223u:16666667u;
  if(floor>UINT64_MAX)return EOVERFLOW;
  if(elapsed<floor)elapsed=(uint64_t)floor;
 }
 int e=history_sample(history,elapsed,source,rate,&sample);if(e)return e;
 if(!sample.step||sample.step>=completed||completed-sample.step>2||
    sample.step<live_step||sample.source_ns<live_camera_ns)return EAGAIN;
 *out=sample;return 0;
}

int ssx3_game_view_history_frame(const struct ssx3_game_view_history *history,uint64_t elapsed,int source,
 uint64_t completed,uint64_t live_step,uint64_t live_camera_ns,struct ssx3_game_view_presentation_time *out)
{
 return ssx3_game_view_history_frame_rate(history,elapsed,source,90,completed,live_step,live_camera_ns,out);
}
