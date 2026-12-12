#include "native_player_board_presentation.h"
#include "native_menu_scene_pose.h"
#include "native_player_color_pulse.h"
#include "native_game_process_context.h"
#include "native_first_state_owner.h"
#include "native_game_services.h"
#include "native_replay_owner.h"
#include "native_player_owner.h"
#include "native_player_manager.h"
#include "native_gameplay_owner.h"
#include "native_game_view_layout.h"
#include "native_menu_scene_lifetime.h"
#include "native_menu_scene_draw.h"
#include "native_renderer_owner.h"
#include "native_renderer_internal.h"
#include "native_renderer_numeric.h"
#include "native_strip_producer.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static int32_t component(float x)
{uint32_t b=ssx3_native_original_color_component(x);int32_t n;memcpy(&n,&b,sizeof n);return n;}
static int pulse_visible(const struct ssx3_player *p,const struct ssx3_native_gameplay_state *g,
 struct ssx3_game_services_owner *services,unsigned view,int sampled,int *visible)
{
 int draw=0;
 if(g->players->human_count>=2){draw=p->view_icon_class&&g->views->active_count>1&&view!=(uint32_t)p->local_human_index;}
 else if(!p->view_icon_class){
  int8_t event=0;
  if(sampled){
   if(!g->process||!g->process->game_mode.service_borrowers)return ENODATA;
   event=g->process->game_mode.selection.event;
  }else{
   if(!services){if(!g->process||!g->process->frontend)return ENODATA;services=g->process->frontend->services;}
   int native=0;if(!ssx3_game_services_mode_current_event(services,&event,&native))return native?native:EIO;
  }
  if(event==4||event==5){if(!g->replay)return ENODATA;draw=g->replay->state==14||g->replay->state==15||g->replay->state==16;}
 }
 *visible=!p->effect_owner_active&&draw;return 0;
}
static int pulse_submit(const float position[4],const float color[4],int32_t selector,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 int error=0;
 struct ssx3_render_state *saved=r->current_draw_state;saved[1]=saved[0];r->current_draw_state=saved+1;
 struct ssx3_render_state *s=r->current_draw_state;*s=r->globals->default_state;s->raster|=0x20000u;s->raster=(s->raster&0xffffff9fu)|0x1cu;
 s->sort_mode=(s->sort_mode&0xfeffffffu)|0x02000000u;s->sort_mode&=0xff00001fu;s->sort_mode=(s->sort_mode&0x03ffffffu)|0x1c000000u;s->texture_id[0]=(int16_t)(uint16_t)selector;
 __m128 base=_mm_loadu_ps(position);
 __m128 up=_mm_set_ps(0,r->camera_matrix[9],r->camera_matrix[5],r->camera_matrix[1]);
 __m128 side=_mm_mul_ps(_mm_set_ps(0,r->camera_matrix[8],r->camera_matrix[4],r->camera_matrix[0]),_mm_set1_ps(85.0f));
 __m128 center[4]={base,_mm_add_ps(base,_mm_mul_ps(up,_mm_set1_ps(130.0f))),_mm_add_ps(base,_mm_mul_ps(up,_mm_set1_ps(20130.0f))),_mm_add_ps(base,_mm_mul_ps(up,_mm_set1_ps(20260.0f)))};
 struct ssx3_native_strip_vertex v[8];for(unsigned i=0;i<8;i++){
  float pos[4];_mm_storeu_ps(pos,(i&1)?_mm_add_ps(center[i/2],side):_mm_sub_ps(center[i/2],side));
  v[i].u=(float)(i&1);v[i].v=(i<2||i==4||i==5)?1.0f:0.0f;
  v[i].red=component(color[1]);v[i].green=component(color[2]);v[i].blue=component(color[3]);v[i].alpha=(i<2||i>=6)?0:component(color[0]);memcpy(v[i].position,pos,sizeof v[i].position);
 }
 ssx3_native_produce_strip(r,banks,8,v);if(r->native_error)error=r->native_error;r->current_draw_state=saved;
 return error;
}
int ssx3_pulse_sample_capture(const struct ssx3_player *p,const struct ssx3_native_gameplay_state *g,
 const struct ssx3_menu_pose_snapshot *pose,int32_t selector,struct ssx3_pulse_sample *out)
{
 if(!p||!g||!g->views||!g->players||!pose||!out||g->views->active_count>2)return EINVAL;
 struct ssx3_pulse_sample next={.selector=selector};
 for(unsigned i=0;i<g->views->active_count;i++){
  int visible=0;int e=pulse_visible(p,g,NULL,i,1,&visible);if(e)return e;
  if(visible)next.views|=1u<<i;
 }
 if(next.views){
  int32_t head=p->load_prefix.binding.head;
  if(head<0||(size_t)head>=pose->count||!pose->current)return ENODATA;
  memcpy(next.position,pose->current[head]+12,sizeof next.position);
  memcpy(next.color,p->physics.effects.pulse.current,sizeof next.color);
 }
 *out=next;return 0;
}
int ssx3_pulse_sample_draw(const struct ssx3_pulse_sample *sample,unsigned view,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if(!sample||view>=2||!r||!banks)return EINVAL;
 if(!(sample->views&(1u<<view)))return 0;
 if(!r->owner||!r->globals||!r->camera_matrix||!r->current_draw_state||!ssx3_renderer_state_scope_available(r))return ENODATA;
 return pulse_submit(sample->position,sample->color,sample->selector,r,banks);
}
int ssx3_player_color_pulse_draw(const struct ssx3_player_color_pulse *pulse,const struct ssx3_player *p,const struct ssx3_native_gameplay_state *g,struct ssx3_game_services_owner *services,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if(!pulse||!p||!g||!g->players||!g->views||!r||!banks)return EINVAL;
 int visible=0;int e=pulse_visible(p,g,services,g->views->current_view,0,&visible);if(e||!visible)return e;
 if(!p->scene_lifetime||!r->owner||!r->globals||!r->effect_assets||!r->current_draw_state||!ssx3_renderer_state_scope_available(r))return ENODATA;
 struct ssx3_menu_scene_lifetime *loan=p->scene_lifetime;if(!ssx3_menu_scene_lifetime_retain(loan))return EBUSY;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(loan);int error=0;int32_t head=p->load_prefix.binding.head;
 if(!scene||head<0||(size_t)head>=scene->pose_count||!scene->pose_current){error=ENODATA;goto done;}
 error=pulse_submit(scene->pose_current[head]+12,pulse->current,r->effect_assets->selectors[43],r,banks);
done:ssx3_menu_scene_lifetime_release(&loan);return error;
}
