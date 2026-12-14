#include "gameplay/states/transition_manager.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "gameplay/views/layout.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "services/process/game_process_context.h"
#include "scene/settings/setting_world.h"
#include "rendering/scene/camera.h"
#include "scene/spatial/view_matrix_stack.h"
#include "rendering/commands/strip_producer.h"
#include "rendering/commands/blit_producer.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/display/widescreen.h"
#include <errno.h>
#include <string.h>
/* 36ABC4/36ABC8 and 301F68..74: independent process-lifetime cells. */
static struct {float x0,y0,x1,dx,y1,dy;} extent={0,0,1,1,1,1};
static float add(float a,float b){return ssx3_native_original_add_f32(a,b);}
static float sub(float a,float b){return ssx3_native_original_sub_f32(a,b);}
static float mul(float a,float b){return ssx3_native_original_mul_f32(a,b);}
static float scaled(float x,float divisor,float scale,float offset)
{
 double v=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(x),divisor);
 v=ssx3_native_pc24_mul_extended(v,scale);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(v,offset));
}
static int32_t component(float x)
{uint32_t b=ssx3_native_original_color_component(x);int32_t n;memcpy(&n,&b,4);return n;}
/* 14FDF0's consumed 48-byte fields, through actual 1CFBA0. */
static void vertex(struct ssx3_native_strip_vertex *v,float x,float y,const float color[4])
{
 v->red=component(color[1]);v->green=component(color[2]);v->blue=component(color[3]);uint32_t alpha=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(color[0],128.0f));
 memcpy(&v->alpha,&alpha,sizeof alpha);
 v->position[0]=x;v->position[1]=y;v->position[2]=0.0f;
 v->u=scaled(x,640.0f,extent.dx,extent.x0);v->v=scaled(y,480.0f,extent.dy,extent.y0);
}
static void produce_shape(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 unsigned count,const struct ssx3_native_strip_vertex *vertices)
{
 float scale=r->graphics->color_target==r->default_color_target?ssx3_widescreen_scale(r->graphics->default_width,r->graphics->default_height):1.0f;
 if(scale==1.0f){ssx3_native_produce_strip(r,banks,count,vertices);return;}
 struct ssx3_native_strip_vertex expanded[80];
 memcpy(expanded,vertices,count*sizeof *vertices);
 for(unsigned i=0;i<count;i++)expanded[i].position[0]=add(320.0f,ssx3_native_original_div_f32(sub(vertices[i].position[0],320.0f),scale));
 ssx3_native_produce_strip(r,banks,count,expanded);
}
/* 14FED0: rects are x,y,width,height; the first is output UV. */
static void rectangle(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const float pos[4],const float uv[4],const float color[4])
{
 struct ssx3_native_strip_vertex v[4];
 float right=add(pos[0],pos[2]),bottom=add(pos[1],pos[3]);
 float uright=add(uv[0],uv[2]),vbottom=add(uv[1],uv[3]);
 for(unsigned i=0;i<4;i++)vertex(&v[i],0,0,color);
 v[0].position[0]=pos[0];v[0].position[1]=pos[1];v[0].u=uv[0];v[0].v=uv[1];
 v[1].position[0]=right;v[1].position[1]=pos[1];v[1].u=uright;v[1].v=uv[1];
 v[2].position[0]=pos[0];v[2].position[1]=bottom;v[2].u=uv[0];v[2].v=vbottom;
 v[3].position[0]=right;v[3].position[1]=bottom;v[3].u=uright;v[3].v=vbottom;
 produce_shape(r,banks,4,v);
}
static float clamp_coord(float x,float maximum)
{
 if(ssx3_native_original_compare_f32(x,0.0f)==SSX3_NUM_LESS)return 0.0f;
 if(ssx3_native_original_compare_f32(x,maximum)==SSX3_NUM_GREATER)return maximum;
 return x;
}
static void draw_shape(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_transition_shape *s,float progress,const float sine[640])
{
 if(s->kind==SSX3_TRANSITION_SOLID){float color[4];memcpy(color,s->color,sizeof color);color[0]=mul(progress,color[0]);
  const float pos[4]={0,0,640,480};float uv[4]={extent.x0,extent.y0,extent.dx,extent.dy};rectangle(r,banks,pos,uv,color);return;}
 if(s->kind==SSX3_TRANSITION_LINEAR){
  float inverse=sub(1.0f,progress);
  float px=ssx3_native_original_i32_f32(s->position.linear.x),py=ssx3_native_original_i32_f32(s->position.linear.y);
  float x=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_mul_pair_extended(px,inverse),640.0f));
  float y=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_mul_pair_extended(py,inverse),-480.0f));
  float left,right,top,bottom,ul,ur,vt,vb;
  if(ssx3_native_original_compare_f32(x,0)==SSX3_NUM_LESS){left=0;right=add(x,640);ul=scaled(x,640,extent.dx,extent.x0);ur=extent.x1;}
  else{left=x;right=640;ul=extent.x0;ur=scaled(sub(640,x),640,extent.dx,extent.x0);}
  if(ssx3_native_original_compare_f32(y,0)==SSX3_NUM_LESS){top=0;bottom=add(y,480);vt=scaled(y,480,extent.dy,extent.y0);vb=extent.y1;}
  else{top=y;bottom=480;vt=extent.y0;vb=scaled(sub(480,y),480,extent.dy,extent.y0);}
  float pos[4]={left,top,sub(right,left),sub(bottom,top)},uv[4]={ul,vt,sub(ur,ul),sub(vb,vt)};
  rectangle(r,banks,pos,uv,s->color);return;
 }
 if(s->kind==SSX3_TRANSITION_RADIAL){
  float radius=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,progress),800.0f));
  float x=s->position.radial.x,y=s->position.radial.y;
  float left=sub(x,radius),right=add(radius,x);
  float lpos[4]={0,0,left,480},luv[4]={extent.x0,extent.y0,scaled(left,640,extent.dx,extent.x0),extent.dy};
  float remaining=sub(640,right);
  double rw=ssx3_native_pc24_mul_pair_extended(remaining,extent.dx);
  rw=ssx3_native_pc24_divide_memory(rw,640.0f);
  float uv_width=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(rw,extent.x0));
  float rpos[4]={right,0,remaining,480},ruv[4]={scaled(right,640,extent.dx,extent.x0),extent.y0,uv_width,extent.dy};
  rectangle(r,banks,lpos,luv,s->color);rectangle(r,banks,rpos,ruv,s->color);
  struct ssx3_native_strip_vertex upper[80],lower[80];float angle=0;
  for(unsigned i=0;i<40;i++){
   double n=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(angle),256.0f);
   n=ssx3_native_pc24_divide_memory(n,0x1.921fb6p+1f);
   unsigned k=ssx3_native_pc24_integer_low_word(n)&511u;
   float yy=mul(sine[k],radius);
   float xx=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
    ssx3_native_pc24_mul_pair_extended(sine[k+128],radius),x));
   xx=clamp_coord(xx,640.0f);
   vertex(&upper[i*2],xx,0,s->color);vertex(&upper[i*2+1],xx,clamp_coord(sub(y,yy),480),s->color);
   vertex(&lower[i*2],xx,clamp_coord(add(y,yy),480),s->color);vertex(&lower[i*2+1],xx,480,s->color);
   angle=add(angle,0x1.49f2a2p-4f);
  }
  produce_shape(r,banks,80,upper);produce_shape(r,banks,80,lower);
 }
}
/* 14F6E0: matching view always publishes viewport globals before active gate.
 * Capture draw remains guarded until the actual +EC/+F4 owner is joined. */
