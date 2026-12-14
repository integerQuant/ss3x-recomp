#include "rendering/scene/camera.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/display/widescreen.h"
#include <string.h>
#include <xmmintrin.h>

void ssx3_renderer_display_modes_initialize(struct ssx3_renderer *r)
{
 /* 1B9AE0: the title supplies one mode and formats this exact description.
  * Packed SDK format words have no place in the native mode object. */
 struct ssx3_native_display_mode *m=&r->owner->world->display_mode;
 *m=(struct ssx3_native_display_mode){.width=640,.height=480,
  .color_format=VK_FORMAT_R8G8B8A8_UNORM,.depth_format=VK_FORMAT_D32_SFLOAT_S8_UINT};
 memcpy(m->description,"640x480x32 fsaa=yes\n",sizeof "640x480x32 fsaa=yes\n");
}
uint32_t ssx3_renderer_frame_width(struct ssx3_renderer *r)
{ return r->owner->display_mode->width; }
uint32_t ssx3_renderer_frame_height(struct ssx3_renderer *r)
{ return r->owner->display_mode->height; }
void ssx3_renderer_set_viewport_limit_mode(struct ssx3_renderer *r,int32_t mode)
{
 struct ssx3_renderer_owner *o=r->owner;
 o->viewport_limit_mode=mode;
 if(mode>=0&&mode<=2)o->viewport_limit_initialized=1;
 switch(mode){
 case 0:o->viewport_factors[0]=0;o->viewport_factors[1]=1;
  o->viewport_factors[2]=1;o->viewport_factors[3]=1;break;
 case 1:o->viewport_factors[0]=0.125f;o->viewport_factors[1]=0.75f;
  o->viewport_factors[2]=1;o->viewport_factors[3]=1;break;
 case 2:o->viewport_factors[0]=0;o->viewport_factors[1]=1;
  o->viewport_factors[2]=0.75f;o->viewport_factors[3]=1;break;
 }
}

/* 1BD260: retain the requested float viewport and derive a separately clipped
 * integer device viewport. Comparison helpers implement FCOMP, including its
 * unordered branches and exception effects, without represented FP flags. */
