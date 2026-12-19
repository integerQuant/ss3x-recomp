#include "runtime/render/geometry_cache.h"
#include "rendering/frames/frame_packet.h"
#include "scene/patches/geometry.h"
#include "scene/spatial/patch.h"
#include "scene/patches/shader.h"
#include <stdlib.h>
#include <math.h>
#include <string.h>

static void patch_bounds(struct ssx3_patch_bounds *box,const struct ssx3_vk_patch_vertex *v,unsigned count)
{
 *box=(struct ssx3_patch_bounds){0};
 for(unsigned i=0;i<count;i++)for(unsigned k=0;k<3;k++){
  float x=v[i].position[k];
  if(!(x>=-2.0f&&x<=2.0f))return;
  if(!i||x<box->low[k])box->low[k]=x;
  if(!i||x>box->high[k])box->high[k]=x;
 }
 box->low[3]=box->high[3]=1.0f;
}
static int clip_range(const struct ssx3_patch_bounds *box,const float *row,double *lo,double *hi)
{
 double low=row[3],high=low,sum=fabs(low);
 for(unsigned i=0;i<3;i++){
  double a=(double)row[i]*box->low[i],b=(double)row[i]*box->high[i];
  low+=a<b?a:b;high+=a<b?b:a;
  sum+=fabs(a)+fabs(b);
 }
 if(!(sum<1.0e12))return 0;
 double margin=(1.0+sum)/65536.0;
 *lo=low-margin;*hi=high+margin;return 1;
}
int ssx3_patch_outside_view(const struct ssx3_patch_bounds *box,const struct ssx3_vk_runtime_draw_request *q)
{
 if(!box||box->low[3]!=1.0f||!q||!q->patch_uniforms||!q->shader_viewport||
    q->logical_width!=640||q->logical_height!=480||!q->width||!q->height||
    q->viewport.x!=0||q->viewport.y!=0||q->viewport.width!=(float)q->width||
    q->viewport.height!=(float)q->height)return 0;
 const struct ssx3_vk_patch_uniforms *u=q->patch_uniforms;
 double near_w,far_w;
 if(!clip_range(box,u->clip_rows[3],&near_w,&far_w))return 0;
 if(far_w<0.0)return 1;
 if(near_w<0.0001)return 0;
 for(unsigned i=0;i<2;i++){
  double lo,hi;
  if(!clip_range(box,u->clip_rows[i],&lo,&hi))continue;
  double scale=q->shader_viewport->scale[i],bias=q->shader_viewport->bias[i];
  double aspect=i?1.0:q->canvas_x_scale?q->canvas_x_scale:q->projection_x_scale?q->projection_x_scale:1.0;
  if(!(fabs(scale)<=8192.0&&fabs(bias)<=8192.0&&aspect>=0.125&&aspect<=8.0))continue;
  double first=i?q->scissor_y:q->scissor_x,last=first+(i?q->scissor_height:q->scissor_width);
  double size=i?q->height:q->width,half=i?240.0:320.0;
  double left=half+((first-1.0)*2.0/size-1.0)*half/aspect;
  double right=half+((last+1.0)*2.0/size-1.0)*half/aspect;
  double a=lo*scale,b=hi*scale;
  double low=a<b?a:b,high=a<b?b:a;
  double lower=left-bias-1.0,upper=right-bias+1.0;
  if(high<lower*(lower<0?far_w:near_w)||low>upper*(upper>0?far_w:near_w))return 1;
 }
 return 0;
}

/* 1CC140: position, UV and reflection-normal streams use first_vertex;
 * stream 1 uses variant when nonnegative, otherwise first_vertex. The
 * executor's selected backing already preserves its source key cache. */