int ssx3_transition_manager_draw(struct ssx3_transition_manager *m,const struct ssx3_native_gameplay_state *game,
 struct ssx3_command_banks *banks,struct ssx3_native_view_matrix_stack *view)
{
 if(!m||!game||!game->views||!m->renderer||!m->renderer->owner||!banks||!view)return EINVAL;
 struct ssx3_renderer *r=m->renderer;
 if(m->view_index<0||(uint32_t)m->view_index!=game->views->current_view)return 0;
 extent.y0=r->owner->viewport_factors[0];
 extent.y1=add(extent.y0,r->owner->viewport_factors[1]);extent.dy=sub(extent.y1,extent.y0);
 if(!m->active)return 0;
 if(m->show_capture&&m->capture_selector<0)return ENODATA;
 if(!game->process||!game->world||!game->world->light_settings||!r->globals||!r->camera||
    !r->current_draw_state||!ssx3_renderer_state_scope_available(r))return ENODATA;
 if(m->capture_pending_draw){
  double end=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(m->hold),m->fade_in);
  enum ssx3_numeric_order order=ssx3_native_pc24_compare_registers(end,ssx3_native_pc24_load_extended(m->elapsed));
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL){
   if(!r->capture_source||!r->blit_cursor||!ssx3_renderer_state_scope_available(r))return ENODATA;
   struct ssx3_native_blit_source input={(uint32_t)m->capture_selector};
   ssx3_native_produce_blit(r,banks,&input);m->capture_pending_draw=0;
   if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
  }
 }
 struct ssx3_transition_shape *shape=m->first;float progress;
 if(!shape){shape=m->second;
  double v=ssx3_native_pc24_sub_extended(m->elapsed,m->hold);
  v=ssx3_native_pc24_divide_memory(v,m->fade_out);
  progress=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(v,1.0f));
 }else{
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(m->elapsed,m->fade_in);
  if(order!=SSX3_NUM_LESS&&m->second){
   float end=add(m->hold,m->fade_in);
   if(ssx3_native_original_compare_f32(m->elapsed,end)==SSX3_NUM_LESS)progress=1.0f;
   else{shape=m->second;double v=ssx3_native_pc24_sub_extended(m->elapsed,end);
    v=ssx3_native_pc24_divide_memory(v,m->fade_out);
    progress=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(v,1.0f));}
  }else progress=ssx3_native_original_div_f32(m->elapsed,m->fade_in);
 }
 if((!m->show_capture||!m->capture_pending_draw)&&
    (!shape||shape->kind<=SSX3_TRANSITION_BASE||shape->kind>SSX3_TRANSITION_RADIAL))return ENOTSUP;
 progress=clamp_coord(progress,1.0f);
 if(ssx3_native_original_compare_f32(progress,0x1.dc28f6p-1f)!=SSX3_NUM_LESS&&
    ssx3_native_original_compare_f32(progress,0x1.dc28f6p-1f)!=SSX3_NUM_UNORDERED)
  ssx3_scene_setting_world_invalidate_queries(game->world->light_settings);
 if(r->camera<r->owner->cameras||r->camera>=r->owner->cameras+3)return EBUSY;
 struct ssx3_render_state *saved=r->current_draw_state,*next=saved+1;*next=*saved;r->current_draw_state=next;
 struct ssx3_camera_state *camera=r->camera;memcpy(camera+1,camera,sizeof *camera);r->camera=camera+1;r->matrix_dirty=1;
 int pushed=0,error=0;
 if(!ssx3_renderer_view_stack_push(r,view))error=EBUSY;else pushed=1;
 if(!error){ssx3_renderer_view_stack_identity(r,view);ssx3_renderer_set_orthographic(r,0,0,640,480,0,1,0,0);
  if(ssx3_renderer_has_error(r))error=r->native_error?r->native_error:EIO;}
 if(!error){next->sort_mode=(next->sort_mode&0x03ffffffu)|0x20000000u;
  next->raster|=0x20000u;next->raster&=~0x1d8000u;next->raster|=0x100000u;
  next->raster=(next->raster&~0x7f80u)|(20u<<7);
  next->raster=(next->raster&~0x7cu)|((4u<<2)&0x7cu);
  next->raster=(next->raster&~0x68u)|0x14u;next->flags|=3u;
  next->sort_mode=(next->sort_mode&~0x01000000u)|0x02000000u;next->sort_mode&=0xff00001fu;
  next->texture_id[0]=m->show_capture?(int16_t)m->capture_selector:-1;
  if(!m->show_capture||!m->capture_pending_draw)draw_shape(r,banks,shape,progress,game->process->player.sine_table);
  if(ssx3_renderer_has_error(r))error=r->native_error?r->native_error:EIO;
 }
 if(pushed&&!ssx3_renderer_view_stack_pop(r,view)&&!error)error=EIO;
 ssx3_renderer_pop_camera(r);r->current_draw_state=saved;return error;
}
