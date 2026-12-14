#include "audio/movie_image.h"
#include "services/strm_owner.h"
#include "rendering/renderer_source.h"
#include "audio/movie_decoder.h"
#include "rendering/renderer_owner.h"
#include "rendering/graphics_owner.h"
#include "rendering/camera.h"
#include "scene/view_matrix_stack.h"
#include "rendering/strip_producer.h"
#include "rendering/widescreen.h"
#include <errno.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

static int image_failure(const struct ssx3_renderer *r)
{
 return r->graphics&&r->graphics->failed&&
  r->graphics->first_failure.code==SSX3_NATIVE_GRAPHICS_HOST_CLOSED?ECANCELED:EIO;
}

int ssx3_native_movie_image_open(struct ssx3_native_movie_image_owner *m,struct ssx3_renderer *r,uint32_t width,uint32_t height,uint32_t draw_sort)
{
 if(m&&m->closing)return EBUSY;
 if(!m||!r||m->renderer||m->selector!=-1||!width||!height||(width&1)||width>INT16_MAX||height>INT16_MAX)return EINVAL;
 if(!ssx3_renderer_is_source(r))return EPERM;
 m->renderer=r;m->width=width;m->height=height;m->draw_sort=draw_sort;
 /* 170F40 centers using the actual renderer extent, then retains the
  * Source PC24 subtract/divide result. Depth starts at zero, scales at one. */
 float extent=ssx3_native_original_u32_f32(ssx3_renderer_frame_width(r));
 float dimension=ssx3_native_original_i32_f32((int32_t)width);
 m->origin[0]=ssx3_native_pc24_div_store(ssx3_native_pc24_sub_extended(extent,dimension),2.0f);
 extent=ssx3_native_original_u32_f32(ssx3_renderer_frame_height(r));
 dimension=ssx3_native_original_i32_f32((int32_t)height);
 m->origin[1]=ssx3_native_pc24_div_store(ssx3_native_pc24_sub_extended(extent,dimension),2.0f);
 m->scale[0]=m->scale[1]=1.0f;m->depth=0.0f;
 enum ssx3_movie_frame_result status=ssx3_native_movie_frames_open(&m->frames,width,height);
 if(status!=SSX3_MOVIE_FRAME_OK)return status==SSX3_MOVIE_FRAME_RESOURCE?ENOMEM:EINVAL;
 /* Allocate the real display texture, then clear it before initial redraw. */
 if(!ssx3_renderer_texture_create_movie(r,m,width,height,&m->selector,&m->creation))return image_failure(r);
 size_t row=(size_t)width*4,bytes=row*height;
 unsigned char *clear=calloc(1,bytes);if(!clear)return ENOMEM;
 for(size_t i=3;i<bytes;i+=4)clear[i]=255;
 struct ssx3_vk_image_level level={.rgba=clear,.width=width,.height=height,.row_stride=row,.bytes=bytes};
 int ok=ssx3_renderer_texture_update_level0(r,(unsigned)m->selector,&level);
 free(clear);if(!ok)return image_failure(r);
 m->opened=1;return 0;
}
int ssx3_native_movie_image_publish(struct ssx3_native_movie_image_owner *m,const struct ssx3_native_movie_input *frame)
{
 if(m&&m->closing)return EBUSY;
 if(!m||!m->opened||!frame||frame->width!=m->width||frame->height!=m->height)return EINVAL;
 if(!ssx3_renderer_is_source(m->renderer))return EPERM;
 if(m->presentation_stage)return EBUSY;
 const struct ssx3_native_movie_image *selected=NULL;
 enum ssx3_movie_frame_result status=ssx3_native_movie_frames_write(&m->frames,frame,&selected);
 if(status!=SSX3_MOVIE_FRAME_OK)return status==SSX3_MOVIE_FRAME_RESOURCE?ENOMEM:EINVAL;
 m->selected=selected;m->published=1;m->dirty=1;
 atomic_thread_fence(memory_order_seq_cst);return 0;
}
int ssx3_native_movie_image_snapshot(struct ssx3_native_movie_image_owner *m)
{
 if(m&&m->closing&&m->close_stage)return EBUSY;
 if(!m||!m->opened||!m->published||!m->selected)return EINVAL;
 if(!ssx3_renderer_is_source(m->renderer))return EPERM;
 if(!m->dirty)return 0;
 size_t row=(size_t)m->width*4,bytes=row*m->height;
 unsigned char *packed=malloc(bytes);if(!packed)return ENOMEM;
 for(uint32_t y=0;y<m->height;++y)
  memcpy(packed+(size_t)y*row,m->selected->pixels+(size_t)y*m->selected->row_bytes,row);
 struct ssx3_vk_image_level level={.rgba=packed,.width=m->width,.height=m->height,.row_stride=row,.bytes=bytes};
 /* The synchronous MAIN operation copies this temporary to real Vulkan
  * staging before returning, including an accepted pending transfer. */
 int ok=ssx3_renderer_texture_update_level0(m->renderer,(unsigned)m->selector,&level);
 free(packed);if(!ok)return image_failure(m->renderer);m->dirty=0;return 0;
}
int ssx3_native_movie_image_consume(struct ssx3_native_movie_image_owner *m)
{
 if(m&&m->closing&&m->close_stage)return EBUSY;
 if(!m||!m->opened)return EINVAL;
 if(!m->published)return 0; /* The actual opaque-black texture is already clear. */
 int error=ssx3_native_movie_image_snapshot(m);
 if(error){if(m&&!m->consumer_error)m->consumer_error=error;return error;}
 return 0;
}

