#include "frontend/alternate/draw.h"
#include "frontend/alternate/menu.h"
#include "frontend/startup/owner.h"
#include "services/process/game_process_context.h"
#include "services/process/game_loop.h"
#include "services/startup/startup_states.h"
#include "services/process/process_startup.h"
#include "rendering/startup/process.h"
#include "rendering/renderer/owner.h"
#include "rendering/scene/camera.h"
#include "scene/spatial/view_matrix_stack.h"
#include "services/game/game_services.h"
#include "services/game/game_music.h"
#include "audio/process/sound_process.h"
#include "frontend/riders/character_process.h"
#include "scene/spatial/screen_rectangle.h"
#include "rendering/fonts/font_measure.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
static float add(float a,float b){return ssx3_native_original_add_f32(a,b);}
static float mul(float a,float b){return ssx3_native_original_mul_f32(a,b);}
int ssx3_alt_frontend_draw_trail(struct ssx3_alt_frontend_menu *o,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if(!o||!r||!banks||o->phase!=4)return EINVAL;
 struct ssx3_render_state *state=r->current_draw_state;
 state->raster=(state->raster&0xfff3ffffu)|0x100000u;state->raster|=0x18000u;
 state->raster=(state->raster&0xffff86ffu)|0x680u;state->raster=(state->raster&0xffffff97u)|0x14u;state->raster|=0x20000u;
 state->texture_id[0]=o->assets.dot;
 for(unsigned i=1;i<64;i++){
  unsigned index=(o->motion.cursor+i)&63u;float x=o->motion.positions[index][0],y=o->motion.positions[index][1];
  float t=mul((float)i,0x1p-6f),square=mul(t,t);
  float color[4]={mul(square,0.15f),0.5f,add(mul(t,0.2f),0.3f),mul(square,0.5f)};
  float low[2]={add(x,-3.0f),add(y,-3.0f)},high[2]={add(x,3.0f),add(y,3.0f)};
  ssx3_native_produce_screen_rectangle(r,banks,low,high,color,0.0f);
  if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
 }
 float x=o->motion.positions[o->motion.cursor][0],y=o->motion.positions[o->motion.cursor][1];
 const float color[4]={0.5f,0.25f,0.25f,0.5f};float low[2]={add(x,-6.0f),add(y,-6.0f)},high[2]={add(x,6.0f),add(y,6.0f)};
 ssx3_native_produce_screen_rectangle(r,banks,low,high,color,0.0f);
 return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}
static int text_width(struct ssx3_native_font_instance *font,const char *text,float *width)
{
 uint16_t wide[256];size_t i=0;for(;text[i];i++){if(i+1>=256)return EOVERFLOW;int8_t byte;memcpy(&byte,&text[i],1);wide[i]=(uint16_t)(int16_t)byte;}wide[i]=0;
 *width=ssx3_native_font_measure16(font,font->scale_x,font->scale_y,wide,NULL,0);return 0;
}
static int text(struct ssx3_renderer *r,struct ssx3_command_banks *banks,struct ssx3_native_font_instance *font,float x,float y,const char *value,int align)
{
 if(align){float width;int error=text_width(font,value,&width);if(error)return error;
  x=add(x,-(align==2?mul(width,0.5f):width));}
 ssx3_native_font_draw8(r,banks,font,x,y,(const uint8_t *)value);
 return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}
static int preview(struct ssx3_alt_frontend_menu *o,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if(o->background<0||(size_t)o->background>=o->assets.backgrounds.selector_count)return EINVAL;
 if(!o->startup||!o->startup->startup||!o->startup->startup->renderer_process||!r->owner||!ssx3_renderer_state_scope_available(r))return EBUSY;
 struct ssx3_native_view_matrix_stack *view=&o->startup->startup->renderer_process->view;
 struct ssx3_camera_state *camera=r->camera;
 if(!camera||camera<r->owner->cameras||camera>=r->owner->cameras+3)return EBUSY;
 struct ssx3_render_state *prior=r->current_draw_state;prior[1]=prior[0];r->current_draw_state=prior+1;
 if(!ssx3_renderer_view_stack_push(r,view)){r->current_draw_state=prior;return EBUSY;}
 memcpy(camera+1,camera,sizeof *camera);r->camera=camera+1;r->matrix_dirty=1;
 ssx3_renderer_set_orthographic(r,0,0,640,480,0,1,0,0);ssx3_renderer_view_stack_identity(r,view);
 struct ssx3_render_state *state=r->current_draw_state;
 state->sort_mode=(state->sort_mode&0x03ffffffu)|0x64000000u;
 state->raster=(state->raster&~0x001c0000u)|0x00040000u;state->raster|=0x18000u;
 state->raster=(state->raster&0xffff86ffu)|0x680u;state->raster=(state->raster&0xffffff97u)|0x14u;
 state->texture_id[0]=o->assets.backgrounds.selectors[o->background];
 const float low[2]={0,0},high[2]={640,480},color[4]={1,1,1,1};
 ssx3_native_produce_screen_rectangle(r,banks,low,high,color,1.0f);
 ssx3_renderer_pop_camera(r);int popped=ssx3_renderer_view_stack_pop(r,view);r->current_draw_state=prior;
 if(!popped)return EIO;return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}