int ssx3_renderer_set_camera_viewport(struct ssx3_renderer *r,const float rect[4],unsigned relative)
{
 for(unsigned i=0;i<4;i++)r->camera->viewport[i]=rect[i];
 float y=rect[1],height=rect[3];
 struct ssx3_renderer_owner *o=r->owner;
 if(o->viewport_limit_mode>=0&&o->viewport_limit_mode<=2){
  float limit=ssx3_native_original_mul_f32(
   ssx3_native_original_u32_f32(ssx3_renderer_frame_height(r)),o->viewport_factors[0]);
  if(ssx3_native_original_compare_f32(y,limit)==SSX3_NUM_LESS)y=limit;
  limit=ssx3_native_original_mul_f32(
   ssx3_native_original_u32_f32(ssx3_renderer_frame_height(r)),o->viewport_factors[1]);
  if(ssx3_native_original_compare_f32(height,limit)==SSX3_NUM_GREATER)height=limit;
 }
 r->camera->viewport[1]=y;r->camera->viewport[3]=height;
 if(relative){
  r->camera->viewport[0]=ssx3_native_original_add_f32(o->viewport_offset[0],r->camera->viewport[0]);
  r->camera->viewport[1]=ssx3_native_original_sub_f32(r->camera->viewport[1],o->viewport_offset[1]);
 }
 memcpy(r->camera->additional_viewport,r->camera->viewport,4*sizeof(float));
 struct ssx3_camera_state *c=r->camera;
 if(ssx3_native_original_compare_f32(c->additional_viewport[0],0)==SSX3_NUM_LESS){
  c->additional_viewport[2]=ssx3_native_original_add_f32(c->additional_viewport[2],c->additional_viewport[0]);
  r->camera->additional_viewport[0]=0;
 }
 c=r->camera;
 if(ssx3_native_original_compare_f32(c->additional_viewport[1],0)==SSX3_NUM_LESS){
  c->additional_viewport[3]=ssx3_native_original_add_f32(c->additional_viewport[3],c->additional_viewport[1]);
  r->camera->additional_viewport[1]=0;
 }
 c=r->camera;
 float extent=ssx3_native_original_u32_f32(ssx3_renderer_frame_width(r));
 if(ssx3_native_original_compare_f32(c->additional_viewport[0],extent)!=SSX3_NUM_LESS)
  r->camera->additional_viewport[0]=ssx3_native_original_u32_f32(ssx3_renderer_frame_width(r));
 c=r->camera;
 extent=ssx3_native_original_u32_f32(ssx3_renderer_frame_height(r));
 if(ssx3_native_original_compare_f32(c->additional_viewport[1],extent)!=SSX3_NUM_LESS)
  r->camera->additional_viewport[1]=ssx3_native_original_u32_f32(ssx3_renderer_frame_height(r));
 c=r->camera;
 extent=ssx3_native_original_u32_f32(ssx3_renderer_frame_width(r));
 if(ssx3_native_original_sub_compare(extent,c->additional_viewport[0],c->additional_viewport[2])!=SSX3_NUM_GREATER){
  c=r->camera;extent=ssx3_native_original_u32_f32(ssx3_renderer_frame_width(r));
  c->additional_viewport[2]=ssx3_native_original_sub_f32(extent,c->additional_viewport[0]);
 }
 c=r->camera;
 extent=ssx3_native_original_u32_f32(ssx3_renderer_frame_height(r));
 if(ssx3_native_original_sub_compare(extent,c->additional_viewport[1],c->additional_viewport[3])!=SSX3_NUM_GREATER){
  c=r->camera;extent=ssx3_native_original_u32_f32(ssx3_renderer_frame_height(r));
  c->additional_viewport[3]=ssx3_native_original_sub_f32(extent,c->additional_viewport[1]);
 }
 c=r->camera;int32_t viewport[4];
 for(unsigned i=0;i<4;i++)viewport[i]=ssx3_float_to_game_int(c->additional_viewport[i]);
 if(!ssx3_graphics_set_viewport(r->graphics,viewport,0,1))return 0;
 r->matrix_dirty=1;return 1;
}
int ssx3_renderer_frame_viewport(struct ssx3_renderer *r,float width,float height)
{
 float rect[4]={0,0,width,height};
 return ssx3_renderer_set_camera_viewport(r,rect,1);
}
static __m128 matrix_scale(__m128 row,__m128 scale)
{ __asm__ volatile("mulps %1,%0":"+x"(row):"x"(scale));return row; }

/* 1BD7E0 followed by 24998D: orthographic camera mutation, optional border
 * expansion/calibration, then the actual native matrix update. */
