#include "scene/weather/weather.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/grid_cache.h"
#include <string.h>

void ssx3_native_weather_initialize(struct ssx3_native_weather *w)
{
 memset(w,0,sizeof *w);w->enabled=1;w->density=8.0f;w->size_scale=10.0f;
 w->maximum_size=3.0f;w->angle_scale=-0.01f;
}
void ssx3_native_weather_clear(struct ssx3_native_weather *w)
{
 if(!w)return;
 for(unsigned i=0;i<512;i++){
  ssx3_renderer_grid_cache_release_reader(w->cache,w->entries[i]);w->entries[i]=NULL;
  ssx3_renderer_grid_patch_release(&w->patches[i]);
 }
 w->count=0;w->cache=NULL;
}
void ssx3_native_weather_dispose(struct ssx3_native_weather *w)
{
 ssx3_native_weather_clear(w);
}
/* 1D14D0: disabled/suppressed admission clears the real pending collection.
 * The owning scene has established patch and tile lifetime before this call. */
int ssx3_native_weather_append(struct ssx3_native_weather *w,struct ssx3_renderer_grid_patch *patch)
{
 if(!w)return 0;
 if(!w->enabled||w->suppressed){ssx3_native_weather_clear(w);return 1;}
 if(!patch||w->count>=512)return 0;
 if(!ssx3_renderer_grid_patch_retain_new(patch))return 0;
 w->patches[w->count++]=patch;return 1;
}
int ssx3_native_weather_bind_patch(struct ssx3_native_weather *w,struct ssx3_renderer_grid_cache *cache,
 struct ssx3_renderer_grid_cache_entry *entry,const struct ssx3_renderer_grid_patch *patch)
{
 if(!w||!cache||!entry||!patch||entry->asset_key!=patch->resource_key||
    (w->cache&&w->cache!=cache))return 0;
 for(uint32_t i=0;i<w->count;i++)if(w->patches[i]->resource_key==patch->resource_key){
  if(w->entries[i]){if(w->entries[i]!=entry)return 0;continue;}
  if(!ssx3_renderer_grid_cache_retain_reader(cache,entry))return 0;
  w->cache=cache;w->entries[i]=entry;
 }
 return 1;
}
static int patch_positions(struct ssx3_vk_weather_point_uniforms *uniforms,
 const struct ssx3_native_stream *stream,int32_t first_vertex)
{
 /* One actual patch admission covers all 64 source vertices before any
  * direct position loads. No guest memory facade or per-word observer. */
 if(!stream||!stream->bytes||first_vertex<0)return 0;
 size_t first=(size_t)first_vertex;
 if(first>SIZE_MAX/sizeof(struct ssx3_vk_grid_vertex))return 0;
 size_t offset=first*sizeof(struct ssx3_vk_grid_vertex);
 if(offset>stream->size||64*sizeof(struct ssx3_vk_grid_vertex)>stream->size-offset)return 0;
 const struct ssx3_vk_grid_vertex *vertices=(const void*)(stream->bytes+offset);
 for(unsigned i=0;i<64;i++){
  memcpy(uniforms->patch_positions[i],vertices[i].position,3*sizeof(float));
  uniforms->patch_positions[i][3]=1.0f;
 }
 return 1;
}
/* 1CE5F0. The original command's ignored payload and SDK shader handles are
 * absent; native positions, named numeric inputs and the actual sampled
 * stage replace those protocols. The process collection remains live across
 * the same real Source/MAIN rendezvous, including its reloaded end count. */