static int patch_geometry_fill(struct ssx3_native_patch_geometry *out,struct ssx3_native_frame_packet_arena *arena,
 struct ssx3_vk_patch_vertex **scratch,uint32_t *scratch_cap,
 const struct ssx3_patch_command *command,const struct ssx3_patch_strip *strip,
 const struct ssx3_patch_stream_selection *selected)
{
 if(!out || out->vertices || !command || !strip || !selected ||
    !selected->primary || !selected->normal_color || !strip->indices ||
    !strip->index_count || strip->index_count>strip->admitted_index_count)return 0;
 const struct ssx3_patch_tile *primary=selected->primary,*normal=selected->normal_color;
 const int lit=command->vertex_material==SSX3_PATCH_LIT ||
               command->vertex_material==SSX3_PATCH_LIT_DETAIL;
 const int reflected=command->vertex_material==SSX3_PATCH_LIT_DETAIL ||
                     command->vertex_material==SSX3_PATCH_COLOR_REFLECTED;
 uint32_t min_index=0,max_index=0;
 int compact=arena&&strip->render_indices&&strip->index_count==strip->admitted_index_count;
 if(compact){
  min_index=strip->min_index;max_index=strip->max_index;
  if(min_index>max_index)return 0;
 }else{
  for(uint32_t i=0;i<strip->index_count;i++)
   if(strip->indices[i]>max_index)max_index=strip->indices[i];
 }
 size_t first=command->first_vertex;
 size_t normal_first=command->variant>=0?(uint32_t)command->variant:first;
 if(!primary->positions || !primary->texcoords ||
    !normal->normal_colors || first>primary->position_count ||
    max_index>=primary->position_count-first || first>primary->texcoord_count ||
    max_index>=primary->texcoord_count-first || normal_first>normal->normal_color_count ||
    max_index>=normal->normal_color_count-normal_first)return 0;
 if(reflected && (!primary->normal_colors || first>primary->normal_color_count ||
    max_index>=primary->normal_color_count-first))return 0;
 first+=min_index;normal_first+=min_index;
 uint32_t count=max_index-min_index+1u;
 struct ssx3_vk_patch_vertex *v=NULL;
 unsigned borrowed=0;
 struct ssx3_patch_bounds *bounds=NULL;
 if(arena&&primary->generation&&normal->generation&&first<=UINT32_MAX&&normal_first<=UINT32_MAX){
  if(!arena->geometry_initialized){
   arena->geometry=calloc(1,sizeof *arena->geometry);arena->geometry_initialized=1;
  }
  uint64_t identity[4]={primary->generation,normal->generation,
   ((uint64_t)first<<32)|normal_first,((uint64_t)count<<32)|(unsigned)lit|((unsigned)reflected<<1)};
  int hit;
  size_t bytes=(size_t)count*sizeof *v;
  struct ssx3_geometry_entry *entry=ssx3_geometry_store(arena->geometry,identity,sizeof identity,sizeof identity+sizeof *bounds+bytes,16,&hit);
  if(entry){
   struct ssx3_geometry_entry prepared=*entry;
   bounds=(struct ssx3_patch_bounds *)(arena->geometry->data+prepared.offset+sizeof identity);
   prepared.offset+=sizeof identity+sizeof *bounds;prepared.bytes=(uint32_t)bytes;
   arena->geometry->prepared=prepared;
   v=(struct ssx3_vk_patch_vertex *)(arena->geometry->data+prepared.offset);borrowed=1;
   if(hit){arena->patch_reused+=bytes;goto ready;}
  }
 }
 if(!v&&scratch && scratch_cap){
  if(count>*scratch_cap){
   uint32_t next=*scratch_cap?*scratch_cap*2u:512u;
   if(next<count)next=count;
   struct ssx3_vk_patch_vertex *grown=realloc(*scratch,(size_t)next*sizeof *grown);
   if(!grown)return 0;
   *scratch=grown;*scratch_cap=next;
  }
  v=*scratch;borrowed=1;
 }else if(!v){
  v=malloc((size_t)count*sizeof *v);
  if(!v)return 0;
 }
 for(uint32_t i=0;i<count;i++) {
  memcpy(v[i].position,primary->positions[first+i].xyz,sizeof v[i].position);
  if(lit){
   memcpy(v[i].normal,normal->normal_colors[normal_first+i].normal,sizeof v[i].normal);
   memset(v[i].color,0,sizeof v[i].color);
  }else{
   memset(v[i].normal,0,sizeof v[i].normal);
   memcpy(v[i].color,normal->normal_colors[normal_first+i].rgba,sizeof v[i].color);
  }
  if(reflected)memcpy(v[i].reflection_normal,primary->normal_colors[first+i].normal,sizeof v[i].reflection_normal);
  else memset(v[i].reflection_normal,0,sizeof v[i].reflection_normal);
  memcpy(v[i].uv,primary->texcoords[first+i].uv,sizeof v[i].uv);
 }
 if(bounds)patch_bounds(bounds,v,count);
ready:
 out->bounds=bounds;
 out->indices=compact?strip->render_indices:strip->indices;
 out->skipped_vertices=min_index;
 out->vertices=v;out->vertex_count=count;out->borrowed=borrowed;return 1;
}
int ssx3_native_patch_geometry_copy(struct ssx3_native_patch_geometry *out,
 const struct ssx3_patch_command *command,const struct ssx3_patch_strip *strip,
 const struct ssx3_patch_stream_selection *selected)
{
 return patch_geometry_fill(out,NULL,NULL,NULL,command,strip,selected);
}
int ssx3_native_patch_geometry_prepare(struct ssx3_native_patch_geometry *out,struct ssx3_native_frame_packet_arena *arena,
 struct ssx3_vk_patch_vertex **scratch,uint32_t *scratch_cap,
 const struct ssx3_patch_command *command,const struct ssx3_patch_strip *strip,
 const struct ssx3_patch_stream_selection *selected)
{
 return patch_geometry_fill(out,arena,scratch,scratch_cap,command,strip,selected);
}
void ssx3_native_patch_geometry_close(struct ssx3_native_patch_geometry *geometry)
{
 if(!geometry)return;
 if(!geometry->borrowed)free(geometry->vertices);
 *geometry=(struct ssx3_native_patch_geometry){0};
}