void ssx3_renderer_set_orthographic(struct ssx3_renderer *r,float x,float y,
 float width,float height,float near_depth,float far_depth,
 unsigned expand_border,unsigned calibrate)
{
 float border_x=ssx3_native_original_mul_div_f32(width,40,640);
 r->camera->projection=0;r->camera->near_depth=near_depth;r->camera->far_depth=far_depth;
 r->camera->aspect_width=4;r->camera->aspect_height=3;
 r->camera->perspective_default=0;
 r->camera->projection_kind=SSX3_PROJECTION_ORTHOGRAPHIC;
 float border_y=ssx3_native_original_mul_div_f32(height,40,480);
 x=ssx3_native_original_sub_f32(x,expand_border?border_x:0);
 y=ssx3_native_original_sub_f32(y,expand_border?border_y:0);
 border_x=expand_border?ssx3_native_original_add_f32(border_x,border_x):0;
 width=ssx3_native_original_add_f32(border_x,width);
 border_y=expand_border?ssx3_native_original_add_f32(border_y,border_y):0;
 height=ssx3_native_original_add_f32(border_y,height);
 struct ssx3_render_world *world=r->owner->world;
 if(calibrate){
  x=ssx3_native_original_add_f32(world->projection_offset[0],x);
  y=ssx3_native_original_add_f32(world->projection_offset[1],y);
  width=ssx3_native_original_mul_f32(world->projection_scale[0],width);
  height=ssx3_native_original_mul_f32(world->projection_scale[1],height);
 }
 struct ssx3_camera_state *c=r->camera;
 float horizontal=ssx3_native_original_div_mul_f32(width,c->viewport[2],c->viewport[0]);
 float vertical=ssx3_native_original_div_mul_f32(height,c->viewport[3],c->viewport[1]);
 c->vector[0]=ssx3_native_original_sub_f32(x,horizontal);
 r->camera->vector[1]=ssx3_native_original_sub_f32(y,vertical);
 r->camera->vector[2]=width;r->camera->vector[3]=height;
 c=r->camera;
 float top=ssx3_native_original_add_f32(c->vector[3],c->vector[1]);
 float right=ssx3_native_original_add_f32(c->vector[2],c->vector[0]);
 /* 1BD939..1BD95E passes the upper Y bound before the lower bound to
  * 24998D. This produces the original top-down orthographic projection. */
 ssx3_native_original_orthographic(c->first_transform,c->vector[0],right,top,c->vector[1],near_depth,far_depth);
 if(world->depth_mode==2){
  c=r->camera;
  float inverse=ssx3_native_original_div_f32(1,c->first_transform[14]);
  inverse=ssx3_native_original_load_store_f32(inverse);
  __m128 scale=_mm_set1_ps(inverse);
  for(unsigned i=0;i<4;i++)_mm_storeu_ps(c->first_transform+i*4,matrix_scale(_mm_loadu_ps(c->first_transform+i*4),scale));
 }
 ssx3_renderer_set_first_projection(r,r->camera->first_transform,r->camera->projection_kind,r->camera->aspect_width,r->camera->aspect_height,r->camera->perspective_default);
 r->matrix_dirty=1;
}

/* 1BD600: retain the original border/aspect correction and per-viewport
 * adjustment before generating the real native projection and shader rows. */
