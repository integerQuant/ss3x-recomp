#include "gameplay/views/layout.h"
#include "gameplay/views/view.h"
#include "services/game/game_camera.h"
#include "rendering/scene/camera.h"
#include "grid/world/sections.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stddef.h>
/*CA500's layout stores follow the real child camera constructors. This is
 * the layout subowner, not a replacement for manual/Script camera factories. */
int ssx3_native_game_view_layout_initialize(struct ssx3_native_game_view_layout *o,
 struct ssx3_renderer *renderer,struct ssx3_native_game_camera *first,
 struct ssx3_native_game_camera *second,unsigned count)
{
 if(!o||!renderer||!renderer->owner||!renderer->owner->display_mode||!first||count<1||count>2||(count==2&&!second))return EINVAL;
 o->camera_count=count;o->cameras[0]=first;o->cameras[1]=count==2?second:NULL;
 o->previous_mode=0;o->active_count=1;o->current_view=0;
 o->viewport[0][0]=0.0f;o->viewport[0][1]=0.0f;
 float height=ssx3_native_original_u32_f32(ssx3_renderer_frame_height(renderer));
 float width=ssx3_native_original_u32_f32(ssx3_renderer_frame_width(renderer));
 o->viewport[0][2]=width;o->viewport[0][3]=height;return 0;
}
int ssx3_native_game_view_layout_update(struct ssx3_native_game_view_layout *o,
 struct ssx3_renderer *renderer,struct ssx3_grid_sections *sections,
 int32_t mode,int32_t state,unsigned second_camera_index)
{
 if(!o)return EINVAL;
 if(o->closing)return EBUSY;
 if(o->construction_error)return o->construction_error;
 if(o->previous_mode==mode)return 0;
 if(state!=0&&state<10)return 0;
 if(o->camera_count==1){o->previous_mode=mode;return 0;}
 if(o->camera_count!=2||!renderer||!renderer->owner||!renderer->owner->display_mode||!sections||!sections->scheduler||!o->cameras[0]||!o->cameras[1]||second_camera_index>=2)return EINVAL;
 o->previous_mode=mode;
 float width=ssx3_native_original_u32_f32(ssx3_renderer_frame_width(renderer));
 float height=ssx3_native_original_u32_f32(ssx3_renderer_frame_height(renderer));
 o->current_view=0;o->viewport[0][0]=0.0f;o->viewport[0][1]=0.0f;
 if(mode>=3&&mode<=5){
  float half=ssx3_native_original_mul_f32(width,0.5f);
  o->active_count=2;o->viewport[0][2]=half;o->viewport[0][3]=height;
  o->viewport[1][0]=half;o->viewport[1][1]=0.0f;o->viewport[1][2]=half;o->viewport[1][3]=height;
  o->cameras[0]->target_projection[2]=20000.0f;o->cameras[1]->target_projection[2]=20000.0f;
  sections->views[0].enabled=0;sections->views[1].enabled=0;
 }else{
  o->active_count=1;o->viewport[0][2]=width;o->viewport[0][3]=height;
  o->cameras[0]->target_projection[2]=30000.0f;sections->views[second_camera_index].enabled=0;
 }
 return 0;
}

int ssx3_game_view_layout_stream_update(struct ssx3_native_game_view_layout *layout)
{
 if(!layout||!layout->game||layout->closing)return EINVAL;
 if(layout->construction_error)return layout->construction_error;
 if(layout->active_count>2||layout->active_count>layout->camera_count)return ERANGE;
 for(uint32_t i=0;i<layout->active_count;i++){
  if(!layout->owned_views[i])return ENODATA;
  int e=ssx3_game_view_stream_update(layout->owned_views[i]);if(e)return e;
 }
 return 0;
}
int ssx3_game_view_layout_stream_ready(const struct ssx3_native_game_view_layout *layout,int *ready)
{
 if(!layout||!ready||!layout->game||layout->closing)return EINVAL;
 if(layout->construction_error)return layout->construction_error;
 if(layout->active_count>2||layout->active_count>layout->camera_count)return ERANGE;
 *ready=0;
 for(uint32_t i=0;i<layout->active_count;i++){
  if(!layout->owned_views[i]||!layout->owned_views[i]->constructed)return ENODATA;
  if(!layout->owned_views[i]->flag_b4)return 0;
 }
 *ready=1;return 0;
}
