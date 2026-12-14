#include "frontend/ui/controller_overlay.h"
#include "frontend/startup/owner.h"
#include "rendering/fonts/font_measure.h"
#include "frontend/ui/locale.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/startup/process.h"
#include "services/process/process_startup.h"
#include "services/process/game_process_context.h"
#include "scene/spatial/view_matrix_stack.h"
#include "rendering/commands/strip_producer.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/scene/camera.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

/* C7568..C75A7: preserve the actual mask table, including multi-port cases. */
static unsigned controller_number(uint32_t mask)
{
 switch(mask){case 2:case 6:case 14:return 2;case 4:case 12:return 3;
  case 8:return 4;default:return 1;}
}
/* The authenticated localized template receives one positive integer. Text
 * remains UTF16 throughout; the completed buffer is owned through glyph copy. */
static int format_controller(const uint16_t *text,unsigned number,uint16_t **out)
{
 size_t length=0;while(text[length]){if(length==SIZE_MAX/sizeof **out-1)return EOVERFLOW;++length;}
 uint16_t *buffer=malloc((length+1)*sizeof *buffer);if(!buffer)return ENOMEM;
 size_t used=0;
 for(size_t i=0;i<length;i++){
  if(text[i]!='%'){buffer[used++]=text[i];continue;}
  uint16_t next=text[++i];
  if(next=='%')buffer[used++]='%';
  else if(next=='d'||next=='i'||next=='u')buffer[used++]=(uint16_t)('0'+number);
  else {free(buffer);return ENOTSUP;}
 }
 buffer[used]=0;*out=buffer;return 0;
}
static void centered(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 struct ssx3_native_font_instance *font,float x,float y,const uint16_t *text)
{
 /* 1B1D50 stores the measured width before its half-width subtraction. */
 float width=ssx3_native_font_measure16(font,font->scale_x,font->scale_y,text,NULL,0);
 float half=ssx3_native_original_mul_f32(width,0.5f);
 x=ssx3_native_original_add_f32(x,-half);
 ssx3_native_font_draw16(r,banks,font,x,y,text);
}
int ssx3_native_ui_controller_overlay_draw_engine(struct ssx3_native_game_process_context *process,
 struct ssx3_ui_engine *engine,struct ssx3_renderer *r,struct ssx3_command_banks *banks,uint32_t mask,int *error)
{
 if(!error)return 0;*error=0;
 if(!process||!engine||!r||!r->owner||!banks||
    !engine->fonts||!engine->locale||!ssx3_renderer_state_scope_available(r)){
  *error=EINVAL;return 0;
 }
 struct ssx3_renderer_process *render=process->startup?process->startup->renderer_process:NULL;
 if(!render||render->renderer!=r->owner){*error=EINVAL;return 0;}
 struct ssx3_native_font_resource *resource=NULL;
 struct ssx3_ui_fonts *fonts=engine->fonts;
 for(unsigned i=0;i<fonts->count;i++)if(fonts->entries[i].name==ssx3_ui_name_id("fefont")){
  resource=fonts->entries[i].font;break;
 }
 if(!resource||!resource->constructed){*error=ENODATA;return 0;}
 const uint16_t *first=NULL,*format=NULL;
 if(!ssx3_ui_locale_lookup(engine->locale,ssx3_ui_name_id("kT_OVRCMNConnectControlXBOX"),&first,error)||
    !ssx3_ui_locale_lookup(engine->locale,ssx3_ui_name_id("kT_OVRCMNConnectControl2"),&format,error))return 0;
 if(!first||!format){*error=ENODATA;return 0;}
 uint16_t *second=NULL;*error=format_controller(format,controller_number(mask),&second);
 if(*error)return 0;
 struct ssx3_camera_state *camera=r->camera;
 if(!camera||camera<r->owner->cameras||camera>=r->owner->cameras+3){
  free(second);*error=EBUSY;return 0;
 }
 struct ssx3_render_state *state=r->current_draw_state;
 state[1]=state[0];r->current_draw_state=state+1;
 memcpy(camera+1,camera,sizeof *camera);r->camera=camera+1;r->matrix_dirty=1;
 if(!ssx3_renderer_view_stack_push(r,&render->view)){
  ssx3_renderer_pop_camera(r);r->current_draw_state=state;free(second);*error=EBUSY;return 0;
 }
 struct ssx3_native_font_instance *font=&resource->style;
 font->scale_x=ssx3_native_original_mul_f32(font->base_scale_x,0x1.666666p-1f);
 font->scale_y=ssx3_native_original_mul_f32(font->base_scale_y,0x1.666666p-1f);
 font->shadow_x=font->shadow_y=0.0f;
 font->color[0]=1.0f;font->color[1]=0x1.ccccccp-1f;
 font->color[2]=font->color[3]=0x1.99999ap-1f;
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&0x03ffffffu)|0x80000000u;
 centered(r,banks,font,320.0f,280.0f,first);
 if(!ssx3_renderer_has_error(r))centered(r,banks,font,320.0f,310.0f,second);
 free(second);
 if(!ssx3_renderer_has_error(r)){
  if(r->graphics&&r->graphics->color_target&&r->graphics->color_target==r->default_color_target&&r->graphics->default_width&&r->graphics->default_height&&
     (uint64_t)r->graphics->default_width*3u!=(uint64_t)r->graphics->default_height*4u&&!ssx3_renderer_set_full_frame_orthographic(r))*error=EIO;
 }
 if(!*error&&!ssx3_renderer_has_error(r)){
  *r->current_draw_state=r->globals->default_state;
  r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&0x03ffffffu)|0x7c000000u;
  struct ssx3_native_strip_vertex vertices[4]={0};
  for(unsigned i=0;i<4;i++){
   vertices[i].alpha=255;
   vertices[i].position[0]=(i&1u)?640.0f:0.0f;
   vertices[i].position[1]=(i&2u)?350.0f:270.0f;
   vertices[i].position[2]=0.0f;
  }
  ssx3_native_produce_strip(r,banks,4,vertices);
 }
 int popped=ssx3_renderer_view_stack_pop(r,&render->view);
 ssx3_renderer_pop_camera(r);
 r->current_draw_state=state;
 if(!popped||*error||ssx3_renderer_has_error(r)){if(!*error)*error=r->native_error?r->native_error:EIO;return 0;}
 return 1;
}

int ssx3_native_ui_controller_overlay_draw(struct ssx3_native_first_state *s,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,uint32_t mask,int *error)
{
 if(!s||!s->process){if(error)*error=EINVAL;return 0;}
 return ssx3_native_ui_controller_overlay_draw_engine(s->process->process_context,s->ui_engine,r,banks,mask,error);
}
