#include "native_ui_mesh.h"
#include "native_renderer_internal.h"
#include "native_renderer_numeric.h"
#include "native_graphics_owner.h"
#include "native_widescreen.h"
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
  m->scaled_positions[i][0]=ssx3_native_original_mul_f32(m->object.scale[0],m->scaled_positions[i][0]);
  m->scaled_positions[i][1]=ssx3_native_original_mul_f32(m->scaled_positions[i][1],m->object.scale[1]);
 }
 if(m->triangles&&m->vertex_count==4&&m->colors&&r->graphics&&r->graphics->color_target==r->default_color_target){
  float margin=ssx3_widescreen_margin(r->graphics->default_width,r->graphics->default_height);
  if(margin>0.0f&&r->camera&&r->camera->projection==0.0f&&r->camera->vector[2]>0.0f)
   margin*=r->camera->vector[2]/640.0f;
  float ox=parent_x+m->object.position[0],oy=parent_y+m->object.position[1];
  unsigned corners=0;int solid=margin>0.0f;
  for(unsigned i=0;i<4&&solid;i++){
   float x=m->scaled_positions[i][0]+ox,y=m->scaled_positions[i][1]+oy;
   if((x!=0.0f&&x!=640.0f)||(y!=0.0f&&y!=480.0f)||memcmp(m->colors[0],m->colors[i],sizeof m->colors[0]))solid=0;
   else corners|=1u<<((x==640.0f?1u:0u)|(y==480.0f?2u:0u));
  }
  if(solid&&corners==15u){
   float left=-margin,right=640.0f+margin,top=0.0f,bottom=480.0f;
   if(r->camera&&r->camera->projection==0.0f&&r->camera->vector[2]>0.0f){
    left=r->camera->vector[0]-margin;right=r->camera->vector[0]+r->camera->vector[2]+margin;
    if(r->camera->vector[3]>0.0f){top=r->camera->vector[1];bottom=r->camera->vector[1]+r->camera->vector[3];}
   }
   for(unsigned i=0;i<4;i++){
    m->scaled_positions[i][0]=(m->scaled_positions[i][0]+ox==0.0f?left:right)-ox;
    m->scaled_positions[i][1]=(m->scaled_positions[i][1]+oy==0.0f?top:bottom)-oy;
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
  ssx3_ui_geometry_draw(r,banks,&g,offset);return;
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