int ssx3_alt_frontend_draw_menu(struct ssx3_alt_frontend_menu *o,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if(!o||o->phase!=4||!o->process||!r||!banks)return EINVAL;
 if(o->background>=0)return preview(o,r,banks);
 struct ssx3_native_first_state_process *p=o->process;struct ssx3_game_mode_process *mode=&p->process_context->game_mode;
 struct ssx3_game_mode_selection *s=&mode->selection;const struct ssx3_game_mode_title_data *title=&mode->title;
 if(s->session<0||s->session>=3||s->category<0||s->category>=7||s->event<0||s->event>=14||s->course<0||s->course>=22)return EINVAL;
 struct ssx3_native_sound_context *sound=p->audio->owner;
 if(o->playlist<0||(size_t)o->playlist>=sound->playlist_count)return EINVAL;
 struct ssx3_native_font_resource *resource=o->assets.fonts.entries[0].font;if(!resource||!resource->constructed)return ENODATA;
 struct ssx3_native_font_instance *font=&resource->style;
 font->scale_x=font->base_scale_x;font->scale_y=font->base_scale_y;
 int error=0,enabled=0;int32_t control_map=0;
 if(!ssx3_game_services_debug_profile_enabled(p->services,0,&enabled,&error)||
    !ssx3_game_services_debug_control_map(p->services,0,&control_map,&error))return error?error:EIO;
 struct ssx3_character_process *characters=NULL;if(!ssx3_game_services_characters(p->services,&characters,&error))return error?error:EIO;
 if(characters->active_selections[0]>=6)return EINVAL;
 int32_t character=characters->selections[characters->active_selections[0]].character;
 if(character<0||character>=10||o->shared_word!=0)return EINVAL;
 const struct ssx3_frontend_map_catalog *catalog=&mode->map_catalog;int32_t course=s->course;
 char track[256],numbers[5][32];int n;
 if(mode->event_selected)n=snprintf(track,sizeof track,"%s (%s-%s)",catalog->course_name[course],catalog->course_world[course],catalog->course_section[course]);
 else n=snprintf(track,sizeof track,"%s (%s)",catalog->course_section[course],catalog->course_section[course]);
 if(n<0||(size_t)n>=sizeof track)return EOVERFLOW;
 snprintf(numbers[0],sizeof numbers[0],"%d",enabled);snprintf(numbers[1],sizeof numbers[1],"%d",control_map);
 snprintf(numbers[2],sizeof numbers[2],"%d",s->variant);snprintf(numbers[3],sizeof numbers[3],"%d",o->background);
 static const char *const labels[12]={"Game Path: ","Game Mode: ","Game Event: ","1st Time WC Flag: ","Track: ","Character: ","Control Map: ","Board: ","Number of AI riders: ","Screen Calibration: ","HDTV: ","Playlist: "};
 const char *values[12]={title->session_name[(unsigned)s->session],title->category_name[(unsigned)s->category],title->event_name[(unsigned)s->event],numbers[0],track,characters->characters[character].names[0],numbers[1],"Board",numbers[2],numbers[3],"Off (NTSC)",sound->playlist_names[o->playlist]};
 float y=20.0f,step=mul(ssx3_native_original_i32_f32(font->asset->line_height),font->scale_y);
 for(unsigned i=0;i<12;i++){
  font->color[0]=1.0f;font->color[1]=0x1.919192p-1f;
  font->color[2]=font->color[3]=o->selected_setting==(int)i?0.0f:0x1.919192p-1f;
  error=text(r,banks,font,60.0f,y,labels[i],0);if(error)return error;
  error=text(r,banks,font,580.0f,y,values[i],1);if(error)return error;y=add(y,step);
 }
 font->color[0]=1.0f;font->color[1]=0x1.919192p-1f;
 font->color[2]=font->color[3]=o->selected_setting==12?0.0f:0x1.919192p-1f;
 error=text(r,banks,font,320.0f,y,"Real Front End",2);if(error)return error;
 if(!p->game_loop->next){font->color[0]=1.0f;font->color[1]=font->color[2]=0.9f;font->color[3]=0.0f;
  error=text(r,banks,font,320.0f,420.0f,"press <start> to play",2);if(error)return error;}
 font->color[0]=1.0f;font->color[1]=font->color[2]=font->color[3]=0.5f;
 font->scale_x=mul(font->base_scale_x,0.5f);font->scale_y=mul(font->base_scale_y,0.5f);
 error=text(r,banks,font,60.0f,420.0f,"Anims: 7",0);
 font->scale_x=font->base_scale_x;font->scale_y=font->base_scale_y;return error;
}