void ssx3_native_weather_render(struct ssx3_renderer *r,struct ssx3_native_weather *w)
{
 int ok=1;
 struct ssx3_renderer_grid_patch *held=NULL;
 if(w->count&&w->enabled){
  struct ssx3_render_world *world=r->owner->world;
  if(!world->geometry_group||!r->effect_geometry){ok=0;goto finished;}
  struct ssx3_renderer_grid_cache *cache=(void *)((unsigned char *)world->geometry_group-
   offsetof(struct ssx3_renderer_grid_cache,group));
  if(r->alternate_transform_active){
   ssx3_renderer_restore_standard_transform(r);r->alternate_transform_active=0;
   if(!ssx3_renderer_reset_derived_state(r)){ok=0;goto finished;}
  }
  float inverse[16],rotation[16],combined[16],angles[3];
  memcpy(combined,world->identity_matrix,sizeof combined);
  memcpy(inverse,r->second_transform,sizeof inverse);
  ssx3_native_matrix_rigid_inverse(inverse,world->zero_vector);
  /* Original operation order is Y, X, Z; each quotient is stored before
   * 212958 and its integer-to-F32 correction is stored before subtraction. */
  const unsigned order[3]={1,0,2};const float period=0x1.921fb6p+2f;
  for(unsigned i=0;i<3;i++)angles[order[i]]=ssx3_native_original_mul_f32(inverse[12+order[i]],w->angle_scale);
  for(unsigned i=0;i<3;i++){
   unsigned axis=order[i];
   float quotient=ssx3_native_original_div_f32(angles[axis],period);
   float integral=ssx3_native_original_i32_f32(ssx3_float_to_game_int(quotient));
   angles[axis]=ssx3_native_original_sub_mul_f32(quotient,integral,period);
  }
  /* The X rotation consumes wrapped camera Y, then Y consumes camera X. */
  for(unsigned axis=0;axis<3;axis++){
   if(!ssx3_native_matrix_axis_angle(rotation,world->unit_axes[axis],angles[order[axis]])){ok=0;goto finished;}
   ssx3_native_matrix_multiply(combined,rotation);
  }
  if(!ssx3_renderer_grid_cache_bind(cache,r)){ok=0;goto finished;}
  struct ssx3_native_grid_geometry *geometry=&cache->geometry;
  int32_t stream_index=geometry->rotates?r->frame_number%3:0;
  if(stream_index<0||!geometry->streams[stream_index]){ok=0;goto finished;}
  const struct ssx3_native_stream *stream=geometry->streams[stream_index];
  struct ssx3_vk_weather_point_uniforms uniforms={0};
  uniforms.point_size_limits[0]=ssx3_native_original_mul_f32(r->globals->effect_size_scale,w->size_scale);
  uniforms.point_size_limits[1]=w->minimum_size;uniforms.point_size_limits[2]=w->maximum_size;
  uniforms.patch_sampling[0]=1.5f;uniforms.patch_sampling[1]=6.9f;
  uniforms.patch_sampling[2]=8.0f;uniforms.patch_sampling[3]=9.0f;
  const float direction[4]={0,0,1,0};float transformed[4];
  ssx3_native_project_vector(transformed,direction,r->second_transform);
  ssx3_native_project_vector(uniforms.opacity_direction,transformed,combined);
  for(uint32_t index=0;index<w->count;index++){
   struct ssx3_renderer_grid_patch *patch=w->patches[index];float displacement[3];
   if(!ssx3_renderer_grid_patch_retain_existing(patch)){ok=0;break;}
   held=patch;
   displacement[2]=ssx3_native_original_sub_f32(patch->geometry.minimum[2],patch->geometry.maximum[2]);
   float metric=ssx3_renderer_current_effect_density(r);
   displacement[1]=ssx3_native_original_sub_f32(patch->geometry.minimum[1],patch->geometry.maximum[1]);
   displacement[0]=ssx3_native_original_sub_f32(patch->geometry.minimum[0],patch->geometry.maximum[0]);
   int32_t count=ssx3_native_original_weather_count(displacement,3000000.0f,metric,w->density);
   if(count>=4096)count=4096;else if(count<=0){ssx3_renderer_grid_patch_release(&held);continue;}
   int32_t first_vertex;
   if(w->cache!=cache||!w->entries[index]||w->entries[index]->asset_key!=patch->resource_key||
      !ssx3_renderer_grid_cache_lookup(cache,patch->resource_key,&first_vertex)||
      !patch_positions(&uniforms,stream,first_vertex)){ok=0;break;}
   int32_t seed=ssx3_native_original_weather_seed(patch->geometry.minimum[0],patch->geometry.minimum[1],patch->geometry.minimum[2]);
   const void *vertices;const uint16_t *sequence;
   if(!ssx3_effect_geometry_admit(r->effect_geometry,(uint32_t)seed,(uint32_t)count,32,&vertices,&sequence)){ok=0;break;}
   /* Actual GPU admission copies these bytes and semantic inputs. No pointer
    * to CPU geometry, scene or renderer survives that ownership transfer. */
   memcpy(uniforms.final_transform,r->special_final_rows,sizeof uniforms.final_transform);
   memcpy(uniforms.point_size_denominator,r->special_first_rows[2],sizeof uniforms.point_size_denominator);
   memcpy(uniforms.viewport_scale,r->uploaded_viewport_scale,sizeof uniforms.viewport_scale);
   memcpy(uniforms.viewport_bias,r->uploaded_viewport_bias,sizeof uniforms.viewport_bias);
   if(!ssx3_renderer_submit_weather(r,vertices,(uint32_t)count,&uniforms)){ok=0;break;}
   ssx3_renderer_grid_patch_release(&held);
  }
 }
finished:
 ssx3_renderer_grid_patch_release(&held);
 /* 1D1470 runs even when the collection or global enable is empty. Native
  * failure is distinct from having submitted/completed any GPU work. */
 ssx3_native_weather_clear(w);
 if(!ok)ssx3_renderer_native_fail(r);
}
