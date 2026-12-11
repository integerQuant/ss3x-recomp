#include "native_hud_draw.h"
#include "native_hud_layout.h"
#include "native_hud_wrapped_text.h"
#include "native_hud_music_draw.h"
#include "native_strip_producer.h"
#include "native_gameplay_owner.h"
#include "native_game_view_layout.h"
#include "native_game_process_context.h"
#include "native_process_startup.h"
#include "native_first_state_owner.h"
#include "native_game_services.h"
#include "native_replay_owner.h"
#include "native_renderer_process.h"
#include "native_renderer_owner.h"
#include "native_renderer.h"
#include "native_renderer_numeric.h"
#include "native_view_matrix_stack.h"
#include "native_camera.h"
#include "native_graphics_owner.h"
#include "native_widescreen.h"
#include <errno.h>
#include <string.h>

static int rectangle(struct ssx3_hud_notice *h,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,const struct ssx3_hud_layout *layouts,float bounds[4])
{
 struct ssx3_hud_notice_process *p=h->process;
 bounds[0]=ssx3_native_original_sub_f32(bounds[0],p->source_2fbb68);
 bounds[1]=ssx3_native_original_sub_f32(bounds[1],p->source_2fbb68);
 double border=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(p->source_2fbb68),p->source_2fbb68);
 bounds[2]=ssx3_native_pc24_add_store(border,bounds[2]);
 bounds[3]=ssx3_native_pc24_add_store(border,bounds[3]);
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|
  ((uint32_t)((int32_t)layouts[62].sort-1)<<26);
 int32_t alpha=(int32_t)ssx3_native_original_ui_color_128(p->text_background[0]);
 int32_t red=(int32_t)ssx3_native_original_ui_color_128(p->text_background[1]);
 int32_t green=(int32_t)ssx3_native_original_ui_color_128(p->text_background[2]);
 int32_t blue=(int32_t)ssx3_native_original_ui_color_128(p->text_background[3]);
 float right=ssx3_native_original_mul_add_f32(1,bounds[2],bounds[0]);
 float bottom=ssx3_native_original_mul_add_f32(1,bounds[3],bounds[1]);
 struct ssx3_native_strip_vertex vertices[4]={
  {0,0,red,green,blue,alpha,{bounds[0],bounds[1],0}},
  {0,0,red,green,blue,alpha,{right,bounds[1],0}},
  {0,0,red,green,blue,alpha,{bounds[0],bottom,0}},
  {0,0,red,green,blue,alpha,{right,bottom,0}}};
 uint16_t selector=UINT16_MAX;memcpy(&r->current_draw_state->texture_id[0],&selector,sizeof selector);
 ssx3_native_produce_strip(r,banks,4,vertices);
 return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}