static int draw_current(struct ssx3_native_movie_image_owner *m,
 struct ssx3_command_banks *banks,struct ssx3_native_view_matrix_stack *view,int *attempted)
{
 *attempted=0;
 if(!m||!m->opened||!banks||!view)return EINVAL;
 struct ssx3_renderer *r=m->renderer;
 if(!ssx3_renderer_is_source(r))return EPERM;
 if(!r->owner||!ssx3_renderer_state_scope_available(r))return EBUSY;
 struct ssx3_camera_state *camera=r->camera;
 if(!camera||camera<r->owner->cameras||camera>=r->owner->cameras+3)return EBUSY;
 /* 171360 calculates the quad before entering its renderer scopes. */
 float width=ssx3_native_original_i32_f32((int32_t)m->width);
 float height=ssx3_native_original_i32_f32((int32_t)m->height);
 float right=ssx3_native_original_mul_add_f32(width,m->scale[0],m->origin[0]);
 float bottom=ssx3_native_original_mul_add_f32(height,m->scale[1],m->origin[1]);
 float frame_width=ssx3_native_original_u32_f32(ssx3_renderer_frame_width(r));
 float frame_height=ssx3_native_original_u32_f32(ssx3_renderer_frame_height(r));
 memcpy(camera+1,camera,sizeof *camera);r->camera=camera+1;r->matrix_dirty=1;
 if(!ssx3_renderer_view_stack_push(r,view)){ssx3_renderer_pop_camera(r);return EBUSY;}
 struct ssx3_render_state *state=r->current_draw_state;
 state[1]=state[0];r->current_draw_state=state+1;
 ssx3_renderer_set_orthographic(r,0.0f,0.0f,frame_width,frame_height,0.0f,1.0f,0,0);
 ssx3_renderer_view_stack_identity(r,view);
 struct ssx3_render_state *current=r->current_draw_state;
 current->sort_mode=(current->sort_mode&0x03ffffffu)|(m->draw_sort<<26);
 current->flags&=~0x10000000u;
 float margin=0.0f;
 if(r->graphics->color_target==r->default_color_target)
  margin=ssx3_widescreen_margin(r->graphics->default_width,r->graphics->default_height);
 if(margin>0.0f){
  float left=m->origin[0],top=m->origin[1],clipped_right=right,clipped_bottom=bottom;
  if(left<0.0f)left=0.0f;if(left>640.0f)left=640.0f;
  if(top<0.0f)top=0.0f;if(top>480.0f)top=480.0f;
  if(clipped_right<left)clipped_right=left;if(clipped_right>640.0f)clipped_right=640.0f;
  if(clipped_bottom<top)clipped_bottom=top;if(clipped_bottom>480.0f)clipped_bottom=480.0f;
  float rects[4][4]={{-margin,0,left,480},{clipped_right,0,640.0f+margin,480},
   {left,0,clipped_right,top},{left,clipped_bottom,clipped_right,480}};
  current->flags&=~3u;current->texture_id[0]=-1;
  for(unsigned n=0;n<4;n++)if(rects[n][2]>rects[n][0]&&rects[n][3]>rects[n][1]){
   struct ssx3_native_strip_vertex bar[4];
   for(unsigned i=0;i<4;i++){
    bar[i]=(struct ssx3_native_strip_vertex){0,0,0,0,0,255,
     {(i&1u)?rects[n][2]:rects[n][0],(i&2u)?rects[n][3]:rects[n][1],m->depth}};
   }
   ssx3_native_produce_strip(r,banks,4,bar);*attempted=1;
   if(ssx3_renderer_has_error(r))break;
  }
 }
 struct ssx3_native_strip_vertex vertices[4];
 for(unsigned i=0;i<4;i++){
  vertices[i].red=vertices[i].green=vertices[i].blue=vertices[i].alpha=255;
  vertices[i].position[0]=(i&1u)?right:m->origin[0];
  vertices[i].position[1]=(i&2u)?bottom:m->origin[1];
  vertices[i].position[2]=m->depth;
  vertices[i].u=(i&1u)?1.0f:0.0f;
  vertices[i].v=(i&2u)?1.0f:0.0f;
 }
 if(margin>0.0f&&right>m->origin[0]&&bottom>m->origin[1]){
  for(unsigned i=0;i<4;i++){
   float x=vertices[i].position[0],y=vertices[i].position[1];
   if(x<0.0f)x=0.0f;if(x>640.0f)x=640.0f;
   if(y<0.0f)y=0.0f;if(y>480.0f)y=480.0f;
   vertices[i].position[0]=x;vertices[i].position[1]=y;
   vertices[i].u=(x-m->origin[0])/(right-m->origin[0]);
   vertices[i].v=(y-m->origin[1])/(bottom-m->origin[1]);
  }
 }
 current->flags|=3u;current->texture_id[0]=(int16_t)m->selector;
 if(!ssx3_renderer_has_error(r)){
  ssx3_native_produce_strip(r,banks,4,vertices);*attempted=1;
 }
 /* Preserve source pop order, including restoration on native failures. */
 ssx3_renderer_pop_camera(r);
 int popped=ssx3_renderer_view_stack_pop(r,view);
 r->current_draw_state=state;
 if(!popped)return EIO;
 if(ssx3_renderer_has_error(r))
  return r->native_error==ECANCELED&&image_failure(r)==ECANCELED?ECANCELED:EIO;
 return 0;
}
int ssx3_native_movie_image_redraw(struct ssx3_native_movie_image_owner *m,
 struct ssx3_command_banks *banks,struct ssx3_native_view_matrix_stack *view)
{
 if(m&&m->closing)return EBUSY;
 if(m&&m->presentation_stage)return EBUSY;
 int attempted;return draw_current(m,banks,view,&attempted);
}

