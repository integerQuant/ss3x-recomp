#include "frontend/ui/mesh.h"
#include "frontend/menus/menu_layout.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/context.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/display/widescreen.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>
static int32_t line_color(float f)
{uint32_t v=ssx3_native_original_ui_div2_color(f);int32_t result;memcpy(&result,&v,4);return result;}
static void mesh_draw_node(struct ssx3_ui_object *o,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,float x,float y)
{ssx3_ui_mesh_draw((struct ssx3_ui_mesh *)o,r,banks,x,y);}
static void mesh_destroy_node(struct ssx3_ui_object *o)
{ssx3_ui_mesh_close((struct ssx3_ui_mesh *)o);}
static void mesh_extent_node(const struct ssx3_ui_object *o,float out[3])
{ssx3_ui_mesh_extent((const struct ssx3_ui_mesh *)o,out);}
static void mesh_set_extent_node(struct ssx3_ui_object *object,const float value[3])
{ssx3_ui_mesh_set_extent((struct ssx3_ui_mesh *)object,value);}
static void mesh_set_color_node(struct ssx3_ui_object *object,const float color[4])
{ssx3_ui_mesh_set_color((struct ssx3_ui_mesh *)object,color);}
static const struct ssx3_ui_node_ops mesh_node_ops={.draw=mesh_draw_node,.destroy=mesh_destroy_node,.extent=mesh_extent_node,.set_extent=mesh_set_extent_node,.set_color=mesh_set_color_node};
void ssx3_ui_mesh_extent(const struct ssx3_ui_mesh *mesh,float out[3])
{
 if(!mesh->source_positions)return;
 /* 1B0890 initializes from the actual shared zero vector, then scans source
  * X/Y only. Preserve the original +/-1000 seed even for empty or outlying
  * geometry; fmin/fmax would change unordered, tie and exception behavior. */
 out[0]=0.0f;out[1]=0.0f;out[2]=0.0f;
 float min_x=1000.0f,max_x=-1000.0f,min_y=1000.0f,max_y=-1000.0f;
 for(size_t i=0;i<mesh->vertex_count;i++){
  float x=mesh->source_positions[i][0];
  if(ssx3_native_original_compare_f32(x,min_x)==SSX3_NUM_LESS)min_x=x;
  if(ssx3_native_original_compare_f32(x,max_x)==SSX3_NUM_GREATER)max_x=x;
  float y=mesh->source_positions[i][1];
  if(ssx3_native_original_compare_f32(y,min_y)==SSX3_NUM_LESS)min_y=y;
  if(ssx3_native_original_compare_f32(y,max_y)==SSX3_NUM_GREATER)max_y=y;
 }
 out[0]=ssx3_native_original_sub_f32(max_x,min_x);
 out[1]=ssx3_native_original_sub_f32(max_y,min_y);
}
void ssx3_ui_mesh_construct(struct ssx3_ui_mesh *m,const float initial_vector[3])
{
 ssx3_ui_object_construct(&m->object,initial_vector);
 memset(m->guide_offset,0,sizeof m->guide_offset);
 m->source_positions=NULL;m->scaled_positions=NULL;m->colors=NULL;m->uv=NULL;
 m->triangle_indices=NULL;m->lines=NULL;m->vertex_count=0;m->triangle_count=0;m->triangles=0;
 ssx3_ui_mesh_bind_properties(m);m->object.node_ops=&mesh_node_ops;
}
int ssx3_ui_mesh_load(struct ssx3_ui_mesh *m,const void *record,size_t bytes,const float initial_vector[3])
{
 if(!m||!record||!initial_vector||bytes<0x24||m->source_positions||m->colors||m->triangle_indices||m->scaled_positions||m->lines)return 0;
 const unsigned char *p=record;int vertices=(int8_t)p[0x20],triangles=(int8_t)p[0x21];
 if(vertices<0||triangles<0||(size_t)triangles>(bytes-0x24)/3)return 0;
 m->vertex_count=(size_t)vertices;m->triangle_count=(size_t)triangles;m->triangles=p[0x22]&1u;
 if(triangles){m->triangle_indices=malloc((size_t)triangles*3);if(!m->triangle_indices)goto fail;
  memcpy(m->triangle_indices,p+0x24,(size_t)triangles*3);}
 if(vertices){
  m->colors=malloc((size_t)vertices*sizeof *m->colors);if(!m->colors)goto fail;
  m->source_positions=malloc((size_t)vertices*sizeof *m->source_positions);if(!m->source_positions)goto fail;
  m->scaled_positions=malloc((size_t)vertices*sizeof *m->scaled_positions);if(!m->scaled_positions)goto fail;
  for(int i=0;i<vertices;i++)memcpy(m->source_positions[i],initial_vector,3*sizeof(float));
 }
 if(!m->triangles&&vertices){m->lines=malloc((size_t)vertices*sizeof *m->lines);if(!m->lines)goto fail;}
 ssx3_ui_mesh_bind_properties(m);return 1;
fail:
 free(m->triangle_indices);free(m->colors);free(m->source_positions);free(m->scaled_positions);free(m->lines);
 m->triangle_indices=NULL;m->colors=NULL;m->source_positions=NULL;m->scaled_positions=NULL;m->lines=NULL;
 m->vertex_count=m->triangle_count=0;return 0;
}
void ssx3_ui_mesh_close(struct ssx3_ui_mesh *m)
{
 free(m->colors);free(m->source_positions);free(m->scaled_positions);free(m->uv);free(m->lines);free(m->triangle_indices);
 m->colors=NULL;m->source_positions=NULL;m->scaled_positions=NULL;m->uv=NULL;m->lines=NULL;m->triangle_indices=NULL;
 m->vertex_count=m->triangle_count=0;
 ssx3_ui_object_destroy_base(&m->object);
}
static void mesh_property(struct ssx3_ui_property_target *target,uint16_t id,float value)
{
 struct ssx3_ui_mesh *m=(struct ssx3_ui_mesh *)target;
 if(!m->source_positions)return;
 if(id<21){ssx3_ui_object_set_property(target,id,value);return;}
 unsigned field=(unsigned)(id-21u),vertex=field/9u,component=field%9u;
 if(vertex>=m->vertex_count)return;
 if(component<3)m->source_positions[vertex][component]=value;
 else if(component<5)m->uv[vertex][component-3]=value;
 else m->colors[vertex][component-5]=value;
}
static void mesh_set_batch(struct ssx3_ui_property_target *target,const struct ssx3_ui_property_value *values,size_t count)
{
 struct ssx3_ui_mesh *m=(struct ssx3_ui_mesh *)target;if(!m->source_positions)return;
 for(size_t i=0;i<count;i++){
  int id=values[i].property;float value=ssx3_native_original_i32_f32(values[i].value);
  if(id<21){if(id>=0&&id!=3&&id!=4&&id!=5)ssx3_ui_object_set_property(target,(uint16_t)id,value);continue;}
  unsigned index=(unsigned)(id-21),vertex=index/9u,component=index%9u;
  if(vertex>=m->vertex_count)continue;
  if(component<3)m->source_positions[vertex][component]=value;
  else if(component>=5)m->colors[vertex][component-5]=value;
 }
}
static int mesh_admit_animation(struct ssx3_ui_property_target *target,const struct ssx3_ui_animation_definition *d)
{return ssx3_ui_mesh_animation_admit((const struct ssx3_ui_mesh *)target,d);}
static const struct ssx3_ui_property_ops mesh_property_ops={.set=mesh_property,.set_batch=mesh_set_batch,.admit=mesh_admit_animation};
void ssx3_ui_mesh_bind_properties(struct ssx3_ui_mesh *m)
{m->object.property_target.ops=&mesh_property_ops;}
int ssx3_ui_mesh_admit(const struct ssx3_ui_mesh *m)
{
 if(!m||m->vertex_count>INT32_MAX||m->triangle_count>INT32_MAX ||
    (m->vertex_count&&(!m->source_positions||!m->scaled_positions||!m->colors)) ||
    (!m->triangles&&m->vertex_count&&!m->lines))return 0;
 if(m->triangles){struct ssx3_ui_geometry g={.triangle_indices=m->triangle_indices,
   .triangle_count=m->triangle_count,.position=(const float (*)[3])m->scaled_positions,
   .color=m->colors,.vertex_count=m->vertex_count};return ssx3_ui_geometry_admit(&g);}
 return 1;
}
int ssx3_ui_mesh_animation_admit(const struct ssx3_ui_mesh *m,
 const struct ssx3_ui_animation_definition *d)
{
 if(!m||!d)return 0;
 for(size_t i=0;i<d->count;i++){
  unsigned id=d->curves[i].property;
  if(id>=21){unsigned slot=id-21u,vertex=slot/9u,field=slot%9u;
   if(vertex<m->vertex_count && field>=3&&field<5&&!m->uv)return 0;
  }
 }
 return 1;
}
void ssx3_ui_mesh_draw(struct ssx3_ui_mesh *m,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,float parent_x,float parent_y)
{
 /* Source first declines when its source position backing is absent. */
 if(!m->source_positions)return;
 for(size_t i=0;i<m->vertex_count;i++){
  /* The original copies all three words before the two x87 stores. */
  memcpy(m->scaled_positions[i],m->source_positions[i],sizeof m->scaled_positions[i]);
  if(m->vertex_count==4)for(unsigned axis=0;axis<2;axis++)
   if(m->guide_offset[i][axis])m->scaled_positions[i][axis]+=m->guide_offset[i][axis];
  m->scaled_positions[i][0]=ssx3_native_original_mul_f32(m->object.scale[0],m->scaled_positions[i][0]);
  m->scaled_positions[i][1]=ssx3_native_original_mul_f32(m->scaled_positions[i][1],m->object.scale[1]);
 }
 uint32_t screen=m->object.screen?m->object.screen->asset_id:0;
 int reader=screen==SSX3_FE_MESSAGE_VIEW,popup=screen==0x007767c0;
 if(reader&&m->object.parent&&m->object.parent->identifier==0x00376566){
  float edge=ssx3_fe_message_edge(ssx3_fe_menu_margin(r));
  if(edge>0.0f)for(size_t i=0;i<m->vertex_count;i++)
   m->scaled_positions[i][0]+=m->source_positions[i][0]<0.0f?-edge:edge;
 }
 if(m->triangles&&m->vertex_count==4&&m->triangle_count==2&&m->triangle_indices&&m->colors&&
    (m->object.identifier==UINT32_C(0x00ab3c45)||m->object.identifier==UINT32_C(0x007df0a5))&&
    r->graphics&&r->graphics->color_target==r->default_color_target){
  float margin=ssx3_widescreen_margin(r->graphics->default_width,r->graphics->default_height);
  float ox=parent_x+m->object.position[0],oy=parent_y+m->object.position[1];
  float x0=m->scaled_positions[0][0]+ox,x1=m->scaled_positions[1][0]+ox;
  float y0=m->scaled_positions[0][1]+oy,y1=m->scaled_positions[2][1]+oy;
  static const uint8_t triangles[6]={1,0,3,2,1,3};
  int spans=x0>=-9.0f&&x0<=1.0f&&x1>=641.0f&&x1<=652.0f;
  int vertical=spans&&!memcmp(m->colors[0],m->colors[1],sizeof m->colors[0])&&
                     !memcmp(m->colors[2],m->colors[3],sizeof m->colors[0]);
  int horizontal=m->object.identifier==UINT32_C(0x007df0a5)&&y0<=0.0f&&y1>=480.0f&&
    (spans||(x0==-9.0f&&x1==512.0f)||(x0==411.0f&&x1==682.0f))&&
    !memcmp(m->colors[0],m->colors[3],sizeof m->colors[0])&&
    !memcmp(m->colors[1],m->colors[2],sizeof m->colors[0]);
  if(margin>0.0f&&(vertical||horizontal)&&y1>y0&&
     m->scaled_positions[2][0]+ox==x1&&m->scaled_positions[3][0]+ox==x0&&
     m->scaled_positions[1][1]+oy==y0&&m->scaled_positions[3][1]+oy==y1&&
     !memcmp(m->triangle_indices,triangles,sizeof triangles)){
   float left=-margin,right=640.0f+margin;
   if(r->camera&&r->camera->projection==0.0f&&r->camera->vector[2]>0.0f){
    margin*=r->camera->vector[2]/640.0f;left=r->camera->vector[0]-margin;right=r->camera->vector[0]+r->camera->vector[2]+margin;}
   if(vertical||(x0<=1.0f&&left<x0))m->scaled_positions[0][0]=m->scaled_positions[3][0]=left-ox;
   if(vertical||(x1>=640.0f&&right>x1))m->scaled_positions[1][0]=m->scaled_positions[2][0]=right-ox;
  }
 }
 if(m->triangles&&(m->object.identifier==0x0af98a67||(popup&&m->object.identifier==0x05cbab62))&&m->vertex_count==25&&m->triangle_count==32&&m->triangle_indices&&m->colors&&r->graphics&&r->graphics->color_target==r->default_color_target){
  float margin=ssx3_widescreen_margin(r->graphics->default_width,r->graphics->default_height);
  float ox=parent_x+m->object.position[0],oy=parent_y+m->object.position[1];int full=margin>0.0f;
  for(unsigned i=0;i<25&&full;i++){
   float x=m->scaled_positions[i][0]+ox,y=m->scaled_positions[i][1]+oy;
   if((i%5==0&&x!=0.0f)||(i%5==4&&x!=640.0f)||(i<5&&y!=0.0f)||(i>=20&&y!=480.0f)||
      !(x>=0.0f&&x<=640.0f&&y>=0.0f&&y<=480.0f)||
      (i%5&&x<=m->scaled_positions[i-1][0]+ox)||(i>=5&&y<=m->scaled_positions[i-5][1]+oy))full=0;
  }
  for(unsigned y=0;y<4&&full;y++)for(unsigned x=0;x<4&&full;x++){
   unsigned v=y*5+x,t=(y*4+x)*6;const uint8_t *p=m->triangle_indices+t;
   if(p[0]!=v||p[1]!=v+5||p[2]!=v+1||p[3]!=v+1||p[4]!=v+6||p[5]!=v+5)full=0;
  }
  if(full){
   float left=-margin,right=640.0f+margin,top=0.0f,bottom=480.0f;
   if(r->camera&&r->camera->projection==0.0f&&r->camera->vector[2]>0.0f){
    margin*=r->camera->vector[2]/640.0f;left=r->camera->vector[0]-margin;right=r->camera->vector[0]+r->camera->vector[2]+margin;
    if(r->camera->vector[3]>0.0f){top=r->camera->vector[1];bottom=top+r->camera->vector[3];}
   }
   for(unsigned i=0;i<25;i++){
    float u=(m->scaled_positions[i][0]+ox)/640.0f,v=(m->scaled_positions[i][1]+oy)/480.0f;
    m->scaled_positions[i][0]=left+(right-left)*u-ox;
    m->scaled_positions[i][1]=top+(bottom-top)*v-oy;
   }
  }
 }
 if(m->triangles&&m->vertex_count==4&&m->colors&&r->graphics&&r->graphics->color_target==r->default_color_target){
  float margin=ssx3_widescreen_margin(r->graphics->default_width,r->graphics->default_height);
  if(margin>0.0f&&r->camera&&r->camera->projection==0.0f&&r->camera->vector[2]>0.0f)
   margin*=r->camera->vector[2]/640.0f;
  float ox=parent_x+m->object.position[0],oy=parent_y+m->object.position[1];
  int shade=m->object.identifier==0x0885e124&&m->triangle_count==2;
  float source_right=640.0f;
  int pda=0;
  if(m->object.identifier==UINT32_C(0x07ac4687)){
   unsigned wide_corners=0;
   float candidate=m->scaled_positions[1][0]+ox;
   for(unsigned i=0;i<4;i++){float x=m->scaled_positions[i][0]+ox,y=m->scaled_positions[i][1]+oy;
    if((x==0.0f||x==candidate)&&(y==0.0f||y==480.0f))wide_corners|=1u<<((x==candidate?1u:0u)|(y==480.0f?2u:0u));}
   if(candidate>=760.0f&&candidate<=1150.0f&&wide_corners==15u){source_right=candidate;pda=1;}
  }
  float shade_top=shade&&screen==SSX3_OV_REPLAY?3.0f:0.0f;
  unsigned corners=0;int full=margin>0.0f;
  for(unsigned i=0;i<4&&full;i++){
   float x=m->scaled_positions[i][0]+ox,y=m->scaled_positions[i][1]+oy-shade_top;
   if(shade){
    if(x>=-2.0f&&x<=2.0f)x=0.0f;
    if(x>=638.0f&&x<=642.0f)x=640.0f;
    if(y>=-2.0f&&y<=2.0f)y=0.0f;
    if(y>=478.0f&&y<=482.0f)y=480.0f;
   }
   if((x!=0.0f&&x!=source_right)||(y!=0.0f&&y!=480.0f))full=0;
   else corners|=1u<<((x==source_right?1u:0u)|(y==480.0f?2u:0u));
  }
  if(full&&corners==15u){
   float left=-margin,right=640.0f+margin,top=0.0f,bottom=480.0f;
   if(r->camera&&r->camera->projection==0.0f&&r->camera->vector[2]>0.0f){
    left=r->camera->vector[0]-margin;right=r->camera->vector[0]+r->camera->vector[2]+margin;
    if(r->camera->vector[3]>0.0f){top=r->camera->vector[1];bottom=r->camera->vector[1]+r->camera->vector[3];}
   }
   for(unsigned i=0;i<4;i++){
    m->scaled_positions[i][0]=(m->scaled_positions[i][0]+ox<=2.0f?left:pda?source_right:right)-ox;
    m->scaled_positions[i][1]=(m->scaled_positions[i][1]+oy-shade_top<=2.0f?top:bottom)-oy;
   }
  }
 }
 if(m->triangles&&m->colors&&m->triangle_indices&&r->graphics&&r->graphics->color_target==r->default_color_target&&
    (m->object.identifier==UINT32_C(0x00ab3c45)||m->object.identifier==UINT32_C(0x007df0a5)||
     m->object.identifier==UINT32_C(0x01702662))){
  static const uint8_t footer[]={1,0,5,3,2,1,4,3,1,4,1,5};
  int help=m->object.identifier==UINT32_C(0x01702662)&&m->vertex_count==6&&m->triangle_count==4&&
   !memcmp(m->triangle_indices,footer,sizeof footer);
  if(help&&m->scaled_positions[3][1]==94.0f&&m->scaled_positions[4][1]==94.0f){
   m->scaled_positions[3][1]=m->scaled_positions[4][1]=78.0f;
  }
  float margin=ssx3_widescreen_margin(r->graphics->default_width,r->graphics->default_height);
  if(margin>0.0f){
   float left=-margin,right=640.0f+margin;
   if(r->camera&&r->camera->projection==0.0f&&r->camera->vector[2]>0.0f){
    margin*=r->camera->vector[2]/640.0f;
    left=r->camera->vector[0]-margin;right=r->camera->vector[0]+r->camera->vector[2]+margin;
   }
   float ox=parent_x+m->object.position[0],oy=parent_y+m->object.position[1];
   float (*v)[3]=m->scaled_positions;
   if(m->vertex_count==4&&m->triangle_count==2&&right>v[1][0]+ox&&
      ((m->object.identifier==UINT32_C(0x00ab3c45)&&v[0][0]+ox==361.0f&&v[1][0]+ox==641.0f&&
        v[0][1]+oy==0.0f&&v[2][1]+oy==480.0f)||
       (m->object.identifier==UINT32_C(0x007df0a5)&&v[0][0]==460.0f&&v[1][0]==661.0f&&
        v[0][1]==-270.0f&&v[2][1]==229.0f&&ox>=-24.0f&&ox<=0.0f))&&
      v[2][0]==v[1][0]&&v[3][0]==v[0][0]&&v[1][1]==v[0][1]&&v[3][1]==v[2][1]){
    float extension=margin<108.0f?margin:108.0f;
    v[0][0]=v[3][0]=v[0][0]+extension*0.46f;
    v[1][0]=v[2][0]=right-ox+extension*1.5f;
   }
   if(help&&ox<=0.0f&&ox>=-64.0f&&left<ox&&
      v[0][0]==0.0f&&v[1][0]==26.0f&&v[5][0]==0.0f&&v[2][0]==513.0f&&v[3][0]==444.0f&&v[4][0]==57.0f){
    v[0][0]=v[5][0]=left-ox;v[1][0]=left-ox+26.0f;
    float extra=0.36f*(margin>108.0f?108.0f:margin);
    v[2][0]+=extra;v[3][0]+=extra;
   }
  }
 }
 struct ssx3_render_state *state=r->current_draw_state;
 uint32_t priority=((m->object.flags>>8)&31u)+10u;
 state->sort_mode=(state->sort_mode&UINT32_C(0x03ffffff))|(priority<<26);
 state->texture_id[0]=-1;
 if(m->triangles){
  float offset[3];
  offset[1]=ssx3_native_original_add_f32(parent_y,m->object.position[1]);
  offset[0]=ssx3_native_original_add_f32(parent_x,m->object.position[0]);offset[2]=0.0f;
  struct ssx3_ui_geometry g={m->triangle_indices,m->triangle_count,
   (const float (*)[3])m->scaled_positions,NULL,m->colors,m->vertex_count};
  ssx3_ui_geometry_draw(r,banks,&g,offset);
  return;
 }
 if(!m->lines)return;
 for(size_t i=0;i<m->vertex_count;i++){
  struct ssx3_native_line_vertex *v=&m->lines[i];
  v->position[0]=ssx3_native_original_ui_add3(m->object.position[0],m->scaled_positions[i][0],parent_x);
  v->position[1]=ssx3_native_original_ui_add3(m->scaled_positions[i][1],m->object.position[1],parent_y);
  memcpy(&v->position[2],&m->scaled_positions[i][2],sizeof(float));
  v->alpha=line_color(m->colors[i][0]);v->red=line_color(m->colors[i][1]);
  v->green=line_color(m->colors[i][2]);v->blue=line_color(m->colors[i][3]);
 }
 ssx3_native_produce_line(r,banks,(int32_t)m->vertex_count,m->lines);
}