int ssx3_hud_notice_draw_prefix(struct ssx3_hud_notice *h,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks)
{
 if(!h||!h->game||!h->game->process||!r||!banks)return EINVAL;
 struct ssx3_native_game_process_context *p=h->game->process;
 if(!p->startup)return ENODATA;
 if(p->startup->arguments.hud_suppressed)return 0;
 if(!p->frontend||!p->frontend->services||!p->startup->renderer_process)return ENODATA;
 struct ssx3_renderer_process *render=p->startup->renderer_process;
 if(!r->owner||render->renderer!=r->owner||!r->camera||!r->globals||!r->owner->display_mode||
    !ssx3_renderer_state_scope_available(r)||r->camera<r->owner->cameras||
    r->camera>=r->owner->cameras+3)return EINVAL;
 struct ssx3_native_view_matrix_stack *view=&render->view;
 if(!view->matrices||view->current>=view->capacity||r->camera_matrix!=view->matrices[view->current])return EINVAL;
 int present=0,e=ssx3_game_services_kind_access(p->frontend->services,4,&present);
 if(e)return e;
 struct ssx3_render_state *prior=r->current_draw_state;
 prior[1]=prior[0];r->current_draw_state=prior+1;
 struct ssx3_camera_state *camera=r->camera;
 memcpy(camera+1,camera,sizeof *camera);r->camera=camera+1;r->matrix_dirty=1;
 if(!ssx3_renderer_view_stack_push(r,view)){ssx3_renderer_pop_camera(r);r->current_draw_state=prior;return EIO;}
 *r->current_draw_state=r->globals->default_state;
 struct ssx3_render_state *state=r->current_draw_state;
 state->raster=(state->raster&UINT32_C(0xfff3ffff))|UINT32_C(0x100000);
 state->raster&=UINT32_C(0xfffe7fff);
 state->raster=(state->raster&UINT32_C(0xffff8a7f))|UINT32_C(0xa00);
 state->raster=(state->raster&UINT32_C(0xffffff97))|UINT32_C(0x14);
 ssx3_renderer_view_stack_identity(r,view);
 float height=ssx3_native_original_u32_f32(ssx3_renderer_frame_height(r));
 float width=ssx3_native_original_u32_f32(ssx3_renderer_frame_width(r));
 if(!ssx3_renderer_frame_viewport(r,width,height))e=EIO;
 if(!e)ssx3_renderer_set_orthographic(r,0,0,640,480,0,1,1,0);
 if(!e&&ssx3_renderer_has_error(r))e=r->native_error?r->native_error:EIO;
 unsigned active_views=0;
 if(!e){if(!h->game->views)e=ENODATA;else active_views=h->game->views->active_count;}
 const struct ssx3_hud_layout *authored=ssx3_hud_layouts(active_views);
 struct ssx3_hud_layout adapted[80];
 float margin=0.0f;
 if(r->graphics&&r->graphics->color_target==r->default_color_target)
  margin=ssx3_widescreen_margin(r->graphics->default_width,r->graphics->default_height);
 if(margin>0.0f&&r->camera&&r->camera->projection==0.0f&&r->camera->vector[2]>0.0f)
  margin*=r->camera->vector[2]/640.0f;
 if(margin>0.0f){
  float original_margin=margin;
  if(active_views==1)margin*=1.125f;
  memcpy(adapted,authored,sizeof adapted);
  for(unsigned i=0;i<80;i++){
   int x=adapted[i].position[0];float delta=0.0f;
   if(active_views==1){float shift=i==69?original_margin:margin;if(x<=160)delta=-shift;else if(x>=480)delta=shift;}
   else if(active_views==2){if(x<=80)delta=-margin;else if(x<240)delta=-margin*0.5f;}
   if(delta!=0.0f){int value=x+(int)(delta+(delta<0.0f?-0.5f:0.5f));
    if(value<INT16_MIN)value=INT16_MIN;if(value>INT16_MAX)value=INT16_MAX;
    adapted[i].position[0]=(int16_t)value;}
  }
  if(active_views==1){adapted[52].position[1]=210;adapted[52].size[1]=220;}
  authored=adapted;
 }
 const struct ssx3_hud_draw_scope scope={authored,active_views};
 const struct ssx3_hud_layout *layouts=scope.layouts;
 if(!e&&(h->hud_flags&UINT32_C(0x20000))){
  float bounds[4];
  if(!h->text_ready[0])e=ENODATA;
  else e=ssx3_hud_wrapped_text_draw(h,r,banks,h->fe_font,layouts,62,h->source_944,0,bounds);
  if(!e)e=rectangle(h,r,banks,layouts,bounds);
 }
 if(!e&&(h->hud_flags&UINT32_C(0x40000))){
  if(!h->text_ready[1])e=ENODATA;
  else e=ssx3_hud_wrapped_text_draw(h,r,banks,h->fe_font,layouts,63,h->source_a48,0,NULL);
 }
 if(!e&&!h->inhibit_depth&&(h->hud_flags&UINT32_C(0x10000))&&
    ssx3_native_original_compare_f32(h->source_190,0)==SSX3_NUM_GREATER)
  e=ssx3_hud_music_draw(h,r,banks,layouts,active_views==1);
 if(!e){enum ssx3_numeric_order c=ssx3_native_original_compare_f32(h->source_c94,0);
  if(c==SSX3_NUM_EQUAL||c==SSX3_NUM_GREATER)e=ssx3_hud_notice_draw_skip(h,r,banks);
 }
 if(!e&&!h->inhibited&&!h->inhibit_depth){
  if(!h->game->replay||!h->game->replay->constructed)e=ENODATA;
  else if(h->game->replay->state==0||h->game->replay->state>=10)e=ssx3_hud_notice_draw_views(h,r,banks,&scope);
 }
 r->current_draw_state=prior;
 ssx3_renderer_pop_camera(r);
 if(!ssx3_renderer_view_stack_pop(r,view)&&!e)e=EIO;
 return e;
}
void ssx3_hud_notice_draw_callback(struct ssx3_ui_context *context,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks)
{
 int e=ssx3_hud_notice_draw_prefix((struct ssx3_hud_notice *)context,r,banks);
 if(e){if(!r->native_error)r->native_error=e;ssx3_renderer_native_fail(r);}
}
