#include "frontend/ui/sprite.h"
#include "frontend/ui/screen.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "rendering/commands/strip_producer.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/display/widescreen.h"
#include <math.h>
#include <string.h>
static void sprite_draw(struct ssx3_ui_object *,struct ssx3_renderer *,struct ssx3_command_banks *,float,float);
static void sprite_destroy(struct ssx3_ui_object *object){ssx3_ui_object_destroy_base(object);}
static void sprite_extent(const struct ssx3_ui_object *object,float out[3])
{/* Inherited B9D70: copy the actual source-order parameter cells. */
 out[0]=object->parameters[0];out[1]=object->parameters[1];out[2]=object->parameters[2];
}
static const struct ssx3_ui_node_ops sprite_ops={.draw=sprite_draw,.destroy=sprite_destroy,.extent=sprite_extent};
static uint16_t u16(const unsigned char *p)
{return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static uint32_t u32(const unsigned char *p)
{return (uint32_t)u16(p)|(uint32_t)u16(p+2)<<16;}
void ssx3_ui_sprite_construct(struct ssx3_ui_sprite *sprite,const float initial[3])
{
 ssx3_ui_object_construct(&sprite->object,initial);
 /* B9C20 clears the low nibble. High bits remain unrepresented until
  * their complete consumer set has been authenticated. */
 sprite->rendering_flags=0;sprite->texture=NULL;sprite->fallback_texture_selector=-1;
 sprite->object.node_ops=&sprite_ops;
}
/* 1AEAF0: selection is re-resolved against the live UI texture owner. */
void ssx3_ui_sprite_set_texture(struct ssx3_ui_sprite *sprite,const struct ssx3_ui_textures *textures,uint32_t identifier)
{
 sprite->texture=NULL;
 for(size_t i=0;i<textures->element_count;i++)if(textures->elements[i].identifier==identifier){
  sprite->texture=&textures->elements[i];break;
 }
}
/* 1AEA00/1AEA20 copy the two raw values without an FP operation. */
void ssx3_ui_sprite_set_percent(struct ssx3_ui_sprite *sprite,float horizontal,float vertical)
{
 memcpy(&sprite->horizontal_percent,&horizontal,sizeof horizontal);
 memcpy(&sprite->vertical_percent,&vertical,sizeof vertical);
}
void ssx3_ui_sprite_load(struct ssx3_ui_sprite *sprite,const void *data,
 const struct ssx3_ui_node_definition *definition,const struct ssx3_ui_textures *textures)
{
 const unsigned char *record=data;
 ssx3_ui_object_load_mesh_header(&sprite->object,definition->identifier,definition->source_flags,definition);
 unsigned flags=u32(record+0x20);
 sprite->rendering_flags=(unsigned char)((sprite->rendering_flags&~2u)|((flags>>1)&2u));
 sprite->rendering_flags=(unsigned char)((sprite->rendering_flags&~12u)|((flags<<2)&12u));
 ssx3_ui_sprite_set_texture(sprite,textures,u32(record+0x24));
 sprite->vertical_percent=ssx3_native_original_div_f32(ssx3_native_original_i32_f32((int32_t)u16(record+0x2a)),100.0f);
 sprite->horizontal_percent=ssx3_native_original_div_f32(ssx3_native_original_i32_f32((int32_t)u16(record+0x28)),100.0f);
}
/* 1AE730 snapshots only its left operand. The right operand remains live
 * between stores, including when it aliases the destination. */
void ssx3_ui_sprite_matrix_multiply(float destination[9],const float right[9])
{
 float left[9];
 memcpy(left,destination,sizeof left);
 for(unsigned column=0;column<3;column++){
  for(unsigned row=0;row<3;row++){
   float a[3],b[3];
   for(unsigned i=0;i<3;i++){
    memcpy(&a[i],&left[column+3*i],sizeof(float));
    memcpy(&b[i],&right[row*3+i],sizeof(float));
   }
   destination[column+row*3]=ssx3_native_original_dot3_zyx(a,b);
  }
 }
}
/* 1AE870: the six intermediate products are stored to F32 before the
 * output operations. Axis values are reloaded as the original writes the
 * matrix, so an admitted aliased axis observes those writes. */
int ssx3_ui_sprite_axis_rotation(float destination[9],const float axis[3],float angle)
{
 float cosine,sine;
 if(!ssx3_native_original_sincos_f32(angle,&cosine,&sine))return 0;
 float inverse=ssx3_native_original_sub_f32(1.0f,cosine);
 float tx=ssx3_native_original_mul_f32(inverse,axis[0]);
 float ty=ssx3_native_original_mul_f32(inverse,axis[1]);
 float tz=ssx3_native_original_mul_f32(inverse,axis[2]);
 float sx=ssx3_native_original_mul_f32(sine,axis[0]);
 float sy=ssx3_native_original_mul_f32(sine,axis[1]);
 float sz=ssx3_native_original_mul_f32(sine,axis[2]);
 destination[0]=ssx3_native_original_mul_add_f32(tx,axis[0],cosine);
 destination[3]=ssx3_native_original_mul_add_f32(tx,axis[1],sz);
 destination[6]=ssx3_native_original_mul_sub_f32(tx,axis[2],sy);
 destination[1]=ssx3_native_original_mul_sub_f32(ty,axis[0],sz);
 destination[4]=ssx3_native_original_mul_add_f32(ty,axis[1],cosine);
 destination[7]=ssx3_native_original_mul_add_f32(ty,axis[2],sx);
 destination[2]=ssx3_native_original_mul_add_f32(tz,axis[0],sy);
 destination[5]=ssx3_native_original_mul_sub_f32(tz,axis[1],sx);
 destination[8]=ssx3_native_original_mul_add_f32(tz,axis[2],cosine);
 return 1;
}
/* 1AE980's caller supplies distinct stack-owned input, matrix and output.
 * Results are computed in x/y/z order; its fourth component is copied raw. */
void ssx3_ui_sprite_transform(float destination[4],const float matrix[9],const float input[4])
{
 float first[3],vector[3],result[3];
 memcpy(vector,input,sizeof vector);
 for(unsigned row=0;row<3;row++){
  for(unsigned column=0;column<3;column++)
   memcpy(&first[column],&matrix[row+column*3],sizeof(float));
  result[row]=ssx3_native_original_dot3_zyx(first,vector);
 }
 memcpy(destination,result,sizeof result);
 memcpy(&destination[3],&input[3],sizeof(float));
}
/* 1AC0B0 applies the vertical anchor before the horizontal anchor. */
void ssx3_ui_sprite_anchor(float position[3],const float size[3],uint32_t object_flags)
{
 unsigned anchor=(object_flags>>13)&63u;
 if(!(anchor&1u)){
  if(anchor&4u)position[1]=ssx3_native_original_sub_f32(position[1],size[1]);
  else position[1]=ssx3_native_original_sub_product(position[1],size[1],0.5f);
 }
 if(!(anchor&8u)){
  if(anchor&32u)position[0]=ssx3_native_original_sub_f32(position[0],size[0]);
  else position[0]=ssx3_native_original_sub_product(position[0],size[0],0.5f);
 }
}
/* 1AE950: construct the axis matrix, then compose it into the live matrix. */
int ssx3_ui_sprite_rotate(float matrix[9],const float axis[3],float angle)
{
 float rotation[9];
 if(!ssx3_ui_sprite_axis_rotation(rotation,axis,angle))return 0;
 ssx3_ui_sprite_matrix_multiply(matrix,rotation);
 return 1;
}
/* 1AEB20's texture selection and UV permutations. 1CFBA0 does not read UVs
 * when texture selector is negative; zeros initialize unused native locals. */
int ssx3_ui_sprite_texture_coordinates(const struct ssx3_ui_sprite *sprite,
 int16_t *selector,float uv[4][2])
{
 int32_t raw;
 if(sprite->texture){
  const struct ssx3_ui_texture_element *e=sprite->texture;
  raw=e->texture_selector;
  static const unsigned indices[4][2]={{1,0},{2,0},{1,3},{2,3}};
  for(unsigned i=0;i<4;i++)for(unsigned j=0;j<2;j++)
   memcpy(&uv[i][j],&e->coordinate[indices[i][j]],sizeof(float));
 }else if(sprite->fallback_texture_selector>0){
  raw=sprite->fallback_texture_selector;
  uv[0][0]=0.0f;uv[0][1]=0.0f;uv[1][0]=1.0f;uv[1][1]=0.0f;
  uv[2][0]=0.0f;uv[2][1]=1.0f;uv[3][0]=1.0f;uv[3][1]=1.0f;
 }else{
  raw=-1;memset(uv,0,4*2*sizeof(float));
 }
 uint16_t low=(uint16_t)(uint32_t)raw;memcpy(selector,&low,sizeof low);
 if(sprite->rendering_flags&2u){
  for(unsigned i=0;i<2;i++)for(unsigned component=0;component<2;component++){
   float temporary;memcpy(&temporary,&uv[i*2][component],sizeof temporary);
   memcpy(&uv[i*2][component],&uv[i*2+1][component],sizeof temporary);
   memcpy(&uv[i*2+1][component],&temporary,sizeof temporary);
  }
 }
 for(unsigned n=(sprite->rendering_flags>>2)&3u;n;n--){
  float temporary[2];memcpy(temporary,uv[0],sizeof temporary);
  memcpy(uv[0],uv[2],sizeof temporary);memcpy(uv[2],uv[3],sizeof temporary);
  memcpy(uv[3],uv[1],sizeof temporary);memcpy(uv[1],temporary,sizeof temporary);
 }
 return 1;
}
/* 1AF1EB converts A, R, G, B in that order, retaining the PC24 product
 * through the real integer conversion. */
void ssx3_ui_sprite_colors(const struct ssx3_ui_sprite *sprite,int32_t rgba[4])
{
 uint32_t bits=ssx3_native_original_ui_color_128(sprite->object.color[0]);
 memcpy(&rgba[3],&bits,sizeof bits);
 for(unsigned i=1;i<4;i++){
  bits=ssx3_native_original_ui_color_128(sprite->object.color[i]);
  memcpy(&rgba[i-1],&bits,sizeof bits);
 }
}
/* 1AED8E–1AEE9E: identity, then X/Y/Z axis rotations for each nonzero or
 * unordered angle. The original performs a quiet comparison with zero. */
int ssx3_ui_sprite_rotation_matrix(float matrix[9],const struct ssx3_ui_sprite *sprite)
{
 static const float identity[9]={1.0f,0.0f,0.0f,0.0f,1.0f,0.0f,0.0f,0.0f,1.0f};
 static const float axes[3][3]={{1.0f,0.0f,0.0f},{0.0f,1.0f,0.0f},{0.0f,0.0f,1.0f}};
 memcpy(matrix,identity,sizeof identity);
 for(unsigned i=0;i<3;i++){
  float angle;memcpy(&angle,&sprite->object.rotation[i],sizeof angle);
  if(!ssx3_native_float_equal(angle,0.0f)&&!ssx3_ui_sprite_rotate(matrix,axes[i],angle))return 0;
 }
 return 1;
}
/* 1AED21–1AF1EB. The owning UI actor admits sprite and output lifetime;
 * all four corners are transformed before the four native SSE additions. */
int ssx3_ui_sprite_positions(const struct ssx3_ui_sprite *sprite,float parent_x,float parent_y,
 float positions[4][4])
{
 float position[3],scale[3],size[3],matrix[9];
 memcpy(position,sprite->object.position,sizeof position);
 memcpy(scale,sprite->object.scale,sizeof scale);
 memcpy(size,sprite->object.parameters,sizeof size);
 size[0]=ssx3_native_original_mul_f32(size[0],scale[0]);
 size[1]=ssx3_native_original_mul_f32(size[1],scale[1]);
 ssx3_ui_sprite_anchor(position,size,sprite->object.flags);
 position[0]=ssx3_native_original_add_f32(position[0],parent_x);
 position[1]=ssx3_native_original_add_f32(position[1],parent_y);
 if(!ssx3_ui_sprite_rotation_matrix(matrix,sprite))return 0;
 float y0=ssx3_native_original_sub_f32(position[1],sprite->object.position[1]);
 float x0=ssx3_native_original_sub_f32(position[0],sprite->object.position[0]);
 float end_y=ssx3_native_original_add_f32(size[1],position[1]);
 float end_x=ssx3_native_original_add_f32(size[0],position[0]);
 float y1=ssx3_native_original_sub_f32(end_y,sprite->object.position[1]);
 float x1=ssx3_native_original_sub_f32(end_x,sprite->object.position[0]);
 float corners[4][4]={{x0,y0,0.0f,1.0f},{x1,y0,0.0f,1.0f},
                      {x0,y1,0.0f,1.0f},{x1,y1,0.0f,1.0f}};
 for(unsigned i=0;i<4;i++)ssx3_ui_sprite_transform(positions[i],matrix,corners[i]);
 for(unsigned i=0;i<4;i++){
  float translation[4];
  memcpy(translation,sprite->object.position,3*sizeof(float));translation[3]=0.0f;
  ssx3_native_sse_add4(positions[i],positions[i],translation);
 }
 return 1;
}
void ssx3_ui_sprite_fit_snow(const struct ssx3_ui_sprite *sprite,float margin,float positions[4][4])
{
 const struct ssx3_ui_object *o=&sprite->object;
 if(margin<=0.0f||!o->screen||o->screen->asset_id!=UINT32_C(0x056d8bbd))return;
 float width=o->parameters[0]*o->scale[0],height=o->parameters[1]*o->scale[1];
 float radius=0.5f*sqrtf(width*width+height*height);
 float offset=(o->position[0]-320.0f)*(margin+radius)/320.0f;
 for(unsigned i=0;i<4;i++)positions[i][0]+=offset;
}
/* 1AEB20: the original actor owns the renderer state and texture elements
 * throughout this operation. The native strip producer owns its queued data. */
static void sprite_draw(struct ssx3_ui_object *object,struct ssx3_renderer *renderer,
 struct ssx3_command_banks *banks,float parent_x,float parent_y)
{
 struct ssx3_ui_sprite *sprite=(struct ssx3_ui_sprite *)object;
 float uv[4][2],positions[4][4];int16_t selector;int32_t color[4];
 if(!ssx3_ui_sprite_texture_coordinates(sprite,&selector,uv)){
  ssx3_renderer_native_fail(renderer);return;
 }
 renderer->current_draw_state->texture_id[0]=selector;
 if(!ssx3_ui_sprite_positions(sprite,parent_x,parent_y,positions)){
  ssx3_renderer_native_fail(renderer);return;
 }
 if(renderer->graphics&&renderer->graphics->color_target==renderer->default_color_target){
  float margin=ssx3_widescreen_margin(renderer->graphics->default_width,renderer->graphics->default_height);
  ssx3_ui_sprite_fit_snow(sprite,margin,positions);
  unsigned corners=0;int full=margin>0.0f;
  for(unsigned i=0;i<4&&full;i++){float x=positions[i][0],y=positions[i][1];
   if((x!=0.0f&&x!=640.0f)||(y!=0.0f&&y!=480.0f))full=0;
   else corners|=1u<<((x==640.0f?1u:0u)|(y==480.0f?2u:0u));}
  if(full&&corners==15u){float left=-margin,right=640.0f+margin,top=0.0f,bottom=480.0f;
   if(renderer->camera&&renderer->camera->projection==0.0f&&renderer->camera->vector[2]>0.0f){
    margin*=renderer->camera->vector[2]/640.0f;left=renderer->camera->vector[0]-margin;right=renderer->camera->vector[0]+renderer->camera->vector[2]+margin;
    if(renderer->camera->vector[3]>0.0f){top=renderer->camera->vector[1];bottom=top+renderer->camera->vector[3];}}
   for(unsigned i=0;i<4;i++){positions[i][0]=positions[i][0]==0.0f?left:right;positions[i][1]=positions[i][1]==0.0f?top:bottom;}
  }
 }
 if(object->identifier==UINT32_C(0x0d5d60b4)&&sprite->texture&&
    uv[0][0]==0.001953125f&&uv[1][0]==0.998046875f&&uv[2][0]==uv[0][0]&&uv[3][0]==uv[1][0]&&
    renderer->graphics&&renderer->graphics->color_target==renderer->default_color_target&&
    ssx3_widescreen_margin(renderer->graphics->default_width,renderer->graphics->default_height)>0.0f)
  uv[0][0]=uv[2][0]=0.005859375f;
 ssx3_ui_sprite_colors(sprite,color);
 struct ssx3_native_strip_vertex vertices[4];
 for(unsigned i=0;i<4;i++){
  memcpy(&vertices[i].u,&uv[i][0],sizeof(float));
  memcpy(&vertices[i].v,&uv[i][1],sizeof(float));
  vertices[i].red=color[0];vertices[i].green=color[1];
  vertices[i].blue=color[2];vertices[i].alpha=color[3];
  memcpy(vertices[i].position,positions[i],3*sizeof(float));
 }
 if(!ssx3_renderer_state_scope_available(renderer)){
  ssx3_renderer_native_fail(renderer);return;
 }
 struct ssx3_render_state *next=renderer->current_draw_state+1;
 *next=*renderer->current_draw_state;renderer->current_draw_state=next;
 next->flags|=3u;
 next->sort_mode=(next->sort_mode&UINT32_C(0x03ffffff))|
  ((((object->flags>>8)&31u)+10u)<<26);
 ssx3_native_produce_strip(renderer,banks,4,vertices);
 if(!ssx3_renderer_has_error(renderer)&&renderer->graphics&&renderer->graphics->color_target==renderer->default_color_target){
  int left=object->identifier==UINT32_C(0x055b6514)||object->identifier==UINT32_C(0x0d5d60b4);
  int right=object->identifier==UINT32_C(0x05bc1154)||object->identifier==UINT32_C(0x05dc4a54);
  float margin=ssx3_widescreen_margin(renderer->graphics->default_width,renderer->graphics->default_height);
  if((left||right)&&margin>0.0f&&positions[0][0]==(left?0.0f:383.0f)&&positions[1][0]==(left?256.0f:639.0f)&&
     positions[2][0]==positions[0][0]&&positions[3][0]==positions[1][0]&&positions[0][1]==positions[1][1]&&positions[2][1]==positions[3][1]){
   float edge=left?-margin:640.0f+margin;
   if(renderer->camera&&renderer->camera->projection==0.0f&&renderer->camera->vector[2]>0.0f){
    margin*=renderer->camera->vector[2]/640.0f;
    edge=left?renderer->camera->vector[0]-margin:renderer->camera->vector[0]+renderer->camera->vector[2]+margin;
   }
   struct ssx3_native_strip_vertex extension[4];
   if(left){extension[0]=extension[1]=vertices[0];extension[2]=extension[3]=vertices[2];extension[0].position[0]=extension[2].position[0]=edge;}
   else {extension[0]=extension[1]=vertices[1];extension[2]=extension[3]=vertices[3];extension[1].position[0]=extension[3].position[0]=edge;}
   ssx3_native_produce_strip(renderer,banks,4,extension);
  }
 }
 renderer->current_draw_state--;
}