int ssx3_renderer_set_perspective(struct ssx3_renderer *r,float fov,float near_depth,float far_depth)
{
 struct ssx3_renderer_owner *owner=r->owner;
 struct ssx3_render_world *world=owner->world;
 if(owner->projection_mode==2)fov=ssx3_native_original_mul_f32(fov,1.5f);
 uint32_t bordered_width=ssx3_renderer_frame_width(r)-80u;
 float border=ssx3_native_original_u32_f32(bordered_width);
 float full=ssx3_native_original_u32_f32(ssx3_renderer_frame_width(r));
 float fraction=ssx3_native_original_div_f32(border,full);
 float near_limit=world->perspective_min_near;
 if(ssx3_native_original_compare_f32(near_depth,world->perspective_min_near)!=SSX3_NUM_LESS)
  near_limit=near_depth;
 r->camera->raw_field_of_view=fov;
 fov=ssx3_native_original_mul_f32(world->perspective_fov_scale,fov);
 fov=ssx3_native_original_mul_f32(fraction,fov);
 struct ssx3_camera_state *camera=r->camera;
 float aspect=ssx3_native_original_div_f32(camera->viewport[2],camera->viewport[3]);
 if(owner->viewport_limit_mode>=0&&owner->viewport_limit_mode<=2){
  fraction=ssx3_native_original_div_f32(1.0f,fraction);
  double amount=ssx3_native_pc24_sub_extended(owner->viewport_factors[3],0.75f);
  amount=ssx3_native_pc24_mul_extended(amount,4.0f);
  double inverse=ssx3_native_pc24_sub_extended(1.0f,fraction);
  amount=ssx3_native_pc24_mul_registers(amount,inverse);
  amount=ssx3_native_pc24_add_memory_extended(amount,fraction);
  fov=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(amount,fov));
  aspect=ssx3_native_original_div_mul_f32(1.0f,owner->viewport_factors[2],aspect);
 }
 struct ssx3_graphics *graphics=r->graphics;
 camera->aspect_width=4;camera->aspect_height=3;
 camera->perspective_base_aspect=aspect;
 camera->perspective_default=graphics&&graphics->color_target&&graphics->color_target==r->default_color_target&&graphics->default_width&&graphics->default_height;
 camera->perspective_depth_mode=world->depth_mode;
 if(camera->perspective_default&&
    (uint64_t)graphics->default_width*3u!=(uint64_t)graphics->default_height*4u){
  float scale=ssx3_widescreen_scale(graphics->default_width,graphics->default_height);
  aspect=ssx3_native_original_div_f32(aspect,scale);
  camera->aspect_width=graphics->default_width;camera->aspect_height=graphics->default_height;
 }
 camera->projection=fov;r->camera->near_depth=near_limit;r->camera->far_depth=far_depth;
 for(unsigned i=0;i<4;i++)r->camera->vector[i]=0.0f;
 if(!ssx3_native_original_perspective(r->camera->first_transform,fov,aspect,near_limit,far_depth))return 0;
 camera->projection_kind=SSX3_PROJECTION_PERSPECTIVE;
 if(world->depth_mode==2){
  camera=r->camera;
  float inverse=ssx3_native_original_div_f32(1.0f,camera->first_transform[14]);
  inverse=ssx3_native_original_load_store_f32(inverse);
  __m128 scale=_mm_set1_ps(inverse);
  for(unsigned i=0;i<4;i++)_mm_storeu_ps(camera->first_transform+4*i,
   matrix_scale(_mm_loadu_ps(camera->first_transform+4*i),scale));
 }
 ssx3_renderer_set_first_projection(r,r->camera->first_transform,r->camera->projection_kind,r->camera->aspect_width,r->camera->aspect_height,r->camera->perspective_default);
 r->matrix_dirty=1;
 return 1;
}
int ssx3_renderer_set_full_frame_orthographic(struct ssx3_renderer *r)
{
 if(!r||!r->camera||(r->camera->projection_kind!=SSX3_PROJECTION_ORTHOGRAPHIC&&r->camera->projection_kind!=SSX3_PROJECTION_ORTHOGRAPHIC_FRAME))return 0;
 r->camera->projection_kind=SSX3_PROJECTION_ORTHOGRAPHIC_FRAME;
 ssx3_renderer_set_first_projection(r,r->camera->first_transform,r->camera->projection_kind,r->camera->aspect_width,r->camera->aspect_height,r->camera->perspective_default);
 r->matrix_dirty=1;return 1;
}
int ssx3_renderer_refresh_default_perspectives(struct ssx3_renderer *r)
{
 if(!r||!r->owner||!r->graphics||!r->graphics->default_width||!r->graphics->default_height)return 0;
 uint32_t width=r->graphics->default_width,height=r->graphics->default_height;
 float matrices[4][16];unsigned changed[4]={0};
 for(unsigned i=0;i<4;i++){
  const struct ssx3_camera_state *camera=&r->owner->cameras[i];
  if(!camera->perspective_default||((uint64_t)camera->aspect_width*height==(uint64_t)width*camera->aspect_height))continue;
  float aspect=camera->perspective_base_aspect;
  if((uint64_t)width*3u!=(uint64_t)height*4u)aspect=ssx3_native_original_div_f32(aspect,ssx3_widescreen_scale(width,height));
  if(!ssx3_native_original_perspective(matrices[i],camera->projection,aspect,camera->near_depth,camera->far_depth))return 0;
  if(camera->perspective_depth_mode==2){
   float inverse=ssx3_native_original_load_store_f32(ssx3_native_original_div_f32(1.0f,matrices[i][14]));
   __m128 scale=_mm_set1_ps(inverse);
   for(unsigned row=0;row<4;row++)_mm_storeu_ps(matrices[i]+4*row,matrix_scale(_mm_loadu_ps(matrices[i]+4*row),scale));
  }
  changed[i]=1;
 }
 for(unsigned i=0;i<4;i++)if(changed[i]){
  struct ssx3_camera_state *camera=&r->owner->cameras[i];
  memcpy(camera->first_transform,matrices[i],sizeof camera->first_transform);
  camera->aspect_width=width;camera->aspect_height=height;
  if(r->camera==camera)ssx3_renderer_set_first_projection(r,camera->first_transform,camera->projection_kind,camera->aspect_width,camera->aspect_height,camera->perspective_default);
  r->matrix_dirty=1;
 }
 return 1;
}