void ssx3_ui_mesh_set_extent(struct ssx3_ui_mesh *mesh,const float value[3])
{
 if(mesh->vertex_count==4){
  for(unsigned vertex=1;vertex<4;vertex++)
   for(unsigned axis=0;axis<3;axis++)mesh->source_positions[vertex][axis]=mesh->source_positions[0][axis];
  mesh->source_positions[1][0]=ssx3_native_original_add_f32(value[0],mesh->source_positions[1][0]);
  mesh->source_positions[3][1]=ssx3_native_original_add_f32(value[1],mesh->source_positions[3][1]);
  mesh->source_positions[2][0]=ssx3_native_original_add_f32(value[0],mesh->source_positions[2][0]);
  mesh->source_positions[2][1]=ssx3_native_original_add_f32(value[1],mesh->source_positions[2][1]);
 }
 mesh->object.parameters[0]=value[0];mesh->object.parameters[1]=value[1];mesh->object.parameters[2]=value[2];
}
/* 1B0180: store base object color[0..3], then scale each channel by 255.0f
 * with x87 PC24 truncation and broadcast into every mesh vertex color. */
void ssx3_ui_mesh_set_color(struct ssx3_ui_mesh *mesh,const float color[4])
{
 memcpy(mesh->object.color,color,sizeof mesh->object.color);
 if(!mesh->colors||!mesh->vertex_count)return;
 float scaled[4];
 for(unsigned k=0;k<4;k++){
  double product=ssx3_native_pc24_mul_pair_extended(color[k],255.0f);
  int32_t integer=(int32_t)ssx3_native_pc24_integer_low_word(product);
  scaled[k]=ssx3_native_original_i32_f32(integer);
 }
 for(size_t i=0;i<mesh->vertex_count;i++)memcpy(mesh->colors[i],scaled,sizeof scaled);
}
