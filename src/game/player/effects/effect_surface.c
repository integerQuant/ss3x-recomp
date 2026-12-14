#include "player/effects/effect_surface.h"
#include "player/presentation/texture_sample.h"
#include "grid/actors/actor.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
static float clamp(float v)
{
 enum ssx3_numeric_order lo=ssx3_native_original_compare_f32(v,0);
 if(lo==SSX3_NUM_LESS)return 0;
 enum ssx3_numeric_order hi=ssx3_native_original_compare_f32(v,1);
 return hi==SSX3_NUM_GREATER?1:v;
}
static float interpolate(float a,float b,float t)
{
 double n=ssx3_native_pc24_sub_extended(b,a);
 n=ssx3_native_pc24_mul_extended(n,t);
 return ssx3_native_pc24_add_store(n,a);
}
static float fraction_1000(float a,float b,float t)
{
 double n=ssx3_native_pc24_sub_extended(b,a);
 n=ssx3_native_pc24_mul_extended(n,t);
 n=ssx3_native_pc24_add_memory_extended(n,a);
 n=ssx3_native_pc24_add_memory_extended(n,1000);
 float v=ssx3_native_pc24_store_extended(n);
 return ssx3_native_original_sub_f32(v,ssx3_native_original_i32_f32(ssx3_float_to_game_int(v)));
}
int ssx3_player_effect_surface(struct ssx3_renderer *renderer,const struct ssx3_native_grid_actor *actor,
 const struct ssx3_renderer_grid_patch *patch,float u,float v,const float tint[4],float color[4],float ambient[4])
{
 if(!renderer||!actor||!tint||!color||!ambient)return EINVAL;
 if(!patch||patch->surface_index<0)return 0;
 size_t section=patch->surface_category,group=(uint16_t)patch->surface_index;
 if(!actor->sections.sections||section>=actor->descriptor.section_count ||
    !actor->scheduler.groups||group>=actor->descriptor.group_count)return ENOTSUP;
 if(actor->sections.sections[section].state!=6||actor->scheduler.groups[group].state!=3)return 0;
 float light[4]={0},base[4]={0};
 for(unsigned i=0;i<3;i++) {
  unsigned layer=(patch->geometry.flags>>(i*3))&7u;
  if(layer==5) {
   float x=ssx3_native_original_mul_add_f32(clamp(u),patch->uv.lightmap_extent[0],patch->uv.lightmap_origin[0]);
   float y=ssx3_native_original_mul_add_f32(clamp(v),patch->uv.lightmap_extent[1],patch->uv.lightmap_origin[1]);
   int e=ssx3_player_renderer_sample_texture(renderer,patch->texture_selector[i],x,y,light);if(e)return e;
  }
  if(layer==1) {
   float a=interpolate(patch->uv.corner[0][0],patch->uv.corner[2][0],u);
   float b=interpolate(patch->uv.corner[1][0],patch->uv.corner[3][0],u);
   float x=fraction_1000(a,b,v);
   a=interpolate(patch->uv.corner[0][1],patch->uv.corner[1][1],v);
   b=interpolate(patch->uv.corner[2][1],patch->uv.corner[3][1],v);
   float y=fraction_1000(a,b,u);
   int e=ssx3_player_renderer_sample_texture(renderer,patch->texture_selector[i],x,y,base);if(e)return e;
  }
 }
 float c[4],a[4];
 for(unsigned i=0;i<4;i++) {
  float p=ssx3_native_original_mul_f32(base[i],light[i]);
  p=ssx3_native_original_mul_f32(p,tint[i]);
  c[i]=ssx3_native_original_add_f32(p,p);a[i]=light[i];
 }
 c[0]=a[0]=1;
 memcpy(color,c,sizeof c);memcpy(ambient,a,sizeof a);return 0;
}