int ssx3_native_movie_image_present(struct ssx3_native_movie_image_owner *m,
 struct ssx3_native_movie_decoder *decoder,struct ssx3_command_banks *banks,
 struct ssx3_native_view_matrix_stack *view,int *frame_consumed)
{
 if(m&&m->closing)return EBUSY;
 if(frame_consumed)*frame_consumed=0;
 if(!m||!m->opened||!decoder||!banks||!view||!frame_consumed)return EINVAL;
 if(!ssx3_renderer_is_source(m->renderer))return EPERM;
 if(m->presenting_decoder&&m->presenting_decoder!=decoder)return EBUSY;
 int error;
 if(!m->presentation_stage){
  struct ssx3_native_movie_input input;
  error=ssx3_native_movie_decoder_frame(decoder,&input);if(error)return error;
  error=ssx3_native_movie_image_publish(m,&input);if(error)return error;
  m->presenting_decoder=decoder;m->presentation_stage=1;
 }
 if(m->presentation_stage==1){
  /* 173140 dispatches MAD virtual+14/2108A0, which releases a decoded
   * image reference. The encoded STRM packet was returned after decode. */
  error=ssx3_native_movie_decoder_release_frame(decoder);if(error)return error;
  m->presentation_stage=2;
 }
 *frame_consumed=1;
 int attempted=0;error=draw_current(m,banks,view,&attempted);
 /* Before producer invocation, native admission failures leave this bank's
  * draw pending. After invocation, the original void operation may have
  * queued a command or made a real capacity/disable decline. Neither outcome
  * may be replayed because later native cleanup failed. */
 if(attempted){m->presentation_stage=0;m->presenting_decoder=NULL;}
 if(error&&!m->operation_error)m->operation_error=error;
 return error;
}

int ssx3_native_movie_image_cancel_presentation(struct ssx3_native_movie_image_owner *m)
{
 if(!m||!m->renderer)return EINVAL;
 if(!ssx3_renderer_is_source(m->renderer))return EPERM;
 struct ssx3_native_movie_decoder *decoder=m->presenting_decoder;
 if(decoder){
  if(decoder->pending)return EBUSY;
  if(decoder->ready){int error=ssx3_native_movie_decoder_release_frame(decoder);if(error)return error;}
 }
 m->presenting_decoder=NULL;m->presentation_stage=0;return 0;
}

int ssx3_native_movie_image_close_continue(struct ssx3_native_movie_image_owner *m,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};if(!m)return EINVAL;
 if(!m->renderer){out->completed=1;return 0;}if(!ssx3_renderer_is_source(m->renderer))return EPERM;
 if(m->presenting_decoder||m->presentation_stage||m->close_running)return EBUSY;
 m->closing=m->close_running=1;int error=0;
 out->operation_error=m->operation_error?m->operation_error:m->consumer_error;
 if(!m->close_stage){if(m->selector>=0&&!ssx3_renderer_texture_remove(m->renderer,(unsigned)m->selector)){error=EIO;goto pending;}
  m->selector=-1;m->opened=0;ssx3_native_movie_frames_close(&m->frames);m->selected=NULL;m->close_stage=1;}
 if(!ssx3_renderer_clear_bindings(m->renderer)){error=EIO;goto pending;}
 out->cleanup_error=m->close_error;out->completed=1;memset(m,0,sizeof *m);m->selector=-1;return out->cleanup_error;
pending:
 if(error&&!m->close_error)m->close_error=error;m->close_running=0;out->cleanup_error=m->close_error;return error;
}
int ssx3_native_movie_image_close(struct ssx3_native_movie_image_owner *m)
{struct ssx3_native_strm_retirement out={0};return ssx3_native_movie_image_close_continue(m,&out);}
